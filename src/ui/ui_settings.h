// The options of the settings screen
#pragma once

#include "ui_app.h"

typedef enum { SEC_VIDEO, SEC_AUDIO, SEC_CONTROLS, SEC_NETWORK, SEC_SESSION, SEC_INTERFACE, SEC_COUNT } ui_section_t;

const char *ui_settings_section_name(ui_section_t section);
int ui_settings_count(ui_section_t section);
void ui_settings_label(ui_section_t section, int row, const char **title, const char **help);
// Writes an empty text for rows without a value
void ui_settings_value(const ui_app_t *app, ui_section_t section, int row, char *out, size_t size);
// Rows which do something instead of having a value
bool ui_settings_is_action(ui_section_t section, int row);
// Moves to the next (1) or previous (-1) value, stops at the ends
void ui_settings_step(ui_app_t *app, ui_section_t section, int row, int dir);
void ui_settings_reset(ui_app_t *app, ui_section_t section);
