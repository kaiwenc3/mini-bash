
  #ifndef _JOB_H_
  #define _JOB_H_ 

  #include <sys/types.h>

  typedef enum job_state{FOREGROUND, BACKGROUND, SUSPENDED, UNDEFINED} job_state_t; 

  // Represents a job in a shell. 
  typedef struct job {
      char *cmd_line;     // The command line for this specific job. 
      job_state_t state;  // The current state for this job 
      pid_t pid;          // The process id for this job 
      int jid;            // The job number for this job 
  }job_t;

  #endif 
  