#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "history.h"
#include "shell.h"

void add_history(msh_t *shell, const char *line) {
    if (!shell || !line || strlen(line) == 0) return;

    // Free existing line at current head if valid
    if (shell->history[shell->history_head]) {
        free(shell->history[shell->history_head]);
    }

    // Add new line
    shell->history[shell->history_head] = strdup(line);
    
    // Update head and count
    shell->history_head = (shell->history_head + 1) % shell->max_history;
    shell->history_count++;
}

void print_history(msh_t *shell) {
    if (!shell) return;
    
    int start = 1;
    if (shell->history_count > shell->max_history) {
        start = shell->history_count - shell->max_history + 1;
    }

   
    
    for (int i = start; i <= shell->history_count; i++) {
        
        char *cmd = history_search(shell, i);
        if (cmd) {
             printf("%5d  %s\n", i, cmd);
        }
    }
}

char *history_search(msh_t *shell, int index) {
    if (!shell || index <= 0 || index > shell->history_count) return NULL;
    
    if (shell->history_count > shell->max_history && 
        index <= (shell->history_count - shell->max_history)) {
        return NULL;
    }
    
    
    int diff = shell->history_count - index;
    int phys_idx = (shell->history_head - 1 - diff) % shell->max_history;
    if (phys_idx < 0) phys_idx += shell->max_history;
    
    return shell->history[phys_idx];
}
