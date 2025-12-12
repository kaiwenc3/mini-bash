#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <getopt.h>
#include <ctype.h>
#include <string.h>

#include "shell.h"
#include "job.h"


static void print_usage() {
    printf("usage: msh [-s NUMBER] [-j NUMBER] [-l NUMBER]\n");
}

static int is_positive_int(const char *s) {
    if (s == NULL || *s == '\0')
        return 0;
    for (int i = 0; s[i]; i++) {
        if (!isdigit((unsigned char)s[i]))
            return 0;
    }
    /* must be > 0 */
    return atoi(s) > 0;
}

int main(int argc, char **argv)
{
    int max_s = 0;  // -s
    int max_j = 0;  // -j
    int max_l = 0;  // -l

    int opt;
    opterr = 0;  

    while ((opt = getopt(argc, argv, "s:j:l:")) != -1) {
        switch (opt) {

        case 's':
            if (!is_positive_int(optarg)) {
                print_usage();
                return 1;
            }
            max_s = atoi(optarg);
            break;

        case 'j':
            if (!is_positive_int(optarg)) {
                print_usage();
                return 1;
            }
            max_j = atoi(optarg);
            break;

        case 'l':
            if (!is_positive_int(optarg)) {
                print_usage();
                return 1;
            }
            max_l = atoi(optarg);
            break;

        default:
            print_usage();
            return 1;
        }
    }

    if (optind != argc) {
        print_usage();
        return 1;
    }

    shell = alloc_shell(max_j, max_l, max_s);
    if (shell == NULL) {
        fprintf(stderr, "failed to allocate shell\n");
        return 1;
    }

    char *line = NULL;
    size_t len = 0;

    while (1) {
        
        printf("msh> ");
        fflush(stdout);

        ssize_t nread = getline(&line, &len, stdin);

        if (nread == -1) {
            // EOF reached - wait for background jobs before exiting
            while (has_background_jobs()) {
                usleep(100000);  // Sleep 100ms for faster response
            }
            free(line);
            exit_shell(shell);
            return 0;
        }

        if (nread > 0 && line[nread - 1] == '\n') {
            line[nread - 1] = '\0';
            nread--;
        }
 
        if (nread > 0 && line[nread - 1] == '\r') {
            line[nread - 1] = '\0';
        }

        if (evaluate(shell, line)) {
            // Wait for all background jobs to complete before exiting
            while (has_background_jobs()) {
                usleep(100000);  
            }
            free(line);
            exit_shell(shell);
            return 0;
        }

        free(line);
        line = NULL; 
    }

    free(line);
    exit_shell(shell);
    return 0;
}