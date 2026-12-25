#include "test.h"
#include "ui_canvas.h"
#include "ui_image.h"

#include <math.h>
#include <png.h>
#include <zlib.h>

#define CJK_FONT "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc"
#define FONT "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"

static const ui_color_t BLACK = {0, 0, 0, 255};
static const ui_color_t WHITE = {255, 255, 255, 255};
static const ui_color_t COLOR = {10, 20, 30, 255};

static const uint8_t *at(int x, int y) {
  return ui_canvas_pixels() + (y * UI_W + x) * 4;
}

static void check_color(int x, int y, int r, int g, int b) {
  CHECK_INT(at(x, y)[0], r);
  CHECK_INT(at(x, y)[1], g);
  CHECK_INT(at(x, y)[2], b);
  CHECK_INT(at(x, y)[3], 255);
}

static void test_fill_bytes(void) {
  ui_clear(BLACK);
  ui_fill((ui_rect_t){100, 100, 50, 50}, 10, COLOR);
  check_color(125, 125, 10, 20, 30);
  check_color(100, 125, 10, 20, 30);
  check_color(149, 125, 10, 20, 30);
  check_color(99, 125, 0, 0, 0);
  check_color(150, 125, 0, 0, 0);
  check_color(100, 100, 0, 0, 0); // rounded corner
}

static void test_outline(void) {
  ui_clear(BLACK);
  ui_outline((ui_rect_t){100, 100, 50, 50}, 6, 4, WHITE);
  check_color(101, 125, 255, 255, 255);
  check_color(125, 125, 0, 0, 0);
}

static void test_clip(void) {
  ui_clear(BLACK);
  ui_fill((ui_rect_t){-50, -50, 100, 100}, 8, WHITE);
  ui_fill((ui_rect_t){1250, 700, 100, 100}, 0, WHITE);
  ui_fill((ui_rect_t){2000, 2000, 10, 10}, 4, WHITE);
  ui_fill((ui_rect_t){10, 10, -5, 5}, 4, WHITE);
  ui_disc(0, 0, 300, 8, WHITE);
  ui_text(-20, 5, 40, WHITE, 5000, "Moonlight");
  ui_text(1270, 725, 40, WHITE, 5000, "Moonlight");
  uint8_t px[4 * 4 * 4] = {0};
  ui_image_t image = {px, 4, 4};
  ui_draw_image((ui_rect_t){-10, -10, 40, 40}, &image, 255);
  ui_draw_image((ui_rect_t){1270, 710, 40, 40}, &image, 255);
  check_color(1279, 719, 255, 255, 255);
}

static void test_disc(void) {
  for (int lit = 0; lit <= 8; lit++) {
    ui_clear(BLACK);
    ui_disc(400, 300, 200, lit, WHITE);
    for (int i = 0; i < 8; i++) {
      double angle = (i + 0.5) * M_PI / 4 - M_PI / 2;
      int value = at(400 + (int) lround(cos(angle) * 120), 300 + (int) lround(sin(angle) * 120))[0];
      if (i < lit)
        CHECK_INT(value, 255);
      else
        CHECK(value > 20 && value < 80);
    }
    check_color(400, 200, 0, 0, 0); // gap between the slices
    check_color(400, 95, 0, 0, 0);  // outside
  }
}

static void test_ellipsis(void) {
  const char *text = "Um nome de aplicativo realmente muito comprido";
  int full = ui_text_width(text, 30);
  CHECK(full > 300);
  ui_clear(BLACK);
  CHECK_INT(ui_text(100, 100, 30, WHITE, full, text), full);
  ui_clear(BLACK);
  int width = ui_text(100, 100, 30, WHITE, 300, text);
  CHECK(width > 200 && width <= 300);
  for (int y = 60; y < 120; y++)
    for (int x = 404; x < 1280; x++)
      CHECK_INT(at(x, y)[0], 0);
}

static void test_utf8(void) {
  CHECK(ui_text_width("ç", 30) > 0);
  CHECK(ui_text_width("Configurações", 30) < ui_text_width("Configurac\xcc\xa7oes____", 30));
  ui_text(10, 100, 30, WHITE, 500, "\xff\xc3");
  ui_text(10, 100, 30, WHITE, 500, "\xe2\x82");
  ui_text(10, 100, 30, WHITE, 500, "");
  CHECK_INT(ui_text_width("", 30), 0);
}

static void test_wrap(void) {
  ui_rect_t rect = {100, 100, 300, 400};
  int one = ui_text_wrap(rect, 24, WHITE, "curto");
  int many = ui_text_wrap(rect, 24, WHITE, "um texto comprido que precisa de algumas linhas para caber");
  CHECK(one > 24 && many >= one * 3);
  CHECK_INT(ui_text_wrap(rect, 24, WHITE, "a\nb"), one * 2);
  ui_text_wrap(rect, 24, WHITE, "umapalavraextremamentecompridaquenaocabeemumalinha");
}

