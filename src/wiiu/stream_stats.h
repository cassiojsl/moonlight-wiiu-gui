// Turns the counters of the stream into what is shown on the screen
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "ui_app.h"

// In milliseconds
#define STATS_INTERVAL 1000
// A single lost frame shouldn't look like a disaster, so the loss is about this many intervals
#define STATS_WINDOW 10

// Since the stream started, they may overflow
typedef struct {
  uint32_t frames, bytes, lost;
} stream_totals_t;

typedef struct {
  bool started;
  uint64_t since;
  stream_totals_t last;
  stream_totals_t window[STATS_WINDOW];
  int next;
} stream_stats_t;

// Returns true if there are new numbers. Doesn't set the latency. The time is in milliseconds.
bool stream_stats_update(stream_stats_t *state, const stream_totals_t *totals, uint64_t now, ui_stats_t *out);
