#include "ui_app.h"
#include "ui_image.h"
#include "ui_settings.h"
#include "conf_store.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COVER_DISTANCE 6
#define FADE_MS 300
#define RETRY_MS 3000
#define STREAM_WORKS_MS 60000
#define MOVE_MS 60 // two thirds of the way are done after this time
// Loading something or drawing can take a while, nothing should jump because of that
#define STEP_MAX_MS 60
#define RETRY_STEP_MAX_MS 1000
#define COVER_MAX 48
#define SHORT_NAME 40

const int ui_bitrates[UI_BITRATE_COUNT] = {
  1000, 1500, 2000, 3000, 4000, 5000, 6000, 8000, 10000, 13000, 15000, 20000,
};

static void connect_host(ui_app_t *app, int index);
static void open_hosts(ui_app_t *app);

static int clamp(int value, int min, int max)
{
  return value < min ? min : value > max ? max : value;
}

static uint32_t new_request(ui_app_t *app)
{
  return ++app->last_request;
}

static bool shows_notice(ui_screen_t screen)
{
  return screen == SCR_HOME || screen == SCR_HOSTS || screen == SCR_EDIT_HOST || screen == SCR_SETTINGS;
}

static void set_screen(ui_app_t *app, ui_screen_t screen)
{
  app->screen = screen;
  app->notice[0] = '\0';
  app->area_count = 0;
  app->busy = false;
  app->retry_ms = 0;
  app->dirty = true;
  if (app->save_failed && shows_notice(screen))
    ui_app_set_notice(app, true, ui_str(STR_SAVE_FAILED));
}

void ui_app_set_notice(ui_app_t *app, bool is_error, const char *text)
{
  snprintf(app->notice, sizeof(app->notice), "%s", text);
  app->notice_is_error = is_error;
  app->dirty = true;
}

// Has to be called after set_screen() to keep the notice about failures
static void save(ui_app_t *app)
{
  app->save_failed = !app->backend->save(app->config);
  if (!app->save_failed)
    app->settings_changed = false;
  if (app->save_failed && shows_notice(app->screen))
    ui_app_set_notice(app, true, ui_str(STR_SAVE_FAILED));
}

const char *ui_host_name(const HOST_ENTRY *host)
{
  return host->name[0] != '\0' ? host->name : host->address;
}

static int find_app(const ui_app_t *app, const char *name)
{
  for (int i = 0; name[0] != '\0' && i < app->app_count; i++) {
    if (strcmp(app->apps[i].name, name) == 0)
      return i;
  }
  return -1;
}

const char *ui_app_name(const ui_app_t *app, int id)
{
  for (int i = 0; i < app->app_count; i++) {
    if (app->apps[i].id == id)
      return app->apps[i].name;
  }
  return ui_str(STR_OTHER_APP);
}

static bool has_decimal_comma(ui_lang_t language)
{
  return language != LANG_EN && language != LANG_JA && language != LANG_KO && language != LANG_ZH &&
         language != LANG_TW;
}

void ui_format_bitrate(char *out, size_t size, int kbps)
{
  if (kbps % 1000 == 0)
    snprintf(out, size, "%d Mbps", kbps / 1000);
  else if (kbps % 100 == 0)
    snprintf(out, size, "%d%c%d Mbps", kbps / 1000, has_decimal_comma(ui_get_language()) ? ',' : '.', kbps / 100 % 10);
  else
    snprintf(out, size, "%d kbps", kbps);
}

void ui_format_resolution(char *out, size_t size, const CONFIGURATION *config)
{
  int w = config->stream.width, h = config->stream.height;
  if ((w == 854 && h == 480) || (w == 1280 && h == 720) || (w == 1920 && h == 1080))
    snprintf(out, size, "%dp", h);
  else
    snprintf(out, size, "%dx%d", w, h);
}

void ui_format_stats(char *out, size_t size, const CONFIGURATION *config, const ui_stats_t *stats)
{
  char resolution[32], bitrate[32], latency[16] = "–", lost[16];
  ui_format_resolution(resolution, sizeof(resolution), config);
  ui_format_bitrate(bitrate, sizeof(bitrate), (stats->kbps + 50) / 100 * 100);
  if (stats->latency >= 0)
    snprintf(latency, sizeof(latency), "%d", stats->latency);
  snprintf(lost, sizeof(lost), "%d%c%d", stats->lost_permille / 10,
           has_decimal_comma(ui_get_language()) ? ',' : '.', stats->lost_permille % 10);
  snprintf(out, size, ui_str(STR_STATS_LINE), resolution, stats->fps, bitrate, latency, lost);
}

static void free_apps(ui_app_entry_t *apps, int count)
{
  for (int i = 0; i < count; i++)
    ui_image_free(&apps[i].cover);
  free(apps);
}

static void disconnect(ui_app_t *app)
{
  free_apps(app->apps, app->app_count);
  app->apps = NULL;
  app->app_count = 0;
  app->selected_app = 0;
  app->connected = false;
  app->current_game = 0;
}

// Covers ------------------------------------------------------------------

bool ui_app_shown(const ui_app_t *app, int index)
{
  const CONFIGURATION *config = app->config;
  const ui_app_entry_t *entry = &app->apps[index];
  return config->app_limit == 0 || index < config->app_limit || entry->id == app->current_game ||
         strcmp(entry->name, config->default_app) == 0 || strcmp(entry->name, config->last_app) == 0;
}

int ui_app_next(const ui_app_t *app, int index, int dir)
{
  for (int i = index + dir; i >= 0 && i < app->app_count; i += dir) {
    if (ui_app_shown(app, i))
      return i;
  }
  return -1;
}

