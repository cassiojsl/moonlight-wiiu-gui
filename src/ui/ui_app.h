// The state of the interface and how it reacts to input and to the backend
#pragma once

#include "config.h"
#include "ui_canvas.h"
#include "ui_strings.h"

typedef enum {
  SCR_CONNECTING,
  SCR_HOME,
  SCR_HOSTS,
  SCR_SEARCH,
  SCR_KEYPAD,
  SCR_EDIT_HOST,
  SCR_PAIRING,
  SCR_SETTINGS,
  SCR_DIALOG,
  SCR_STARTING,
  SCR_STREAMING
} ui_screen_t;

typedef enum { HOST_UNKNOWN, HOST_READY, HOST_NEEDS_PAIRING, HOST_OFFLINE } host_status_t;

enum {
  UI_A = 1,
  UI_B = 2,
  UI_X = 4,
  UI_Y = 8,
  UI_UP = 16,
  UI_DOWN = 32,
  UI_LEFT = 64,
  UI_RIGHT = 128,
  UI_L = 256,
  UI_R = 512,
  UI_PLUS = 1024,
  UI_MINUS = 2048,
  UI_HOME = 4096 // only while a stream is paused
};

typedef struct {
  uint32_t pressed;
  bool tapped;
  int x, y;
} ui_input_t;

#define COVER_W 240
#define COVER_H 360

typedef struct {
  int id;
  char name[128];
  ui_image_t cover;
  bool cover_requested;
  int cover_opacity; // 0 to 255, a new cover fades in
  float focus; // 1 when selected and 0 when not, changes slowly
} ui_app_entry_t;

typedef enum {
  EV_PROBED,         // value: index, status
  EV_CONNECTED,      // status, text: name of the PC, current_game, apps
  EV_CONNECT_FAILED, // value: 1 if the keys of this console are the problem, text: details
  EV_PAIRED,
  EV_PAIR_FAILED,    // text: details
  EV_STAGE,          // value: finished slices, 0 to 8
  EV_STREAM_STARTED,
  EV_START_FAILED,   // value: error code, text: details
  EV_APP_RUNNING,    // instead of starting. value: id of another app which is open on the PC
  EV_STREAM_ENDED,   // value: error code, 0 if it ended normally
  EV_APP_QUIT,
  EV_QUIT_FAILED,    // text: details
  EV_COVER,          // value: app id, cover: without pixels if there is none
  EV_KEYS_RESET,
  EV_KEYS_FAILED,
  EV_SEARCH_PROGRESS, // value: percent
  EV_FOUND,           // address, text: name of the PC
  EV_SEARCH_DONE      // value: 1 if there is no network
} ui_event_type_t;

typedef struct {
  ui_event_type_t type;
  uint32_t request;
  int value;
  host_status_t status;
  int current_game;
  char text[256];
  char address[16];
  // Owned by whoever receives the event
  ui_app_entry_t *apps;
  int app_count;
  ui_image_t cover;
} ui_event_t;

// Everything returns right away, results arrive as events with the same request
typedef struct {
  void (*probe)(uint32_t request, int index, const HOST_ENTRY *host);
  void (*connect)(uint32_t request, const HOST_ENTRY *host);
  void (*pair)(uint32_t request, const char pin[5]);
  void (*cancel)(void);
  void (*start)(uint32_t request, int app_id, const CONFIGURATION *config);
  void (*quit_app)(uint32_t request);
  void (*fetch_cover)(uint32_t request, int app_id);
  void (*reset_keys)(uint32_t request);
  void (*search)(uint32_t request);
  void (*end_stream)(void); // answers with EV_STREAM_ENDED
  void (*exit)(void); // closes the program
  bool (*save)(const CONFIGURATION *config);
  uint32_t (*random)(void);
} ui_backend_t;

// About the running stream
typedef struct {
  int fps, kbps;
  int latency; // round trip to the PC in milliseconds, -1 if unknown
  int lost_permille;
} ui_stats_t;

typedef enum { FIELD_NEW_HOST, FIELD_ADDRESS, FIELD_PORT } ui_field_t;

// Keys 0 to 11 are the pad, the last one confirms
#define KEYPAD_BACKSPACE 11
#define KEYPAD_CONFIRM 12

typedef enum {
  ACT_HOME,
  ACT_HOSTS,
  ACT_REFRESH,
  ACT_CONTINUE_APP,
  ACT_CLOSE_AND_OPEN,
  ACT_RETRY,
  ACT_RETRY_LOWER,
  ACT_VIDEO_SETTINGS,
  ACT_PAIR_AGAIN,
  ACT_REMOVE_HOST,
  ACT_RESET_KEYS,
  ACT_SETTINGS,
  ACT_RESUME,
  ACT_TOGGLE_STATS,
  ACT_END_STREAM
} ui_action_t;

