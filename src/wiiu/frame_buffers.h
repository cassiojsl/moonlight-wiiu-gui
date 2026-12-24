#pragma once

// One is drawn, one waits to be drawn and one is decoded to
#define FRAME_BUFFERS 3

// Says which buffer is used for what, so that a frame is never written while it is being drawn.
// Not thread safe.
typedef struct {
  int ready; // the newest complete frame, -1 if it was taken already
  int shown; // belongs to whoever draws until the next one is taken, -1 for none
} frame_buffers_t;

void frame_buffers_reset(frame_buffers_t *buffers);

// Returns the buffer to decode the next frame to
int frame_buffers_next(const frame_buffers_t *buffers);

// The frame is complete. Replaces one which nobody took.
void frame_buffers_done(frame_buffers_t *buffers, int index);

// Returns the newest frame, -1 if there is no new one
int frame_buffers_take(frame_buffers_t *buffers);