static void request_cover(ui_app_t *app, int index)
{
  if (index < 0 || app->apps[index].cover_requested)
    return;
  app->apps[index].cover_requested = true;
  app->backend->fetch_cover(app->apps_request, app->apps[index].id);
}

// The closest ones first
static void request_covers(ui_app_t *app)
{
  if (app->app_count == 0)
    return;
  int left = app->selected_app, right = app->selected_app;
  request_cover(app, app->selected_app);
  for (int distance = 1; distance <= COVER_DISTANCE; distance++) {
    left = left < 0 ? -1 : ui_app_next(app, left, -1);
    right = right < 0 ? -1 : ui_app_next(app, right, 1);
    request_cover(app, left);
    request_cover(app, right);
  }
}

static void store_cover(ui_app_t *app, int id, ui_image_t *cover)
{
  int loaded = 0, farthest = -1;
  for (int i = 0; i < app->app_count; i++) {
    ui_app_entry_t *entry = &app->apps[i];
    if (entry->id == id && entry->cover.px == NULL) {
      entry->cover = *cover;
      entry->cover_opacity = 0;
      cover->px = NULL;
    }
    if (entry->cover.px != NULL) {
      loaded++;
      if (farthest < 0 || abs(i - app->selected_app) > abs(farthest - app->selected_app))
        farthest = i;
    }
  }
  if (loaded > COVER_MAX) {
    ui_image_free(&app->apps[farthest].cover);
    app->apps[farthest].cover_requested = false;
  }
}

// Dialogs -----------------------------------------------------------------

static ui_dialog_t *open_dialog(ui_app_t *app, ui_action_t back)
{
  set_screen(app, SCR_DIALOG);
  memset(&app->dialog, 0, sizeof(app->dialog));
  app->dialog.back = back;
  return &app->dialog;
}

static void add_option(ui_dialog_t *dialog, ui_action_t action, ui_string_id_t text, const char *argument)
{
  snprintf(dialog->options[dialog->option_count].text, sizeof(dialog->options[0].text),
           ui_str(text), argument);
  dialog->options[dialog->option_count++].action = action;
}

// Long names would push the options off the screen
static const char *short_name(const ui_app_t *app, int id, char out[SHORT_NAME])
{
  const char *name = ui_app_name(app, id);
  size_t length = strlen(name);
  if (length < SHORT_NAME - 3) {
    memcpy(out, name, length + 1);
    return out;
  }
  length = SHORT_NAME - 4;
  // Don't end in the middle of a character
  while (length > 0 && ((unsigned char) name[length] & 0xc0) == 0x80)
    length--;
  memcpy(out, name, length);
  strcpy(out + length, "…");
  return out;
}

// The dialog with the error has to be open
static void retry_soon(ui_app_t *app)
{
  if (!app->config->auto_retry || app->retries >= UI_RETRIES_MAX)
    return;
  app->retries++;
  app->retry_ms = RETRY_MS;
}

static void open_running_dialog(ui_app_t *app)
{
  char running[SHORT_NAME], wanted[SHORT_NAME];
  short_name(app, app->current_game, running);
  short_name(app, app->starting_id, wanted);
  ui_dialog_t *dialog = open_dialog(app, ACT_HOME);
  snprintf(dialog->title, sizeof(dialog->title), ui_str(STR_RUNNING_TITLE), running);
  snprintf(dialog->body, sizeof(dialog->body), ui_str(STR_RUNNING_BODY), wanted);
  add_option(dialog, ACT_CONTINUE_APP, STR_CONTINUE_APP, running);
  add_option(dialog, ACT_CLOSE_AND_OPEN, STR_CLOSE_AND_OPEN, wanted);
  add_option(dialog, ACT_HOME, STR_CANCEL, "");
}

// The next bitrate to try, 0 if it can't get any lower
static int lower_bitrate(const CONFIGURATION *config)
{
  int current = conf_effective_bitrate(config);
  int lower = 0;
  if (current <= ui_bitrates[0])
    return 0;
  lower = ui_bitrates[0];
  for (int i = 0; i < UI_BITRATE_COUNT; i++) {
    if (ui_bitrates[i] <= current / 2)
      lower = ui_bitrates[i];
  }
  return lower;
}

static void open_stream_error(ui_app_t *app, int code)
{
  ui_string_id_t title = STR_ERR_LOST, body = STR_ERR_LOST_BODY;
  char bitrate[32];
  int lower = 0;

  switch (code) {
  case ML_ERROR_NO_VIDEO_FRAME:
    title = STR_ERR_NETWORK;
    body = STR_ERR_NETWORK_BODY;
    lower = lower_bitrate(app->config);
    break;
  case ML_ERROR_NO_VIDEO_TRAFFIC:
    title = STR_ERR_NO_VIDEO;
    body = STR_ERR_NO_VIDEO_BODY;
    break;
  case ML_ERROR_UNEXPECTED_EARLY_TERMINATION:
  case ML_ERROR_PROTECTED_CONTENT:
    title = STR_ERR_CAPTURE;
    body = STR_ERR_CAPTURE_BODY;
    break;
  }

  ui_dialog_t *dialog = open_dialog(app, ACT_REFRESH);
  ui_format_bitrate(bitrate, sizeof(bitrate), conf_effective_bitrate(app->config));
  snprintf(dialog->title, sizeof(dialog->title), "%s", ui_str(title));
  snprintf(dialog->body, sizeof(dialog->body), ui_str(body), bitrate);
  snprintf(dialog->detail, sizeof(dialog->detail), ui_str(STR_ERROR_CODE), code);
  if (lower > 0) {
    ui_format_bitrate(bitrate, sizeof(bitrate), lower);
    add_option(dialog, ACT_RETRY_LOWER, STR_RETRY_WITH, bitrate);
  } else {
    add_option(dialog, ACT_RETRY, STR_RETRY, "");
  }
  add_option(dialog, ACT_VIDEO_SETTINGS, STR_OPEN_VIDEO_SETTINGS, "");
  add_option(dialog, ACT_REFRESH, STR_BACK_HOME, "");
}

