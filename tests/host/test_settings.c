#include "test.h"
#include "fake_backend.h"
#include "ui_settings.h"
#include "conf_store.h"

static CONFIGURATION config;
static ui_app_t app;

static void press(uint32_t button) {
  ui_app_input(&app, &(ui_input_t){.pressed = button});
}

static void send(ui_event_t event) {
  event.request = fake.request;
  ui_app_event(&app, &event);
}

static void begin(void) {
  fake_reset();
  ui_app_fini(&app);
  conf_defaults(&config);
  conf_parse_host("192.168.0.10 PC", &config.hosts[0]);
  config.host_count = 1;
  ui_app_init(&app, &config, &fake_backend);
  ui_app_entry_t *apps = calloc(2, sizeof(*apps));
  apps[0].id = 1;
  strcpy(apps[0].name, "Desktop");
  apps[1].id = 2;
  strcpy(apps[1].name, "Steam Big Picture");
  send((ui_event_t){.type = EV_CONNECTED, .status = HOST_READY, .text = "PC", .apps = apps, .app_count = 2});
  press(UI_PLUS);
  CHECK_INT(app.screen, SCR_SETTINGS);
}

static const char *value(int section, int row) {
  static char text[256];
  ui_settings_value(&app, section, row, text, sizeof(text));
  return text;
}

// Goes to the first value, then checks every value up to the last one
static void check_values(int section, int row, const char *const *expected) {
  for (int i = 0; i < 30; i++)
    ui_settings_step(&app, section, row, -1);
  int count = 0;
  for (; expected[count]; count++) {
    CHECK_STR(value(section, row), expected[count]);
    ui_settings_step(&app, section, row, 1);
  }
  CHECK_STR(value(section, row), expected[count - 1]);
}

#define VALUES(...) (const char *const[]){__VA_ARGS__, NULL}

static void test_every_option(void) {
  begin();
  CHECK_INT(ui_settings_count(SEC_VIDEO), 6);
  check_values(SEC_VIDEO, 0, VALUES("480p", "720p", "1080p"));
  CHECK_INT(config.stream.width, 1920);
  CHECK_INT(config.stream.height, 1080);
  ui_settings_reset(&app, SEC_VIDEO);
  check_values(SEC_VIDEO, 1, VALUES("30 fps", "60 fps"));
  CHECK_INT(config.stream.fps, 60);
  ui_settings_reset(&app, SEC_VIDEO);
  check_values(SEC_VIDEO, 2, VALUES("Automatic (5 Mbps)", "1 Mbps", "1.5 Mbps", "2 Mbps", "3 Mbps", "4 Mbps",
                                    "5 Mbps", "6 Mbps", "8 Mbps", "10 Mbps", "13 Mbps", "15 Mbps", "20 Mbps"));
  CHECK_INT(config.stream.bitrate, 20000);
  check_values(SEC_VIDEO, 3, VALUES("Full", "Limited"));
  CHECK_INT(config.stream.colorRange, COLOR_RANGE_LIMITED);
  check_values(SEC_VIDEO, 4, VALUES("Off", "On"));
  CHECK(config.gamepad_video);
  CHECK_STR(value(SEC_VIDEO, 5), "Off"); // only for those who want them
  check_values(SEC_VIDEO, 5, VALUES("Off", "On"));
  CHECK(config.stats);

  CHECK_INT(ui_settings_count(SEC_AUDIO), 3);
  check_values(SEC_AUDIO, 0, VALUES("TV and GamePad", "TV only", "GamePad only"));
  CHECK_INT(config.audio_output, AUDIO_OUTPUT_GAMEPAD);
  check_values(SEC_AUDIO, 1, VALUES("Stereo", "5.1", "7.1"));
  CHECK_INT(config.stream.audioConfiguration, AUDIO_CONFIGURATION_71_SURROUND);
  check_values(SEC_AUDIO, 2, VALUES("Off", "On"));
  CHECK(config.localaudio);

  CHECK_INT(ui_settings_count(SEC_CONTROLS), 6);
  check_values(SEC_CONTROLS, 0, VALUES("Off", "On"));
  CHECK(!config.disable_gamepad);
  check_values(SEC_CONTROLS, 1, VALUES("Wii U", "Xbox"));
  CHECK(config.swap_buttons);
  check_values(SEC_CONTROLS, 2, VALUES("Mouse, like a touchpad", "Mouse, where you touch", "Touch screen"));
  CHECK_INT(config.mouse_mode, MOUSE_MODE_TOUCHSCREEN);
  check_values(SEC_CONTROLS, 3, VALUES("25%", "50%", "75%", "100%", "125%", "150%", "175%", "200%", "225%",
                                       "250%", "275%", "300%"));
  CHECK_INT(config.touch_sensitivity, 300);
  CHECK_STR(value(SEC_CONTROLS, 4), "Off");
  check_values(SEC_CONTROLS, 4, VALUES("Off", "On"));
  CHECK(config.rumble);
  check_values(SEC_CONTROLS, 5, VALUES("Off", "On"));
  CHECK(config.viewonly);

  CHECK_INT(ui_settings_count(SEC_NETWORK), 4);
  check_values(SEC_NETWORK, 0, VALUES("Automatic", "Local network", "Internet"));
  CHECK_INT(config.stream.streamingRemotely, STREAM_CFG_REMOTE);
  check_values(SEC_NETWORK, 1, VALUES("1024 bytes", "1200 bytes", "1392 bytes"));
  CHECK_INT(config.stream.packetSize, 1392);
  check_values(SEC_NETWORK, 2, VALUES("Off", "On"));
  CHECK(config.auto_retry);
  CHECK(ui_settings_is_action(SEC_NETWORK, 3));
  CHECK_STR(value(SEC_NETWORK, 3), "");

  CHECK_INT(ui_settings_count(SEC_SESSION), 4);
  check_values(SEC_SESSION, 1, VALUES("Off", "On"));
  CHECK(config.autostream);
  check_values(SEC_SESSION, 2, VALUES("Ask", "Close it"));
  CHECK(config.close_other);
  check_values(SEC_SESSION, 3, VALUES("Off", "On"));
  CHECK(config.quitappafter);

  CHECK_INT(ui_settings_count(SEC_INTERFACE), 3);
  check_values(SEC_INTERFACE, 1, VALUES("All", "2", "3", "4", "6", "8", "10", "15", "20"));
  CHECK_INT(config.app_limit, 20);
  check_values(SEC_INTERFACE, 2, VALUES("Off", "On"));
  CHECK(config.animations);

  for (int s = 0; s < SEC_COUNT; s++) {
    CHECK(ui_settings_section_name(s)[0] != 0);
    for (int r = 0; r < ui_settings_count(s); r++) {
      const char *title = NULL, *help = NULL;
      ui_settings_label(s, r, &title, &help);
      CHECK(title[0] != 0 && help[0] != 0);
    }
  }
}

