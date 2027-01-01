#include "test.h"
#include "fake_backend.h"
#include "conf_store.h"

static CONFIGURATION config;
static ui_app_t app;

static void press(uint32_t button) {
  ui_input_t input = {.pressed = button};
  ui_app_input(&app, &input);
}

static void press_times(uint32_t button, int count) {
  while (count-- > 0)
    press(button);
}

static void send(ui_event_t event) {
  if (event.request == 0)
    event.request = fake.request;
  ui_app_event(&app, &event);
}

static ui_app_entry_t *make_apps(int count, const char *const *names) {
  ui_app_entry_t *apps = calloc(count ? count : 1, sizeof(*apps));
  for (int i = 0; i < count; i++) {
    apps[i].id = 100 + i;
    if (names)
      strcpy(apps[i].name, names[i]);
    else
      sprintf(apps[i].name, "App %d", i);
  }
  return apps;
}

static const char *const NAMES[] = {"Desktop", "Steam Big Picture", "Emuladores"};

static void send_connected(int current_game) {
  send((ui_event_t){.type = EV_CONNECTED, .status = HOST_READY, .text = "PC da sala",
                    .current_game = current_game, .apps = make_apps(3, NAMES), .app_count = 3});
}

// Starts the interface with the given number of computers
static void begin(int hosts) {
  fake_reset();
  ui_app_fini(&app);
  conf_defaults(&config);
  for (int i = 0; i < hosts; i++) {
    char text[64];
    sprintf(text, "192.168.0.%d PC %d", 10 + i, i);
    CHECK(conf_parse_host(text, &config.hosts[i]));
  }
  config.host_count = hosts;
}

static void begin_home(int current_game) {
  begin(1);
  ui_app_init(&app, &config, &fake_backend);
  send_connected(current_game);
  CHECK_INT(app.screen, SCR_HOME);
}

static void type(const char *text) {
  for (; *text; text++) {
    int key = *text == '0' ? 10 : *text == '.' ? 9 : *text - '1';
    ui_app_add_area(&app, (ui_rect_t){0, 0, 10, 10}, key, UI_A);
    ui_app_input(&app, &(ui_input_t){.tapped = true, .x = 5, .y = 5});
  }
}

static void test_first_run(void) {
  begin(0);
  ui_app_init(&app, &config, &fake_backend);
  press(UI_A); // enter the address instead of searching
  CHECK_INT(app.screen, SCR_KEYPAD);

  type("192.168.164");
  CHECK_STR(app.input, "192.168.164");
  press(UI_PLUS);
  CHECK(app.has_input_error);
  CHECK_INT(app.screen, SCR_KEYPAD);
  CHECK_INT(fake.connects, 0);

  press_times(UI_Y, 11);
  CHECK_STR(app.input, "");
  type("192.168.0.15");
  press(UI_PLUS);
  CHECK_INT(app.screen, SCR_CONNECTING);
  CHECK_INT(fake.connects, 1);
  CHECK_STR(fake.host.address, "192.168.0.15");
  CHECK_INT(fake.host.port, 47989);
  CHECK_INT(fake.saved.host_count, 1);
}

static void test_keypad_navigation(void) {
  begin(0);
  ui_app_init(&app, &config, &fake_backend);
  press(UI_A); // enter the address instead of searching
  CHECK_INT(app.selected_key, 0);
  press(UI_A);
  press(UI_RIGHT);
  press(UI_DOWN);
  press(UI_A);
  CHECK_STR(app.input, "15");
  press_times(UI_LEFT, 5);
  CHECK_INT(app.selected_key, KEYPAD_CONFIRM);
  press_times(UI_RIGHT, 9);
  CHECK(app.selected_key % 3 == 2 && app.selected_key < 12);
  for (int i = 0; i < 40; i++)
    type("9");
  CHECK_INT(strlen(app.input), 15);
}

static void test_reconnect_last(void) {
  begin(3);
  strcpy(config.last_address, "192.168.0.12");
  ui_app_init(&app, &config, &fake_backend);
  CHECK_INT(app.screen, SCR_CONNECTING);
  CHECK_STR(fake.host.address, "192.168.0.12");
  send((ui_event_t){.type = EV_CONNECT_FAILED, .text = "timeout"});
  CHECK_INT(app.screen, SCR_HOSTS);
  CHECK(app.notice_is_error);
  CHECK(strstr(app.notice, "PC 2") != NULL);
  CHECK_INT(app.selected_host, 2);
  CHECK_INT(app.host_status[2], HOST_OFFLINE);
  CHECK_INT(fake.probes, 3);

  begin(1);
  ui_app_init(&app, &config, &fake_backend);
  send((ui_event_t){.type = EV_CONNECT_FAILED, .value = 1, .text = "Failed to parse certificate"});
  CHECK_STR(app.notice, ui_str(STR_KEYS_BROKEN));
  CHECK_INT(app.host_status[0], HOST_UNKNOWN);
}

static void test_probe_results(void) {
  begin(2);
  ui_app_init(&app, &config, &fake_backend);
  press(UI_B);
  send((ui_event_t){.type = EV_PROBED, .request = fake.probe_request, .value = 1,
                    .status = HOST_NEEDS_PAIRING, .text = "NOTEBOOK"});
  CHECK_INT(app.host_status[1], HOST_NEEDS_PAIRING);
  CHECK_STR(config.hosts[1].name, "NOTEBOOK");
  send((ui_event_t){.type = EV_PROBED, .request = fake.probe_request, .value = 9, .status = HOST_READY});
  CHECK_INT(app.host_status[0], HOST_UNKNOWN);
}

static void test_cancel_connect(void) {
  begin(1);
  ui_app_init(&app, &config, &fake_backend);
  press(UI_B);
  CHECK_INT(fake.cancels, 1);
  CHECK_INT(app.screen, SCR_HOSTS);
}