static void open_start_error(ui_app_t *app, const ui_event_t *event)
{
  char name[SHORT_NAME];
  ui_dialog_t *dialog = open_dialog(app, ACT_REFRESH);
  snprintf(dialog->title, sizeof(dialog->title), ui_str(STR_ERR_START), short_name(app, app->starting_id, name));
  snprintf(dialog->body, sizeof(dialog->body), "%s", ui_str(STR_ERR_START_BODY));
  int length = snprintf(dialog->detail, sizeof(dialog->detail), ui_str(STR_ERROR_CODE), event->value);
  if (event->text[0] != '\0')
    snprintf(dialog->detail + length, sizeof(dialog->detail) - length, ". %s", event->text);
  add_option(dialog, ACT_RETRY, STR_RETRY, "");
  // It was already open and maybe can't be continued
  if (app->current_game != 0 && app->current_game == app->starting_id)
    add_option(dialog, ACT_CLOSE_AND_OPEN, STR_CLOSE_AND_RETRY, "");
  add_option(dialog, ACT_VIDEO_SETTINGS, STR_OPEN_VIDEO_SETTINGS, "");
  add_option(dialog, ACT_REFRESH, STR_BACK_HOME, "");
}

static void open_quit_error(ui_app_t *app, const char *detail)
{
  char name[SHORT_NAME];
  ui_dialog_t *dialog = open_dialog(app, ACT_REFRESH);
  snprintf(dialog->title, sizeof(dialog->title), ui_str(STR_QUIT_FAILED), short_name(app, app->current_game, name));
  snprintf(dialog->body, sizeof(dialog->body), "%s", ui_str(STR_QUIT_FAILED_BODY));
  snprintf(dialog->detail, sizeof(dialog->detail), "%s", detail);
  add_option(dialog, ACT_CLOSE_AND_OPEN, STR_RETRY, "");
  add_option(dialog, ACT_REFRESH, STR_BACK_HOME, "");
}

static void open_pair_error(ui_app_t *app, const char *detail)
{
  ui_dialog_t *dialog = open_dialog(app, ACT_HOSTS);
  snprintf(dialog->title, sizeof(dialog->title), "%s", ui_str(STR_PAIR_FAILED));
  snprintf(dialog->body, sizeof(dialog->body), "%s", ui_str(STR_PAIR_FAILED_BODY));
  snprintf(dialog->detail, sizeof(dialog->detail), "%s", detail);
  add_option(dialog, ACT_PAIR_AGAIN, STR_RETRY, "");
  add_option(dialog, ACT_HOSTS, STR_BACK_COMPUTERS, "");
}

static void open_pair_busy(ui_app_t *app)
{
  ui_dialog_t *dialog = open_dialog(app, ACT_HOSTS);
  snprintf(dialog->title, sizeof(dialog->title), "%s", ui_str(STR_PAIR_BUSY));
  snprintf(dialog->body, sizeof(dialog->body), "%s", ui_str(STR_PAIR_BUSY_BODY));
  add_option(dialog, ACT_REFRESH, STR_RETRY, "");
  add_option(dialog, ACT_HOSTS, STR_BACK_COMPUTERS, "");
}

static void ask_remove_host(ui_app_t *app, int index)
{
  app->edited_host = index;
  ui_dialog_t *dialog = open_dialog(app, ACT_HOSTS);
  snprintf(dialog->title, sizeof(dialog->title), ui_str(STR_REMOVE_TITLE),
           ui_host_name(&app->config->hosts[index]));
  snprintf(dialog->body, sizeof(dialog->body), "%s", ui_str(STR_REMOVE_BODY));
  add_option(dialog, ACT_REMOVE_HOST, STR_REMOVE, "");
  add_option(dialog, ACT_HOSTS, STR_CANCEL, "");
}

void ui_app_ask_reset_keys(ui_app_t *app)
{
  ui_dialog_t *dialog = open_dialog(app, ACT_SETTINGS);
  snprintf(dialog->title, sizeof(dialog->title), "%s", ui_str(STR_REPAIR_TITLE));
  snprintf(dialog->body, sizeof(dialog->body), "%s", ui_str(STR_REPAIR_HELP));
  add_option(dialog, ACT_RESET_KEYS, STR_REPAIR_CONFIRM, "");
  add_option(dialog, ACT_SETTINGS, STR_CANCEL, "");
}

// Moving between the screens ----------------------------------------------

// Moves the list if the selected application isn't completely on the screen
static void show_selected(ui_app_t *app)
{
  int position = 0, count = 0;
  for (int i = 0; i < app->app_count; i++) {
    if (!ui_app_shown(app, i))
      continue;
    if (i < app->selected_app)
      position++;
    count++;
  }
  app->first_app = clamp(app->first_app, position - UI_APPS_VISIBLE + 1, position);
  app->first_app = clamp(app->first_app, 0, count > UI_APPS_VISIBLE ? count - UI_APPS_VISIBLE : 0);
}

static void select_app(ui_app_t *app, int index)
{
  app->selected_app = index;
  show_selected(app);
}

