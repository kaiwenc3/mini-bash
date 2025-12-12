#ifndef _HISTORY_H_
#define _HISTORY_H_

#include "shell.h"

void add_history(msh_t *shell, const char *line);
void print_history(msh_t *shell);
char *history_search(msh_t *shell, int index);

#endif
