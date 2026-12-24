#include "ui_canvas.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_SYNTHESIS_H

#define IMAGE_RADIUS 6
#define ELLIPSIS 0x2026

// Rendered glyphs, everything is thrown away once half of the slots are used
#define GLYPH_SLOTS 2048

typedef struct {
  uint32_t code;
  int px; // 0 for a free slot
  int left, top, advance;
  int w, h;
  uint8_t *coverage;
} glyph_t;

static uint8_t *pixels;
static FT_Library ft_library;
static FT_Face ft_face;
static int face_px;
static glyph_t glyphs[GLYPH_SLOTS];
static int glyph_count;

bool ui_canvas_init(const void *font, size_t size)
{
  pixels = malloc(UI_W * UI_H * 4);
  if (pixels == NULL)
    return false;
  if (FT_Init_FreeType(&ft_library) != 0) {
    ft_library = NULL;
    ui_canvas_fini();
    return false;
  }
  if (FT_New_Memory_Face(ft_library, font, (FT_Long) size, 0, &ft_face) != 0) {
    ft_face = NULL;
    ui_canvas_fini();
    return false;
  }
  face_px = 0;
  ui_clear((ui_color_t){0, 0, 0, 255});
  return true;
}

static void drop_glyphs(void)
{
  for (int i = 0; i < GLYPH_SLOTS; i++)
    free(glyphs[i].coverage);
  memset(glyphs, 0, sizeof(glyphs));
  glyph_count = 0;
}

void ui_canvas_fini(void)
{
  drop_glyphs();
  if (ft_face != NULL)
    FT_Done_Face(ft_face);
  if (ft_library != NULL)
    FT_Done_FreeType(ft_library);
  ft_face = NULL;
  ft_library = NULL;
  free(pixels);
  pixels = NULL;
}

uint8_t *ui_canvas_pixels(void)
{
  return pixels;
}

static inline void put(uint8_t *p, ui_color_t c)
{
  p[0] = c.r;
  p[1] = c.g;
  p[2] = c.b;
  p[3] = 255;
}

static inline void blend(uint8_t *p, ui_color_t c, int alpha)
{
  alpha = alpha * c.a / 255;
  if (alpha >= 255) {
    put(p, c);
  } else if (alpha > 0) {
    p[0] += (c.r - p[0]) * alpha / 255;
    p[1] += (c.g - p[1]) * alpha / 255;
    p[2] += (c.b - p[2]) * alpha / 255;
  }
}

static inline int to_alpha(float coverage)
{
  return coverage <= 0 ? 0 : coverage >= 1 ? 255 : (int) (coverage * 255);
}

void ui_clear(ui_color_t color)
{
  for (int x = 0; x < UI_W; x++)
    put(pixels + x * 4, color);
  for (int y = 1; y < UI_H; y++)
    memcpy(pixels + y * UI_W * 4, pixels, UI_W * 4);
}

// How much of a pixel is inside of a rounded rect, 0 to 1
static float rounded_coverage(ui_rect_t r, float radius, int x, int y)
{
  float px = x + 0.5f, py = y + 0.5f;
  float dx = fmaxf(fmaxf(r.x + radius - px, px - (r.x + r.w - radius)), 0);
  float dy = fmaxf(fmaxf(r.y + radius - py, py - (r.y + r.h - radius)), 0);
  if (dx == 0 || dy == 0)
    return px > r.x && px < r.x + r.w && py > r.y && py < r.y + r.h ? 1 : 0;
  return radius - sqrtf(dx * dx + dy * dy) + 0.5f;
}

static ui_rect_t clip(ui_rect_t r)
{
  int x0 = r.x < 0 ? 0 : r.x, y0 = r.y < 0 ? 0 : r.y;
  int x1 = r.x + r.w > UI_W ? UI_W : r.x + r.w;
  int y1 = r.y + r.h > UI_H ? UI_H : r.y + r.h;
  return (ui_rect_t){x0, y0, x1 > x0 ? x1 - x0 : 0, y1 > y0 ? y1 - y0 : 0};
}

