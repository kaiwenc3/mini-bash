#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "job.h"

static int next_jid(job_t *jobs, int max_jobs) {
    for (int i = 0; i < max_jobs; i++) {
        if (jobs[i].cmd_line == NULL) {
            return i + 1;   // jid is 1-indexed
        }
    }
    return -1;  // full
}

bool add_job(job_t *jobs, int max_jobs, pid_t pid, job_state_t state, const char *cmd_line)
{
    if (jobs == NULL || cmd_line == NULL || pid <= 0)
        return false;

    int jid = next_jid(jobs, max_jobs);
    if (jid == -1) {
        
        return false;
    }

    int index = jid - 1;


    char *copy = strdup(cmd_line);
    if (!copy) {
        perror("strdup");
        return false;
    }

    jobs[index].pid = pid;
    jobs[index].jid = jid;
    jobs[index].cmd_line = copy;
    jobs[index].state = state;

    return true;
}

bool delete_job(job_t *jobs, int max_jobs, pid_t pid)
{
    if (jobs == NULL || pid <= 0)
        return false;

    for (int i = 0; i < max_jobs; i++) {
        if (jobs[i].cmd_line != NULL && jobs[i].pid == pid) {

            free(jobs[i].cmd_line); 
            jobs[i].cmd_line = NULL;

            jobs[i].pid = 0;
            jobs[i].jid = 0;
            jobs[i].state = UNDEFINED;

            return true;
        }
    }

    return false; // pid not found
}

void free_jobs(job_t *jobs, int max_jobs)
{
    if (jobs == NULL) return;

    for (int i = 0; i < max_jobs; i++) {
        if (jobs[i].cmd_line != NULL) {
            free(jobs[i].cmd_line);
            jobs[i].cmd_line = NULL;
        }
    }

    free(jobs);
}
