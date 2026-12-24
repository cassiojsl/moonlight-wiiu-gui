#pragma once

// A short log on the SD card, which also survives when the console freezes.
// Not meant for things which happen while streaming, every line is written at once.
void wiiu_log_init(const char *directory);
void wiiu_log(const char *format, ...) __attribute__((format(printf, 1, 2)));