static void test_unpaired(void) {
  begin(1);
  ui_app_init(&app, &config, &fake_backend);
  send((ui_event_t){.type = EV_CONNECTED, .status = HOST_NEEDS_PAIRING, .text = "PC"});
  CHECK_INT(app.screen, SCR_PAIRING);
  CHECK_INT(strlen(app.pin), 4);
  CHECK_INT(strspn(app.pin, "0123456789"), 4);
  CHECK_STR(fake.pin, app.pin);

  char first[5];
  strcpy(first, app.pin);
  send((ui_event_t){.type = EV_PAIR_FAILED, .text = "x"});
  CHECK_INT(app.screen, SCR_DIALOG);
  press(UI_A);
  CHECK_INT(fake.pairs, 2);
  CHECK(strcmp(first, app.pin) != 0);

  int connects = fake.connects;
  send((ui_event_t){.type = EV_PAIRED});
  CHECK_INT(fake.connects, connects + 1);

  send((ui_event_t){.type = EV_CONNECTED, .status = HOST_NEEDS_PAIRING, .text = "PC"});
  press(UI_B);
  CHECK_INT(fake.cancels, 1);
  CHECK_INT(app.screen, SCR_HOSTS);
}

static void test_connected_saves_host(void) {
  begin_home(0);
  CHECK_STR(fake.saved.last_address, "192.168.0.10");
  CHECK_STR(fake.saved.hosts[0].name, "PC da sala");
}

static void test_selection(void) {
  begin_home(0);
  CHECK_INT(app.selected_app, 0);

  begin(1);
  strcpy(config.last_app, "Emuladores");
  ui_app_init(&app, &config, &fake_backend);
  send_connected(0);
  CHECK_INT(app.selected_app, 2);

  begin(1);
  strcpy(config.last_app, "Emuladores");
  strcpy(config.default_app, "Steam Big Picture");
  ui_app_init(&app, &config, &fake_backend);
  send_connected(0);
  CHECK_INT(app.selected_app, 1);

  press_times(UI_RIGHT, 5);
  CHECK_INT(app.selected_app, 2);
  press_times(UI_LEFT, 5);
  CHECK_INT(app.selected_app, 0);
}

static void test_start_saves_last_app(void) {
  begin_home(0);
  press(UI_RIGHT);
  press(UI_A);
  CHECK_INT(app.screen, SCR_STARTING);
  CHECK_INT(fake.starts, 1);
  CHECK_INT(fake.app_id, 101);
  CHECK_STR(fake.saved.last_app, "Steam Big Picture");
  send((ui_event_t){.type = EV_STAGE, .value = 5});
  CHECK_INT(app.stage, 5);
  send((ui_event_t){.type = EV_STREAM_STARTED});
  CHECK_INT(app.screen, SCR_STREAMING);
}

static void test_y_sets_default(void) {
  begin_home(0);
  press(UI_RIGHT);
  press(UI_Y);
  CHECK_STR(fake.saved.default_app, "Steam Big Picture");
  CHECK(!app.notice_is_error && app.notice[0]);
}

static void test_running_same(void) {
  begin_home(100);
  press(UI_A);
  CHECK_INT(app.screen, SCR_STARTING);
  CHECK_INT(fake.app_id, 100);
  CHECK_INT(fake.quits, 0);
}

static void test_running_other(void) {
  // Only the answer to the start counts, it could have been closed on the PC since connecting
  begin_home(101);
  press(UI_A);
  CHECK_INT(app.screen, SCR_STARTING);
  CHECK_INT(fake.app_id, 100);
  send((ui_event_t){.type = EV_STREAM_STARTED});
  CHECK_INT(app.screen, SCR_STREAMING);

  // It could also have been opened since then
  begin_home(0);
  press(UI_A);
  send((ui_event_t){.type = EV_APP_RUNNING, .value = 101});
  CHECK_INT(app.screen, SCR_DIALOG);
  CHECK(strstr(app.dialog.title, "Steam Big Picture") != NULL);
  press(UI_B);
  CHECK_INT(app.screen, SCR_HOME);

  press(UI_A);
  send((ui_event_t){.type = EV_APP_RUNNING, .value = 101});
  press(UI_A); // continue
  CHECK_INT(fake.app_id, 101);
  CHECK_INT(fake.quits, 0);

  begin_home(0);
  press(UI_A);
  send((ui_event_t){.type = EV_APP_RUNNING, .value = 101});
  press(UI_DOWN);
  press(UI_A);
  CHECK_INT(fake.quits, 1);
  CHECK_INT(fake.starts, 1);
  send((ui_event_t){.type = EV_APP_QUIT});
  CHECK_INT(fake.starts, 2);
  CHECK_INT(fake.app_id, 100);

  begin_home(0);
  press(UI_A);
  send((ui_event_t){.type = EV_APP_RUNNING, .value = 999}); // not in the list
  CHECK_INT(app.screen, SCR_DIALOG);
  press(UI_DOWN);
  press(UI_A);
  send((ui_event_t){.type = EV_QUIT_FAILED, .text = "denied"});
  CHECK_INT(app.screen, SCR_DIALOG);
  CHECK_INT(fake.starts, 1);
}

static void test_close_other(void) {
  begin_home(0);
  config.close_other = true;
  press(UI_A);
  send((ui_event_t){.type = EV_APP_RUNNING, .value = 101});
  CHECK_INT(app.screen, SCR_STARTING);
  CHECK(app.closing);
  CHECK_INT(fake.quits, 1);
  send((ui_event_t){.type = EV_APP_QUIT});
  CHECK_INT(fake.starts, 2);
  CHECK_INT(fake.app_id, 100);
  // Ask if closing it didn't help, instead of trying it forever
  send((ui_event_t){.type = EV_APP_RUNNING, .value = 101});
  CHECK_INT(app.screen, SCR_DIALOG);
  CHECK_INT(fake.quits, 1);
  press(UI_B);
  press(UI_A);
  send((ui_event_t){.type = EV_APP_RUNNING, .value = 101});
  CHECK_INT(fake.quits, 2);
}