static void open_home(ui_app_t *app)
{
  set_screen(app, SCR_HOME);
  // The limit could have changed
  if (app->app_count > 0 && !ui_app_shown(app, app->selected_app))
    app->selected_app = 0;
  // Nothing moves when the screen opens
  show_selected(app);
  app->scroll = app->first_app;
  for (int i = 0; i < app->app_count; i++)
    app->apps[i].focus = i == app->selected_app;
  request_covers(app);
}

static void open_hosts(ui_app_t *app)
{
  set_screen(app, SCR_HOSTS);
  app->selected_host = clamp(app->selected_host, 0, app->config->host_count + 1);
  app->probe_request = new_request(app);
  for (int i = 0; i < app->config->host_count; i++) {
    app->host_status[i] = HOST_UNKNOWN;
    app->backend->probe(app->probe_request, i, &app->config->hosts[i]);
  }
}

static void open_keypad(ui_app_t *app, ui_field_t field)
{
  set_screen(app, SCR_KEYPAD);
  app->field = field;
  app->selected_key = 0;
  app->has_input_error = false;
  app->input[0] = '\0';
  if (field == FIELD_ADDRESS)
    snprintf(app->input, sizeof(app->input), "%.31s", app->config->hosts[app->edited_host].address);
  else if (field == FIELD_PORT)
    snprintf(app->input, sizeof(app->input), "%u", app->config->hosts[app->edited_host].port);
}

static void open_search(ui_app_t *app)
{
  set_screen(app, SCR_SEARCH);
  app->found_count = 0;
  app->selected_found = 0;
  app->searching = true;
  app->no_network = false;
  app->search_progress = 0;
  app->request = new_request(app);
  app->backend->search(app->request);
}

static void open_settings(ui_app_t *app, int section, ui_screen_t from)
{
  set_screen(app, SCR_SETTINGS);
  app->section = section;
  app->setting = 0;
  app->settings_return = from;
}

static void close_settings(ui_app_t *app)
{
  if (app->settings_return == SCR_HOSTS || !app->connected)
    open_hosts(app);
  else if (app->needs_refresh)
    connect_host(app, app->host);
  else
    open_home(app);
  save(app);
}

static void connect_host(ui_app_t *app, int index)
{
  disconnect(app);
  app->host = app->selected_host = index;
  app->needs_refresh = false;
  set_screen(app, SCR_CONNECTING);
  app->request = new_request(app);
  app->backend->connect(app->request, &app->config->hosts[index]);
}

static void start_pairing(ui_app_t *app)
{
  set_screen(app, SCR_PAIRING);
  snprintf(app->pin, sizeof(app->pin), "%04u", (unsigned) (app->backend->random() % 10000));
  app->request = new_request(app);
  app->backend->pair(app->request, app->pin);
}

static void start_app(ui_app_t *app, int id)
{
  set_screen(app, SCR_STARTING);
  app->starting_id = id;
  app->closing = false;
  app->stage = 0;
  app->retries = 0;
  app->closed_other = false;
  for (int i = 0; i < app->app_count; i++) {
    if (app->apps[i].id == id && strcmp(app->config->last_app, app->apps[i].name) != 0) {
      snprintf(app->config->last_app, sizeof(app->config->last_app), "%s", app->apps[i].name);
      save(app);
    }
  }
  app->request = new_request(app);
  app->backend->start(app->request, id, app->config);
}

static void close_running_app(ui_app_t *app)
{
  set_screen(app, SCR_STARTING);
  app->closing = true;
  app->stage = 0;
  app->request = new_request(app);
  app->backend->quit_app(app->request);
}

static void remove_host(ui_app_t *app, int index)
{
  CONFIGURATION *config = app->config;
  config->host_count--;
  memmove(&config->hosts[index], &config->hosts[index + 1],
          (config->host_count - index) * sizeof(HOST_ENTRY));
  if (app->host == index)
    disconnect(app);
  else if (app->host > index)
    app->host--;

  open_hosts(app);
  save(app);
}

static void run_action(ui_app_t *app, ui_action_t action)
{
  switch (action) {
  case ACT_HOME:
    open_home(app);
    break;
  case ACT_HOSTS:
    open_hosts(app);
    break;
  case ACT_REFRESH:
    connect_host(app, app->host);
    break;
  case ACT_CONTINUE_APP:
    start_app(app, app->current_game);
    break;
  case ACT_CLOSE_AND_OPEN:
    close_running_app(app);
    break;
  case ACT_RETRY_LOWER:
    app->config->stream.bitrate = lower_bitrate(app->config);
    start_app(app, app->starting_id);
    save(app);
    break;
  case ACT_RETRY:
    start_app(app, app->starting_id);
    break;
  case ACT_VIDEO_SETTINGS:
    app->needs_refresh = true;
    open_settings(app, 0, SCR_HOME);
    break;
  case ACT_PAIR_AGAIN:
    start_pairing(app);
    break;
  case ACT_REMOVE_HOST:
    remove_host(app, app->edited_host);
    break;
  case ACT_RESET_KEYS:
    app->request = new_request(app);
    app->backend->reset_keys(app->request);
    app->busy = true;
    break;
  case ACT_SETTINGS:
    set_screen(app, SCR_SETTINGS);
    break;
  case ACT_RESUME:
    set_screen(app, SCR_STREAMING);
    break;
  case ACT_TOGGLE_STATS:
    app->config->stats = !app->config->stats;
    save(app);
    set_screen(app, SCR_STREAMING);
    break;
  case ACT_END_STREAM:
    app->backend->end_stream();
    app->busy = true;
    break;
  }
}

// Input -------------------------------------------------------------------

