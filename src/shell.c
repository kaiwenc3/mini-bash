#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

#include "shell.h"
#include "history.h"
#include "signal_handlers.h"
#include <signal.h>

/* Define the constants declared in the header */
const int MAX_LINE    = 1024;
const int MAX_JOBS    = 16;
const int MAX_HISTORY = 10;

msh_t *shell = NULL;

extern char **environ;

/*basic shell allocation / teardown*/

msh_t *alloc_shell(int max_jobs, int max_line, int max_history)
{
    msh_t *shell = malloc(sizeof(msh_t));
    if (!shell) return NULL;

    shell->max_jobs = (max_jobs == 0) ? MAX_JOBS : max_jobs;
    shell->max_line = (max_line == 0) ? MAX_LINE : max_line;
    shell->max_history = (max_history == 0) ? MAX_HISTORY : max_history;

    // allocate job array
    shell->jobs = malloc(sizeof(job_t) * shell->max_jobs);
    if (!shell->jobs) {
        free(shell);
        return NULL;
    }

    // initialize job slots
    for (int i = 0; i < shell->max_jobs; i++) {
        shell->jobs[i].cmd_line = NULL;
        shell->jobs[i].pid = 0;
        shell->jobs[i].jid = 0;
        shell->jobs[i].state = UNDEFINED;
    }

    // initialize history
    shell->history = calloc(shell->max_history, sizeof(char*));
    shell->history_head = 0;
    shell->history_count = 0;

    initialize_signal_handlers();

    return shell;
}

void exit_shell(msh_t *shell)
{
    if (shell == NULL) return;

    free_jobs(shell->jobs, shell->max_jobs); // free job array
    
    // Free history
    if (shell->history) {
        for (int i = 0; i < shell->max_history; i++) {
            if (shell->history[i]) free(shell->history[i]);
        }
        free(shell->history);
    }
    
    free(shell);
}

/* parse_tok implementation */

char *parse_tok(char *line, int *job_type)
{
    static char *next = NULL;

    if (job_type == NULL) {
        return NULL;
    }

    if (line != NULL) {
        next = line;
    }

    if (next == NULL || *next == '\0') {
        *job_type = -1;
        return NULL;
    }

    char *start = next;

    while (*next != '\0' && *next != ';' && *next != '&') {
        next++;
    }

    char sep = *next;          /* ';', '&', or '\0' */

    if (sep == ';' || sep == '&') {
        *next = '\0'; 
        next++;
    } else { 
        next = NULL;
    }


    char *s = start;
    while (*s != '\0' && isspace((unsigned char)*s)) {
        s++;
    }
    
    if (*s == '\0') {
        return parse_tok(NULL, job_type);
    }

    if (sep == '&') {
        *job_type = 0;          /* BACKGROUND */
    } else {                    /* ';' or '\0' */
        *job_type = 1;          /* FOREGROUND */
    }

    return start;
}


/* separate_args implementation*/

