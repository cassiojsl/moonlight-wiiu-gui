#include "ui_settings.h"
#include "conf_store.h"

#include <stdio.h>
#include <string.h>

typedef enum {
  OPT_RESOLUTION,
  OPT_FPS,
  OPT_BITRATE,
  OPT_COLOR_RANGE,
  OPT_GAMEPAD_VIDEO,
  OPT_STATS,
  OPT_AUDIO_OUTPUT,
  OPT_SURROUND,
  OPT_LOCALAUDIO,
  OPT_GAMEPAD_CONTROL,
  OPT_LAYOUT,
  OPT_TOUCH,
  OPT_SENSITIVITY,
  OPT_RUMBLE,
  OPT_VIEWONLY,
  OPT_REMOTE,
  OPT_PACKET,
  OPT_AUTO_RETRY,
  OPT_RESET_KEYS,
  OPT_DEFAULT_APP,
  OPT_APP_LIMIT,
  OPT_ANIMATIONS,
  OPT_AUTOSTREAM,
  OPT_CLOSE_OTHER,
  OPT_QUIT_AFTER,
  OPT_LANGUAGE,
} option_t;

#define MAX_ROWS 6

static const struct {
  ui_string_id_t name;
  int count;
  option_t rows[MAX_ROWS];
} sections[SEC_COUNT] = {
  [SEC_VIDEO] = {STR_VIDEO, 6, {OPT_RESOLUTION, OPT_FPS, OPT_BITRATE, OPT_COLOR_RANGE, OPT_GAMEPAD_VIDEO, OPT_STATS}},
  [SEC_AUDIO] = {STR_AUDIO, 3, {OPT_AUDIO_OUTPUT, OPT_SURROUND, OPT_LOCALAUDIO}},
  [SEC_CONTROLS] = {STR_CONTROLS, 6, {OPT_GAMEPAD_CONTROL, OPT_LAYOUT, OPT_TOUCH, OPT_SENSITIVITY, OPT_RUMBLE,
                                      OPT_VIEWONLY}},
  [SEC_NETWORK] = {STR_NETWORK, 4, {OPT_REMOTE, OPT_PACKET, OPT_AUTO_RETRY, OPT_RESET_KEYS}},
  [SEC_SESSION] = {STR_SESSION, 4, {OPT_DEFAULT_APP, OPT_AUTOSTREAM, OPT_CLOSE_OTHER, OPT_QUIT_AFTER}},
  [SEC_INTERFACE] = {STR_INTERFACE, 3, {OPT_LANGUAGE, OPT_APP_LIMIT, OPT_ANIMATIONS}},
};

// The values of an option in the order they are shown
typedef struct {
  ui_string_id_t title, help;
  int count;
  int values[13];
} choices_t;