static void home_input(ui_app_t *app, uint32_t pressed)
{
  if (pressed & UI_X) {
    open_hosts(app);
    return;
  }
  if (pressed & UI_PLUS) {
    open_settings(app, 0, SCR_HOME);
    return;
  }
  if (pressed & UI_MINUS) {
    app->backend->exit();
    return;
  }
  if (app->app_count == 0)
    return;

  int step = (pressed & UI_RIGHT ? 1 : 0) - (pressed & UI_LEFT ? 1 : 0);
  int selected = step != 0 ? ui_app_next(app, app->selected_app, step) : app->selected_app;
  if (selected < 0)
    selected = app->selected_app;
  if (selected != app->selected_app)
    app->notice[0] = '\0';
  select_app(app, selected);
  request_covers(app);

  const ui_app_entry_t *entry = &app->apps[app->selected_app];
  if (pressed & UI_A) {
    start_app(app, entry->id);
  } else if (pressed & UI_Y) {
    char text[256];
    snprintf(app->config->default_app, sizeof(app->config->default_app), "%s", entry->name);
    snprintf(text, sizeof(text), ui_str(STR_DEFAULT_SET), entry->name);
    ui_app_set_notice(app, false, text);
    save(app);
  }
}

static void add_host(ui_app_t *app, const HOST_ENTRY *host)
{
  CONFIGURATION *config = app->config;
  for (int i = 0; i < config->host_count; i++) {
    if (strcmp(config->hosts[i].address, host->address) == 0) {
      connect_host(app, i);
      return;
    }
  }
  if (config->host_count == HOST_MAX) {
    open_hosts(app);
    ui_app_set_notice(app, true, ui_str(STR_HOSTS_FULL));
    return;
  }
  config->hosts[config->host_count++] = *host;
  connect_host(app, config->host_count - 1);
  save(app);
}

static void stop_search(ui_app_t *app)
{
  if (app->searching)
    app->backend->cancel();
  app->searching = false;
  // Results which are still on their way are ignored
  app->request = new_request(app);
}

static void search_input(ui_app_t *app, uint32_t pressed)
{
  int step = (pressed & UI_DOWN ? 1 : 0) - (pressed & UI_UP ? 1 : 0);
  app->selected_found = clamp(app->selected_found + step, 0, app->found_count);

  if (pressed & UI_A) {
    stop_search(app);
    if (app->selected_found < app->found_count)
      add_host(app, &app->found[app->selected_found]);
    else
      open_keypad(app, FIELD_NEW_HOST);
  } else if ((pressed & UI_Y) && !app->searching) {
    open_search(app);
  } else if (pressed & UI_B) {
    stop_search(app);
    open_hosts(app);
  }
}

static void hosts_input(ui_app_t *app, uint32_t pressed)
{
  int count = app->config->host_count;
  int step = (pressed & UI_DOWN ? 1 : 0) - (pressed & UI_UP ? 1 : 0);
  app->selected_host = clamp(app->selected_host + step, 0, count + 1);
  bool on_host = app->selected_host < count;

  if (pressed & UI_A) {
    if (on_host)
      connect_host(app, app->selected_host);
    else if (count == HOST_MAX)
      ui_app_set_notice(app, true, ui_str(STR_HOSTS_FULL));
    else if (app->selected_host == count)
      open_search(app);
    else
      open_keypad(app, FIELD_NEW_HOST);
  } else if ((pressed & UI_Y) && on_host) {
    app->edited_host = app->selected_host;
    app->edit_row = 0;
    set_screen(app, SCR_EDIT_HOST);
  } else if ((pressed & UI_MINUS) && on_host) {
    ask_remove_host(app, app->selected_host);
  } else if (pressed & UI_PLUS) {
    open_settings(app, 0, SCR_HOSTS);
  } else if ((pressed & UI_B) && app->connected) {
    open_home(app);
  }
}

static void edit_input(ui_app_t *app, uint32_t pressed)
{
  int step = (pressed & UI_DOWN ? 1 : 0) - (pressed & UI_UP ? 1 : 0);
  app->edit_row = clamp(app->edit_row + step, 0, 2);
  if (pressed & UI_B)
    open_hosts(app);
  else if ((pressed & UI_A) && app->edit_row == 0)
    open_keypad(app, FIELD_ADDRESS);
  else if ((pressed & UI_A) && app->edit_row == 1)
    open_keypad(app, FIELD_PORT);
  else if (pressed & UI_A)
    ask_remove_host(app, app->edited_host);
}

static void input_error(ui_app_t *app, ui_string_id_t text)
{
  app->input_error = text;
  app->has_input_error = true;
}

static void confirm_new_host(ui_app_t *app)
{
  HOST_ENTRY host;
  if (conf_parse_host(app->input, &host))
    add_host(app, &host);
  else
    input_error(app, STR_IP_INVALID);
}

static void confirm_edit(ui_app_t *app)
{
  HOST_ENTRY *host = &app->config->hosts[app->edited_host];
  if (app->field == FIELD_ADDRESS) {
    HOST_ENTRY changed;
    if (!conf_parse_host(app->input, &changed)) {
      input_error(app, STR_IP_INVALID);
      return;
    }
    if (strcmp(app->config->last_address, host->address) == 0)
      memcpy(app->config->last_address, changed.address, sizeof(changed.address));
    memcpy(host->address, changed.address, sizeof(host->address));
  } else {
    int port = atoi(app->input);
    // HTTPS uses the port five below this one
    if (port < 6 || port > 65535) {
      input_error(app, STR_PORT_INVALID);
      return;
    }
    host->port = (uint16_t) port;
  }
  if (app->host == app->edited_host)
    disconnect(app);
  set_screen(app, SCR_EDIT_HOST);
  save(app);
}

static void delete_character(ui_app_t *app)
{
  size_t length = strlen(app->input);
  if (length > 0)
    app->input[length - 1] = '\0';
  app->has_input_error = false;
}

