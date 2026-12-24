#include "ui_screens.h"
#include "ui_settings.h"
#include "conf_store.h"
#include "version.h"

#include <stdio.h>
#include <string.h>

static const ui_color_t BASE = {0x2b, 0x2b, 0x2b, 255};
static const ui_color_t BAR = {0x1f, 0x1f, 0x1f, 255};
static const ui_color_t RAISED = {0x42, 0x42, 0x42, 255};
static const ui_color_t LINE = {0x4a, 0x4a, 0x4a, 255};
static const ui_color_t DIM = {0xc0, 0xc0, 0xc0, 255};
static const ui_color_t WHITE = {0xff, 0xff, 0xff, 255};
static const ui_color_t DARK = {0x1f, 0x1f, 0x1f, 255};
static const ui_color_t DARK_DIM = {0x4d, 0x4d, 0x4d, 255};
static const ui_color_t GOOD = {0x8b, 0xe8, 0xb8, 255};
static const ui_color_t BAD = {0xff, 0xb0, 0xa3, 255};
static const ui_color_t NOTHING = {0, 0, 0, 0};

#define LEFT 64
#define RIGHT (UI_W - 64)
#define TOP 124
#define FOOTER_Y 648

static int middle(int center_y, int px)
{
  return center_y + (px & ~UI_BOLD) * 36 / 100;
}

static int text_mid(int x, int center_y, int px, ui_color_t color, int max_w, const char *text)
{
  return ui_text(x, middle(center_y, px), px, color, max_w, text);
}

// Aligned to the right, returns the left edge
static int text_right(int right, int center_y, int px, ui_color_t color, int max_w, const char *text)
{
  int width = ui_text_width(text, px);
  if (width > max_w)
    width = max_w;
  ui_text(right - width, middle(center_y, px), px, color, max_w, text);
  return right - width;
}

static int wrapped_height(int width, int px, const char *text)
{
  return ui_text_wrap((ui_rect_t){0, 0, width, 0}, px, NOTHING, text);
}

// Points to the left (-1) or to the right (1)
static void arrow(int center_x, int center_y, int dir, ui_color_t color)
{
  for (int i = 0; i < 14; i++) {
    int half = (14 - i) * 9 / 14;
    ui_fill((ui_rect_t){center_x + dir * (i - 7), center_y - half, 1, half * 2}, 0, color);
  }
}

static void header(const char *title)
{
  ui_disc(LEFT + 20, 64, 20, 8, WHITE);
  text_mid(LEFT + 56, 64, 32 | UI_BOLD, WHITE, 700, title);
}

static void header_host(const ui_app_t *app)
{
  int left = text_right(RIGHT, 64, 24, DIM, 360, ui_host_name(&app->config->hosts[app->host]));
  ui_fill((ui_rect_t){left - 26, 57, 14, 14}, 7, GOOD);
}

static void footer(void)
{
  ui_fill((ui_rect_t){0, FOOTER_Y, UI_W, UI_H - FOOTER_Y}, 0, BAR);
}

static int hint_key_width(const char *key)
{
  int width = ui_text_width(key, 20 | UI_BOLD) + 16;
  return width < 34 ? 34 : width;
}

static void hint_key(int x, const char *key)
{
  int width = hint_key_width(key);
  int center = (FOOTER_Y + UI_H) / 2;
  ui_outline((ui_rect_t){x, center - 17, width, 34}, 17, 2, WHITE);
  text_mid(x + (width - ui_text_width(key, 20 | UI_BOLD)) / 2, center, 20 | UI_BOLD, WHITE, width, key);
}

static int hint_width(const char *key, const char *text)
{
  return hint_key_width(key) + 10 + ui_text_width(text, 24);
}

// A button and what it does, returns where the next one starts
static int hint(ui_app_t *app, int x, const char *key, uint32_t button, ui_string_id_t id)
{
  const char *text = ui_str(id);
  int width = hint_width(key, text);
  hint_key(x, key);
  text_mid(x + hint_key_width(key) + 10, (FOOTER_Y + UI_H) / 2, 24, WHITE, 400, text);
  ui_app_add_area(app, (ui_rect_t){x - 12, FOOTER_Y, width + 24, UI_H - FOOTER_Y}, -1, button);
  return x + width + 36;
}

