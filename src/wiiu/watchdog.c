#include "watchdog.h"

#include <coreinit/exit.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>

#include <stdbool.h>
#include <stdint.h>

#define INTERVAL_MS 250

static OSThread thread;
static uint8_t stack[8 * 1024] __attribute__((aligned(16)));
// In intervals, 0 if there is no limit
static volatile int remaining;

static int watchdog_thread(int argc, const char **argv)
{
  while (true) {
    OSSleepTicks(OSMillisecondsToTicks(INTERVAL_MS));
    int left = remaining;
    // Doesn't write to the log, the step could be stuck while it does
    if (left == 1)
      _Exit(0);
    if (left > 1)
      remaining = left - 1;
  }
  return 0;
}

void wiiu_watchdog_init(void)
{
  // The other cores are suspended as soon as the program loses the screen
  if (!OSCreateThread(&thread, watchdog_thread, 0, NULL, stack + sizeof(stack), sizeof(stack), 8,
                      OS_THREAD_ATTRIB_AFFINITY_CPU2 | OS_THREAD_ATTRIB_DETACHED))
    return;
  OSSetThreadName(&thread, "Watchdog");
  OSResumeThread(&thread);
}

void wiiu_watchdog_arm(int seconds)
{
  remaining = seconds * 1000 / INTERVAL_MS;
}

void wiiu_watchdog_disarm(void)
{
  remaining = 0;
}