static void press_key(ui_app_t *app)
{
  if (app->selected_key == KEYPAD_BACKSPACE) {
    delete_character(app);
    return;
  }

  char c = "123456789.0"[app->selected_key];
  size_t length = strlen(app->input);
  size_t max = app->field == FIELD_PORT ? 5 : 15;
  if (length >= max || (app->field == FIELD_PORT && c == '.'))
    return;
  app->input[length] = c;
  app->input[length + 1] = '\0';
  app->has_input_error = false;
}

static void keypad_input(ui_app_t *app, uint32_t pressed)
{
  int key = app->selected_key;
  if (key == KEYPAD_CONFIRM) {
    if (pressed & UI_RIGHT)
      key = 3;
  } else {
    if ((pressed & UI_UP) && key >= 3)
      key -= 3;
    if ((pressed & UI_DOWN) && key < 9)
      key += 3;
    if ((pressed & UI_RIGHT) && key % 3 < 2)
      key++;
    if (pressed & UI_LEFT)
      key = key % 3 > 0 ? key - 1 : KEYPAD_CONFIRM;
  }
  app->selected_key = key;

  if ((pressed & UI_PLUS) || ((pressed & UI_A) && key == KEYPAD_CONFIRM)) {
    if (app->field == FIELD_NEW_HOST)
      confirm_new_host(app);
    else
      confirm_edit(app);
  } else if (pressed & UI_A) {
    press_key(app);
  } else if (pressed & UI_Y) {
    delete_character(app);
  } else if (pressed & UI_B) {
    if (app->field != FIELD_NEW_HOST)
      set_screen(app, SCR_EDIT_HOST);
    else
      open_hosts(app);
  }
}

static void dialog_input(ui_app_t *app, uint32_t pressed)
{
  ui_dialog_t *dialog = &app->dialog;
  if (app->busy)
    return;
  // Somebody is there to decide
  app->retry_ms = 0;
  int step = (pressed & UI_DOWN ? 1 : 0) - (pressed & UI_UP ? 1 : 0);
  dialog->selected = clamp(dialog->selected + step, 0, dialog->option_count - 1);
  if (pressed & UI_A)
    run_action(app, dialog->options[dialog->selected].action);
  else if ((pressed & UI_B) || ((pressed & UI_HOME) && dialog->back == ACT_RESUME))
    run_action(app, dialog->back);
}

static void settings_input(ui_app_t *app, uint32_t pressed)
{
  if (pressed & UI_B) {
    close_settings(app);
    return;
  }

  int section = (pressed & UI_R ? 1 : 0) - (pressed & UI_L ? 1 : 0);
  if (section != 0) {
    app->section = (app->section + section + SEC_COUNT) % SEC_COUNT;
    app->setting = 0;
    return;
  }

  int row = (pressed & UI_DOWN ? 1 : 0) - (pressed & UI_UP ? 1 : 0);
  int setting = app->setting + row;
  if (setting >= ui_settings_count(app->section) && app->section < SEC_COUNT - 1) {
    app->section++;
    setting = 0;
  } else if (setting < 0 && app->section > 0) {
    app->section--;
    setting = ui_settings_count(app->section) - 1;
  }
  app->setting = clamp(setting, 0, ui_settings_count(app->section) - 1);

  if (pressed & UI_Y)
    ui_settings_reset(app, app->section);
  else if (ui_settings_is_action(app->section, app->setting)) {
    if (pressed & UI_A)
      ui_app_ask_reset_keys(app);
  } else if (pressed & (UI_RIGHT | UI_LEFT))
    ui_settings_step(app, app->section, app->setting, pressed & UI_RIGHT ? 1 : -1);
}

static void select_item(ui_app_t *app, int item)
{
  switch (app->screen) {
  case SCR_HOME:
    select_app(app, clamp(item, 0, app->app_count - 1));
    break;
  case SCR_HOSTS:
    app->selected_host = clamp(item, 0, app->config->host_count + 1);
    break;
  case SCR_SEARCH:
    app->selected_found = clamp(item, 0, app->found_count);
    break;
  case SCR_KEYPAD:
    app->selected_key = item;
    break;
  case SCR_EDIT_HOST:
    app->edit_row = item;
    break;
  case SCR_DIALOG:
    app->dialog.selected = clamp(item, 0, app->dialog.option_count - 1);
    break;
  case SCR_SETTINGS:
    if (item >= UI_ITEM_SECTION) {
      app->section = clamp(item - UI_ITEM_SECTION, 0, SEC_COUNT - 1);
      app->setting = 0;
    } else {
      app->setting = item;
    }
    break;
  default:
    break;
  }
}