static void hint_right(ui_app_t *app, const char *key, uint32_t button, ui_string_id_t id)
{
  hint(app, RIGHT - hint_width(key, ui_str(id)), key, button, id);
}

static void stream_info(const CONFIGURATION *config, char *out, size_t size)
{
  char resolution[32], bitrate[32];
  ui_format_resolution(resolution, sizeof(resolution), config);
  ui_format_bitrate(bitrate, sizeof(bitrate), conf_effective_bitrate(config));
  snprintf(out, size, ui_str(STR_STREAM_INFO), resolution, config->stream.fps, bitrate);
}

// A row with a title, a help text and room for a value on the right
static ui_color_t row(ui_rect_t rect, bool selected, bool bold, const char *title, const char *help, int text_w)
{
  if (selected)
    ui_fill(rect, 8, WHITE);
  else
    ui_fill((ui_rect_t){rect.x, rect.y + rect.h - 1, rect.w, 1}, 0, LINE);

  int center = rect.y + rect.h / 2;
  ui_color_t color = selected ? DARK : WHITE;
  ui_text(rect.x + 28, center - 7, bold ? 26 | UI_BOLD : 26, color, text_w, title);
  ui_text(rect.x + 28, center + 24, 22, selected ? DARK_DIM : DIM, text_w, help);
  return color;
}

static void notice(const ui_app_t *app, ui_rect_t rect)
{
  if (app->notice[0] != '\0')
    ui_text_wrap(rect, 24, app->notice_is_error ? BAD : GOOD, app->notice);
}

// Screens -----------------------------------------------------------------

static void draw_cover(const ui_app_entry_t *entry, ui_rect_t rect, bool moving)
{
  void (*draw_image)(ui_rect_t, const ui_image_t *, int) = moving ? ui_draw_image_fast : ui_draw_image;
  static const ui_color_t colors[] = {
    {0x1f, 0x6f, 0x8b, 255}, {0x8a, 0x3b, 0x6b, 255}, {0x2f, 0x7a, 0x56, 255},
    {0xa0, 0x57, 0x2a, 255}, {0x4a, 0x56, 0xa6, 255}, {0x6b, 0x6b, 0x7a, 255},
  };

  if (entry->cover.px != NULL && entry->cover_opacity == 255) {
    draw_image(rect, &entry->cover, 255);
    return;
  }

  unsigned hash = 0;
  for (const char *c = entry->name; *c != '\0'; c++)
    hash = hash * 31 + (unsigned char) *c;
  ui_fill(rect, 6, colors[hash % (sizeof(colors) / sizeof(*colors))]);

  char name[40];
  snprintf(name, sizeof(name), "%.39s", entry->name);
  size_t length = strlen(name);
  // Don't end in the middle of a character
  while (length == sizeof(name) - 1 && length > 0 && (name[length - 1] & 0xc0) == 0x80)
    name[--length] = '\0';
  int height = wrapped_height(rect.w - 36, 24 | UI_BOLD, name);
  if (height > rect.h - 24)
    height = rect.h - 24;
  ui_text_wrap((ui_rect_t){rect.x + 18, rect.y + rect.h - 14 - height, rect.w - 36, 0},
               24 | UI_BOLD, WHITE, name);
  draw_image(rect, &entry->cover, entry->cover_opacity);
}

// The place of a cover, 0 is the selected one, 1 the next one
static ui_rect_t cover_place(int position)
{
  if (position == 0)
    return (ui_rect_t){LEFT, 128, COVER_W, COVER_H};
  return (ui_rect_t){position < 0 ? 64 + position * 224 : 116 + position * 224, 158, 200, 300};
}

// The same while the covers move
static ui_rect_t moving_place(int position, int slide)
{
  int at = position * UI_SLIDE_ONE + slide;
  int before = at >= 0 ? at / UI_SLIDE_ONE : -((UI_SLIDE_ONE - 1 - at) / UI_SLIDE_ONE);
  int part = at - before * UI_SLIDE_ONE;
  ui_rect_t a = cover_place(before), b = cover_place(before + 1);
  return (ui_rect_t){a.x + (b.x - a.x) * part / UI_SLIDE_ONE, a.y + (b.y - a.y) * part / UI_SLIDE_ONE,
                     a.w + (b.w - a.w) * part / UI_SLIDE_ONE, a.h + (b.h - a.h) * part / UI_SLIDE_ONE};
}

