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

static uint8_t *screen;
// What is drawn to
static uint8_t *pixels;
static int target_w, target_h, stride;
static FT_Library ft_library;
static FT_Face faces[UI_FONT_COUNT];
static int face_px[UI_FONT_COUNT];
static ui_font_t preferred;
static glyph_t glyphs[GLYPH_SLOTS];
static int glyph_count;

bool ui_canvas_init(const void *font, size_t size)
{
  screen = malloc(UI_W * UI_H * 4);
  if (screen == NULL)
    return false;
  ui_canvas_target(NULL, 0, 0, 0);
  if (FT_Init_FreeType(&ft_library) != 0) {
    ft_library = NULL;
    ui_canvas_fini();
    return false;
  }
  if (!ui_canvas_add_font(UI_FONT_STANDARD, font, size)) {
    ui_canvas_fini();
    return false;
  }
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

bool ui_canvas_add_font(ui_font_t slot, const void *font, size_t size)
{
  if (faces[slot] != NULL || FT_New_Memory_Face(ft_library, font, (FT_Long) size, 0, &faces[slot]) != 0) {
    return false;
  }
  face_px[slot] = 0;
  drop_glyphs();
  return true;
}

void ui_canvas_prefer_font(ui_font_t slot)
{
  if (slot != preferred)
    drop_glyphs();
  preferred = slot;
}

static bool has_glyph(ui_font_t slot, uint32_t code)
{
  return faces[slot] != NULL && FT_Get_Char_Index(faces[slot], code) != 0;
}

void ui_canvas_fini(void)
{
  drop_glyphs();
  for (int i = 0; i < UI_FONT_COUNT; i++) {
    if (faces[i] != NULL)
      FT_Done_Face(faces[i]);
    faces[i] = NULL;
  }
  preferred = UI_FONT_STANDARD;
  if (ft_library != NULL)
    FT_Done_FreeType(ft_library);
  ft_library = NULL;
  free(screen);
  screen = NULL;
  pixels = NULL;
}

uint8_t *ui_canvas_pixels(void)
{
  return screen;
}

void ui_canvas_target(uint8_t *px, int w, int h, int row)
{
  pixels = px != NULL ? px : screen;
  target_w = px != NULL ? w : UI_W;
  target_h = px != NULL ? h : UI_H;
  stride = px != NULL ? row : UI_W;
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
    p[3] += (255 - p[3]) * alpha / 255;
  }
}

static inline int to_alpha(float coverage)
{
  return coverage <= 0 ? 0 : coverage >= 1 ? 255 : (int) (coverage * 255);
}

void ui_clear(ui_color_t color)
{
  for (int x = 0; x < target_w; x++)
    put(pixels + x * 4, color);
  for (int y = 1; y < target_h; y++)
    memcpy(pixels + y * stride * 4, pixels, target_w * 4);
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
  int x1 = r.x + r.w > target_w ? target_w : r.x + r.w;
  int y1 = r.y + r.h > target_h ? target_h : r.y + r.h;
  return (ui_rect_t){x0, y0, x1 > x0 ? x1 - x0 : 0, y1 > y0 ? y1 - y0 : 0};
}

void ui_fill(ui_rect_t rect, int radius, ui_color_t color)
{
  ui_rect_t c = clip(rect);
  for (int y = c.y; y < c.y + c.h; y++) {
    uint8_t *p = pixels + (y * stride + c.x) * 4;
    bool corner_row = y < rect.y + radius || y >= rect.y + rect.h - radius;
    if (!corner_row && color.a == 255) {
      for (int x = 0; x < c.w; x++)
        put(p + x * 4, color);
      continue;
    }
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
      blend(pixels + (y * stride + x) * 4, color,
            to_alpha(fminf(outer, 1) - fmaxf(fminf(inner, 1), 0)));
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
      blend(pixels + (y * stride + x) * 4, (ui_color_t){v[0], v[1], v[2], v[3]}, alpha);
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
      blend(pixels + (py * stride + px) * 4, color, alpha);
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

  int f = preferred;
  if (!has_glyph(f, code)) {
    f = 0;
    while (f < UI_FONT_COUNT && !has_glyph(f, code))
      f++;
    // This one draws the replacement for unknown characters
    if (f == UI_FONT_COUNT)
      f = UI_FONT_STANDARD;
  }
  if (face_px[f] != (px & ~UI_BOLD)) {
    face_px[f] = px & ~UI_BOLD;
    FT_Set_Pixel_Sizes(faces[f], 0, face_px[f]);
  }

  glyph_t *glyph = &glyphs[slot];
  glyph->code = code;
  glyph->px = px;
  glyph_count++;

  if (FT_Load_Char(faces[f], code, FT_LOAD_DEFAULT) != 0)
    return glyph;
  FT_GlyphSlot source = faces[f]->glyph;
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
    uint8_t *p = pixels + (py * stride + c.x) * 4;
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

// Chinese and Japanese don't separate words, a line can end after almost every character
static bool is_cjk(uint32_t code)
{
  return (code >= 0x2e80 && code < 0xa000) || (code >= 0xf900 && code < 0xfb00) || (code >= 0xff00 && code < 0xffe0);
}

// Characters which belong to the one before them
static bool never_first(uint32_t code)
{
  static const uint32_t codes[] = {
    '!', ')', ',', '.', ':', ';', '?', '%', 0x2019, 0x201d, 0x2026, 0x3001, 0x3002, 0x300d, 0x300f, 0x3011,
    0x3041, 0x3043, 0x3045, 0x3047, 0x3049, 0x3063, 0x3083, 0x3085, 0x3087,
    0x30a1, 0x30a3, 0x30a5, 0x30a7, 0x30a9, 0x30c3, 0x30e3, 0x30e5, 0x30e7, 0x30fc,
    0xff01, 0xff05, 0xff09, 0xff0c, 0xff0e, 0xff1a, 0xff1b, 0xff1f,
  };
  for (size_t i = 0; i < sizeof(codes) / sizeof(*codes); i++) {
    if (codes[i] == code)
      return true;
  }
  return false;
}

static bool never_last(uint32_t code)
{
  return code == '(' || code == 0x2018 || code == 0x201c || code == 0x300c || code == 0x300e || code == 0x3010 ||
         code == 0xff08;
}

// The last place up to the limit where a line can end, the start of the text if there is none
static const char *line_end(const char *text, const char *limit)
{
  const char *end = text, *position = text;
  uint32_t before = 0;
  while (position <= limit && *position != '\0') {
    const char *next = position;
    uint32_t code = next_code(&next);
    if (before != 0 && before != ' ' &&
        (code == ' ' || ((is_cjk(before) || is_cjk(code)) && !never_first(code) && !never_last(before))))
      end = position;
    before = code;
    position = next;
  }
  return end;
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
      // Long words are split
      const char *last = line_end(utf8, end);
      if (last > utf8)
        next = end = last;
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