static void test_wrap_without_spaces(void) {
  int one = ui_text_wrap((ui_rect_t){100, 100, 1000, 400}, 24, WHITE, "あ");
  int width = ui_text_width("あ", 24);

  // Ten characters in lines of four
  ui_rect_t rect = {100, 100, width * 4, 400};
  CHECK_INT(ui_text_wrap(rect, 24, WHITE, "あいうえおかきくけこ"), one * 3);
  // Doesn't go back to the space at the start
  CHECK_INT(ui_text_wrap(rect, 24, WHITE, "a あいうえおか"), one * 2);
  // A line can't start with a full stop, it takes the character before it along
  CHECK_INT(ui_text_wrap(rect, 24, WHITE, "あいうえ。あいう"), one * 3);
  // Korean has spaces
  CHECK_INT(ui_text_wrap(rect, 24, WHITE, "가나 다라마"), one * 2);
}

static void test_more_fonts(void) {
  // Not in DejaVu Sans, which draws a box for it
  int before = ui_text_width("漢", 24);
  static uint8_t other[40000000];
  FILE *f = fopen(CJK_FONT, "rb");
  if (f == NULL) {
    printf("skipped, no " CJK_FONT "\n");
    return;
  }
  size_t size = fread(other, 1, sizeof(other), f);
  fclose(f);
  int latin = ui_text_width("abc", 24);
  CHECK(!ui_canvas_add_font(UI_FONT_CHINESE, "x", 1));
  CHECK(ui_canvas_add_font(UI_FONT_CHINESE, other, size));
  CHECK_INT(ui_text_width("漢", 24), 24);
  CHECK(before != 24);
  CHECK_INT(ui_text_width("abc", 24), latin);
  ui_canvas_prefer_font(UI_FONT_CHINESE);
  CHECK(ui_text_width("abc", 24) != latin);
  // A font which the console doesn't have
  ui_canvas_prefer_font(UI_FONT_KOREAN);
  CHECK_INT(ui_text_width("abc", 24), latin);
  ui_canvas_prefer_font(UI_FONT_STANDARD);
}

static void test_many_glyphs(void) {
  char text[2] = "a";
  for (int px = 10; px < 60; px++)
    for (char c = 'A'; c <= 'z'; c++) {
      text[0] = c;
      ui_text(100, 100, px, WHITE, 500, text);
    }
}

static png_alloc_size_t make_png(uint8_t *out, png_alloc_size_t size, int w, int h) {
  png_image image = {.version = PNG_IMAGE_VERSION, .width = w, .height = h, .format = PNG_FORMAT_RGB};
  uint8_t *px = malloc(w * h * 3);
  for (int i = 0; i < w * h; i++) {
    px[i * 3] = 200;
    px[i * 3 + 1] = 100;
    px[i * 3 + 2] = 50;
  }
  CHECK(png_image_write_to_memory(&image, out, &size, 0, px, 0, NULL));
  free(px);
  return size;
}

static uint8_t png[65536];

static void test_png(void) {
  size_t size = make_png(png, sizeof(png), 600, 800);
  ui_image_t image;
  CHECK(ui_image_from_png(png, size, 240, 360, &image));
  CHECK_INT(image.w, 240);
  CHECK_INT(image.h, 360);
  for (int i = 0; i < 240 * 360; i++) {
    CHECK_INT(image.px[i * 4], 200);
    CHECK_INT(image.px[i * 4 + 1], 100);
    CHECK_INT(image.px[i * 4 + 2], 50);
    CHECK_INT(image.px[i * 4 + 3], 255);
  }
  ui_clear(BLACK);
  ui_draw_image((ui_rect_t){100, 100, 200, 300}, &image, 255);
  check_color(200, 250, 200, 100, 50);
  ui_image_free(&image);
  CHECK(image.px == NULL);

  size = make_png(png, sizeof(png), 3, 2); // smaller than the target
  CHECK(ui_image_from_png(png, size, 240, 360, &image));
  ui_image_free(&image);
}

static void test_bad_png(void) {
  ui_image_t image;
  size_t size = make_png(png, sizeof(png), 60, 80);
  CHECK(!ui_image_from_png(png, 0, 240, 360, &image));
  CHECK(!ui_image_from_png(png, size / 2, 240, 360, &image));
  CHECK(!ui_image_from_png("\xff\xd8\xff\xe0 jpeg data", 14, 240, 360, &image));

  uint8_t huge[] = {0, 0, 0x4e, 0x20, 0, 0, 0x4e, 0x20}; // 20000 x 20000
  memcpy(png + 16, huge, 8);
  uint32_t crc = crc32(0, png + 12, 17);
  for (int i = 0; i < 4; i++)
    png[29 + i] = crc >> (24 - i * 8);
  CHECK(!ui_image_from_png(png, size, 240, 360, &image));
}

int main(void) {
  static uint8_t font[2000000];
  FILE *f = fopen(FONT, "rb");
  CHECK(f != NULL);
  size_t size = fread(font, 1, sizeof(font), f);
  fclose(f);
  CHECK(!ui_canvas_init("x", 1));
  CHECK(ui_canvas_init(font, size));

  RUN(test_fill_bytes);
  RUN(test_outline);
  RUN(test_clip);
  RUN(test_disc);
  RUN(test_ellipsis);
  RUN(test_utf8);
  RUN(test_wrap);
  RUN(test_wrap_without_spaces);
  RUN(test_many_glyphs);
  RUN(test_png);
  RUN(test_bad_png);
  RUN(test_more_fonts);
  ui_canvas_fini();
  return 0;
}