void ui_app_input(ui_app_t *app, const ui_input_t *input)
{
  uint32_t pressed = input->pressed;
  bool was_dirty = app->dirty;

  if (input->tapped) {
    for (int i = app->area_count - 1; i >= 0; i--) {
      const ui_area_t *area = &app->areas[i];
      if (input->x >= area->rect.x && input->x < area->rect.x + area->rect.w &&
          input->y >= area->rect.y && input->y < area->rect.y + area->rect.h) {
        if (area->item >= 0)
          select_item(app, area->item);
        pressed |= area->button;
        // The areas are only right for what was on the screen
        app->area_count = 0;
        app->dirty = true;
        break;
      }
    }
  }

  // Drawing everything takes too long to do it for every step
  bool only_selection = !was_dirty && app->screen == SCR_HOME && app->app_count > 0 &&
                        (input->tapped || pressed != 0) && (pressed & ~(UI_LEFT | UI_RIGHT)) == 0;
  if (only_selection) {
    app->dirty = false;
    app->selection_dirty = true;
  } else if (pressed != 0) {
    app->dirty = true;
  }
  if (pressed == 0)
    return;

  switch (app->screen) {
  case SCR_CONNECTING:
  case SCR_PAIRING:
    if (pressed & UI_B) {
      app->backend->cancel();
      app->request = new_request(app);
      app->autostream_pending = false;
      open_hosts(app);
    }
    break;
  case SCR_HOME:
    home_input(app, pressed);
    break;
  case SCR_HOSTS:
    hosts_input(app, pressed);
    break;
  case SCR_SEARCH:
    search_input(app, pressed);
    break;
  case SCR_KEYPAD:
    keypad_input(app, pressed);
    break;
  case SCR_EDIT_HOST:
    edit_input(app, pressed);
    break;
  case SCR_DIALOG:
    dialog_input(app, pressed);
    break;
  case SCR_SETTINGS:
    settings_input(app, pressed);
    break;
  case SCR_STARTING:
  case SCR_STREAMING:
    break;
  }
}

void ui_app_add_area(ui_app_t *app, ui_rect_t rect, int item, uint32_t button)
{
  if (app->area_count < UI_MAX_AREAS)
    app->areas[app->area_count++] = (ui_area_t){rect, item, button};
}

// Events ------------------------------------------------------------------

static bool update_host_name(ui_app_t *app, int index, const char *name)
{
  HOST_ENTRY *host = &app->config->hosts[index];
  char text[sizeof(host->name)];
  snprintf(text, sizeof(text), "%s", name);
  if (text[0] == '\0' || strcmp(host->name, text) == 0)
    return false;
  memcpy(host->name, text, sizeof(text));
  return true;
}

static void on_connected(ui_app_t *app, ui_event_t *event)
{
  CONFIGURATION *config = app->config;
  const char *address = config->hosts[app->host].address;
  bool changed = update_host_name(app, app->host, event->text);
  if (strcmp(config->last_address, address) != 0) {
    snprintf(config->last_address, sizeof(config->last_address), "%s", address);
    changed = true;
  }

  if (event->status != HOST_READY) {
    if (event->current_game != 0)
      open_pair_busy(app);
    else
      start_pairing(app);
    if (changed)
      save(app);
    return;
  }

  app->connected = true;
  app->current_game = event->current_game;
  app->apps = event->apps;
  app->app_count = event->app_count;
  event->apps = NULL;
  event->app_count = 0;
  app->apps_request = app->request;

  int preselected = find_app(app, config->default_app);
  if (preselected < 0)
    preselected = find_app(app, config->last_app);
  app->selected_app = preselected < 0 ? 0 : preselected;

  open_home(app);
  if (changed)
    save(app);

  if (app->autostream_pending) {
    app->autostream_pending = false;
    const char *wanted = config->default_app[0] != '\0' ? config->default_app : config->last_app;
    int index = find_app(app, wanted);
    if (index >= 0) {
      start_app(app, app->apps[index].id);
    } else if (wanted[0] != '\0') {
      char text[256];
      snprintf(text, sizeof(text), ui_str(STR_DEFAULT_MISSING), wanted);
      ui_app_set_notice(app, true, text);
    }
  }
}

static void on_connect_failed(ui_app_t *app, bool keys_broken)
{
  char text[sizeof(app->notice)];
  int host = app->host;
  if (keys_broken)
    snprintf(text, sizeof(text), "%s", ui_str(STR_KEYS_BROKEN));
  else
    snprintf(text, sizeof(text), ui_str(STR_CONNECT_FAILED), ui_host_name(&app->config->hosts[host]));
  app->autostream_pending = false;
  open_hosts(app);
  if (!keys_broken)
    app->host_status[host] = HOST_OFFLINE;
  ui_app_set_notice(app, true, text);
}

static void on_found(ui_app_t *app, const ui_event_t *event)
{
  HOST_ENTRY host;
  if (app->found_count == HOST_MAX || !conf_parse_host(event->address, &host))
    return;
  snprintf(host.name, sizeof(host.name), "%.*s", (int) sizeof(host.name) - 1, event->text);
  // Stay on the entry for the address if the user moved there
  if (app->found_count > 0 && app->selected_found == app->found_count)
    app->selected_found++;
  app->found[app->found_count++] = host;
}

static void handle_event(ui_app_t *app, ui_event_t *event)
{
  switch (event->type) {
  case EV_PROBED:
    if (event->request != app->probe_request || event->value < 0 || event->value >= app->config->host_count)
      return;
    app->host_status[event->value] = event->status;
    if (update_host_name(app, event->value, event->text))
      save(app);
    app->dirty = true;
    return;
  case EV_COVER:
    if (event->request != app->apps_request)
      return;
    store_cover(app, event->value, &event->cover);
    return;
  default:
    break;
  }

  if (event->request != app->request)
    return;
  app->dirty = true;

  switch (event->type) {
  case EV_CONNECTED:
    on_connected(app, event);
    break;
  case EV_CONNECT_FAILED:
    on_connect_failed(app, event->value == 1);
    break;
  case EV_PAIRED:
    connect_host(app, app->host);
    break;
  case EV_PAIR_FAILED:
    open_pair_error(app, event->text);
    break;
  case EV_STAGE:
    app->stage = event->value;
    break;
  case EV_STREAM_STARTED:
    app->current_game = app->starting_id;
    app->stream_ms = 0;
    set_screen(app, SCR_STREAMING);
    break;
  case EV_APP_RUNNING:
    app->current_game = event->value;
    if (app->config->close_other && !app->closed_other) {
      app->closed_other = true;
      close_running_app(app);
    } else {
      open_running_dialog(app);
    }
    break;
  case EV_START_FAILED:
    open_start_error(app, event);
    retry_soon(app);
    break;
  case EV_STREAM_ENDED:
    if (event->value == 0) {
      connect_host(app, app->host);
    } else {
      open_stream_error(app, event->value);
      retry_soon(app);
    }
    break;
  case EV_APP_QUIT: {
    bool closed_other = app->closed_other;
    app->current_game = 0;
    start_app(app, app->starting_id);
    app->closed_other = closed_other;
    break;
  }
  case EV_QUIT_FAILED:
    open_quit_error(app, event->text);
    break;
  case EV_KEYS_RESET:
    disconnect(app);
    open_hosts(app);
    ui_app_set_notice(app, false, ui_str(STR_REPAIR_DONE));
    break;
  case EV_KEYS_FAILED:
    set_screen(app, SCR_SETTINGS);
    ui_app_set_notice(app, true, ui_str(STR_REPAIR_FAILED));
    break;
  case EV_SEARCH_PROGRESS:
    app->search_progress = event->value;
    break;
  case EV_FOUND:
    on_found(app, event);
    break;
  case EV_SEARCH_DONE:
    app->searching = false;
    app->no_network = event->value == 1;
    break;
  case EV_PROBED:
  case EV_COVER:
    break;
  }
}