static void test_autostream_once(void) {
  begin(1);
  config.autostream = true;
  strcpy(config.default_app, "Steam Big Picture");
  ui_app_init(&app, &config, &fake_backend);
  send_connected(0);
  CHECK_INT(app.screen, SCR_STARTING);
  CHECK_INT(fake.app_id, 101);
  send((ui_event_t){.type = EV_STREAM_STARTED});
  send((ui_event_t){.type = EV_STREAM_ENDED, .value = 0});
  CHECK_INT(app.screen, SCR_CONNECTING);
  send_connected(101);
  CHECK_INT(app.screen, SCR_HOME);
  CHECK_INT(fake.starts, 1);

  begin(1);
  config.autostream = true;
  strcpy(config.default_app, "Missing");
  ui_app_init(&app, &config, &fake_backend);
  send_connected(0);
  CHECK_INT(app.screen, SCR_HOME);
  CHECK_INT(fake.starts, 0);
  CHECK(strstr(app.notice, "Missing") != NULL);
}

static void stream_error(int bitrate, int code) {
  begin_home(0);
  config.stream.bitrate = bitrate;
  press(UI_A);
  send((ui_event_t){.type = EV_STREAM_STARTED});
  send((ui_event_t){.type = EV_STREAM_ENDED, .value = code});
  CHECK_INT(app.screen, SCR_DIALOG);
}

static void test_low_bitrate_retry(void) {
  char code[16];
  stream_error(10000, -101);
  sprintf(code, "%d", -101);
  CHECK(strstr(app.dialog.detail, code) != NULL);
  CHECK(strstr(app.dialog.options[0].text, "5 Mbps") != NULL);
  press(UI_A);
  CHECK_INT(fake.saved.stream.bitrate, 5000);
  CHECK_INT(fake.starts, 2);
  CHECK_INT(fake.bitrate, 5000);

  stream_error(1000, -101);
  CHECK_INT(app.dialog.options[0].action, ACT_RETRY);
  press(UI_A);
  CHECK_INT(fake.bitrate, 1000);
}

static void test_error_actions(void) {
  stream_error(5000, -1);
  CHECK(strstr(app.dialog.detail, "-1") != NULL);
  press(UI_DOWN);
  press(UI_A);
  CHECK_INT(app.screen, SCR_SETTINGS);
  int connects = fake.connects;
  press(UI_B); // the state of the PC is unknown after an error
  CHECK_INT(app.screen, SCR_CONNECTING);
  CHECK_INT(fake.connects, connects + 1);

  begin_home(0);
  press(UI_A);
  send((ui_event_t){.type = EV_START_FAILED, .value = -5, .text = "App start request failed"});
  CHECK_INT(app.screen, SCR_DIALOG);
  CHECK(strstr(app.dialog.title, "Desktop") != NULL);
  CHECK(strstr(app.dialog.detail, "App start request failed") != NULL);
}

static void wait_ms(int ms) {
  for (int i = 0; i < ms / 100; i++)
    ui_app_tick(&app, 100);
}

static void test_auto_retry(void) {
  begin_home(0);
  press(UI_A);
  for (int i = 1; i <= UI_RETRIES_MAX; i++) {
    CHECK_INT(app.screen, SCR_STARTING);
    CHECK_INT(fake.starts, i);
    send((ui_event_t){.type = EV_START_FAILED, .value = -5});
    CHECK_INT(app.screen, SCR_DIALOG);
    CHECK_INT(app.retries, i);
    ui_app_take_dirty(&app);
    wait_ms(1200);
    CHECK(ui_app_take_dirty(&app)); // the seconds count down
    wait_ms(1000);
    CHECK_INT(fake.starts, i);
    wait_ms(1000);
  }
  // It doesn't go on forever
  send((ui_event_t){.type = EV_START_FAILED, .value = -5});
  wait_ms(20000);
  CHECK_INT(fake.starts, 1 + UI_RETRIES_MAX);
  CHECK_INT(app.screen, SCR_DIALOG);
  // Doing it by hand starts over
  press(UI_A);
  send((ui_event_t){.type = EV_START_FAILED, .value = -5});
  CHECK(app.retry_ms > 0);

  // Any button stops it
  press(UI_DOWN);
  wait_ms(20000);
  CHECK_INT(app.screen, SCR_DIALOG);
  CHECK_INT(fake.starts, 2 + UI_RETRIES_MAX);
}

static void test_auto_retry_stream(void) {
  // A stream which fails right away again counts
  begin_home(0);
  press(UI_A);
  send((ui_event_t){.type = EV_STREAM_STARTED});
  wait_ms(5000);
  send((ui_event_t){.type = EV_STREAM_ENDED, .value = -1});
  wait_ms(6000);
  CHECK_INT(fake.starts, 2);
  CHECK_INT(fake.app_id, 100);
  send((ui_event_t){.type = EV_STREAM_STARTED});
  send((ui_event_t){.type = EV_STREAM_ENDED, .value = -1});
  CHECK_INT(app.retries, 2);
  // One which worked for a while doesn't
  wait_ms(6000);
  send((ui_event_t){.type = EV_STREAM_STARTED});
  wait_ms(61000);
  send((ui_event_t){.type = EV_STREAM_ENDED, .value = -1});
  CHECK_INT(app.retries, 1);

  // Not when it ended normally, when another app is open or when it is turned off
  begin_home(0);
  press(UI_A);
  send((ui_event_t){.type = EV_APP_RUNNING, .value = 101});
  wait_ms(20000);
  CHECK_INT(fake.starts, 1);
  begin_home(0);
  config.auto_retry = false;
  press(UI_A);
  send((ui_event_t){.type = EV_START_FAILED, .value = -5});
  wait_ms(20000);
  CHECK_INT(fake.starts, 1);
}

