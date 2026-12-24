// The parts of the input handling which don't depend on the console
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define REPEAT_DELAY 400
#define REPEAT_INTERVAL 100

typedef struct {
  uint32_t held;
  uint64_t next_repeat;
} menu_repeat_t;

// Returns the buttons which count as pressed now. Buttons which are part of
// repeatable are pressed again while they are held. Times are in milliseconds.
uint32_t menu_repeat(menu_repeat_t *state, uint32_t held, uint32_t triggered, uint32_t repeatable, uint64_t now);

// How long HOME has to be released before the HOME menu is allowed again
#define HOME_DELAY 500

typedef struct {
  bool released;
  uint64_t released_since;
} home_button_t;

// Whether HOME was pressed. Ignores a button which was already held at the start.
bool home_pressed(home_button_t *state, bool held);

// Whether HOME isn't held anymore for a while. The time is in milliseconds.
bool home_let_go(home_button_t *state, bool held, uint64_t now);

// Scales a movement and keeps what is lost by rounding for the next one
int scale_movement(int delta, int percent, int *rest);
