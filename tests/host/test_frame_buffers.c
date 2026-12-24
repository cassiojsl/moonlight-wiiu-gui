#include "test.h"
#include "frame_buffers.h"

static frame_buffers_t b;

static int decode(void) {
  int index = frame_buffers_next(&b);
  CHECK(index >= 0 && index < FRAME_BUFFERS);
  frame_buffers_done(&b, index);
  return index;
}

static void test_latest(void) {
  frame_buffers_reset(&b);
  CHECK_INT(frame_buffers_take(&b), -1);
  decode();
  decode();
  int last = decode();
  CHECK_INT(frame_buffers_take(&b), last);
  CHECK_INT(frame_buffers_take(&b), -1);
}

static void test_never_writes_what_is_drawn(void) {
  frame_buffers_reset(&b);
  decode();
  for (int round = 0; round < 20; round++) {
    // It takes a while to draw it, and any number of frames can arrive until then
    int shown = frame_buffers_take(&b);
    CHECK(shown >= 0);
    int last = -1;
    for (int i = 0; i <= round % 5; i++) {
      int next = frame_buffers_next(&b);
      CHECK(next != shown);
      CHECK(next != last); // it could be taken at any time
      frame_buffers_done(&b, next);
      last = next;
    }
  }
}

static void test_taken_while_decoding(void) {
  frame_buffers_reset(&b);
  int first = decode();
  int next = frame_buffers_next(&b);
  CHECK_INT(frame_buffers_take(&b), first);
  CHECK(next != first);
  // Stays the same after a frame which failed
  CHECK_INT(frame_buffers_next(&b), next);
  frame_buffers_done(&b, next);
  CHECK_INT(frame_buffers_take(&b), next);
}

static void test_reset(void) {
  frame_buffers_reset(&b);
  decode();
  frame_buffers_reset(&b);
  CHECK_INT(frame_buffers_take(&b), -1);
}

int main(void) {
  RUN(test_latest);
  RUN(test_never_writes_what_is_drawn);
  RUN(test_taken_while_decoding);
  RUN(test_reset);
  return 0;
}