static void test_resume_failed(void) {
  // The app was left open on the PC and can't be continued
  begin_home(100); // Desktop is open
  press(UI_A);
  CHECK_INT(app.screen, SCR_STARTING);
  int starts = fake.starts;
  send((ui_event_t){.type = EV_START_FAILED, .value = -5});
  CHECK_INT(app.dialog.option_count, 4);
  CHECK_INT(app.dialog.options[1].action, ACT_CLOSE_AND_OPEN);
  press(UI_DOWN);
  press(UI_A);
  CHECK_INT(fake.quits, 1);
  send((ui_event_t){.type = EV_APP_QUIT});
  CHECK_INT(fake.starts, starts + 1);

  // Nothing to close if it wasn't running
  begin_home(0);
  press(UI_A);
  send((ui_event_t){.type = EV_START_FAILED, .value = -5});
  CHECK_INT(app.dialog.option_count, 3);
}

static void test_leave_keypad_without_hosts(void) {
  begin(0);
  ui_app_init(&app, &config, &fake_backend);
  press(UI_A); // enter the address instead of searching
  CHECK_INT(app.screen, SCR_KEYPAD);
  press(UI_B);
  CHECK_INT(app.screen, SCR_HOSTS);
  press(UI_PLUS);
  CHECK_INT(app.screen, SCR_SETTINGS);
  press(UI_B);
  CHECK_INT(app.screen, SCR_HOSTS);
  press(UI_A);
  CHECK_INT(app.screen, SCR_SEARCH);
  press(UI_B);
  press(UI_DOWN);
  press(UI_A);
  CHECK_INT(app.screen, SCR_KEYPAD);
}

static void test_search(void) {
  begin(0);
  ui_app_init(&app, &config, &fake_backend);
  CHECK_INT(app.screen, SCR_SEARCH); // nothing to connect to yet
  CHECK_INT(fake.searches, 1);
  CHECK(app.searching);
  send((ui_event_t){.type = EV_SEARCH_PROGRESS, .value = 30});
  CHECK_INT(app.search_progress, 30);
  press(UI_Y); // still searching
  CHECK_INT(fake.searches, 1);
  send((ui_event_t){.type = EV_FOUND, .address = "192.168.0.9", .text = "Notebook"});
  send((ui_event_t){.type = EV_FOUND, .address = "192.168.0.15", .text = "PC da sala"});
  CHECK_INT(app.found_count, 2);
  send((ui_event_t){.type = EV_SEARCH_DONE});
  CHECK(!app.searching);
  CHECK_INT(app.selected_found, 0);
  press(UI_DOWN);
  press(UI_A);
  CHECK_INT(app.screen, SCR_CONNECTING);
  CHECK_STR(fake.host.address, "192.168.0.15");
  CHECK_INT(fake.host.port, 47989);
  CHECK_INT(fake.saved.host_count, 1);
  CHECK_STR(fake.saved.hosts[0].name, "PC da sala");
}

static void test_search_keeps_selection(void) {
  begin(0);
  ui_app_init(&app, &config, &fake_backend);
  send((ui_event_t){.type = EV_FOUND, .address = "192.168.0.9", .text = "a"});
  press(UI_DOWN); // to the manual entry, which moves down with the next result
  send((ui_event_t){.type = EV_FOUND, .address = "192.168.0.15", .text = "b"});
  CHECK_INT(app.selected_found, 2);
  press(UI_A);
  CHECK_INT(app.screen, SCR_KEYPAD);
}

static void test_search_again(void) {
  begin(2);
  ui_app_init(&app, &config, &fake_backend);
  press(UI_B);
  press_times(UI_DOWN, 2);
  press(UI_A);
  CHECK_INT(app.screen, SCR_SEARCH);
  uint32_t old = fake.request;
  // A PC of the list isn't added again
  send((ui_event_t){.type = EV_FOUND, .address = "192.168.0.11", .text = "x"});
  send((ui_event_t){.type = EV_SEARCH_DONE, .value = 0});
  press(UI_Y);
  CHECK_INT(fake.searches, 2);
  CHECK_INT(app.found_count, 0);
  send((ui_event_t){.type = EV_FOUND, .request = old, .address = "192.168.0.99", .text = "late"});
  CHECK_INT(app.found_count, 0);
  send((ui_event_t){.type = EV_FOUND, .address = "192.168.0.11", .text = "x"});
  int cancels = fake.cancels;
  press(UI_A); // while still searching
  CHECK_INT(fake.cancels, cancels + 1);
  CHECK_INT(app.screen, SCR_CONNECTING);
  CHECK_INT(config.host_count, 2);
  CHECK_STR(fake.host.address, "192.168.0.11");
}

static void test_search_leave(void) {
  begin(0);
  ui_app_init(&app, &config, &fake_backend);
  uint32_t old = fake.request;
  press(UI_B);
  CHECK_INT(app.screen, SCR_HOSTS);
  CHECK_INT(fake.cancels, 1);
  send((ui_event_t){.type = EV_SEARCH_DONE, .request = old});
  CHECK_INT(app.screen, SCR_HOSTS);
}

static void test_search_many(void) {
  begin(0);
  ui_app_init(&app, &config, &fake_backend);
  for (int i = 1; i < 60; i++) {
    ui_event_t event = {.type = EV_FOUND, .text = "x"};
    snprintf(event.address, sizeof(event.address), "10.0.0.%u", i & 255u);
    send(event);
  }
  CHECK_INT(app.found_count, HOST_MAX);
}

