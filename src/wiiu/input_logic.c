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