void ui_fill(ui_rect_t rect, int radius, ui_color_t color)
{
  ui_rect_t c = clip(rect);
  for (int y = c.y; y < c.y + c.h; y++) {
    uint8_t *p = pixels + (y * UI_W + c.x) * 4;
    bool corner_row = y < rect.y + radius || y >= rect.y + rect.h - radius;
    for (int x = c.x; x < c.x + c.w; x++, p += 4) {
      if (corner_row && (x < rect.x + radius || x >= rect.x + rect.w - radius))
        blend(p, color, to_alpha(rounded_coverage(rect, radius, x, y)));
      else
        blend(p, color, 255);
    }
  }
}

void ui_outline(ui_rect_t rect, int radius, int width, ui_color_t color)
{
  ui_rect_t c = clip(rect);
  ui_rect_t in = {rect.x + width, rect.y + width, rect.w - 2 * width, rect.h - 2 * width};
  float in_radius = radius > width ? radius - width : 0;
  for (int y = c.y; y < c.y + c.h; y++) {
    bool edge_row = y < rect.y + width + radius || y >= rect.y + rect.h - width - radius;
    for (int x = c.x; x < c.x + c.w; x++) {
      if (!edge_row && x == rect.x + width)
        x = rect.x + rect.w - width;
      if (x < c.x || x >= c.x + c.w)
        continue;
      float inner = rounded_coverage(in, in_radius, x, y);
      float outer = rounded_coverage(rect, radius, x, y);
      blend(pixels + (y * UI_W + x) * 4, color,
            to_alpha(fminf(outer, 1) - fmaxf(fminf(inner, 1), 0)));
    }
  }
}

void ui_draw_image_fast(ui_rect_t dst, const ui_image_t *image, int opacity)
{
  if (dst.w <= 0 || dst.h <= 0 || image->px == NULL)
    return;

  ui_rect_t c = clip(dst);
  int step = image->w * 65536 / dst.w;
  for (int y = c.y; y < c.y + c.h; y++) {
    const uint8_t *row = image->px + (y - dst.y) * image->h / dst.h * image->w * 4;
    uint8_t *p = pixels + (y * UI_W + c.x) * 4;
    int sx = (c.x - dst.x) * step + step / 2;
    bool corner_row = y < dst.y + IMAGE_RADIUS || y >= dst.y + dst.h - IMAGE_RADIUS;
    for (int x = c.x; x < c.x + c.w; x++, p += 4, sx += step) {
      const uint8_t *v = row + (sx >> 16) * 4;
      int alpha = opacity;
      if (corner_row && (x < dst.x + IMAGE_RADIUS || x >= dst.x + dst.w - IMAGE_RADIUS))
        alpha = to_alpha(rounded_coverage(dst, IMAGE_RADIUS, x, y)) * opacity / 255;
      blend(p, (ui_color_t){v[0], v[1], v[2], v[3]}, alpha);
    }
  }
}

void ui_draw_image(ui_rect_t dst, const ui_image_t *image, int opacity)
{
  if (dst.w <= 0 || dst.h <= 0 || image->px == NULL)
    return;

  ui_rect_t c = clip(dst);
  for (int y = c.y; y < c.y + c.h; y++) {
    // 8 bits of fraction, sampled at the center of the pixel
    int sy = ((2 * (y - dst.y) + 1) * image->h * 128) / dst.h - 128;
    sy = sy < 0 ? 0 : sy;
    int y0 = sy >> 8, fy = sy & 255;
    int y1 = y0 + 1 < image->h ? y0 + 1 : y0;
    bool corner_row = y < dst.y + IMAGE_RADIUS || y >= dst.y + dst.h - IMAGE_RADIUS;
    for (int x = c.x; x < c.x + c.w; x++) {
      int sx = ((2 * (x - dst.x) + 1) * image->w * 128) / dst.w - 128;
      sx = sx < 0 ? 0 : sx;
      int x0 = sx >> 8, fx = sx & 255;
      int x1 = x0 + 1 < image->w ? x0 + 1 : x0;
      const uint8_t *a = image->px + (y0 * image->w + x0) * 4;
      const uint8_t *b = image->px + (y0 * image->w + x1) * 4;
      const uint8_t *d = image->px + (y1 * image->w + x0) * 4;
      const uint8_t *e = image->px + (y1 * image->w + x1) * 4;
      uint8_t v[4];
      for (int i = 0; i < 4; i++)
        v[i] = ((a[i] * (256 - fx) + b[i] * fx) * (256 - fy) +
                (d[i] * (256 - fx) + e[i] * fx) * fy) >> 16;
      int alpha = opacity;
      if (corner_row && (x < dst.x + IMAGE_RADIUS || x >= dst.x + dst.w - IMAGE_RADIUS))
        alpha = to_alpha(rounded_coverage(dst, IMAGE_RADIUS, x, y)) * opacity / 255;
      blend(pixels + (y * UI_W + x) * 4, (ui_color_t){v[0], v[1], v[2], v[3]}, alpha);
    }
  }
}