static const choices_t options[] = {
  [OPT_RESOLUTION] = {STR_RESOLUTION, STR_RESOLUTION_HELP, 3, {854, 1280, 1920}},
  [OPT_FPS] = {STR_FPS, STR_FPS_HELP, 2, {30, 60}},
  [OPT_BITRATE] = {STR_BITRATE, STR_BITRATE_HELP, 13,
                   {-1, 1000, 1500, 2000, 3000, 4000, 5000, 6000, 8000, 10000, 13000, 15000, 20000}},
  [OPT_COLOR_RANGE] = {STR_COLOR_RANGE, STR_COLOR_RANGE_HELP, 2, {COLOR_RANGE_FULL, COLOR_RANGE_LIMITED}},
  [OPT_GAMEPAD_VIDEO] = {STR_GAMEPAD_VIDEO, STR_GAMEPAD_VIDEO_HELP, 2, {0, 1}},
  [OPT_STATS] = {STR_STATS, STR_STATS_HELP, 2, {0, 1}},
  [OPT_AUDIO_OUTPUT] = {STR_AUDIO_OUTPUT, STR_AUDIO_OUTPUT_HELP, 3,
                        {AUDIO_OUTPUT_BOTH, AUDIO_OUTPUT_TV, AUDIO_OUTPUT_GAMEPAD}},
  [OPT_SURROUND] = {STR_SURROUND, STR_SURROUND_HELP, 3,
                    {AUDIO_CONFIGURATION_STEREO, AUDIO_CONFIGURATION_51_SURROUND, AUDIO_CONFIGURATION_71_SURROUND}},
  [OPT_LOCALAUDIO] = {STR_LOCALAUDIO, STR_LOCALAUDIO_HELP, 2, {0, 1}},
  [OPT_GAMEPAD_CONTROL] = {STR_GAMEPAD_CONTROL, STR_GAMEPAD_CONTROL_HELP, 2, {0, 1}},
  [OPT_LAYOUT] = {STR_LAYOUT, STR_LAYOUT_HELP, 2, {0, 1}},
  [OPT_TOUCH] = {STR_TOUCH, STR_TOUCH_HELP, 3,
                 {MOUSE_MODE_RELATIVE, MOUSE_MODE_ABSOLUTE, MOUSE_MODE_TOUCHSCREEN}},
  [OPT_SENSITIVITY] = {STR_SENSITIVITY, STR_SENSITIVITY_HELP, 12,
                       {25, 50, 75, 100, 125, 150, 175, 200, 225, 250, 275, 300}},
  [OPT_RUMBLE] = {STR_RUMBLE, STR_RUMBLE_HELP, 2, {0, 1}},
  [OPT_VIEWONLY] = {STR_VIEWONLY, STR_VIEWONLY_HELP, 2, {0, 1}},
  [OPT_REMOTE] = {STR_REMOTE, STR_REMOTE_HELP, 3, {STREAM_CFG_AUTO, STREAM_CFG_LOCAL, STREAM_CFG_REMOTE}},
  [OPT_PACKET] = {STR_PACKET, STR_PACKET_HELP, 3, {1024, 1200, 1392}},
  [OPT_AUTO_RETRY] = {STR_AUTO_RETRY, STR_AUTO_RETRY_HELP, 2, {0, 1}},
  [OPT_RESET_KEYS] = {STR_REPAIR, STR_REPAIR_HELP, 0, {0}},
  [OPT_DEFAULT_APP] = {STR_DEFAULT_APP, STR_DEFAULT_APP_HELP, 0, {0}},
  [OPT_APP_LIMIT] = {STR_APP_LIMIT, STR_APP_LIMIT_HELP, 9, {0, 2, 3, 4, 6, 8, 10, 15, 20}},
  [OPT_ANIMATIONS] = {STR_ANIMATIONS, STR_ANIMATIONS_HELP, 2, {0, 1}},
  [OPT_AUTOSTREAM] = {STR_AUTOSTREAM, STR_AUTOSTREAM_HELP, 2, {0, 1}},
  [OPT_CLOSE_OTHER] = {STR_CLOSE_OTHER, STR_CLOSE_OTHER_HELP, 2, {0, 1}},
  [OPT_QUIT_AFTER] = {STR_QUIT_AFTER, STR_QUIT_AFTER_HELP, 2, {0, 1}},
  [OPT_LANGUAGE] = {STR_LANGUAGE, STR_LANGUAGE_HELP, LANG_COUNT,
                    {LANG_AUTO, LANG_EN, LANG_PT, LANG_FR, LANG_DE, LANG_IT, LANG_ES, LANG_NL, LANG_RU, LANG_JA,
                     LANG_KO, LANG_ZH, LANG_TW}},
};

static int get(const CONFIGURATION *config, option_t option)
{
  switch (option) {
  case OPT_RESOLUTION: return config->stream.width;
  case OPT_FPS: return config->stream.fps;
  case OPT_BITRATE: return config->stream.bitrate;
  case OPT_COLOR_RANGE: return config->stream.colorRange;
  case OPT_GAMEPAD_VIDEO: return config->gamepad_video;
  case OPT_STATS: return config->stats;
  case OPT_AUDIO_OUTPUT: return config->audio_output;
  case OPT_SURROUND: return config->stream.audioConfiguration;
  case OPT_LOCALAUDIO: return config->localaudio;
  case OPT_GAMEPAD_CONTROL: return !config->disable_gamepad;
  case OPT_LAYOUT: return config->swap_buttons;
  case OPT_TOUCH: return config->mouse_mode;
  case OPT_SENSITIVITY: return config->touch_sensitivity;
  case OPT_VIEWONLY: return config->viewonly;
  case OPT_RUMBLE: return config->rumble;
  case OPT_REMOTE: return config->stream.streamingRemotely;
  case OPT_PACKET: return config->stream.packetSize;
  case OPT_APP_LIMIT: return config->app_limit;
  case OPT_ANIMATIONS: return config->animations;
  case OPT_AUTO_RETRY: return config->auto_retry;
  case OPT_AUTOSTREAM: return config->autostream;
  case OPT_CLOSE_OTHER: return config->close_other;
  case OPT_QUIT_AFTER: return config->quitappafter;
  case OPT_LANGUAGE: return config->language;
  case OPT_RESET_KEYS:
  case OPT_DEFAULT_APP:
    break;
  }
  return 0;
}

