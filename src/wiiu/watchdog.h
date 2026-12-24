// Stops the program if a step takes too long. The Wii U Menu can't appear before the program is gone.
#pragma once

void wiiu_watchdog_init(void);
// Starts the time for a step again
void wiiu_watchdog_arm(int seconds);
void wiiu_watchdog_disarm(void);
