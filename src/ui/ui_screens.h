#pragma once

#include "ui_app.h"

// Draws the current screen and registers its touch areas
void ui_draw(ui_app_t *app);
// Only the covers which are fading in. The start screen has to be there already.
void ui_draw_fading(ui_app_t *app);
