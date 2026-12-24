#include "frame_queue.h"

#include <stddef.h>

void frame_queue_reset(frame_queue_t *queue)
{
  queue->read = queue->write = 0;
}

bool frame_queue_push(frame_queue_t *queue, void *frame)
{
  if (queue->write - queue->read == FRAME_QUEUE_SIZE)
    return false;

  queue->items[queue->write++ % FRAME_QUEUE_SIZE] = frame;
  return true;
}

void *frame_queue_pop_latest(frame_queue_t *queue)
{
  if (queue->write == queue->read)
    return NULL;

  queue->read = queue->write;
  return queue->items[(queue->write - 1) % FRAME_QUEUE_SIZE];
}