// The slice a point belongs to, clockwise from the top
static int disc_slice(float x, float y)
{
  if (x >= 0 && y < 0)
    return x < -y ? 0 : 1;
  if (x >= 0)
    return y < x ? 2 : 3;
  if (y >= 0)
    return -x < y ? 4 : 5;
  return -y < -x ? 6 : 7;
}

void ui_disc(int cx, int cy, int radius, int lit, ui_color_t color)
{
  const float half_gap = radius * 0.035f;
  const float diagonal = 0.70710678f;
  ui_rect_t c = clip((ui_rect_t){cx - radius - 1, cy - radius - 1, 2 * radius + 2, 2 * radius + 2});

  for (int py = c.y; py < c.y + c.h; py++) {
    float y = py + 0.5f - cy;
    for (int px = c.x; px < c.x + c.w; px++) {
      float x = px + 0.5f - cx;
      float square = x * x + y * y;
      if (square > (radius + 1.0f) * (radius + 1.0f))
        continue;

      // Distance to the closest of the four lines between the slices
      float line = fminf(fminf(fabsf(x), fabsf(y)),
                         fminf(fabsf(x - y), fabsf(x + y)) * diagonal);
      float coverage = line - half_gap + 0.5f;
      if (square > (radius - 1.0f) * (radius - 1.0f))
        coverage = fminf(coverage, radius - sqrtf(square) + 0.5f);

      int alpha = to_alpha(coverage);
      if (disc_slice(x, y) >= lit)
        alpha = alpha * 16 / 100;
      blend(pixels + (py * UI_W + px) * 4, color, alpha);
    }
  }
}

// Returns the next code point and moves the text along, 0 at the end
static uint32_t next_code(const char **text)
{
  const uint8_t *s = (const uint8_t *) *text;
  uint32_t code = *s;
  int extra = 0;

  if (code == 0)
    return 0;
  if (code >= 0xf0 && code < 0xf8) {
    code &= 0x07;
    extra = 3;
  } else if (code >= 0xe0 && code < 0xf0) {
    code &= 0x0f;
    extra = 2;
  } else if (code >= 0xc0 && code < 0xe0) {
    code &= 0x1f;
    extra = 1;
  } else if (code >= 0x80) {
    code = '?';
  }
  s++;
  for (; extra > 0; extra--, s++) {
    if ((*s & 0xc0) != 0x80) {
      code = '?';
      break;
    }
    code = (code << 6) | (*s & 0x3f);
  }
  *text = (const char *) s;
  return code;
}

