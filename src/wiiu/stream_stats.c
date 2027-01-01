#include "stream_stats.h"

bool stream_stats_update(stream_stats_t *state, const stream_totals_t *totals, uint64_t now, ui_stats_t *out)
{
  if (!state->started) {
    *state = (stream_stats_t){.started = true, .since = now, .last = *totals};
    return false;
  }
  uint64_t elapsed = now - state->since;
  if (elapsed < STATS_INTERVAL)
    return false;

  stream_totals_t part = {
    totals->frames - state->last.frames, totals->bytes - state->last.bytes, totals->lost - state->last.lost,
  };
  state->window[state->next] = part;
  state->next = (state->next + 1) % STATS_WINDOW;
  state->last = *totals;
  state->since = now;

  uint64_t frames = 0, lost = 0;
  for (int i = 0; i < STATS_WINDOW; i++) {
    frames += state->window[i].frames;
    lost += state->window[i].lost;
  }
  out->fps = ((uint64_t) part.frames * 1000 + elapsed / 2) / elapsed;
  out->kbps = (uint64_t) part.bytes * 8 / elapsed;
  out->lost_permille = frames + lost > 0 ? (lost * 1000 + (frames + lost) / 2) / (frames + lost) : 0;
  return true;
}
