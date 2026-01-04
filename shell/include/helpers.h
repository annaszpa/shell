#ifndef _HELPERS_H_
#define _HELPERS_H_

#define MAX_TER_PROCESSES 7
#define MAX_MSG_BUFFER 1024
#define MAX_TERMINATION_MESSAGES 128
#define MAX_MESSAGE_LENGTH 256


typedef struct
{
    pid_t pid;
    int status;
} active_process;


extern active_process active_processes[MAX_TER_PROCESSES];
extern volatile int active_count;
extern active_process active_processes_background[MAX_TER_PROCESSES];
extern volatile int background_active_count;
extern int pr;
extern char termination_messages[MAX_TERMINATION_MESSAGES][MAX_MESSAGE_LENGTH];
extern volatile int termination_message_count;


void sigchld_handler(int sig);
void setup_signal_handling(struct sigaction *act, sigset_t *mask);

void syntax_error();
void handle_redirections(redirseq *redirs, int ilosc_redir);
int open_redirect_file(redir *redirection, int std_fd);
void close_pipe(int *pipes);

int pipes_number(pipelineseq *ln);
int commands_number(commandseq *cma);
int argseq_number(argseq *args);
int redirseq_number(redirseq *red);

void add_active_process(pid_t pid);
void add_background_proces(pid_t pid);

void to_char_array(char *argv[], int argc, argseq *args);
void change_my_line(char *myline, char *start, size_t size_of_current_line, size_t *counter);
void change_counter(size_t *counter, char **start, char *newline_pos);

void problems(int err, char *argv0);

#endif /* !_HELPERS_H_ */