char **separate_args(char *line, int *argc, bool *is_builtin)
{
    if (argc == NULL) {
        return NULL;
    }

    if (is_builtin != NULL) {
        *is_builtin = false;   /* we ignore builtins for now */
    }

    if (line == NULL) {
        *argc = 0;
        return NULL;
    }

    /* Skip leading whitespace */
    char *p = line;
    while (*p != '\0' && isspace((unsigned char)*p)) {
        p++;
    }

    if (*p == '\0') {
        /* no arguments */
        *argc = 0;
        return NULL;
    }

    /* First pass: count words */
    int count = 0;
    int in_word = 0;
    for (char *q = p; *q != '\0'; q++) {
        if (!isspace((unsigned char)*q)) {
            if (!in_word) {
                in_word = 1;
                count++;
            }
        } else {
            in_word = 0;
        }
    }

    if (count == 0) {
        *argc = 0;
        return NULL;
    }

    /* Allocate argv array: count args + 1 for NULL */
    char **argv = malloc(sizeof(char *) * (count + 1));
    if (argv == NULL) {
        perror("malloc");
        *argc = 0;
        return NULL;
    }

    /* Second pass: extract words */
    int idx = 0;
    while (*p != '\0' && idx < count) {
        /* skip whitespace */
        while (*p != '\0' && isspace((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') break;

        char *start = p;
        while (*p != '\0' && !isspace((unsigned char)*p)) {
            p++;
        }

        size_t len = (size_t)(p - start);
        char *arg = malloc(len + 1);
        if (arg == NULL) {
            perror("malloc");
            /* clean up what we already allocated */
            for (int i = 0; i < idx; i++) {
                free(argv[i]);
            }
            free(argv);
            *argc = 0;
            return NULL;
        }

        memcpy(arg, start, len);
        arg[len] = '\0';
        argv[idx++] = arg;
    }

    argv[idx] = NULL;
    *argc = idx;

    return argv;
}

/* Helper to check if a command is a builtin */
bool is_builtin(char *cmd) {
    if (cmd == NULL) return false;
    if (strcmp(cmd, "jobs") == 0) return true;
    if (strcmp(cmd, "bg") == 0) return true;
    if (strcmp(cmd, "fg") == 0) return true;
    if (strcmp(cmd, "kill") == 0) return true;
    if (strcmp(cmd, "exit") == 0) return true;
    // History and !N are optional, but we can add hooks if implemented
    if (strcmp(cmd, "history") == 0) return true;
    if (cmd[0] == '!') return true;
    return false;
}

/* Helper to wait for foreground job */
void waitfg(pid_t pid) {
    while (1) {
        bool is_fg = false;
        for (int i = 0; i < shell->max_jobs; i++) {
            if (shell->jobs[i].pid == pid && shell->jobs[i].state == FOREGROUND) {
                is_fg = true;
                break;
            }
        }
        if (!is_fg) break;
        usleep(100000);  // Sleep 100ms instead of 1s for faster response
    }
}

/* Helper to check if there are any background jobs */
bool has_background_jobs() {
    for (int i = 0; i < shell->max_jobs; i++) {
        if (shell->jobs[i].cmd_line != NULL && 
            (shell->jobs[i].state == BACKGROUND || shell->jobs[i].state == SUSPENDED)) {
            return true;
        }
    }
    return false;
}

/* Builtin commands implementation */
char *builtin_cmd(char **argv) {
    if (strcmp(argv[0], "jobs") == 0) {
        for (int i = 0; i < shell->max_jobs; i++) {
            if (shell->jobs[i].cmd_line != NULL) {
                const char *state_str = "RUNNING";
                if (shell->jobs[i].state == SUSPENDED) state_str = "Stopped";
                printf("[%d] %d %s %s\n", shell->jobs[i].jid, shell->jobs[i].pid, state_str, shell->jobs[i].cmd_line);
            }
        }
        return NULL;
    }
    else if (strcmp(argv[0], "bg") == 0 || strcmp(argv[0], "fg") == 0) {
        if (argv[1] == NULL) {
            printf("%s command requires PID or %%jobid argument\n", argv[0]);
            return NULL;
        }
        job_t *job = NULL;
        int id = -1;
        if (argv[1][0] == '%') {
            id = atoi(&argv[1][1]);
            for (int i = 0; i < shell->max_jobs; i++) {
                if (shell->jobs[i].jid == id) {
                    job = &shell->jobs[i];
                    break;
                }
            }
        } else {
            id = atoi(argv[1]);
            for (int i = 0; i < shell->max_jobs; i++) {
                if (shell->jobs[i].pid == id) {
                    job = &shell->jobs[i];
                    break;
                }
            }
        }

        if (job == NULL) {
            printf("%s: No such job\n", argv[1]);
            return NULL;
        }

        if (strcmp(argv[0], "bg") == 0) {
            job->state = BACKGROUND;
            printf("[%d] %d %s %s\n", job->jid, job->pid, "RUNNING", job->cmd_line); // bg usually prints
            kill(-job->pid, SIGCONT);
        } else {
            job->state = FOREGROUND;
            kill(-job->pid, SIGCONT);
            waitfg(job->pid);
        }
        return NULL;
    }
    else if (strcmp(argv[0], "kill") == 0) {
        if (argv[1] == NULL || argv[2] == NULL) {
             printf("usage: kill SIG_NUM PID\n");
             return NULL;
        }
        int sig = atoi(argv[1]);
        pid_t pid = atoi(argv[2]);
        
        if (sig != 2 && sig != 9 && sig != 18 && sig != 19) {
            // Note: user instructions say output "error: invalid signal number"
            printf("error: invalid signal number\n");
            return NULL;
        }
        
        if (kill(pid, sig) < 0) {
            perror("kill");
        }
        return NULL;
    }
    else if (strcmp(argv[0], "history") == 0) {
        print_history(shell);
        return NULL;
    }
    else if (argv[0][0] == '!') {
         return NULL;
    }
    
    return NULL;
}

int evaluate(msh_t *shell, char *line)
{
    if (shell == NULL || line == NULL) {
        return 0;
    }
    
    // History expansion handling
    if (line[0] == '!') {
         int target_idx = atoi(&line[1]);
         char *expanded = history_search(shell, target_idx);
         if (expanded == NULL) {
             printf("%s: event not found\n", line); // bash style error
             return 0; // Don't continue
         }
         printf("%s\n", expanded); // "This command must display to the user the command that was chosen"
         // Recursive call with actual command
         return evaluate(shell, expanded);
    }

    if ((int)strlen(line) > shell->max_line) {
        /* FIX: Print to stdout for test compatibility */
        printf("error: reached the maximum line limit\n");
        return 0;
    }
    
    int should_exit = 0;
    
    // Add to history if not !N and valid
    bool empty = true;
    for(int i=0; line[i]; i++) { 
        if(!isspace((unsigned char)line[i])) { 
            empty = false; 
            break;
        } 
    }
    
    if (!empty) {
         add_history(shell, line);
    }

    int job_type;
    char *job = parse_tok(line, &job_type);
    
    sigset_t mask, prev_mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGCHLD);

    while (job != NULL) {
        int argc = 0;
        bool is_builtin_arg = false;
        char **argv = separate_args(job, &argc, &is_builtin_arg);

        if (argv != NULL && argc > 0) {
            if (strcmp(argv[0], "exit") == 0) {
                should_exit = 1;
                for (int i = 0; i < argc; i++) free(argv[i]);
                free(argv);
                break;
            }
            
            if (is_builtin(argv[0])) {
                builtin_cmd(argv);
            } else {
                // Not a builtin, execute external command
                sigprocmask(SIG_BLOCK, &mask, &prev_mask); /* Block SIGCHLD */
                
                pid_t pid = fork();
                if (pid == 0) {
                    /* Child */
                    setpgid(0, 0); /* Create new process group */
                    sigprocmask(SIG_SETMASK, &prev_mask, NULL); /* Unblock signals */
                    
                    execve(argv[0], argv, environ);
                    printf("%s: Command not found.\n", argv[0]);
                    _exit(1);
                } else if (pid > 0) {
                    /* Parent */
                    job_state_t state = (job_type == 1) ? FOREGROUND : BACKGROUND;
                    add_job(shell->jobs, shell->max_jobs, pid, state, job);
                    
                    /* CRITICAL: Unblock signals BEFORE waiting so signal handler can run */
                    sigprocmask(SIG_SETMASK, &prev_mask, NULL); /* Unblock signals */
                    
                    if (state == FOREGROUND) {
                        waitfg(pid);
                    } else {
                        // Background job - do not print anything here as per test expectations
                    }
                } else {
                    perror("fork");
                    // Unblock if fork failed
                     sigprocmask(SIG_SETMASK, &prev_mask, NULL);
                }
            }
        }
        if (argv) {
             for (int i=0; i<argc; i++) free(argv[i]); 
             free(argv);
        }
        job = parse_tok(NULL, &job_type);
    }
    return should_exit;
}