static void set(CONFIGURATION *config, option_t option, int value)
{
  switch (option) {
  case OPT_RESOLUTION:
    config->stream.width = value;
    config->stream.height = value == 854 ? 480 : value == 1920 ? 1080 : 720;
    break;
  case OPT_FPS: config->stream.fps = value; break;
  case OPT_BITRATE: config->stream.bitrate = value; break;
  case OPT_COLOR_RANGE: config->stream.colorRange = value; break;
  case OPT_GAMEPAD_VIDEO: config->gamepad_video = value; break;
  case OPT_STATS: config->stats = value; break;
  case OPT_AUDIO_OUTPUT: config->audio_output = value; break;
  case OPT_SURROUND: config->stream.audioConfiguration = value; break;
  case OPT_LOCALAUDIO: config->localaudio = value; break;
  case OPT_GAMEPAD_CONTROL: config->disable_gamepad = !value; break;
  case OPT_LAYOUT: config->swap_buttons = value; break;
  case OPT_TOUCH: config->mouse_mode = value; break;
  case OPT_SENSITIVITY: config->touch_sensitivity = value; break;
  case OPT_VIEWONLY: config->viewonly = value; break;
  case OPT_RUMBLE: config->rumble = value; break;
  case OPT_REMOTE: config->stream.streamingRemotely = value; break;
  case OPT_PACKET: config->stream.packetSize = value; break;
  case OPT_APP_LIMIT: config->app_limit = value; break;
  case OPT_ANIMATIONS: config->animations = value; break;
  case OPT_AUTO_RETRY: config->auto_retry = value; break;
  case OPT_AUTOSTREAM: config->autostream = value; break;
  case OPT_CLOSE_OTHER: config->close_other = value; break;
  case OPT_QUIT_AFTER: config->quitappafter = value; break;
  case OPT_LANGUAGE:
    config->language = value;
    ui_set_language(value);
    break;
  case OPT_RESET_KEYS:
  case OPT_DEFAULT_APP:
    break;
  }
}

const char *ui_settings_section_name(ui_section_t section)
{
  return ui_str(sections[section].name);
}

int ui_settings_count(ui_section_t section)
{
  return sections[section].count;
}

void ui_settings_label(ui_section_t section, int row, const char **title, const char **help)
{
  const choices_t *choices = &options[sections[section].rows[row]];
  *title = ui_str(choices->title);
  *help = ui_str(choices->help);
}

bool ui_settings_is_action(ui_section_t section, int row)
{
  return sections[section].rows[row] == OPT_RESET_KEYS;
}