static void draw_covers(ui_app_t *app, bool only_changed)
{
  // Start with the first one which could be visible
  int index = app->selected_app, position = 0;
  for (int i = ui_app_next(app, index, -1); i >= 0 && moving_place(position, app->slide).x > 0;
       i = ui_app_next(app, i, -1)) {
    index = i;
    position--;
  }
  for (; index >= 0; index = ui_app_next(app, index, 1), position++) {
    ui_rect_t rect = moving_place(position, app->slide);
    if (rect.x >= UI_W)
      break;
    if (only_changed && !app->apps[index].cover_changed)
      continue;
    if (only_changed)
      ui_fill(rect, 0, BASE);
    draw_cover(&app->apps[index], rect, app->slide != 0);
  }

  // Stays in its place
  if (!only_changed) {
    ui_rect_t rect = cover_place(0);
    ui_outline((ui_rect_t){rect.x - 12, rect.y - 12, rect.w + 24, rect.h + 24}, 12, 6, WHITE);
  }
}

static void add_cover_areas(ui_app_t *app)
{
  ui_rect_t rect = cover_place(-1);
  if (ui_app_next(app, app->selected_app, -1) >= 0)
    ui_app_add_area(app, (ui_rect_t){0, rect.y, 46, rect.h}, -1, UI_LEFT);
  ui_app_add_area(app, cover_place(0), app->selected_app, UI_A);
  int position = 1;
  for (int i = ui_app_next(app, app->selected_app, 1); i >= 0; i = ui_app_next(app, i, 1), position++) {
    rect = cover_place(position);
    if (rect.x >= UI_W)
      break;
    // The last one is cut off by the edge of the screen
    if (rect.x + rect.w > UI_W)
      rect.w = UI_W - rect.x;
    ui_app_add_area(app, rect, i, 0);
  }
}

void ui_draw_moving(ui_app_t *app)
{
  if (app->screen != SCR_HOME || app->app_count == 0)
    return;
  if (app->slid) {
    ui_fill((ui_rect_t){0, 116, UI_W, 384}, 0, BASE);
    draw_covers(app, false);
  } else {
    draw_covers(app, true);
  }
}

static void draw_home(ui_app_t *app)
{
  char info[128], text[256];
  header("Moonlight");
  header_host(app);
  footer();

  if (app->app_count == 0) {
    ui_text(LEFT, 210, 48 | UI_BOLD, WHITE, 1100, ui_str(STR_NO_APPS));
    ui_text_wrap((ui_rect_t){LEFT, 236, 860, 0}, 26, DIM, ui_str(STR_NO_APPS_BODY));
    int x = hint(app, LEFT, "X", UI_X, STR_COMPUTERS);
    hint(app, x, "+", UI_PLUS, STR_SETTINGS);
    hint_right(app, "-", UI_MINUS, STR_HINT_EXIT);
    return;
  }

  int selected = app->selected_app;
  draw_covers(app, false);
  add_cover_areas(app);

  const ui_app_entry_t *entry = &app->apps[selected];
  ui_text(LEFT, 566, 48 | UI_BOLD, WHITE, RIGHT - LEFT, entry->name);
  if (app->notice[0] != '\0') {
    notice(app, (ui_rect_t){LEFT, 580, RIGHT - LEFT, 0});
  } else {
    stream_info(app->config, info, sizeof(info));
    if (entry->id == app->current_game)
      snprintf(text, sizeof(text), ui_str(STR_RUNNING_INFO), info);
    else if (strcmp(entry->name, app->config->default_app) == 0)
      snprintf(text, sizeof(text), ui_str(STR_DEFAULT_INFO), info);
    else if (strcmp(entry->name, app->config->last_app) == 0)
      snprintf(text, sizeof(text), ui_str(STR_LAST_USED_INFO), info);
    else
      snprintf(text, sizeof(text), "%s", info);
    ui_text(LEFT, 608, 26, DIM, RIGHT - LEFT, text);
  }

  int x = hint(app, LEFT, "A", UI_A, STR_HINT_START);
  x = hint(app, x, "Y", UI_Y, STR_HINT_SET_DEFAULT);
  x = hint(app, x, "X", UI_X, STR_COMPUTERS);
  hint(app, x, "+", UI_PLUS, STR_SETTINGS);
  hint_right(app, "-", UI_MINUS, STR_HINT_EXIT);
}

