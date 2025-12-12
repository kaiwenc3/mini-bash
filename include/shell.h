#ifndef SHELL_H
#define SHELL_H

#include <stddef.h>
#include <stdbool.h>
#include "job.h"


extern const int MAX_LINE;     
extern const int MAX_JOBS;     
extern const int MAX_HISTORY;  

typedef struct msh {
    int max_jobs;
    int max_line;
    int max_history;
    job_t *jobs;
    char **history;       // History array
    int history_head;     // Current insertion point (next slot)
    int history_count;    // Total commands entered so far

} msh_t;

extern msh_t *shell;


msh_t *alloc_shell(int max_jobs, int max_line, int max_history);


char *parse_tok(char *line, int *job_type);


char **separate_args(char *line, int *argc, bool *is_builtin);


int evaluate(msh_t *shell, char *line);

void exit_shell(msh_t *shell);

bool has_background_jobs();

#endif
