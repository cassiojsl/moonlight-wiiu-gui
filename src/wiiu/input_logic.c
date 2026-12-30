#include "input_logic.h"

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
