// The order in which the network thread works. Not thread safe on its own.
#pragma once

#include "../config.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum {
  // These wait for everything else and are dropped once something else comes in
  JOB_PROBE,
  JOB_COVER,
  JOB_SEARCH,
  JOB_CONNECT,
  JOB_PAIR,
  JOB_START,
  JOB_QUIT_APP,
  JOB_RESET_KEYS,
  JOB_STOP
} job_type_t;

typedef struct job {
  job_type_t type;
  uint32_t request;
  int value; // index of the computer, app id or whether to quit the app
  HOST_ENTRY host;
  char pin[5];
  CONFIGURATION config;
  struct job *next;
} job_t;

typedef struct {
  job_t *first;
} job_queue_t;

bool job_is_background(job_type_t type);
// Whether the user is allowed to give up on a job while it is running
bool job_is_cancellable(job_type_t type);

// Takes ownership of the job
void job_queue_push(job_queue_t *queue, job_t *job);
// Returns NULL if there is nothing to do, the caller frees the job
job_t *job_queue_pop(job_queue_t *queue);
// Drops everything but JOB_STOP
void job_queue_cancel(job_queue_t *queue);
