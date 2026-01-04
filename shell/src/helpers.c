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
#include "helpers.h"

// **Signal Handling Functions**

void sigchld_handler(int sig)
{
    int status;
    pid_t pid;

    while ((pid = waitpid(-1, &status, WNOHANG)) > 0)
    {
        for (int i = 0; i < background_active_count; i++)
        {
            if (active_processes_background[i].pid == pid)
            {
                if (termination_message_count < MAX_TERMINATION_MESSAGES)
                {
                    if (WIFEXITED(status))
                    {
                        snprintf(termination_messages[termination_message_count], MAX_MESSAGE_LENGTH,
                                 "Background process %d terminated. (exited with status %d)\n", pid, WEXITSTATUS(status));
                    }
                    else if (WIFSIGNALED(status))
                    {
                        snprintf(termination_messages[termination_message_count], MAX_MESSAGE_LENGTH,
                                 "Background process %d terminated. (killed by signal %d)\n", pid, WTERMSIG(status));
                    }
                    termination_message_count++;
                }
            }
        }
        for (int i = 0; i < active_count; i++)
        {
            if (active_processes[i].pid == pid)
            {
                for (int j = i; j < active_count - 1; j++)
                {
                    active_processes[j] = active_processes[j + 1];
                }
                active_count--;
                break;
            }
        }
    }
}

void setup_signal_handling(struct sigaction *act, sigset_t *mask)
{
    act->sa_handler = sigchld_handler;
    act->sa_flags = 0;
    sigemptyset(&act->sa_mask);
    sigaction(SIGCHLD, act, NULL);

    sigemptyset(mask);
    sigaddset(mask, SIGCHLD);
}

// **I/O and Redirection Functions**
void syntax_error()
{
    write(STDERR_FILENO, SYNTAX_ERROR_STR, strlen(SYNTAX_ERROR_STR));
    write(STDERR_FILENO, "\n", 1);
}

void handle_redirections(redirseq *redirs, int ilosc_redir)
{
    while (ilosc_redir > 0)
    {
        ilosc_redir--;
        redir *r = redirs->r;
        if (IS_RIN(r->flags))
        {
            if (open_redirect_file(r, STDIN_FILENO) == -1)
                exit(EXIT_FAILURE);
        }
        else if (IS_ROUT(r->flags) || IS_RAPPEND(r->flags))
        {
            if (open_redirect_file(r, STDOUT_FILENO) == -1)
                exit(EXIT_FAILURE);
        }
        redirs = redirs->next;
    }
}

int open_redirect_file(redir *redirection, int std_fd)
{
    int fd;
    if (IS_RIN(redirection->flags))
    {
        fd = open(redirection->filename, O_RDONLY);
    }
    else if (IS_ROUT(redirection->flags))
    {
        fd = open(redirection->filename, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    }
    else if (IS_RAPPEND(redirection->flags))
    {
        fd = open(redirection->filename, O_WRONLY | O_CREAT | O_APPEND, 0666);
    }
    else
    {
        return -1;
    }

    if (fd == -1)
    {
        problems(errno, redirection->filename);
        return -1;
    }

    dup2(fd, std_fd);
    close(fd);
    return 0;
}

void close_pipe(int *pipes)
{
    if (pipes[0] != -1)
        close(pipes[0]);
    if (pipes[1] != -1)
        close(pipes[1]);
}

// **Counting Functions**
int pipes_number(pipelineseq *ln)
{
    int pipes = 0;
    pipelineseq *tmp = ln;
    do
    {
        pipes++;
        tmp = tmp->next;
    } while (tmp != ln);
    return pipes;
}

int commands_number(commandseq *cma)
{
    int commands = 0;
    commandseq *tmp = cma;
    do
    {
        commands++;
        tmp = tmp->next;
    } while (tmp != cma);
    return commands;
}

int argseq_number(argseq *args)
{
    int argc = 0;
    argseq *tmp = args;
    do
    {
        argc++;
        tmp = tmp->next;
    } while (tmp != args);
    return argc;
}
int redirseq_number(redirseq *red)
{
    int ilosc_redir = 0;
    redirseq *tmp = red;
    do
    {
        ilosc_redir++;
        tmp = tmp->next;
    } while (red != tmp);
    return ilosc_redir;
}

// **Process Handling Functions**
void add_active_process(pid_t pid)
{
    if (active_count < MAX_TER_PROCESSES)
    {
        active_processes[active_count].pid = pid;
        active_processes[active_count].status = 0;
        active_count++;
    }
}

void add_background_proces(pid_t pid)
{
    if (background_active_count < MAX_TER_PROCESSES)
    {
        active_processes_background[background_active_count].pid = pid;
        active_processes_background[background_active_count].status = 0;
        background_active_count++;
    }
}

// **Argument Handling Functions**

void to_char_array(char *argv[], int argc, argseq *args)
{
    argseq *tmp = args;
    for (int j = 0; j < argc; j++)
    {
        argv[j] = tmp->arg;
        tmp = tmp->next;
    }
    argv[argc] = NULL;
}

void change_my_line(char *myline, char *start, size_t size_of_current_line, size_t *counter)
{
    memcpy(myline + *counter, start, size_of_current_line);
    *counter += size_of_current_line;
    myline[*counter] = '\0';
}

void change_counter(size_t *counter, char **start, char *newline_pos)
{
    *counter = 0;
    *start = newline_pos + 1;
}

// **Error Handling Functions**
void problems(int err, char *argv0)
{
    if (err == ENOENT)
    {
        fprintf(stderr, "%s: no such file or directory\n", argv0);
    }
    else if (errno == EACCES)
    {
        fprintf(stderr, "%s: permission denied\n", argv0);
    }
    else
    {
        fprintf(stderr, "%s: exec error\n", argv0);
    }
}
