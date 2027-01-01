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

// How long HOME has to be held during the stream to open the menu
#define HOME_HOLD 1000
// How long the PC sees the guide button after a short press
#define GUIDE_TIME 100

typedef enum { HOME_NONE, HOME_GUIDE, HOME_MENU } home_action_t;

typedef struct {
  bool released;
  bool down;
  uint64_t down_since;
  uint64_t guide_until;
} home_stream_t;

// What HOME does during the stream. A short press is the guide button, which is only
// known once it is released, and holding it opens the menu. Ignores a button which
// was already held at the start. The time is in milliseconds.
home_action_t home_stream(home_stream_t *state, bool held, uint64_t now);

// Whether HOME isn't held anymore for a while. The time is in milliseconds.
bool home_let_go(home_button_t *state, bool held, uint64_t now);

// The Wii U can only turn the motors on and off, so there are a few levels made of short pauses
#define RUMBLE_LEVELS 8
// Below this the motor doesn't start
#define RUMBLE_MIN 2
// Controllers without levels ignore what is weaker
#define RUMBLE_SIMPLE_MIN 3

// The level for the strength of both motors, 0 for none
int rumble_level(uint16_t low, uint16_t high);
// Which of eight steps the motor is on in, the highest bit is the first one
uint8_t rumble_pattern(int level);

#define TOUCH_WIDTH 1280
#define TOUCH_HEIGHT 720
// The position isn't reliable in the first sample
#define TOUCH_SETTLE 2
// How far a finger may move and still count as resting
#define TOUCH_REST 8
// How long a finger has to rest for a right click
#define TOUCH_HOLD 500
// A finger which starts right of this scrolls
#define TOUCH_EDGE (TOUCH_WIDTH * 92 / 100)
// 120 is one step of a mouse wheel
#define SCROLL_PER_PIXEL 3

typedef struct {
  int samples;
  bool edge; // the finger started at the edge, so it doesn't move the mouse
  bool moved;
  bool held;
  int start_x, start_y;
  int last_y;
  uint64_t start;
} touch_gesture_t;

typedef struct {
  bool right_click;
  bool tap; // the finger was lifted without having moved
  int scroll; // positive is up. The content follows the finger.
} touch_action_t;

// Has to be called for every sample. The time is in milliseconds.
touch_action_t touch_gesture(touch_gesture_t *state, bool touched, int x, int y, uint64_t now);

// Scales a movement and keeps what is lost by rounding for the next one
int scale_movement(int delta, int percent, int *rest);
