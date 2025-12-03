#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

#include "shell.h"

/* Define the constants declared in the header */
const int MAX_LINE    = 1024;
const int MAX_JOBS    = 16;
const int MAX_HISTORY = 10;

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

    return shell;
}

void exit_shell(msh_t *shell)
{
    if (shell == NULL) return;

    free_jobs(shell->jobs, shell->max_jobs); // free job array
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

/* basic evaluate (without full job module yet)  */

int evaluate(msh_t *shell, char *line)
{
    if (shell == NULL || line == NULL) {
        return 0;
    }

    if ((int)strlen(line) > shell->max_line) {
        /* FIX: Print to stdout for test compatibility */
        printf("error: reached the maximum line limit\n");
        return 0;
    }
    
    
    int should_exit = 0;
    int job_type;
    char *job = parse_tok(line, &job_type);
    

    while (job != NULL) {
        int argc = 0;
        bool is_builtin = false;
        char **argv = separate_args(job, &argc, &is_builtin);

        if (argv != NULL && argc > 0) {
            if (strcmp(argv[0], "exit") == 0) {
                should_exit = 1;
                for (int i = 0; i < argc; i++) free(argv[i]);
                free(argv);
                break;
            }
            
            pid_t pid = fork();
            if (pid == 0) {
                execve(argv[0], argv, environ);
                perror("execve");
                _exit(1);
            } else if (pid > 0) {
                job_state_t state = (job_type == 1) ? FOREGROUND : BACKGROUND;
                add_job(shell->jobs, shell->max_jobs, pid, state, job);
                if (state == FOREGROUND) {
                    int status;
                    waitpid(pid, &status, 0);
                    delete_job(shell->jobs, shell->max_jobs, pid);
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
