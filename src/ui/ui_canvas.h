// Draws the interface into an image in memory
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define UI_W 1280
#define UI_H 720

// Add to a text size for bold text
#define UI_BOLD 0x1000

typedef struct { uint8_t r, g, b, a; } ui_color_t;
typedef struct { int x, y, w, h; } ui_rect_t;
typedef struct { uint8_t *px; int w, h; } ui_image_t; // RGBA without padding

// The font has to stay in memory
bool ui_canvas_init(const void *font, size_t size);
void ui_canvas_fini(void);
uint8_t *ui_canvas_pixels(void); // of the screen
// Draws to another image from now on, row is the distance between two rows in pixels.
// Its colors end up multiplied with alpha if it was transparent. NULL for the screen again.
void ui_canvas_target(uint8_t *px, int w, int h, int row);

void ui_clear(ui_color_t color);
void ui_fill(ui_rect_t rect, int radius, ui_color_t color);
// Draws a border of the given width inside of the rect
void ui_outline(ui_rect_t rect, int radius, int width, ui_color_t color);
void ui_draw_image(ui_rect_t dst, const ui_image_t *image, int opacity); // 0 to 255
// The Moonlight logo with 0 to 8 bright slices, clockwise from the top
void ui_disc(int cx, int cy, int radius, int lit, ui_color_t color);

int ui_text_width(const char *utf8, int px);
// Shortens the text with "…" if it's wider than max_w. Returns the width.
int ui_text(int x, int baseline, int px, ui_color_t color, int max_w, const char *utf8);
// Breaks lines between words. Returns the used height.
int ui_text_wrap(ui_rect_t rect, int px, ui_color_t color, const char *utf8);
