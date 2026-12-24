#include "ui_image.h"

#include <png.h>
#include <setjmp.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SIZE 4096

typedef struct {
  const uint8_t *data;
  size_t left;
} reader_t;

static void read_data(png_structp png, png_bytep out, size_t size)
{
  reader_t *reader = png_get_io_ptr(png);
  if (size > reader->left)
    png_error(png, "unexpected end");
  memcpy(out, reader->data, size);
  reader->data += size;
  reader->left -= size;
}

static void on_error(png_structp png, png_const_charp message)
{
  png_longjmp(png, 1);
}

static void on_warning(png_structp png, png_const_charp message) { }

typedef struct {
  uint8_t *px;
  png_bytep *rows;
} decoded_t;

static bool decode(const void *data, size_t size, decoded_t *out, int *w, int *h)
{
  png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, on_error, on_warning);
  if (png == NULL)
    return false;
  png_infop info = png_create_info_struct(png);
  if (info == NULL || setjmp(png_jmpbuf(png))) {
    png_destroy_read_struct(&png, &info, NULL);
    return false;
  }

  reader_t reader = {data, size};
  png_set_read_fn(png, &reader, read_data);
  png_set_user_limits(png, MAX_SIZE, MAX_SIZE);
  png_read_info(png, info);

  *w = png_get_image_width(png, info);
  *h = png_get_image_height(png, info);
  png_set_expand(png);
  png_set_strip_16(png);
  png_set_gray_to_rgb(png);
  png_set_filler(png, 255, PNG_FILLER_AFTER);
  png_set_interlace_handling(png);
  png_read_update_info(png, info);
  if (png_get_rowbytes(png, info) != (size_t) *w * 4)
    png_error(png, "unexpected format");

  // The caller frees these, also after an error
  out->px = malloc((size_t) *w * *h * 4);
  out->rows = malloc(sizeof(png_bytep) * *h);
  if (out->px == NULL || out->rows == NULL)
    png_error(png, "out of memory");
  for (int y = 0; y < *h; y++)
    out->rows[y] = out->px + (size_t) y * *w * 4;
  png_read_image(png, out->rows);

  png_destroy_read_struct(&png, &info, NULL);
  return true;
}

// Every target pixel is the average of the source area it covers
static void scale(const uint8_t *src, int src_w, int src_h, ui_image_t *out)
{
  int crop_w = src_w, crop_h = src_h;
  if ((int64_t) src_w * out->h > (int64_t) src_h * out->w)
    crop_w = (int64_t) src_h * out->w / out->h;
  else
    crop_h = (int64_t) src_w * out->h / out->w;
  crop_w = crop_w < 1 ? 1 : crop_w;
  crop_h = crop_h < 1 ? 1 : crop_h;
  int left = (src_w - crop_w) / 2, top = (src_h - crop_h) / 2;

  for (int y = 0; y < out->h; y++) {
    int y0 = top + y * crop_h / out->h, y1 = top + (y + 1) * crop_h / out->h;
    y1 = y1 > y0 ? y1 : y0 + 1;
    for (int x = 0; x < out->w; x++) {
      int x0 = left + x * crop_w / out->w, x1 = left + (x + 1) * crop_w / out->w;
      x1 = x1 > x0 ? x1 : x0 + 1;
      uint32_t sum[4] = {0}, count = (x1 - x0) * (y1 - y0);
      for (int sy = y0; sy < y1; sy++) {
        const uint8_t *p = src + ((size_t) sy * src_w + x0) * 4;
        for (int sx = x0; sx < x1; sx++, p += 4)
          for (int i = 0; i < 4; i++)
            sum[i] += p[i];
      }
      for (int i = 0; i < 4; i++)
        out->px[(y * out->w + x) * 4 + i] = sum[i] / count;
    }
  }
}

bool ui_image_from_png(const void *data, size_t size, int w, int h, ui_image_t *out)
{
  *out = (ui_image_t){NULL, w, h};
  if (size < 8 || png_sig_cmp(data, 0, 8) != 0)
    return false;

  decoded_t decoded = {NULL, NULL};
  int src_w = 0, src_h = 0;
  bool ok = decode(data, size, &decoded, &src_w, &src_h);
  if (ok) {
    out->px = malloc((size_t) w * h * 4);
    ok = out->px != NULL;
  }
  if (ok)
    scale(decoded.px, src_w, src_h, out);
  free(decoded.px);
  free(decoded.rows);
  return ok;
}

void ui_image_free(ui_image_t *image)
{
  free(image->px);
  image->px = NULL;
}