void ui_app_event(ui_app_t *app, ui_event_t *event)
{
  handle_event(app, event);

  // Whatever wasn't taken over isn't needed
  free_apps(event->apps, event->app_count);
  event->apps = NULL;
  event->app_count = 0;
  ui_image_free(&event->cover);
}

void ui_app_save_changes(ui_app_t *app)
{
  if (app->settings_changed)
    save(app);
}

bool ui_app_take_selection_dirty(ui_app_t *app)
{
  bool dirty = app->selection_dirty;
  app->selection_dirty = false;
  return dirty;
}

bool ui_app_take_dirty(ui_app_t *app)
{
  bool dirty = app->dirty;
  // Now it is drawn
  if (dirty && shows_notice(app->screen) && strcmp(app->notice, ui_str(STR_SAVE_FAILED)) == 0)
    app->save_failed = false;
  app->dirty = false;
  if (dirty)
    app->selection_dirty = false;
  return dirty;
}

void ui_app_init(ui_app_t *app, CONFIGURATION *config, const ui_backend_t *backend)
{
  memset(app, 0, sizeof(*app));
  app->config = config;
  app->backend = backend;
  app->autostream_pending = config->autostream;
  ui_set_language(config->language);

  if (config->host_count == 0) {
    open_search(app);
    return;
  }
  int host = 0;
  for (int i = 0; i < config->host_count; i++) {
    if (strcmp(config->hosts[i].address, config->last_address) == 0)
      host = i;
  }
  connect_host(app, host);
}

void ui_app_fini(ui_app_t *app)
{
  disconnect(app);
}

void ui_app_pause(ui_app_t *app)
{
  ui_dialog_t *dialog = open_dialog(app, ACT_RESUME);
  snprintf(dialog->title, sizeof(dialog->title), "%s", ui_str(STR_PAUSED_TITLE));
  snprintf(dialog->body, sizeof(dialog->body), "%s", ui_str(STR_PAUSED_BODY));
  add_option(dialog, ACT_RESUME, STR_RESUME, "");
  add_option(dialog, ACT_TOGGLE_STATS, app->config->stats ? STR_HIDE_STATS : STR_SHOW_STATS, "");
  add_option(dialog, ACT_END_STREAM, STR_END_STREAM, "");
}

static bool move_to(float *value, float target, float part)
{
  if (*value == target)
    return false;
  *value += (target - *value) * part;
  if (fabsf(target - *value) < 0.002f)
    *value = target;
  return true;
}

static void tick_retry(ui_app_t *app, float elapsed_ms)
{
  if (app->screen == SCR_STREAMING) {
    app->stream_ms += elapsed_ms;
    if (app->stream_ms >= STREAM_WORKS_MS)
      app->retries = 0;
  }
  if (app->retry_ms <= 0)
    return;
  int seconds = ui_app_retry_seconds(app);
  app->retry_ms -= elapsed_ms;
  if (app->retry_ms <= 0) {
    int retries = app->retries;
    start_app(app, app->starting_id);
    app->retries = retries;
  } else if (ui_app_retry_seconds(app) != seconds) {
    app->dirty = true;
  }
}

int ui_app_retry_seconds(const ui_app_t *app)
{
  return app->retry_ms > 0 ? (int) ceilf(app->retry_ms / 1000) : 0;
}

bool ui_app_tick(ui_app_t *app, float elapsed_ms)
{
  tick_retry(app, elapsed_ms > RETRY_STEP_MAX_MS ? RETRY_STEP_MAX_MS : elapsed_ms);
  if (elapsed_ms > STEP_MAX_MS)
    elapsed_ms = STEP_MAX_MS;
  int fade = (int) (elapsed_ms * 255 / FADE_MS);
  float part = 1 - expf(-elapsed_ms / MOVE_MS);
  if (!app->config->animations) {
    fade = 255;
    part = 1;
  }
  bool changed = move_to(&app->scroll, app->first_app, part);
  for (int i = 0; i < app->app_count; i++) {
    ui_app_entry_t *entry = &app->apps[i];
    changed |= move_to(&entry->focus, i == app->selected_app, part);
    if (entry->cover.px != NULL && entry->cover_opacity < 255) {
      entry->cover_opacity = clamp(entry->cover_opacity + (fade > 0 ? fade : 1), 0, 255);
      changed = true;
    }
  }
  return changed;
}
