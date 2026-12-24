#pragma once

#include "ui_app.h"

// Draws the current screen and registers its touch areas
void ui_draw(ui_app_t *app);
// Only the covers which move or fade in. The start screen has to be there already.
void ui_draw_moving(ui_app_t *app);