static void format_address(const HOST_ENTRY *host, char *out, size_t size)
{
  if (host->port == DEFAULT_PORT)
    snprintf(out, size, "%s", host->address);
  else
    snprintf(out, size, "%s:%u", host->address, host->port);
}

static void draw_hosts(ui_app_t *app)
{
  static const ui_string_id_t states[] = {
    [HOST_UNKNOWN] = STR_HOST_CHECKING,
    [HOST_READY] = STR_HOST_READY,
    [HOST_NEEDS_PAIRING] = STR_HOST_UNPAIRED,
    [HOST_OFFLINE] = STR_HOST_OFFLINE,
  };
  const CONFIGURATION *config = app->config;
  int top = TOP, visible = 5;

  header(ui_str(STR_COMPUTERS));
  footer();
  if (app->notice[0] != '\0') {
    notice(app, (ui_rect_t){LEFT, 106, RIGHT - LEFT, 0});
    top = 190;
    visible = 4;
  }

  int count = config->host_count + 2;
  int first = app->selected_host - visible + 1;
  if (first < 0)
    first = 0;
  for (int i = first; i < count && i < first + visible; i++) {
    ui_rect_t rect = {LEFT, top + (i - first) * 104, RIGHT - LEFT, 104};
    bool selected = i == app->selected_host;
    if (i == config->host_count) {
      row(rect, selected, true, ui_str(STR_SEARCH), ui_str(STR_SEARCH_HELP), 1000);
    } else if (i == config->host_count + 1) {
      row(rect, selected, true, ui_str(STR_ENTER_ADDRESS), ui_str(STR_ADD_COMPUTER_HELP), 1000);
    } else {
      char address[96];
      format_address(&config->hosts[i], address, sizeof(address));
      ui_color_t color = row(rect, selected, true, ui_host_name(&config->hosts[i]), address, 640);
      bool strong = app->host_status[i] == HOST_READY || app->host_status[i] == HOST_NEEDS_PAIRING;
      text_right(rect.x + rect.w - 28, rect.y + rect.h / 2, strong ? 26 | UI_BOLD : 26,
                 strong || selected ? color : DIM, 420, ui_str(states[app->host_status[i]]));
    }
    ui_app_add_area(app, rect, i, UI_A);
  }

  bool on_host = app->selected_host < config->host_count;
  int x = hint(app, LEFT, "A", UI_A, on_host ? STR_CONNECT : STR_HINT_CHOOSE);
  if (on_host) {
    x = hint(app, x, "Y", UI_Y, STR_HINT_EDIT);
    x = hint(app, x, "-", UI_MINUS, STR_REMOVE);
  }
  hint(app, x, "+", UI_PLUS, STR_SETTINGS);
  if (app->connected)
    hint_right(app, "B", UI_B, STR_HINT_BACK);
}

static void draw_edit_host(ui_app_t *app)
{
  const HOST_ENTRY *host = &app->config->hosts[app->edited_host];
  char text[128];
  snprintf(text, sizeof(text), ui_str(STR_EDIT_COMPUTER), ui_host_name(host));
  header(text);
  footer();

  for (int i = 0; i < 3; i++) {
    static const ui_string_id_t titles[] = {STR_IP_ADDRESS, STR_PORT, STR_REMOVE_COMPUTER};
    static const ui_string_id_t helps[] = {STR_IP_ADDRESS_HELP, STR_PORT_HELP, STR_REMOVE_COMPUTER_HELP};
    ui_rect_t rect = {LEFT, TOP + i * 104, RIGHT - LEFT, 104};
    ui_color_t color = row(rect, i == app->edit_row, false, ui_str(titles[i]), ui_str(helps[i]), 680);
    text[0] = '\0';
    if (i == 0)
      snprintf(text, sizeof(text), "%s", host->address);
    else if (i == 1)
      snprintf(text, sizeof(text), host->port == DEFAULT_PORT ? ui_str(STR_PORT_DEFAULT) : "%d", host->port);
    text_right(rect.x + rect.w - 28, rect.y + rect.h / 2, 26 | UI_BOLD, color, 400, text);
    ui_app_add_area(app, rect, i, UI_A);
  }
  notice(app, (ui_rect_t){LEFT, 470, RIGHT - LEFT, 0});

  hint(app, LEFT, "A", UI_A, STR_HINT_EDIT);
  hint_right(app, "B", UI_B, STR_HINT_BACK);
}

