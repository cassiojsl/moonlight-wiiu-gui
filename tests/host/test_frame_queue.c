#include "test.h"
#include "frame_queue.h"

static int frames[32];

static void test_latest(void) {
  frame_queue_t q;
  frame_queue_reset(&q);
  CHECK(frame_queue_pop_latest(&q) == NULL);
  for (int i = 0; i < 3; i++)
    CHECK(frame_queue_push(&q, &frames[i]));
  CHECK(frame_queue_pop_latest(&q) == &frames[2]);
  CHECK(frame_queue_pop_latest(&q) == NULL);
}

static void test_full_then_recover(void) {
  frame_queue_t q;
  frame_queue_reset(&q);
  int refused = 0;
  for (int i = 0; i < 20; i++)
    refused += !frame_queue_push(&q, &frames[i]);
  CHECK_INT(refused, 4);
  CHECK(frame_queue_pop_latest(&q) == &frames[15]);
  CHECK(frame_queue_push(&q, &frames[20]));
  CHECK(frame_queue_pop_latest(&q) == &frames[20]);
}

static void test_reset(void) {
  frame_queue_t q;
  frame_queue_reset(&q);
  frame_queue_push(&q, &frames[0]);
  frame_queue_reset(&q);
  CHECK(frame_queue_pop_latest(&q) == NULL);
}

int main(void) {
  RUN(test_latest);
  RUN(test_full_then_recover);
  RUN(test_reset);
  return 0;
}
