#include "ui_strings.h"

static const char *const strings[STR_COUNT][LANG_COUNT] = {
#define X(id, en, pt) [id] = {en, pt},
  UI_STRINGS(X)
#undef X
};

static ui_lang_t current = LANG_EN;

void ui_set_language(ui_lang_t language)
{
  current = language;
}

ui_lang_t ui_get_language(void)
{
  return current;
}

const char *ui_str(ui_string_id_t id)
{
  return strings[id][current];
}
