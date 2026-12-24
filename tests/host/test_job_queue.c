#include "test.h"
#include "job_queue.h"

static job_queue_t queue;

static void push(job_type_t type, uint32_t request, int value) {
  job_t *job = calloc(1, sizeof(*job));
  job->type = type;
  job->request = request;
  job->value = value;
  job_queue_push(&queue, job);
}

static void expect(int type, uint32_t request, int value) {
  job_t *job = job_queue_pop(&queue);
  CHECK(job != NULL);
  CHECK_INT(job->type, type);
  CHECK_INT(job->request, request);
  CHECK_INT(job->value, value);
  free(job);
}

static void expect_empty(void) {
  CHECK(job_queue_pop(&queue) == NULL);
}

static void test_order(void) {
  expect_empty();
  push(JOB_STOP, 1, 1);
  push(JOB_CONNECT, 2, 0);
  expect(JOB_STOP, 1, 1);
  expect(JOB_CONNECT, 2, 0);
  expect_empty();
}

static void test_background_is_dropped(void) {
  push(JOB_COVER, 1, 100);
  push(JOB_PROBE, 2, 0);
  push(JOB_PROBE, 2, 1);
  push(JOB_START, 3, 7);
  expect(JOB_START, 3, 7);
  expect_empty();
}

static void test_search(void) {
  CHECK(!job_is_background(JOB_SEARCH));
  CHECK(job_is_cancellable(JOB_SEARCH));
}

static void test_background_waits(void) {
  push(JOB_CONNECT, 1, 0);
  push(JOB_COVER, 2, 100);
  push(JOB_COVER, 2, 101);
  expect(JOB_CONNECT, 1, 0);
  expect(JOB_COVER, 2, 100);
  expect(JOB_COVER, 2, 101);
  expect_empty();
}

static void test_new_probes_replace_old_ones(void) {
  push(JOB_PROBE, 1, 0);
  push(JOB_COVER, 9, 100);
  push(JOB_PROBE, 1, 1);
  push(JOB_PROBE, 2, 0);
  push(JOB_PROBE, 2, 1);
  expect(JOB_COVER, 9, 100);
  expect(JOB_PROBE, 2, 0);
  expect(JOB_PROBE, 2, 1);
  expect_empty();
}

static void test_cancel_keeps_stop(void) {
  push(JOB_CONNECT, 1, 0);
  push(JOB_STOP, 2, 0);
  push(JOB_CONNECT, 3, 0);
  push(JOB_PROBE, 4, 0);
  job_queue_cancel(&queue);
  expect(JOB_STOP, 2, 0);
  expect_empty();
}

static void test_kinds(void) {
  CHECK(job_is_background(JOB_PROBE) && job_is_background(JOB_COVER));
  CHECK(!job_is_background(JOB_CONNECT) && !job_is_background(JOB_STOP));
  CHECK(job_is_cancellable(JOB_CONNECT) && job_is_cancellable(JOB_PAIR));
  CHECK(!job_is_cancellable(JOB_STOP) && !job_is_cancellable(JOB_START) && !job_is_cancellable(JOB_QUIT_APP));
}

int main(void) {
  RUN(test_order);
  RUN(test_background_is_dropped);
  RUN(test_search);
  RUN(test_background_waits);
  RUN(test_new_probes_replace_old_ones);
  RUN(test_cancel_keeps_stop);
  RUN(test_kinds);
  return 0;
}