static void begin_paused(void) {
  begin_home(0);
  press(UI_A);
  send((ui_event_t){.type = EV_STREAM_STARTED});
  ui_app_take_dirty(&app);
  ui_app_pause(&app);
  CHECK_INT(app.screen, SCR_DIALOG);
  CHECK(app.dirty);
}

static void test_pause(void) {
  uint32_t resume[] = {UI_A, UI_B, UI_HOME};
  for (int i = 0; i < 3; i++) {
    begin_paused();
    press(resume[i]);
    CHECK_INT(app.screen, SCR_STREAMING);
    CHECK_INT(fake.ends, 0);
    CHECK_INT(fake.starts, 1);
  }

  begin_paused();
  press(UI_DOWN);
  press(UI_DOWN);
  press(UI_A);
  CHECK_INT(fake.ends, 1);
  press(UI_A); // only once
  press(UI_HOME);
  CHECK_INT(fake.ends, 1);
  CHECK_INT(app.screen, SCR_DIALOG);
  send((ui_event_t){.type = EV_STREAM_ENDED});
  CHECK_INT(app.screen, SCR_CONNECTING);
  send_connected(100);
  CHECK_INT(app.screen, SCR_HOME);
}

static void test_pause_stats(void) {
  for (int i = 0; i < 2; i++) {
    begin_paused();
    config.stats = i;
    int saves = fake.saves;
    ui_app_pause(&app);
    CHECK_STR(app.dialog.options[1].text, i ? "Hide statistics" : "Show statistics");
    press(UI_DOWN);
    press(UI_A);
    CHECK_INT(config.stats, !i);
    CHECK_INT(fake.saves, saves + 1);
    CHECK_INT(fake.ends, 0);
    CHECK_INT(app.screen, SCR_STREAMING);
  }
}

static void test_format_stats(void) {
  begin_home(0);
  char text[UI_STATS_SIZE];
  ui_format_stats(text, sizeof(text), &config, &(ui_stats_t){.fps = 60, .kbps = 9849, .latency = 4, .lost_permille = 2});
  CHECK_STR(text, "720p · 60 fps · 9.8 Mbps · network 4 ms · 0.2% lost");
  ui_format_stats(text, sizeof(text), &config, &(ui_stats_t){.latency = -1, .lost_permille = 1000});
  CHECK_STR(text, "720p · 0 fps · 0 Mbps · network – ms · 100.0% lost");
}

static void test_connection_lost_while_paused(void) {
  begin_paused();
  send((ui_event_t){.type = EV_STREAM_ENDED, .value = -1});
  CHECK_INT(app.screen, SCR_DIALOG);
  CHECK(app.dialog.back != ACT_RESUME);
  press(UI_HOME); // means nothing here
  CHECK_INT(app.screen, SCR_DIALOG);
}

static void test_exit(void) {
  begin_home(0);
  press(UI_MINUS);
  CHECK_INT(fake.exits, 1);
  // Also without any applications
  begin(1);
  ui_app_init(&app, &config, &fake_backend);
  send((ui_event_t){.type = EV_CONNECTED, .status = HOST_READY, .text = "PC"});
  press(UI_MINUS);
  CHECK_INT(fake.exits, 1);
}

static void test_stale_event(void) {
  begin(2);
  ui_app_init(&app, &config, &fake_backend);
  uint32_t old = fake.request;
  press(UI_B);
  send((ui_event_t){.type = EV_CONNECTED, .request = old, .status = HOST_READY, .text = "x",
                    .apps = make_apps(3, NAMES), .app_count = 3});
  CHECK_INT(app.screen, SCR_HOSTS);
  CHECK(!app.connected);
  send((ui_event_t){.type = EV_COVER, .request = old + 1000, .value = 100,
                    .cover = {malloc(16), 2, 2}});
}

static void test_empty_apps(void) {
  begin(1);
  ui_app_init(&app, &config, &fake_backend);
  send((ui_event_t){.type = EV_CONNECTED, .status = HOST_READY, .text = "PC", .apps = make_apps(0, NULL)});
  CHECK_INT(app.screen, SCR_HOME);
  press(UI_A);
  press(UI_Y);
  press(UI_LEFT);
  press(UI_RIGHT);
  CHECK_INT(app.screen, SCR_HOME);
  CHECK_INT(fake.starts, 0);
}

static void test_many_apps(void) {
  begin(1);
  ui_app_init(&app, &config, &fake_backend);
  send((ui_event_t){.type = EV_CONNECTED, .status = HOST_READY, .text = "PC",
                    .apps = make_apps(300, NULL), .app_count = 300});
  CHECK_INT(fake.covers, 7);
  int answered = 0;
  for (int i = 0; i < 299; i++) {
    while (answered < fake.covers) {
      send((ui_event_t){.type = EV_COVER, .request = fake.cover_request, .value = fake.cover_ids[answered],
                        .cover = {malloc(16), 2, 2}});
      answered++;
    }
    int loaded = 0;
    for (int j = 0; j < app.app_count; j++)
      loaded += app.apps[j].cover.px != NULL;
    CHECK(loaded <= 48);
    CHECK(app.apps[app.selected_app].cover.px != NULL);
    press(UI_RIGHT);
    for (int j = answered; j < fake.covers; j++)
      CHECK(abs(fake.cover_ids[j] - 100 - app.selected_app) <= 6);
  }
  CHECK_INT(app.selected_app, 299);
  press_times(UI_LEFT, 299);
  CHECK(fake.covers > 306); // evicted covers are loaded again
}