static void test_custom_value(void) {
  begin();
  config.stream.bitrate = 7000;
  CHECK_STR(value(SEC_VIDEO, 2), "7 Mbps");
  ui_settings_step(&app, SEC_VIDEO, 2, 1);
  CHECK_INT(config.stream.bitrate, 8000);
  config.stream.bitrate = 7000;
  ui_settings_step(&app, SEC_VIDEO, 2, -1);
  CHECK_INT(config.stream.bitrate, 6000);
  config.stream.bitrate = 50000;
  ui_settings_step(&app, SEC_VIDEO, 2, 1);
  CHECK_INT(config.stream.bitrate, 50000);
  config.stream.width = 960;
  config.stream.height = 540;
  CHECK_STR(value(SEC_VIDEO, 0), "960x540");
  ui_settings_step(&app, SEC_VIDEO, 0, 1);
  CHECK_INT(config.stream.width, 1280);
}

static void test_auto_label(void) {
  begin();
  config.stream.fps = 60;
  CHECK_STR(value(SEC_VIDEO, 2), "Automatic (10 Mbps)");
}

static void test_reset_section(void) {
  begin();
  config.stream.fps = 60;
  config.stream.bitrate = 3000;
  config.gamepad_video = false;
  config.viewonly = true;
  press(UI_Y);
  CHECK_INT(config.stream.fps, 30);
  CHECK_INT(config.stream.bitrate, -1);
  CHECK(config.gamepad_video);
  CHECK(config.viewonly);
  CHECK_INT(config.host_count, 1);
  for (int s = 0; s < SEC_COUNT; s++)
    ui_settings_reset(&app, s);
  CHECK(!config.viewonly);
}

static void test_default_app(void) {
  begin();
  check_values(SEC_SESSION, 0, VALUES("Last used", "Desktop", "Steam Big Picture"));
  CHECK_STR(config.default_app, "Steam Big Picture");
  strcpy(config.default_app, "Gone"); // not on this PC
  CHECK_STR(value(SEC_SESSION, 0), "Gone");
  ui_settings_step(&app, SEC_SESSION, 0, 1);
  CHECK_STR(config.default_app, "Desktop");
  strcpy(config.default_app, "Gone");
  ui_settings_step(&app, SEC_SESSION, 0, -1);
  CHECK_STR(config.default_app, "");

  ui_app_fini(&app); // no connection
  strcpy(config.default_app, "Steam");
  CHECK_STR(value(SEC_SESSION, 0), "Steam");
  ui_settings_step(&app, SEC_SESSION, 0, 1);
  CHECK_STR(config.default_app, "Steam");
}

static void test_language(void) {
  begin();
  CHECK_STR(value(SEC_INTERFACE, 0), "Automatic");
  ui_settings_step(&app, SEC_INTERFACE, 0, 1);
  CHECK_STR(value(SEC_INTERFACE, 0), "English");
  // Changes at once, with the name in its own language
  ui_settings_step(&app, SEC_INTERFACE, 0, 1);
  CHECK_INT(config.language, LANG_PT);
  CHECK_STR(value(SEC_INTERFACE, 0), "Português");
  CHECK_STR(ui_str(STR_CANCEL), "Cancelar");
  for (int i = 0; i < 20; i++)
    ui_settings_step(&app, SEC_INTERFACE, 0, 1);
  CHECK_INT(config.language, LANG_COUNT - 1);
  ui_settings_reset(&app, SEC_INTERFACE);
  CHECK_INT(config.language, LANG_AUTO);
  CHECK_STR(ui_str(STR_CANCEL), "Cancel");
}