void ui_settings_value(const ui_app_t *app, ui_section_t section, int row, char *out, size_t size)
{
  const CONFIGURATION *config = app->config;
  option_t option = sections[section].rows[row];
  int value = get(config, option);
  char text[32];

  switch (option) {
  case OPT_RESOLUTION:
    ui_format_resolution(out, size, config);
    break;
  case OPT_FPS:
    snprintf(out, size, "%d fps", value);
    break;
  case OPT_BITRATE:
    ui_format_bitrate(text, sizeof(text), conf_effective_bitrate(config));
    snprintf(out, size, value == -1 ? ui_str(STR_BITRATE_AUTO) : "%s", text);
    break;
  case OPT_COLOR_RANGE:
    snprintf(out, size, "%s", ui_str(value == COLOR_RANGE_FULL ? STR_FULL : STR_LIMITED));
    break;
  case OPT_AUDIO_OUTPUT:
    snprintf(out, size, "%s", ui_str(value == AUDIO_OUTPUT_TV ? STR_OUTPUT_TV :
                                     value == AUDIO_OUTPUT_GAMEPAD ? STR_OUTPUT_GAMEPAD : STR_OUTPUT_BOTH));
    break;
  case OPT_SURROUND:
    snprintf(out, size, "%s", value == AUDIO_CONFIGURATION_51_SURROUND ? "5.1" :
                              value == AUDIO_CONFIGURATION_71_SURROUND ? "7.1" : ui_str(STR_STEREO));
    break;
  case OPT_LAYOUT:
    snprintf(out, size, "%s", value ? "Xbox" : "Wii U");
    break;
  case OPT_TOUCH:
    snprintf(out, size, "%s", ui_str(value == MOUSE_MODE_ABSOLUTE ? STR_TOUCH_ABSOLUTE :
                                     value == MOUSE_MODE_TOUCHSCREEN ? STR_TOUCH_SCREEN : STR_TOUCH_RELATIVE));
    break;
  case OPT_SENSITIVITY:
    snprintf(out, size, "%d%%", value);
    break;
  case OPT_REMOTE:
    snprintf(out, size, "%s", ui_str(value == STREAM_CFG_LOCAL ? STR_REMOTE_LOCAL :
                                     value == STREAM_CFG_REMOTE ? STR_REMOTE_INTERNET : STR_AUTOMATIC));
    break;
  case OPT_PACKET:
    snprintf(out, size, "%d bytes", value);
    break;
  case OPT_DEFAULT_APP:
    snprintf(out, size, "%s", config->default_app[0] != '\0' ? config->default_app : ui_str(STR_LAST_USED));
    break;
  case OPT_APP_LIMIT:
    if (value == 0)
      snprintf(out, size, "%s", ui_str(STR_ALL));
    else
      snprintf(out, size, "%d", value);
    break;
  case OPT_LANGUAGE:
    snprintf(out, size, "%s", ui_language_name(value));
    break;
  case OPT_CLOSE_OTHER:
    snprintf(out, size, "%s", ui_str(value ? STR_CLOSE_IT : STR_ASK));
    break;
  case OPT_RESET_KEYS:
    out[0] = '\0';
    break;
  case OPT_ANIMATIONS:
  case OPT_AUTO_RETRY:
  case OPT_GAMEPAD_VIDEO:
  case OPT_STATS:
  case OPT_RUMBLE:
  case OPT_LOCALAUDIO:
  case OPT_GAMEPAD_CONTROL:
  case OPT_VIEWONLY:
  case OPT_AUTOSTREAM:
  case OPT_QUIT_AFTER:
    snprintf(out, size, "%s", ui_str(value ? STR_ON : STR_OFF));
    break;
  }
}

// "Last used" comes first, followed by the apps of the PC
static void step_default_app(ui_app_t *app, int dir)
{
  char *current = app->config->default_app;
  int index = -1; // before the first app
  bool found = current[0] == '\0';
  for (int i = 0; !found && i < app->app_count; i++) {
    if (strcmp(app->apps[i].name, current) == 0) {
      index = i;
      found = true;
    }
  }

  // An app which isn't on this PC is between "last used" and the first app
  if (found || dir > 0)
    index += dir;
  if (index < -1 || index >= app->app_count)
    return;
  snprintf(current, sizeof(app->config->default_app), "%s", index < 0 ? "" : app->apps[index].name);
}

void ui_settings_step(ui_app_t *app, ui_section_t section, int row, int dir)
{
  option_t option = sections[section].rows[row];
  const choices_t *choices = &options[option];
  int current = get(app->config, option);

  app->dirty = true;
  app->settings_changed = true;
  if (option == OPT_DEFAULT_APP) {
    step_default_app(app, dir);
    return;
  }

  for (int i = 0; i < choices->count; i++) {
    if (choices->values[i] == current) {
      if (i + dir >= 0 && i + dir < choices->count)
        set(app->config, option, choices->values[i + dir]);
      else if (option == OPT_RESOLUTION)
        set(app->config, option, current); // fixes an unusual height
      return;
    }
  }

  // The value came from the file, continue with the closest one
  if (dir > 0) {
    for (int i = 0; i < choices->count; i++) {
      if (choices->values[i] > current) {
        set(app->config, option, choices->values[i]);
        return;
      }
    }
  } else {
    for (int i = choices->count - 1; i >= 0; i--) {
      if (choices->values[i] < current) {
        set(app->config, option, choices->values[i]);
        return;
      }
    }
  }
}

void ui_settings_reset(ui_app_t *app, ui_section_t section)
{
  CONFIGURATION defaults;
  conf_defaults(&defaults);
  for (int row = 0; row < sections[section].count; row++) {
    option_t option = sections[section].rows[row];
    if (option == OPT_DEFAULT_APP)
      app->config->default_app[0] = '\0';
    else
      set(app->config, option, get(&defaults, option));
  }
  app->dirty = true;
  app->settings_changed = true;
}