static const glyph_t *get_glyph(uint32_t code, int px)
{
  uint32_t slot = (code * 31 + (uint32_t) px * 1021) % GLYPH_SLOTS;
  while (glyphs[slot].px != 0) {
    if (glyphs[slot].code == code && glyphs[slot].px == px)
      return &glyphs[slot];
    slot = (slot + 1) % GLYPH_SLOTS;
  }

  if (glyph_count >= GLYPH_SLOTS / 2) {
    drop_glyphs();
    return get_glyph(code, px);
  }

  if (face_px != (px & ~UI_BOLD)) {
    face_px = px & ~UI_BOLD;
    FT_Set_Pixel_Sizes(ft_face, 0, face_px);
  }

  glyph_t *glyph = &glyphs[slot];
  glyph->code = code;
  glyph->px = px;
  glyph_count++;

  if (FT_Load_Char(ft_face, code, FT_LOAD_DEFAULT) != 0)
    return glyph;
  FT_GlyphSlot source = ft_face->glyph;
  if (px & UI_BOLD)
    FT_GlyphSlot_Embolden(source);
  glyph->advance = source->advance.x >> 6;
  if (FT_Render_Glyph(source, FT_RENDER_MODE_NORMAL) != 0)
    return glyph;

  int w = source->bitmap.width, h = source->bitmap.rows;
  if (w > 0 && h > 0 && (glyph->coverage = malloc(w * h)) != NULL) {
    glyph->w = w;
    glyph->h = h;
    glyph->left = source->bitmap_left;
    glyph->top = source->bitmap_top;
    for (int y = 0; y < h; y++)
      memcpy(glyph->coverage + y * w, source->bitmap.buffer + y * source->bitmap.pitch, w);
  }
  return glyph;
}

static int draw_glyph(int x, int baseline, int px, ui_color_t color, uint32_t code)
{
  const glyph_t *glyph = get_glyph(code, px);
  int left = x + glyph->left, top = baseline - glyph->top;
  ui_rect_t c = clip((ui_rect_t){left, top, glyph->w, glyph->h});
  for (int py = c.y; py < c.y + c.h; py++) {
    const uint8_t *coverage = glyph->coverage + (py - top) * glyph->w + (c.x - left);
    uint8_t *p = pixels + (py * UI_W + c.x) * 4;
    for (int i = 0; i < c.w; i++, p += 4)
      blend(p, color, coverage[i]);
  }
  return glyph->advance;
}

static int measure(const char *text, const char *end, int px)
{
  int width = 0;
  while (text != end) {
    uint32_t code = next_code(&text);
    if (code == 0)
      break;
    width += get_glyph(code, px)->advance;
  }
  return width;
}

int ui_text_width(const char *utf8, int px)
{
  return measure(utf8, NULL, px);
}

static int draw_range(int x, int baseline, int px, ui_color_t color, const char *text, const char *end)
{
  int start = x;
  while (text != end) {
    uint32_t code = next_code(&text);
    if (code == 0)
      break;
    x += draw_glyph(x, baseline, px, color, code);
  }
  return x - start;
}

// The longest part of the text which fits, always at least one character
static const char *fitting_end(const char *text, int px, int max_w)
{
  int width = 0;
  const char *end = text;
  while (*text != '\0') {
    width += get_glyph(next_code(&text), px)->advance;
    if (width > max_w && end != NULL)
      break;
    end = text;
  }
  return end;
}

int ui_text(int x, int baseline, int px, ui_color_t color, int max_w, const char *utf8)
{
  if (ui_text_width(utf8, px) <= max_w)
    return draw_range(x, baseline, px, color, utf8, NULL);

  int dots = get_glyph(ELLIPSIS, px)->advance;
  if (dots > max_w)
    return 0;
  const char *end = fitting_end(utf8, px, max_w - dots);
  while (end > utf8 && end[-1] == ' ')
    end--;
  int width = draw_range(x, baseline, px, color, utf8, end);
  return width + draw_glyph(x + width, baseline, px, color, ELLIPSIS);
}

int ui_text_wrap(ui_rect_t rect, int px, ui_color_t color, const char *utf8)
{
  int size = px & ~UI_BOLD;
  int line_height = size * 13 / 10;
  int height = 0;

  while (*utf8 != '\0') {
    const char *newline = strchr(utf8, '\n');
    const char *end = fitting_end(utf8, px, rect.w);
    const char *next = end;
    if (newline != NULL && newline <= end) {
      end = newline;
      next = newline + 1;
    } else if (*end != '\0') {
      // Go back to the last space, long words are split
      const char *space = end;
      while (space > utf8 && *space != ' ')
        space--;
      if (space > utf8)
        next = end = space;
      if (end == utf8)
        next_code(&end), next = end;
      while (*next == ' ')
        next++;
    }
    draw_range(rect.x, rect.y + height + size, px, color, utf8, end);
    height += line_height;
    utf8 = next;
  }
  return height;
}
