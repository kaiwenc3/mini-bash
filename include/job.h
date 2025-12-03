
#ifndef _JOB_H_
#define _JOB_H_

#include <sys/types.h>
#include <stdbool.h>

/* Job states */
typedef enum job_state { FOREGROUND, BACKGROUND, SUSPENDED, UNDEFINED } job_state_t;


typedef struct job {
    char *cmd_line;     
    job_state_t state;  
    pid_t pid;          
    int jid;            
} job_t;


bool add_job(job_t *jobs, int max_jobs, pid_t pid, job_state_t state, const char *cmd_line);


bool delete_job(job_t *jobs, int max_jobs, pid_t pid);


void free_jobs(job_t *jobs, int max_jobs);

#endif