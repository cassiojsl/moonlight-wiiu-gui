#include "frame_buffers.h"

void frame_buffers_reset(frame_buffers_t *buffers)
{
  buffers->ready = buffers->shown = -1;
}

int frame_buffers_next(const frame_buffers_t *buffers)
{
  int index = 0;
  while (index == buffers->ready || index == buffers->shown)
    index++;
  return index;
}

void frame_buffers_done(frame_buffers_t *buffers, int index)
{
  buffers->ready = index;
}

int frame_buffers_take(frame_buffers_t *buffers)
{
  int index = buffers->ready;
  if (index >= 0) {
    buffers->shown = index;
    buffers->ready = -1;
  }
  return index;
}
