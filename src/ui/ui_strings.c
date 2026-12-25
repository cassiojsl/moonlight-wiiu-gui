#include "ui_strings.h"

#include <stddef.h>

static const char *const strings[LANG_COUNT][STR_COUNT] = {
  [LANG_EN] = {
#define X(id, en) [id] = en,
    UI_STRINGS(X)
#undef X
  },
  [LANG_PT] = {
#include "lang/pt.h"
  },
  [LANG_FR] = {
#include "lang/fr.h"
  },
  [LANG_DE] = {
#include "lang/de.h"
  },
  [LANG_IT] = {
#include "lang/it.h"
  },
  [LANG_ES] = {
#include "lang/es.h"
  },
  [LANG_NL] = {
#include "lang/nl.h"
  },
  [LANG_RU] = {
#include "lang/ru.h"
  },
  [LANG_JA] = {
#include "lang/ja.h"
  },
  [LANG_KO] = {
#include "lang/ko.h"
  },
  [LANG_ZH] = {
#include "lang/zh.h"
  },
  [LANG_TW] = {
#include "lang/tw.h"
  },
};

static const char *const names[LANG_COUNT] = {
  [LANG_EN] = "English",
  [LANG_PT] = "Português",
  [LANG_FR] = "Français",
  [LANG_DE] = "Deutsch",
  [LANG_IT] = "Italiano",
  [LANG_ES] = "Español",
  [LANG_NL] = "Nederlands",
  [LANG_RU] = "Русский",
  [LANG_JA] = "日本語",
  [LANG_KO] = "한국어",
  [LANG_ZH] = "简体中文",
  [LANG_TW] = "繁體中文",
};

static ui_lang_t console = LANG_EN;
static ui_lang_t current = LANG_AUTO;

void ui_set_console_language(ui_lang_t language)
{
  console = language;
}

void ui_set_language(ui_lang_t language)
{
  current = language;
}

ui_lang_t ui_get_language(void)
{
  return current == LANG_AUTO ? console : current;
}

const char *ui_language_name(ui_lang_t language)
{
  return language == LANG_AUTO ? ui_str(STR_AUTOMATIC) : names[language];
}

const char *ui_str(ui_string_id_t id)
{
  const char *text = strings[ui_get_language()][id];
  return text != NULL ? text : strings[LANG_EN][id];
}