static void test_navigation(void) {
  begin();
  press(UI_L);
  CHECK_INT(app.section, SEC_INTERFACE);
  press(UI_R);
  CHECK_INT(app.section, SEC_VIDEO);
  press(UI_DOWN);
  press(UI_RIGHT);
  CHECK_INT(config.stream.fps, 60);
  press(UI_LEFT);
  CHECK_INT(config.stream.fps, 30);
  for (int i = 0; i < 3; i++)
    press(UI_DOWN);
  CHECK_INT(app.setting, 4);
  press(UI_R);
  CHECK_INT(app.setting, 0);
  int saves = fake.saves;
  press(UI_B);
  CHECK_INT(app.screen, SCR_HOME);
  CHECK_INT(fake.saves, saves + 1);
}

static void open_reset(void) {
  begin();
  for (int i = 0; i < 3; i++)
    press(UI_R);
  press(UI_DOWN);
  press(UI_DOWN);
  press(UI_DOWN);
  press(UI_RIGHT);
  CHECK_INT(app.screen, SCR_SETTINGS);
  press(UI_A);
  CHECK_INT(app.screen, SCR_DIALOG);
  CHECK_INT(fake.resets, 0);
}

static void test_reset_keys(void) {
  open_reset();
  press(UI_B);
  CHECK_INT(app.screen, SCR_SETTINGS);
  CHECK_INT(app.section, SEC_NETWORK);
  press(UI_A);
  press(UI_A);
  CHECK_INT(fake.resets, 1);
  send((ui_event_t){.type = EV_KEYS_RESET});
  CHECK_INT(app.screen, SCR_HOSTS);
  CHECK(!app.connected);
  CHECK(app.notice[0] && !app.notice_is_error);

  open_reset();
  press(UI_A);
  send((ui_event_t){.type = EV_KEYS_FAILED});
  CHECK_INT(app.screen, SCR_SETTINGS);
  CHECK(app.notice_is_error);
}

static void test_reset_keys_busy(void) {
  open_reset();
  press(UI_A);
  CHECK(app.busy);
  press(UI_A);
  press(UI_B);
  press(UI_DOWN);
  CHECK_INT(app.screen, SCR_DIALOG);
  CHECK_INT(fake.resets, 1);
  send((ui_event_t){.type = EV_KEYS_RESET});
  CHECK(!app.busy);
  CHECK_INT(app.screen, SCR_HOSTS);
}

static void test_save_on_exit(void) {
  begin();
  int saves = fake.saves;
  ui_app_save_changes(&app);
  CHECK_INT(fake.saves, saves); // nothing changed
  press(UI_DOWN);
  press(UI_RIGHT);
  ui_app_save_changes(&app);
  CHECK_INT(fake.saves, saves + 1);
  CHECK_INT(fake.saved.stream.fps, 60);
  ui_app_save_changes(&app);
  CHECK_INT(fake.saves, saves + 1);
  press(UI_Y); // defaults
  ui_app_save_changes(&app);
  CHECK_INT(fake.saved.stream.fps, 30);
}

static void test_rows_continue_in_next_section(void) {
  begin();
  press(UI_UP); // the very first row
  CHECK_INT(app.section, SEC_VIDEO);
  CHECK_INT(app.setting, 0);
  int rows = 0;
  for (int i = 0; i < SEC_COUNT; i++)
    rows += ui_settings_count(i);
  for (int i = 0; i < ui_settings_count(SEC_VIDEO); i++)
    press(UI_DOWN);
  CHECK_INT(app.section, SEC_VIDEO + 1);
  CHECK_INT(app.setting, 0);
  press(UI_UP);
  CHECK_INT(app.section, SEC_VIDEO);
  CHECK_INT(app.setting, ui_settings_count(SEC_VIDEO) - 1);
  for (int i = 0; i < rows + 3; i++)
    press(UI_DOWN);
  CHECK_INT(app.section, SEC_COUNT - 1); // stops at the very last row
  CHECK_INT(app.setting, ui_settings_count(SEC_COUNT - 1) - 1);
}

static void test_save_error(void) {
  begin();
  fake.save_fails = true;
  press(UI_DOWN);
  press(UI_RIGHT);
  press(UI_B);
  CHECK_INT(app.screen, SCR_HOME);
  CHECK_INT(config.stream.fps, 60);
  CHECK(app.notice_is_error);
}

int main(void) {
  RUN(test_every_option);
  RUN(test_custom_value);
  RUN(test_auto_label);
  RUN(test_reset_section);
  RUN(test_default_app);
  RUN(test_language);
  RUN(test_navigation);
  RUN(test_reset_keys);
  RUN(test_reset_keys_busy);
  RUN(test_save_on_exit);
  RUN(test_rows_continue_in_next_section);
  RUN(test_save_error);
  ui_app_fini(&app);
  return 0;
}
