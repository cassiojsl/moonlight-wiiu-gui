// The statistics on top of the stream
#include "wiiu.h"
#include "stream_stats.h"

#include <coreinit/time.h>

// Only written by the decoder
static volatile uint32_t frames, bytes, lost;
static int last_number;

static bool enabled;
static stream_stats_t stats;

void wiiu_stats_reset(void)
{
  frames = bytes = lost = 0;
  last_number = 0;
}

void wiiu_stats_frame(int number, int size)
{
  // Frames which didn't arrive or can't be decoded without them are left out
  if (last_number > 0 && number > last_number + 1)
    lost += number - last_number - 1;
  last_number = number;
  frames++;
  bytes += size;
}

void wiiu_stats_begin(bool enable)
{
  enabled = enable;
  stats = (stream_stats_t){0};
  wiiu_overlay_set(NULL);
}

void wiiu_stats_update(const CONFIGURATION *config)
{
  if (!enabled)
    return;
  stream_totals_t totals = {frames, bytes, lost};
  ui_stats_t now;
  if (!stream_stats_update(&stats, &totals, OSTicksToMilliseconds(OSGetTime()), &now))
    return;
  uint32_t rtt;
  now.latency = LiGetEstimatedRttInfo(&rtt, NULL) ? (int) rtt : -1;
  char text[UI_STATS_SIZE];
  ui_format_stats(text, sizeof(text), config, &now);
  wiiu_overlay_set(text);
}
