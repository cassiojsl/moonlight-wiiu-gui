#include "input_logic.h"

#include <stdlib.h>

uint32_t menu_repeat(menu_repeat_t *state, uint32_t held, uint32_t triggered, uint32_t repeatable, uint64_t now)
{
  uint32_t pressed = triggered | (held & ~state->held);
  state->held = held;

  if (pressed & repeatable) {
    state->next_repeat = now + REPEAT_DELAY;
  } else if ((held & repeatable) && now >= state->next_repeat) {
    pressed |= held & repeatable;
    state->next_repeat = now + REPEAT_INTERVAL;
  }
  return pressed;
}

int scale_movement(int delta, int percent, int *rest)
{
  int total = delta * percent + *rest;
  *rest = total % 100;
  return total / 100;
}

bool home_pressed(home_button_t *state, bool held)
{
  if (!held)
    state->released = true;
  return held && state->released;
}

home_action_t home_stream(home_stream_t *state, bool held, uint64_t now)
{
  if (held) {
    if (!state->released)
      return HOME_NONE;
    if (!state->down) {
      state->down = true;
      state->down_since = now;
      state->guide_until = 0;
    }
    if (now - state->down_since < HOME_HOLD)
      return HOME_NONE;
    // Nothing else happens until it is released
    state->released = false;
    state->down = false;
    return HOME_MENU;
  }
  if (state->down)
    state->guide_until = now + GUIDE_TIME;
  state->down = false;
  state->released = true;
  return now < state->guide_until ? HOME_GUIDE : HOME_NONE;
}

bool home_let_go(home_button_t *state, bool held, uint64_t now)
{
  if (held) {
    state->released = false;
    return false;
  }
  if (!state->released) {
    state->released = true;
    state->released_since = now;
  }
  return now - state->released_since >= HOME_DELAY;
}

touch_action_t touch_gesture(touch_gesture_t *state, bool touched, int x, int y, uint64_t now)
{
  touch_action_t action = {0};
  if (!touched) {
    action.tap = state->samples > 0 && !state->moved;
    state->samples = 0;
    return action;
  }

  if (state->samples < TOUCH_SETTLE) {
    state->samples++;
    state->edge = x >= TOUCH_EDGE;
    state->moved = false;
    state->held = false;
    state->start_x = x;
    state->start_y = y;
    state->last_y = y;
    state->start = now;
    return action;
  }

  if (abs(x - state->start_x) > TOUCH_REST || abs(y - state->start_y) > TOUCH_REST)
    state->moved = true;
  if (!state->moved) {
    if (!state->held && now - state->start >= TOUCH_HOLD) {
      state->held = true;
      action.right_click = true;
    }
  } else if (state->edge && !state->held) {
    action.scroll = (y - state->last_y) * SCROLL_PER_PIXEL;
    state->last_y = y;
  }
  return action;
}

int rumble_level(uint16_t low, uint16_t high)
{
  int strength = low > high ? low : high;
  if (strength < 0x10000 / 32)
    return 0;
  int level = (strength * RUMBLE_LEVELS + 0xffff) >> 16;
  return level < RUMBLE_MIN ? RUMBLE_MIN : level;
}

uint8_t rumble_pattern(int level)
{
  uint8_t pattern = 0;
  for (int i = 0; i < RUMBLE_LEVELS; i++) {
    if (i * level % RUMBLE_LEVELS < level)
      pattern |= 0x80 >> i;
  }
  return pattern;
}