static void button(ui_app_t *app, ui_rect_t rect, bool selected, const char *text, int item)
{
  ui_fill(rect, 8, selected ? WHITE : RAISED);
  text_mid(rect.x + 28, rect.y + rect.h / 2, selected ? 26 | UI_BOLD : 26, selected ? DARK : WHITE,
           rect.w - 56, text);
  ui_app_add_area(app, rect, item, UI_A);
}

static void draw_search(ui_app_t *app)
{
  char text[128];
  int top = TOP + 84, visible = 4;
  header(ui_str(STR_SEARCH));
  footer();

  if (app->searching) {
    snprintf(text, sizeof(text), ui_str(STR_SEARCHING), app->search_progress);
    ui_text(LEFT, TOP + 26, 26, WHITE, RIGHT - LEFT, text);
    ui_fill((ui_rect_t){LEFT, TOP + 48, RIGHT - LEFT, 4}, 0, LINE);
    ui_fill((ui_rect_t){LEFT, TOP + 48, (RIGHT - LEFT) * app->search_progress / 100, 4}, 0, WHITE);
  } else {
    ui_string_id_t status = app->no_network ? STR_SEARCH_NO_NETWORK
                            : app->found_count > 0 ? STR_SEARCH_FOUND : STR_SEARCH_NOTHING;
    ui_text_wrap((ui_rect_t){LEFT, TOP, RIGHT - LEFT, 0}, 26, app->found_count > 0 ? DIM : WHITE, ui_str(status));
  }

  int first = app->selected_found - visible + 1;
  if (first < 0)
    first = 0;
  for (int i = first; i <= app->found_count && i < first + visible; i++) {
    ui_rect_t rect = {LEFT, top + (i - first) * 104, RIGHT - LEFT, 104};
    bool selected = i == app->selected_found;
    if (i == app->found_count) {
      row(rect, selected, true, ui_str(STR_ENTER_ADDRESS), ui_str(STR_ADD_COMPUTER_HELP), 1000);
    } else {
      const HOST_ENTRY *host = &app->found[i];
      ui_color_t color = row(rect, selected, true, ui_host_name(host), host->address, 640);
      for (int k = 0; k < app->config->host_count; k++) {
        if (strcmp(app->config->hosts[k].address, host->address) == 0)
          text_right(rect.x + rect.w - 28, rect.y + rect.h / 2, 26, selected ? color : DIM, 420, ui_str(STR_IN_LIST));
      }
    }
    ui_app_add_area(app, rect, i, UI_A);
  }

  // Three rows leave room for it
  if (app->found_count < 3)
    ui_text_wrap((ui_rect_t){LEFT, 556, RIGHT - LEFT, 0}, 24, DIM, ui_str(STR_LAN_TIP));

  int x = hint(app, LEFT, "A", UI_A, app->selected_found < app->found_count ? STR_CONNECT : STR_HINT_CHOOSE);
  if (!app->searching)
    hint(app, x, "Y", UI_Y, STR_SEARCH_AGAIN);
  hint_right(app, "B", UI_B, STR_HINT_BACK);
}

