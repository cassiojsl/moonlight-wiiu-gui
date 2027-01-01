#pragma once

#include "ui_app.h"

// Draws the current screen and registers its touch areas
void ui_draw(ui_app_t *app);

// Only the part of the start screen below this line, enough when another application was selected
#define UI_SELECTED_Y 500
void ui_draw_selected(ui_app_t *app);

// Images on top of the screen which the graphics chip can move, from the back to the front
typedef enum { SPRITE_FRAME, SPRITE_CARD, SPRITE_COVER } ui_sprite_type_t;
typedef struct {
  ui_sprite_type_t type;
  int app; // index, all frames look the same
  float x, y, w, h;
  int opacity; // 0 to 255
} ui_sprite_t;

#define UI_SPRITES_MAX 32
// There is a transparent border around the image
#define UI_SPRITE_PAD 2
#define UI_SPRITE_W (COVER_W + 2 * UI_SPRITE_PAD)
#define UI_SPRITE_H (COVER_H + 2 * UI_SPRITE_PAD)
// The corners of a cover which fades in are left out, they are transparent
#define UI_SPRITE_CORNER 6

// Returns how many there are
int ui_sprites(const ui_app_t *app, ui_sprite_t *out);
// Draws the image of a sprite with colors multiplied with alpha. row is the width of the target in pixels.
void ui_draw_sprite(const ui_app_t *app, const ui_sprite_t *sprite, uint8_t *px, int row);

// The statistics on top of the stream, drawn like a sprite. What isn't needed stays transparent.
#define UI_STATS_W 960
#define UI_STATS_H 44
void ui_draw_stats(const char *text, uint8_t *px, int row);