static void test_cover_fades_in(void) {
  begin_home(0);
  CHECK(!ui_app_tick(&app, 20));
  send((ui_event_t){.type = EV_COVER, .request = fake.cover_request, .value = 100, .cover = {malloc(16), 2, 2}});
  CHECK_INT(app.apps[0].cover_opacity, 0);
  CHECK(ui_app_tick(&app, 100));
  CHECK(app.apps[0].cover_opacity > 0 && app.apps[0].cover_opacity < 255);
  for (int i = 0; i < 10; i++)
    ui_app_tick(&app, 100);
  CHECK_INT(app.apps[0].cover_opacity, 255);
  CHECK(!ui_app_tick(&app, 20));
  // A long wait isn't part of the fade
  send((ui_event_t){.type = EV_COVER, .request = fake.cover_request, .value = 101, .cover = {malloc(16), 2, 2}});
  CHECK(ui_app_tick(&app, 60000));
  CHECK(app.apps[1].cover_opacity < 255);
}

static void settle(void) {
  for (int i = 0; i < 100 && ui_app_tick(&app, 60); i++)
    ;
}

static void begin_limited(int limit, const char *last, int current_game) {
  begin(1);
  config.app_limit = limit;
  strcpy(config.last_app, last);
  ui_app_init(&app, &config, &fake_backend);
  send((ui_event_t){.type = EV_CONNECTED, .status = HOST_READY, .text = "PC", .current_game = current_game,
                    .apps = make_apps(20, NULL), .app_count = 20});
}

static void test_selection_moves(void) {
  begin_limited(0, "", 0);
  CHECK(app.apps[0].focus == 1); // nothing moves when the screen opens
  CHECK(!ui_app_tick(&app, 16));
  ui_app_take_dirty(&app);
  press(UI_RIGHT);
  CHECK(!ui_app_take_dirty(&app)); // the rest of the screen stays
  CHECK(ui_app_take_selection_dirty(&app));
  CHECK(!ui_app_take_selection_dirty(&app));
  CHECK(app.apps[1].focus == 0);
  CHECK(ui_app_tick(&app, 16));
  CHECK(app.apps[0].focus > 0 && app.apps[0].focus < 1);
  CHECK(app.apps[1].focus > 0 && app.apps[1].focus < 1);
  settle();
  CHECK(app.apps[0].focus == 0 && app.apps[1].focus == 1);
  CHECK(app.scroll == 0);

  // The list only moves when it has to
  press_times(UI_RIGHT, 3);
  settle();
  CHECK_INT(app.selected_app, 4);
  CHECK(app.scroll == 0);
  press(UI_RIGHT);
  CHECK(app.scroll == 0);
  ui_app_tick(&app, 16);
  CHECK(app.scroll > 0 && app.scroll < 1);
  settle();
  CHECK(app.scroll == 1);
  press_times(UI_LEFT, 4);
  settle();
  CHECK(app.scroll == 1);
  press(UI_LEFT);
  settle();
  CHECK_INT(app.selected_app, 0);
  CHECK(app.scroll == 0);

  // Everything is in its place when coming back
  press_times(UI_RIGHT, 10);
  press(UI_X);
  press(UI_B);
  CHECK(app.apps[10].focus == 1);
  CHECK(app.scroll == 6);
  CHECK(!ui_app_tick(&app, 16));
}

static void test_no_animations(void) {
  begin_limited(0, "", 0);
  config.animations = false;
  press_times(UI_RIGHT, 10);
  send((ui_event_t){.type = EV_COVER, .request = fake.cover_request, .value = app.apps[10].id,
                    .cover = {malloc(16), 2, 2}});
  CHECK(ui_app_tick(&app, 1));
  CHECK(app.apps[0].focus == 0 && app.apps[10].focus == 1);
  CHECK(app.scroll == 6);
  CHECK_INT(app.apps[10].cover_opacity, 255);
  CHECK(!ui_app_tick(&app, 1));
}

static void test_tap_selects_quickly(void) {
  begin_limited(0, "", 0);
  ui_app_take_dirty(&app);
  ui_app_add_area(&app, (ui_rect_t){0, 0, 10, 10}, 2, 0);
  ui_app_input(&app, &(ui_input_t){.tapped = true, .x = 5, .y = 5});
  CHECK_INT(app.selected_app, 2);
  CHECK(!ui_app_take_dirty(&app));
  CHECK(ui_app_take_selection_dirty(&app));
}

static void test_app_limit(void) {
  begin_limited(4, "", 0);
  press_times(UI_RIGHT, 30);
  CHECK_INT(app.selected_app, 3);
  CHECK_INT(fake.covers, 4); // the hidden ones aren't loaded
  press_times(UI_LEFT, 30);
  CHECK_INT(app.selected_app, 0);
  begin_limited(0, "", 0);
  press_times(UI_RIGHT, 30);
  CHECK_INT(app.selected_app, 19);
}

static void test_app_limit_keeps_important_apps(void) {
  begin_limited(4, "App 10", 115);
  CHECK_INT(app.selected_app, 10);
  press(UI_RIGHT);
  CHECK_INT(app.selected_app, 15);
  press(UI_RIGHT);
  CHECK_INT(app.selected_app, 15);
  press_times(UI_LEFT, 2);
  CHECK_INT(app.selected_app, 3);
}

static void test_app_limit_hides_the_selected_app(void) {
  begin_limited(0, "", 0);
  press_times(UI_RIGHT, 12);
  press(UI_PLUS);
  config.app_limit = 4;
  press(UI_B);
  CHECK_INT(app.screen, SCR_HOME);
  CHECK_INT(app.selected_app, 0);
}

static void test_missing_cover_is_not_requested_again(void) {
  begin_home(0);
  CHECK_INT(fake.covers, 3);
  send((ui_event_t){.type = EV_COVER, .request = fake.cover_request, .value = 100});
  press(UI_RIGHT);
  press(UI_LEFT);
  CHECK_INT(fake.covers, 3);
}