static void draw_keypad(ui_app_t *app)
{
  static const char *const labels[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", ".", "0"};
  bool is_new = app->field == FIELD_NEW_HOST;
  bool is_port = app->field == FIELD_PORT;
  char text[128];

  if (is_new)
    snprintf(text, sizeof(text), "%s", ui_str(STR_ADD_COMPUTER));
  else
    snprintf(text, sizeof(text), ui_str(STR_EDIT_COMPUTER), ui_host_name(&app->config->hosts[app->edited_host]));
  header(text);
  footer();

  ui_text(LEFT, 176, 26, DIM, 560, ui_str(is_port ? STR_PORT : STR_IP_ADDRESS_OF_PC));
  int width = ui_text(LEFT, 246, 60 | UI_BOLD, WHITE, 550, app->input);
  ui_fill((ui_rect_t){LEFT + width + 4, 194, 3, 62}, 0, DIM);
  ui_fill((ui_rect_t){LEFT, 268, 560, 4}, 0, WHITE);

  ui_string_id_t help = app->has_input_error ? app->input_error : is_port ? STR_PORT_HELP : STR_IP_HELP;
  int height = ui_text_wrap((ui_rect_t){LEFT, 286, 560, 0}, 24, app->has_input_error ? BAD : DIM, ui_str(help));
  button(app, (ui_rect_t){LEFT, 286 + height + 32, 260, 72}, app->selected_key == KEYPAD_CONFIRM,
         ui_str(is_new ? STR_CONNECT : STR_SAVE), KEYPAD_CONFIRM);

  for (int i = 0; i < 12; i++) {
    ui_rect_t rect = {RIGHT - 474 + i % 3 * 162, TOP + i / 3 * 124, 150, 112};
    bool selected = app->selected_key == i;
    ui_color_t color = selected ? DARK : WHITE;
    if (is_port && i == 9)
      continue;
    ui_fill(rect, 8, selected ? WHITE : RAISED);
    const char *label = i == KEYPAD_BACKSPACE ? ui_str(STR_HINT_DELETE) : labels[i];
    int px = (i == KEYPAD_BACKSPACE ? 24 : 36) | UI_BOLD;
    text_mid(rect.x + (rect.w - ui_text_width(label, px)) / 2, rect.y + rect.h / 2, px, color, rect.w, label);
    ui_app_add_area(app, rect, i, UI_A);
  }

  int x = hint(app, LEFT, "A", UI_A, STR_HINT_TYPE);
  x = hint(app, x, "Y", UI_Y, STR_HINT_DELETE);
  hint(app, x, "+", UI_PLUS, is_new ? STR_CONNECT : STR_SAVE);
  hint_right(app, "B", UI_B, STR_HINT_BACK);
}

// Screens with the big logo have their text on the right of it
#define DISC_TEXT_X 590
#define DISC_TEXT_W 620

static void footer_text(const char *text)
{
  footer();
  text_mid(LEFT, (FOOTER_Y + UI_H) / 2, 24, DIM, 900, text);
}

static void draw_pairing(ui_app_t *app)
{
  const HOST_ENTRY *host = &app->config->hosts[app->host];
  char text[256];
  ui_disc(290, 330, 210, 8, WHITE);
  ui_text(DISC_TEXT_X, 176, 48 | UI_BOLD, WHITE, DISC_TEXT_W, ui_str(STR_PAIR_TITLE));

  int x = DISC_TEXT_X;
  for (int i = 0; app->pin[i] != '\0'; i++) {
    char digit[2] = {app->pin[i], '\0'};
    x += ui_text(x, 330, 150 | UI_BOLD, WHITE, 200, digit) + 12;
  }
  ui_text_wrap((ui_rect_t){DISC_TEXT_X, 375, DISC_TEXT_W, 0}, 26, DIM, ui_str(STR_PAIR_BODY));
  ui_text_wrap((ui_rect_t){DISC_TEXT_X, 540, DISC_TEXT_W, 0}, 24, DIM, ui_str(STR_LAN_TIP));

  snprintf(text, sizeof(text), ui_str(STR_PAIRING_WITH), ui_host_name(host), host->address);
  footer_text(text);
  hint_right(app, "B", UI_B, STR_CANCEL);
}

static void draw_connecting(ui_app_t *app)
{
  char text[256];
  ui_disc(290, 330, 210, 0, WHITE);
  snprintf(text, sizeof(text), ui_str(STR_CONNECTING), ui_host_name(&app->config->hosts[app->host]));
  int height = ui_text_wrap((ui_rect_t){DISC_TEXT_X, 270, DISC_TEXT_W, 0}, 48 | UI_BOLD, WHITE, text);
  ui_text_wrap((ui_rect_t){DISC_TEXT_X, 270 + height + 10, DISC_TEXT_W, 0}, 26, DIM, ui_str(STR_CONNECTING_BODY));
  footer();
  hint_right(app, "B", UI_B, STR_CANCEL);
}

static void draw_starting(ui_app_t *app)
{
  char text[256];
  const char *name = ui_app_name(app, app->closing ? app->current_game : app->starting_id);
  ui_disc(290, 330, 210, app->stage, WHITE);
  snprintf(text, sizeof(text), ui_str(app->closing ? STR_CLOSING : STR_OPENING), name);
  int y = 224;
  y += ui_text(DISC_TEXT_X, y + 48, 48 | UI_BOLD, WHITE, DISC_TEXT_W, text) > 0 ? 76 : 0;
  if (!app->closing) {
    snprintf(text, sizeof(text), ui_str(STR_STARTING_VIDEO), ui_host_name(&app->config->hosts[app->host]));
    y += ui_text_wrap((ui_rect_t){DISC_TEXT_X, y, DISC_TEXT_W, 0}, 26, DIM, text) + 36;
    ui_text_wrap((ui_rect_t){DISC_TEXT_X, y, DISC_TEXT_W, 0}, 26, WHITE, ui_str(STR_HOME_HINT));
  }
  stream_info(app->config, text, sizeof(text));
  footer_text(text);
}

static void draw_settings(ui_app_t *app)
{
  header(ui_str(STR_SETTINGS));
  text_right(RIGHT, 64, 24, DIM, 300, "Moonlight " VERSION_STRING);
  footer();

  for (int i = 0; i < SEC_COUNT; i++) {
    ui_rect_t rect = {LEFT, TOP + i * 64, 250, 64};
    bool selected = i == app->section;
    if (selected)
      ui_fill((ui_rect_t){rect.x, rect.y, 5, rect.h}, 0, WHITE);
    text_mid(rect.x + 24, rect.y + 32, selected ? 26 | UI_BOLD : 26, selected ? WHITE : DIM, 220,
             ui_settings_section_name(i));
    ui_app_add_area(app, rect, UI_ITEM_SECTION + i, 0);
  }

  int y = TOP;
  for (int i = 0; i < ui_settings_count(app->section); i++) {
    const char *title, *help;
    char value[160];
    bool selected = i == app->setting;
    ui_settings_label(app->section, i, &title, &help);
    ui_settings_value(app, app->section, i, value, sizeof(value));

    if (ui_settings_is_action(app->section, i)) {
      int height = 50 + wrapped_height(810, 22, help) + 14;
      ui_rect_t rect = {350, y + 24, RIGHT - 350, height};
      if (selected)
        ui_fill(rect, 8, WHITE);
      ui_text(rect.x + 28, rect.y + 38, 26, selected ? DARK : WHITE, 810, title);
      ui_text_wrap((ui_rect_t){rect.x + 28, rect.y + 48, 810, 0}, 22, selected ? DARK_DIM : DIM, help);
      ui_app_add_area(app, rect, i, UI_A);
      y += 24 + height;
      continue;
    }

    ui_rect_t rect = {350, y, RIGHT - 350, 84};
    int center = rect.y + rect.h / 2, right = rect.x + rect.w - 28;
    int value_w = ui_text_width(value, 26 | UI_BOLD);
    value_w = value_w > 380 ? 380 : value_w;
    int arrows = selected ? 72 : 0;
    ui_color_t color = row(rect, selected, false, title, help, rect.w - 56 - value_w - arrows - 24);
    ui_app_add_area(app, rect, i, 0);
    if (selected) {
      arrow(right - 7, center, 1, color);
      ui_app_add_area(app, (ui_rect_t){right - 50, rect.y, 78, rect.h}, i, UI_RIGHT);
      int left = text_right(right - 36, center, 26 | UI_BOLD, color, 380, value);
      arrow(left - 29, center, -1, color);
      ui_app_add_area(app, (ui_rect_t){left - 68, rect.y, 78, rect.h}, i, UI_LEFT);
    } else {
      text_right(right, center, 26 | UI_BOLD, color, 380, value);
    }
    y += rect.h;
  }

  if (app->section == SEC_VIDEO && app->notice[0] == '\0')
    ui_text(378, 590, 22, DIM, RIGHT - 378, ui_str(STR_VIDEO_TIP));
  if (app->section == SEC_NETWORK && app->notice[0] == '\0')
    ui_text_wrap((ui_rect_t){378, 556, RIGHT - 378, 0}, 22, DIM, ui_str(STR_LAN_TIP));
  notice(app, (ui_rect_t){378, 564, RIGHT - 378, 0});

  int center = (FOOTER_Y + UI_H) / 2;
  ui_outline((ui_rect_t){LEFT, center - 17, 58, 34}, 17, 2, WHITE);
  arrow(LEFT + 19, center, -1, WHITE);
  arrow(LEFT + 39, center, 1, WHITE);
  int x = LEFT + 68 + text_mid(LEFT + 68, center, 24, WHITE, 300, ui_str(STR_HINT_CHANGE)) + 36;
  hint_key(x, "L");
  ui_app_add_area(app, (ui_rect_t){x - 12, FOOTER_Y, 50, UI_H - FOOTER_Y}, -1, UI_L);
  x = hint(app, x + 40, "R", UI_R, STR_HINT_SECTION);
  hint(app, x, "B", UI_B, STR_HINT_BACK);
  hint_right(app, "Y", UI_Y, STR_HINT_RESET);
}

static void draw_dialog(ui_app_t *app)
{
  const ui_dialog_t *dialog = &app->dialog;
  header("Moonlight");
  if (app->connected)
    header_host(app);
  footer();

  int title_h = wrapped_height(900, 48 | UI_BOLD, dialog->title);
  int body_h = wrapped_height(860, 26, dialog->body);
  int detail_h = dialog->detail[0] != '\0' ? 46 : 0;
  int y = 144, gap = 36, option_h = 72, space = 14;
  if (y + title_h + 10 + body_h + gap + dialog->option_count * (option_h + space) + detail_h > FOOTER_Y) {
    y = 108;
    gap = 20;
    option_h = 60;
    space = 8;
  }

  ui_text_wrap((ui_rect_t){LEFT, y, 900, 0}, 48 | UI_BOLD, WHITE, dialog->title);
  y += title_h + 10;
  ui_text_wrap((ui_rect_t){LEFT, y, 860, 0}, 26, DIM, dialog->body);
  y += body_h + gap;
  if (app->busy) {
    ui_text_wrap((ui_rect_t){LEFT, y, 860, 0}, 26, WHITE,
                 ui_str(dialog->back == ACT_RESUME ? STR_ENDING : STR_REPAIR_BUSY));
    return;
  }
  for (int i = 0; i < dialog->option_count; i++) {
    button(app, (ui_rect_t){LEFT, y, 640, option_h}, i == dialog->selected, dialog->options[i].text, i);
    y += option_h + space;
  }
  ui_text(LEFT, y + 28, 22, BAD, RIGHT - LEFT, dialog->detail);

  hint(app, LEFT, "A", UI_A, STR_HINT_CHOOSE);
  hint_right(app, "B", UI_B, STR_HINT_BACK);
}

void ui_draw(ui_app_t *app)
{
  app->area_count = 0;
  ui_clear(BASE);

  switch (app->screen) {
  case SCR_CONNECTING:
    draw_connecting(app);
    break;
  case SCR_HOME:
    draw_home(app);
    break;
  case SCR_HOSTS:
    draw_hosts(app);
    break;
  case SCR_SEARCH:
    draw_search(app);
    break;
  case SCR_KEYPAD:
    draw_keypad(app);
    break;
  case SCR_EDIT_HOST:
    draw_edit_host(app);
    break;
  case SCR_PAIRING:
    draw_pairing(app);
    break;
  case SCR_SETTINGS:
    draw_settings(app);
    break;
  case SCR_DIALOG:
    draw_dialog(app);
    break;
  case SCR_STARTING:
    draw_starting(app);
    break;
  case SCR_STREAMING:
    break;
  }
}
