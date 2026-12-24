#include "job_queue.h"

#include <stdlib.h>

bool job_is_background(job_type_t type)
{
  return type == JOB_PROBE || type == JOB_COVER;
}

bool job_is_cancellable(job_type_t type)
{
  return job_is_background(type) || type == JOB_SEARCH || type == JOB_CONNECT || type == JOB_PAIR;
}

static bool replaces(const job_t *job, const job_t *old)
{
  if (!job_is_background(old->type))
    return false;
  if (!job_is_background(job->type))
    return true;
  return job->type == old->type && job->request != old->request;
}

void job_queue_push(job_queue_t *queue, job_t *job)
{
  job_t **link = &queue->first;
  while (*link != NULL) {
    job_t *old = *link;
    if (replaces(job, old)) {
      *link = old->next;
      free(old);
    } else {
      link = &old->next;
    }
  }
  job->next = NULL;
  *link = job;
}

job_t *job_queue_pop(job_queue_t *queue)
{
  job_t *job = queue->first;
  if (job != NULL)
    queue->first = job->next;
  return job;
}

void job_queue_cancel(job_queue_t *queue)
{
  job_t **link = &queue->first;
  while (*link != NULL) {
    job_t *old = *link;
    if (old->type != JOB_STOP) {
      *link = old->next;
      free(old);
    } else {
      link = &old->next;
    }
  }
}
