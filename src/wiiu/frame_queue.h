#pragma once

#include <stdbool.h>
#include <stdint.h>

#define FRAME_QUEUE_SIZE 16

// Decoded frames on their way to the display. Not thread safe.
typedef struct {
  void *items[FRAME_QUEUE_SIZE];
  uint32_t read, write;
} frame_queue_t;

void frame_queue_reset(frame_queue_t *queue);

// Returns false and drops the frame if the queue is full
bool frame_queue_push(frame_queue_t *queue, void *frame);

// Returns the newest frame and drops all older ones, NULL if there is none
void *frame_queue_pop_latest(frame_queue_t *queue);
