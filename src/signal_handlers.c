#include "signal_handlers.h" 
#include <unistd.h> 
#include <string.h> 
#include <ctype.h> 
#include <signal.h> 
#include <stdlib.h> 
#include <errno.h> 
#include <stdio.h>
#include <sys/wait.h> 
#include "shell.h"


void sigchld_handler(int sig) { 
    (void)sig; 
    int olderrno = errno;
    int status;
    pid_t pid;

    while ((pid = waitpid(-1, &status, WNOHANG | WUNTRACED | WCONTINUED)) > 0) {
        if (WIFEXITED(status) || WIFSIGNALED(status)) {
            delete_job(shell->jobs, shell->max_jobs, pid);
        } else if (WIFSTOPPED(status)) {
            for (int i = 0; i < shell->max_jobs; i++) {
                if (shell->jobs[i].pid == pid) {
                    shell->jobs[i].state = SUSPENDED;
                    // Print info about stopped job
                    printf("[%d] %d Stopped %s\n", shell->jobs[i].jid, shell->jobs[i].pid, shell->jobs[i].cmd_line);
                    break;
                }
            }
        } else if (WIFCONTINUED(status)) {
            for (int i = 0; i < shell->max_jobs; i++) {
                if (shell->jobs[i].pid == pid) {
                     if (shell->jobs[i].state == SUSPENDED) {
                        shell->jobs[i].state = BACKGROUND; 
                     }
                     break;
                }
            }
        }
    }
    errno = olderrno;
} 


void sigint_handler(int sig) { 
    (void)sig; // Suppress unused warning
    if (shell == NULL) return;
    int olderrno = errno;
    for (int i = 0; i < shell->max_jobs; i++) {
        if (shell->jobs[i].state == FOREGROUND) {
            kill(-shell->jobs[i].pid, SIGINT);
            break;
        }
    }
    errno = olderrno;
} 


void sigtstp_handler(int sig) { 
    (void)sig; // Suppress unused warning
    if (shell == NULL) return;
    int olderrno = errno;
    for (int i = 0; i < shell->max_jobs; i++) {
        if (shell->jobs[i].state == FOREGROUND) {
            kill(-shell->jobs[i].pid, SIGTSTP);
            break;
        }
    }
    errno = olderrno;
} 


typedef void handler_t(int); 
handler_t *setup_handler(int signum, handler_t *handler) { 
    struct sigaction action, old_action; 
    action.sa_handler = handler; 
    sigemptyset(&action.sa_mask); /* block sigs of type being handled */ 
    action.sa_flags = SA_RESTART; /* restart syscalls if possible */ 
    if (sigaction(signum, &action, &old_action) < 0) { 
        perror("Signal error"); 
        exit(1); 
    } 
    return (old_action.sa_handler); 
} 

void initialize_signal_handlers() { 
    // sigint handler: Catches SIGINT (ctrl-c) signals. 
    setup_handler(SIGINT, sigint_handler); /* ctrl-c */ 
    // sigtstp handler: Catches SIGTSTP (ctrl-z) signals. 
    setup_handler(SIGTSTP, sigtstp_handler); /* ctrl-z */ 
    // sigchld handler: Catches SIGCHILD signals. 
    setup_handler(SIGCHLD, sigchld_handler); /* Terminated or stopped child */ 
}