typedef struct {
  char title[256];
  char body[512];
  char detail[320];
  struct {
    char text[192];
    ui_action_t action;
  } options[4];
  int option_count;
  int selected;
  ui_action_t back;
} ui_dialog_t;

// A part of the screen which reacts to touch
typedef struct {
  ui_rect_t rect;
  int item;        // selected first, -1 for none
  uint32_t button; // pressed afterwards
} ui_area_t;

#define UI_MAX_AREAS 64

#define UI_RETRIES_MAX 3
// Applications which are completely on the screen
#define UI_APPS_VISIBLE 5

// Added to the index of a section to use it as an item
#define UI_ITEM_SECTION 100

#define UI_BITRATE_COUNT 12
extern const int ui_bitrates[UI_BITRATE_COUNT];

typedef struct {
  CONFIGURATION *config;
  const ui_backend_t *backend;
  ui_screen_t screen;
  bool dirty;

  uint32_t last_request;
  uint32_t request, probe_request, apps_request;

  char notice[384];
  bool notice_is_error;
  bool save_failed; // and the user wasn't told yet

  // The computer in use
  int host;
  bool connected;
  int current_game;
  ui_app_entry_t *apps;
  int app_count;
  int selected_app;
  bool selection_dirty; // only what depends on the selected application has to be drawn
  int first_app; // position of the first one which is completely on the screen
  float scroll;  // moves to first_app
  bool autostream_pending;
  bool closed_other; // for the app which is starting

  // Starting again after an error
  int retries;     // since somebody started an app or the stream worked for a while
  float retry_ms;  // until the next one, 0 if there is none
  float stream_ms; // how long the stream has been running

  host_status_t host_status[HOST_MAX];
  int selected_host; // host_count is the entry to search, the next one to enter the address

  // Computers in the network
  HOST_ENTRY found[HOST_MAX];
  int found_count;
  int selected_found; // found_count is the entry to enter the address
  bool searching;
  bool no_network;
  int search_progress;

  int edited_host;
  int edit_row;
  ui_field_t field;
  char input[32];
  int selected_key;
  ui_string_id_t input_error;
  bool has_input_error;

  char pin[5];

  int starting_id;
  bool closing;
  int stage;

  ui_dialog_t dialog;
  bool busy; // the dialog waits for a result

  int section;
  int setting;
  ui_screen_t settings_return;
  bool needs_refresh;
  bool settings_changed; // and not saved yet

  ui_area_t areas[UI_MAX_AREAS];
  int area_count;
} ui_app_t;

void ui_app_init(ui_app_t *app, CONFIGURATION *config, const ui_backend_t *backend);
void ui_app_fini(ui_app_t *app);
void ui_app_input(ui_app_t *app, const ui_input_t *input);
// Takes ownership of the apps and the cover of the event
void ui_app_event(ui_app_t *app, ui_event_t *event);
// Shows the menu over a running stream. The screen is SCR_STREAMING again once it goes on.
void ui_app_pause(ui_app_t *app);
// Saves settings which were changed without leaving the screen, for when the program is closed
void ui_app_save_changes(ui_app_t *app);
// Returns true if the screen has to be drawn again
bool ui_app_take_dirty(ui_app_t *app);
bool ui_app_take_selection_dirty(ui_app_t *app);

// Lets time pass, also during the stream. Moves and fades the covers and starts again after an error.
// Returns true if a cover changed.
bool ui_app_tick(ui_app_t *app, float elapsed_ms);
// Until it starts again after an error, 0 if it does not
int ui_app_retry_seconds(const ui_app_t *app);

// The apps on the start screen: the first ones up to the limit and the default, the last used and the open one
bool ui_app_shown(const ui_app_t *app, int index);
// The next one in the direction, -1 if there is none
int ui_app_next(const ui_app_t *app, int index, int dir);

// Called while drawing
void ui_app_add_area(ui_app_t *app, ui_rect_t rect, int item, uint32_t button);

// The name to show for a computer
const char *ui_host_name(const HOST_ENTRY *host);
const char *ui_app_name(const ui_app_t *app, int id);
void ui_format_bitrate(char *out, size_t size, int kbps);
void ui_format_resolution(char *out, size_t size, const CONFIGURATION *config);
// All statistics in one line
#define UI_STATS_SIZE 192
void ui_format_stats(char *out, size_t size, const CONFIGURATION *config, const ui_stats_t *stats);

// Shared with the settings
void ui_app_set_notice(ui_app_t *app, bool is_error, const char *text);
void ui_app_ask_reset_keys(ui_app_t *app);