static void test_hosts_limit(void) {
  begin(HOST_MAX);
  ui_app_init(&app, &config, &fake_backend);
  press(UI_B);
  press_times(UI_DOWN, 30);
  CHECK_INT(app.selected_host, HOST_MAX + 1);
  press(UI_A);
  CHECK_INT(app.screen, SCR_HOSTS);
  CHECK(app.notice_is_error);
}

static void test_duplicate_host(void) {
  begin(2);
  ui_app_init(&app, &config, &fake_backend);
  press(UI_B);
  press_times(UI_DOWN, 5);
  press(UI_A);
  CHECK_INT(app.screen, SCR_KEYPAD);
  type("192.168.0.11");
  press(UI_PLUS);
  CHECK_INT(config.host_count, 2);
  CHECK_STR(fake.host.address, "192.168.0.11");
}

static void test_remove_host(void) {
  begin(3);
  ui_app_init(&app, &config, &fake_backend);
  send_connected(0);
  press(UI_X);
  CHECK_INT(app.screen, SCR_HOSTS);
  press(UI_DOWN);
  press(UI_MINUS);
  CHECK_INT(app.screen, SCR_DIALOG);
  press(UI_B);
  CHECK_INT(config.host_count, 3);
  press(UI_MINUS);
  press(UI_A);
  CHECK_INT(config.host_count, 2);
  CHECK_STR(config.hosts[1].address, "192.168.0.12");
  CHECK_INT(fake.saved.host_count, 2);
  CHECK(app.connected);
  press(UI_UP);
  press(UI_MINUS); // the one in use
  press(UI_A);
  CHECK(!app.connected);
  press(UI_B);
  CHECK_INT(app.screen, SCR_HOSTS);
  press(UI_MINUS);
  press(UI_A);
  CHECK_INT(config.host_count, 0);
  CHECK_INT(app.screen, SCR_HOSTS);
  press(UI_MINUS); // there is nothing to remove or to edit
  press(UI_Y);
  CHECK_INT(app.screen, SCR_HOSTS);
}

static void test_edit_host(void) {
  begin(1);
  strcpy(config.last_address, "192.168.0.10");
  ui_app_init(&app, &config, &fake_backend);
  press(UI_B);
  press(UI_Y);
  CHECK_INT(app.screen, SCR_EDIT_HOST);
  press(UI_DOWN);
  press(UI_A);
  CHECK_INT(app.screen, SCR_KEYPAD);
  CHECK_STR(app.input, "47989");
  press_times(UI_Y, 5);
  type("70000");
  press(UI_PLUS);
  CHECK(app.has_input_error);
  press_times(UI_Y, 5);
  type("48.000"); // the dot is ignored
  press(UI_PLUS);
  CHECK_INT(app.screen, SCR_EDIT_HOST);
  CHECK_INT(fake.saved.hosts[0].port, 48000);
  press(UI_UP);
  press(UI_A);
  CHECK_STR(app.input, "192.168.0.10");
  press(UI_Y);
  type("9");
  press(UI_PLUS);
  CHECK_STR(fake.saved.hosts[0].address, "192.168.0.19");
  CHECK_INT(fake.saved.hosts[0].port, 48000);
  CHECK_STR(fake.saved.last_address, "192.168.0.19");
  press(UI_B);
  CHECK_INT(app.screen, SCR_HOSTS);
}

static void test_save_failure_notice(void) {
  begin_home(0);
  fake.save_fails = true;
  press(UI_Y);
  CHECK(app.notice_is_error);
  CHECK_STR(config.default_app, "Desktop");
}

static void test_save_failure_reaches_the_user(void) {
  // Adding a PC which has to be paired
  begin(0);
  fake.save_fails = true;
  ui_app_init(&app, &config, &fake_backend);
  type("192.168.0.15");
  press(UI_PLUS);
  ui_app_take_dirty(&app);
  send((ui_event_t){.type = EV_CONNECTED, .status = HOST_NEEDS_PAIRING, .text = "PC"});
  ui_app_take_dirty(&app);
  send((ui_event_t){.type = EV_PAIRED});
  ui_app_take_dirty(&app);
  send((ui_event_t){.type = EV_CONNECTED, .status = HOST_READY, .text = "PC"});
  CHECK_INT(app.screen, SCR_HOME);
  CHECK_STR(app.notice, ui_str(STR_SAVE_FAILED));

  // Changing the settings after an error
  stream_error(5000, -1);
  press(UI_DOWN);
  press(UI_A);
  press(UI_RIGHT);
  fake.save_fails = true;
  press(UI_B);
  ui_app_take_dirty(&app);
  CHECK_INT(app.screen, SCR_CONNECTING);
  send_connected(0);
  CHECK_STR(app.notice, ui_str(STR_SAVE_FAILED));
  CHECK(app.notice_is_error);
  // Shown once
  ui_app_take_dirty(&app);
  press(UI_X);
  CHECK_STR(app.notice, "");

  // Another message doesn't replace it for good
  begin_home(0);
  fake.save_fails = true;
  press(UI_A);
  send((ui_event_t){.type = EV_STREAM_STARTED});
  send((ui_event_t){.type = EV_STREAM_ENDED});
  send((ui_event_t){.type = EV_CONNECT_FAILED});
  CHECK(strstr(app.notice, "Can't connect") != NULL);
  ui_app_take_dirty(&app);
  press(UI_PLUS);
  CHECK_STR(app.notice, ui_str(STR_SAVE_FAILED));
}

static void test_touch(void) {
  begin_home(0);
  ui_app_add_area(&app, (ui_rect_t){100, 100, 50, 50}, 2, UI_A);
  ui_app_input(&app, &(ui_input_t){.tapped = true, .x = 10, .y = 10});
  CHECK_INT(app.screen, SCR_HOME);
  ui_app_input(&app, &(ui_input_t){.tapped = true, .x = 120, .y = 120});
  CHECK_INT(fake.app_id, 102);
}

