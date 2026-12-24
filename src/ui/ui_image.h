#pragma once

#include "ui_canvas.h"

// Decodes a PNG and scales it to fill w x h, cropping what doesn't fit
bool ui_image_from_png(const void *data, size_t size, int w, int h, ui_image_t *out);
void ui_image_free(ui_image_t *image);
