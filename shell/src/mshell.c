#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <stdbool.h>
#include <fcntl.h>

#include "config.h"
#include "siparse.h"
#include "utils.h"
#include "builtins.h"
#include "helpers.h"

#define MAX_TER_PROCESSES 7
#define MAX_TERMINATION_MESSAGES 128
#define MAX_MESSAGE_LENGTH 256

char termination_messages[MAX_TERMINATION_MESSAGES][MAX_MESSAGE_LENGTH];
volatile int termination_message_count = 0;

active_process active_processes[MAX_TER_PROCESSES];
active_process active_processes_background[MAX_TER_PROCESSES];

volatile int active_count = 0;
volatile int background_active_count = 0;
int if_prompt = 0;

void execute_command(int ilosc_komend, int in_background, commandseq *cma, sigset_t prev_mask)
{
    command * com;
    int pipes[2];
    int prev_pipes[2] = {-1, -1};
    while (ilosc_komend > 0)
        {
            com = cma->com;
            cma = cma->next;
            ilosc_komend--;

            if (com == NULL || com->args == NULL || com->args->arg[0] == NULL)
            {
                continue;
            }

            int argc = argseq_number(com->args);
            char *argv[argc + 1];
            to_char_array(argv, argc, com->args);

            int (*fun)(char **) = NULL;
            if (wbudowane(argv[0], &fun) == 1)
            {
                int w = fun(argv);
                if (w != 0)
                    fprintf(stderr, "Builtin %s error.\n", argv[0]);
                continue;
            }
            else
            {
                if (ilosc_komend > 0)
                {
                    if (pipe(pipes) == -1)
                    {
                        perror("Pipe error");
                        exit(EXIT_FAILURE);
                    }
                }

                pid_t pid = fork();
                if (pid < 0)
                {
                    perror("Fork error");
                    exit(EXIT_FAILURE);
                }
                else if (pid == 0)
                {
                    if (in_background)
                    {
                        setsid();
                    }
                    if (prev_pipes[0] != -1)
                    {
                        dup2(prev_pipes[0], STDIN_FILENO);
                        close(prev_pipes[0]);
                        close(prev_pipes[1]);
                    }

                    if (ilosc_komend > 0)
                    {
                        close(pipes[0]);
                        dup2(pipes[1], STDOUT_FILENO);
                        close(pipes[1]);
                    }

                    sigprocmask(SIG_SETMASK, &prev_mask, NULL);

                    redirseq *red = com->redirs;

                    if (red != NULL)
                    {
                        int ilosc_redir = redirseq_number(red);
                        handle_redirections(red, ilosc_redir);
                    }
                    execvp(argv[0], argv);
                    problems(errno, argv[0]);
                    exit(EXIT_FAILURE);
                }
                else
                {
                    if (!in_background)
                    {
                        add_active_process(pid);
                    }
                    else
                    {
                        add_background_proces(pid);
                    }

                    if (prev_pipes[0] != -1)
                    {
                        close(prev_pipes[0]);
                        close(prev_pipes[1]);
                    }

                    if (ilosc_komend > 0)
                    {
                        prev_pipes[0] = pipes[0];
                        prev_pipes[1] = pipes[1];
                    }
                }
            }
        }
}

void execute_pipeline(int ilosc_pipe, pipelineseq * ln, sigset_t mask, sigset_t prev_mask)
{
    while (ilosc_pipe > 0)
    {
        sigprocmask(SIG_BLOCK, &mask, NULL);
        ilosc_pipe--;
        commandseq *cma = ln->pipeline->commands;
        int in_background = ln->pipeline->flags & INBACKGROUND;
        int ilosc_komend = commands_number(cma);

        int cmd_index = 0;
        execute_command(ilosc_komend, in_background, cma,prev_mask);
        sigset_t temp_sigset;
        sigfillset(&temp_sigset);
        sigdelset(&temp_sigset, SIGCHLD);
        while (active_count > 0)
        {
            sigsuspend(&temp_sigset);
        }
        sigprocmask(SIG_UNBLOCK, &mask, NULL);

        ln = ln->next;
    }
}

int main(int argc, char *argv[])
{
    pipelineseq *ln;
    char buf[MAX_LINE_LENGTH + 1];
    char myline[MAX_LINE_LENGTH + 1];
    ssize_t n;
    struct stat statbuf;
    ssize_t counter = 0;

    struct sigaction act;
    sigset_t mask, sigint_mask, prev_mask;
    setup_signal_handling(&act, &mask);

    sigemptyset(&sigint_mask);
    sigaddset(&sigint_mask, SIGINT);
    sigprocmask(SIG_BLOCK, &sigint_mask, &prev_mask);

    fstat(STDIN_FILENO, &statbuf);

    while (1)
    {   
        if_prompt = 0;
        if (S_ISCHR(statbuf.st_mode))
        {
            for (int i = 0; i < termination_message_count; i++)
            {
                write(STDOUT_FILENO, termination_messages[i], strlen(termination_messages[i]));
            }
            write(STDOUT_FILENO, PROMPT_STR, strlen(PROMPT_STR));
            if_prompt = 1;
        }
        termination_message_count = 0;
        n = read(STDIN_FILENO, buf, MAX_LINE_LENGTH);
        
        if(n<0)
        {
            continue;
        }

        if (n == 0)
            exit(0);

        if(n == -1)
        {
            continue;
        }

        if (n < 0 || n > MAX_LINE_LENGTH)
        {
            syntax_error();
            continue;
        }
        active_count = 0;
        ssize_t i = 0;
        char *start = buf;
        char *newline_pos;
        size_t size_of_current_line = 0;
        while ((newline_pos = memchr(start, '\n', buf + n - start)) != NULL)
        {
            size_of_current_line = newline_pos - start;

            if (counter + size_of_current_line > MAX_LINE_LENGTH)
            {
                syntax_error();
                counter = 0;
                start = newline_pos + 1;
                continue;
            }

            change_my_line(myline, start, size_of_current_line, &counter);

            ln = parseline(myline);
            if (ln == NULL)
            {
                change_counter(&counter, &start, newline_pos);
                syntax_error();
                continue;
            }

            int ilosc_pipe = pipes_number(ln);
            execute_pipeline(ilosc_pipe, ln, mask, prev_mask);
            change_counter(&counter, &start, newline_pos);
        }

        if (start < buf + n)
        {
            size_t remaining_length = buf + n - start;
            counter += remaining_length;
            if (counter <= MAX_LINE_LENGTH)
            {
                counter -= remaining_length;
                change_my_line(myline, start, remaining_length, &counter);
            }
        }
    }

    return 0;
}
