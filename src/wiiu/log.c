#include "log.h"

#include <coreinit/mutex.h>
#include <coreinit/time.h>

#include <stdarg.h>
#include <stdio.h>

static OSMutex mutex;
static char path[256];
static OSTime start;

void wiiu_log_init(const char *directory)
{
  char old_path[256];
  OSInitMutex(&mutex);
  start = OSGetTime();
  snprintf(path, sizeof(path), "%s/log.txt", directory);
  // Keep the one of the last start, it could be about a freeze
  snprintf(old_path, sizeof(old_path), "%s/log-old.txt", directory);
  remove(old_path);
  rename(path, old_path);
}

void wiiu_log(const char *format, ...)
{
  OSLockMutex(&mutex);
  // Only closing the file makes sure that everything is on the card
  FILE *file = fopen(path, "a");
  if (file != NULL) {
    va_list args;
    fprintf(file, "%8u ms  ", (unsigned) OSTicksToMilliseconds(OSGetTime() - start));
    va_start(args, format);
    vfprintf(file, format, args);
    va_end(args);
    fputc('\n', file);
    fclose(file);
  }
  OSUnlockMutex(&mutex);
}