static void test_notice_goes_away(void) {
  begin_home(0);
  press(UI_Y);
  CHECK(app.notice[0]);
  press(UI_LEFT); // already the first one
  CHECK(app.notice[0]);
  press(UI_RIGHT);
  CHECK_STR(app.notice, "");
}

static void test_pair_while_playing(void) {
  begin(1);
  ui_app_init(&app, &config, &fake_backend);
  send((ui_event_t){.type = EV_CONNECTED, .status = HOST_NEEDS_PAIRING, .text = "PC", .current_game = 5});
  CHECK_INT(app.screen, SCR_DIALOG);
  CHECK_STR(app.dialog.title, ui_str(STR_PAIR_BUSY));
  CHECK_INT(fake.pairs, 0);
  int connects = fake.connects;
  press(UI_A); // look again
  CHECK_INT(fake.connects, connects + 1);
  send((ui_event_t){.type = EV_CONNECTED, .status = HOST_NEEDS_PAIRING, .text = "PC"});
  CHECK_INT(app.screen, SCR_PAIRING);
}

static void test_dirty(void) {
  begin_home(0);
  CHECK(ui_app_take_dirty(&app));
  CHECK(!ui_app_take_dirty(&app));
  ui_app_input(&app, &(ui_input_t){0});
  CHECK(!ui_app_take_dirty(&app));
  press(UI_Y);
  CHECK(ui_app_take_dirty(&app));
}

static void test_strings(void) {
  for (int l = LANG_EN; l < LANG_COUNT; l++) {
    for (int i = 0; i < STR_COUNT; i++) {
      ui_set_language(LANG_EN);
      const char *a = ui_str(i);
      ui_set_language(l);
      const char *b = ui_str(i);
      CHECK(b != NULL && b[0] != 0);
      // all need the same placeholders in the same order
      while ((a = strchr(a, '%')) && (b = strchr(b, '%'))) {
        CHECK_INT(a[1], b[1]);
        a += 2;
        b += 2;
      }
      CHECK(a == NULL && (b == NULL || strchr(b, '%') == NULL));
    }
    // English is used for a missing text, which would be easy to overlook
    CHECK(l == LANG_EN || strcmp(ui_str(STR_RETRY), "Try again") != 0);
    CHECK(ui_language_name(l)[0] != 0);
  }
  ui_set_language(LANG_EN);
}

static void test_language(void) {
  ui_set_console_language(LANG_FR);
  begin_home(0);
  CHECK_STR(ui_str(STR_CANCEL), "Annuler");
  CHECK_STR(ui_language_name(LANG_AUTO), "Automatique");
  const ui_backend_t *backend = app.backend;
  ui_app_fini(&app);
  config.language = LANG_DE;
  ui_app_init(&app, &config, backend);
  CHECK_STR(ui_str(STR_CANCEL), "Abbrechen");
  ui_set_console_language(LANG_EN);
  ui_set_language(LANG_AUTO);
}

static void test_formats(void) {
  char text[32];
  ui_format_bitrate(text, sizeof(text), 5000);
  CHECK_STR(text, "5 Mbps");
  ui_format_bitrate(text, sizeof(text), 1500);
  CHECK_STR(text, "1.5 Mbps");
  ui_set_language(LANG_PT);
  ui_format_bitrate(text, sizeof(text), 1500);
  CHECK_STR(text, "1,5 Mbps");
  ui_set_language(LANG_EN);
  ui_format_bitrate(text, sizeof(text), 1234);
  CHECK_STR(text, "1234 kbps");
}

int main(void) {
  RUN(test_first_run);
  RUN(test_keypad_navigation);
  RUN(test_reconnect_last);
  RUN(test_probe_results);
  RUN(test_cancel_connect);
  RUN(test_unpaired);
  RUN(test_connected_saves_host);
  RUN(test_selection);
  RUN(test_start_saves_last_app);
  RUN(test_y_sets_default);
  RUN(test_running_same);
  RUN(test_running_other);
  RUN(test_close_other);
  RUN(test_autostream_once);
  RUN(test_low_bitrate_retry);
  RUN(test_error_actions);
  RUN(test_auto_retry);
  RUN(test_auto_retry_stream);
  RUN(test_resume_failed);
  RUN(test_leave_keypad_without_hosts);
  RUN(test_search);
  RUN(test_search_keeps_selection);
  RUN(test_search_again);
  RUN(test_search_leave);
  RUN(test_search_many);
  RUN(test_pause);
  RUN(test_pause_stats);
  RUN(test_format_stats);
  RUN(test_connection_lost_while_paused);
  RUN(test_exit);
  RUN(test_stale_event);
  RUN(test_empty_apps);
  RUN(test_many_apps);
  RUN(test_missing_cover_is_not_requested_again);
  RUN(test_cover_fades_in);
  RUN(test_selection_moves);
  RUN(test_tap_selects_quickly);
  RUN(test_no_animations);
  RUN(test_app_limit);
  RUN(test_app_limit_keeps_important_apps);
  RUN(test_app_limit_hides_the_selected_app);
  RUN(test_hosts_limit);
  RUN(test_duplicate_host);
  RUN(test_remove_host);
  RUN(test_edit_host);
  RUN(test_save_failure_notice);
  RUN(test_save_failure_reaches_the_user);
  RUN(test_touch);
  RUN(test_notice_goes_away);
  RUN(test_pair_while_playing);
  RUN(test_dirty);
  RUN(test_strings);
  RUN(test_language);
  RUN(test_formats);
  ui_app_fini(&app);
  return 0;
}
