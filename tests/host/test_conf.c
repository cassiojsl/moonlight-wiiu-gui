#include "test.h"
#include "conf_store.h"

#include <sys/stat.h>

#define FILE_PATH "out/test.conf"

static void put(const char *path, const char *text) {
  FILE *f = fopen(path, "wb");
  CHECK(f != NULL);
  fputs(text, f);
  fclose(f);
}

static char *get(const char *path) {
  static char buf[8192];
  FILE *f = fopen(path, "rb");
  CHECK(f != NULL);
  buf[fread(buf, 1, sizeof(buf) - 1, f)] = 0;
  fclose(f);
  return buf;
}

static void load_text(const char *text, PCONFIGURATION c) {
  put(FILE_PATH, text);
  conf_defaults(c);
  CHECK(conf_load(FILE_PATH, c));
}

static void test_defaults(void) {
  CONFIGURATION c;
  conf_defaults(&c);
  CHECK_INT(c.stream.width, 1280);
  CHECK_INT(c.stream.height, 720);
  CHECK_INT(c.stream.fps, 30);
  CHECK_INT(c.stream.bitrate, -1);
  CHECK_INT(c.stream.packetSize, 1392);
  CHECK_INT(c.stream.streamingRemotely, STREAM_CFG_AUTO);
  CHECK_INT(c.stream.audioConfiguration, AUDIO_CONFIGURATION_STEREO);
  CHECK_INT(c.stream.colorRange, COLOR_RANGE_FULL);
  CHECK_INT(c.touch_sensitivity, 100);
  CHECK(c.gamepad_video);
  CHECK(c.animations && c.auto_retry);
  CHECK_INT(c.audio_output, AUDIO_OUTPUT_BOTH);
  CHECK_INT(c.app_limit, 0);
  CHECK_INT(c.language, LANG_AUTO);
  CHECK_INT(c.mouse_mode, MOUSE_MODE_RELATIVE);
  CHECK_STR(c.default_app, "");
  CHECK_INT(c.host_count, 0);
}

static void test_missing_file(void) {
  CONFIGURATION c;
  conf_defaults(&c);
  CHECK(!conf_load("out/none.conf", &c));
  CHECK_INT(c.stream.width, 1280);
}

static void test_spaces_crlf(void) {
  CONFIGURATION c;
  load_text("app = Steam Big Picture\r\nfps = 60\r\n", &c);
  CHECK_STR(c.default_app, "Steam Big Picture");
  CHECK_INT(c.stream.fps, 60);
}

static void test_bool_false(void) {
  CONFIGURATION c;
  load_text("localaudio = true\nlocalaudio = false\nviewonly = true\n", &c);
  CHECK(!c.localaudio);
  CHECK(c.viewonly);
}

static void test_invalid_values(void) {
  CONFIGURATION c;
  load_text("width = abc\nheight = -5\nfps = 0\npacketsize = 9\ntouch_sensitivity = 9999\nmouse_mode = x\n", &c);
  CHECK_INT(c.stream.width, 1280);
  CHECK_INT(c.stream.height, 720);
  CHECK_INT(c.stream.fps, 30);
  CHECK_INT(c.stream.packetSize, 1392);
  CHECK_INT(c.touch_sensitivity, 100);
  CHECK_INT(c.mouse_mode, MOUSE_MODE_RELATIVE);
}

static void test_hosts(void) {
  CONFIGURATION c;
  load_text("address = 192.168.0.15 PC da sala\naddress = 10.0.0.2:48000\naddress = my-pc.local\n", &c);
  CHECK_INT(c.host_count, 3);
  CHECK_STR(c.hosts[0].address, "192.168.0.15");
  CHECK_INT(c.hosts[0].port, 47989);
  CHECK_STR(c.hosts[0].name, "PC da sala");
  CHECK_STR(c.hosts[1].address, "10.0.0.2");
  CHECK_INT(c.hosts[1].port, 48000);
  CHECK_STR(c.hosts[1].name, "");
  CHECK_STR(c.hosts[2].address, "my-pc.local");
}

static void test_too_many_hosts(void) {
  char text[2048] = "";
  for (int i = 1; i <= 20; i++)
    sprintf(text + strlen(text), "address = 10.0.0.%d\n", i);
  CONFIGURATION c;
  load_text(text, &c);
  CHECK_INT(c.host_count, HOST_MAX);
}

static void test_reject_host(void) {
  const char *bad[] = {"192.168.164", "1.2.3.256", "1.2.3.4:0", "1.2.3.4:70000", "", " ",
                       "1.2.3.4.5", "1..2.3", "a/b", "1.2.3.4:"};
  HOST_ENTRY h;
  for (size_t i = 0; i < sizeof(bad) / sizeof(*bad); i++)
    CHECK(!conf_parse_host(bad[i], &h));
}

static void test_roundtrip(void) {
  CONFIGURATION a, b;
  put(FILE_PATH, "");
  conf_defaults(&a);
  a.stream.width = 854;
  a.stream.height = 480;
  a.stream.fps = 60;
  a.stream.bitrate = 3000;
  a.stream.packetSize = 1024;
  a.stream.streamingRemotely = STREAM_CFG_REMOTE;
  a.stream.audioConfiguration = AUDIO_CONFIGURATION_51_SURROUND;
  a.stream.colorRange = COLOR_RANGE_FULL;
  a.gamepad_video = false;
  a.animations = a.auto_retry = false;
  a.audio_output = AUDIO_OUTPUT_GAMEPAD;
  a.localaudio = a.quitappafter = a.viewonly = a.disable_gamepad = a.swap_buttons = a.autostream = true;
  a.close_other = a.stats = a.rumble = true;
  a.mouse_mode = MOUSE_MODE_TOUCHSCREEN;
  a.touch_sensitivity = 150;
  a.app_limit = 8;
  a.language = LANG_TW;
  strcpy(a.default_app, "Steam Big Picture");
  strcpy(a.last_app, "Desktop");
  strcpy(a.last_address, "10.0.0.2");
  CHECK(conf_parse_host("192.168.0.15 PC da sala", &a.hosts[0]));
  CHECK(conf_parse_host("10.0.0.2:48000 Notebook", &a.hosts[1]));
  a.host_count = 2;
  CHECK(conf_save(FILE_PATH, &a));

  conf_defaults(&b);
  CHECK(conf_load(FILE_PATH, &b));
  CHECK_INT(b.stream.width, 854);
  CHECK_INT(b.stream.height, 480);
  CHECK_INT(b.stream.fps, 60);
  CHECK_INT(b.stream.bitrate, 3000);
  CHECK_INT(b.stream.packetSize, 1024);
  CHECK_INT(b.stream.streamingRemotely, STREAM_CFG_REMOTE);
  CHECK_INT(b.stream.audioConfiguration, AUDIO_CONFIGURATION_51_SURROUND);
  CHECK_INT(b.stream.colorRange, COLOR_RANGE_FULL);
  CHECK(!b.gamepad_video);
  CHECK(!b.animations && !b.auto_retry);
  CHECK_INT(b.audio_output, AUDIO_OUTPUT_GAMEPAD);
  CHECK(b.localaudio && b.quitappafter && b.viewonly && b.disable_gamepad && b.swap_buttons && b.autostream);
  CHECK(b.close_other && b.stats && b.rumble);
  CHECK_INT(b.mouse_mode, MOUSE_MODE_TOUCHSCREEN);
  CHECK_INT(b.touch_sensitivity, 150);
  CHECK_INT(b.app_limit, 8);
  CHECK_INT(b.language, LANG_TW);
  CHECK_STR(b.default_app, "Steam Big Picture");
  CHECK_STR(b.last_app, "Desktop");
  CHECK_STR(b.last_address, "10.0.0.2");
  CHECK_INT(b.host_count, 2);
  CHECK_STR(b.hosts[0].name, "PC da sala");
  CHECK_INT(b.hosts[1].port, 48000);

  /* going back to the defaults must win over what the file says */
  conf_defaults(&a);
  CHECK(conf_save(FILE_PATH, &a));
  conf_defaults(&b);
  CHECK(conf_load(FILE_PATH, &b));
  CHECK_INT(b.stream.width, 1280);
  CHECK_INT(b.stream.audioConfiguration, AUDIO_CONFIGURATION_STEREO);
  CHECK(b.gamepad_video && !b.localaudio && !b.stats && !b.rumble);
  CHECK_INT(b.host_count, 0);
}

static void test_preserve(void) {
  CONFIGURATION c;
  load_text("## Title\n#width = 1280\naddress = 1.2.3.4\n\nrotate = 90\n# note\nfps = 30\nchave_futura = x y\n", &c);
  c.stream.fps = 60;
  c.stream.width = 1920;
  CHECK(conf_save(FILE_PATH, &c));
  CHECK_STR(get(FILE_PATH),
            "## Title\n#width = 1280\naddress = 1.2.3.4\n\nrotate = 90\n# note\nfps = 60\nchave_futura = x y\nwidth = 1920\n");
}

static void test_keep_unusable_addresses(void) {
  CONFIGURATION c;
  char *text;
  load_text("address = my_pc\naddress = 192.168.0.300\naddress = 10.0.0.1\n", &c);
  CHECK_INT(c.host_count, 2);
  CHECK_STR(c.hosts[0].address, "my_pc");
  CHECK(conf_save(FILE_PATH, &c));
  CHECK(conf_save(FILE_PATH, &c));
  text = get(FILE_PATH);
  CHECK(strstr(text, "address = my_pc\n") && strstr(text, "address = 10.0.0.1\n"));
  text = strstr(text, "address = 192.168.0.300\n");
  CHECK(text != NULL && strstr(text + 20, "192.168.0.300") == NULL);
}

static void test_keep_addresses_over_limit(void) {
  CONFIGURATION c;
  char text[2048] = "";
  for (int i = 1; i <= HOST_MAX + 2; i++)
    sprintf(text + strlen(text), "address = 10.0.0.%d\n", i);
  load_text(text, &c);
  CHECK_INT(c.host_count, HOST_MAX);
  // Remove the first one and save repeatedly
  c.host_count--;
  memmove(&c.hosts[0], &c.hosts[1], c.host_count * sizeof(HOST_ENTRY));
  for (int i = 0; i < 3; i++)
    CHECK(conf_save(FILE_PATH, &c));
  CONFIGURATION again;
  conf_defaults(&again);
  CHECK(conf_load(FILE_PATH, &again));
  CHECK_INT(again.host_count, HOST_MAX);
  CHECK_STR(again.hosts[0].address, "10.0.0.2");
  CHECK_STR(again.hosts[HOST_MAX - 1].address, "10.0.0.17");
  CHECK(strstr(get(FILE_PATH), "address = 10.0.0.18\n") != NULL);
}

static void test_no_final_newline(void) {
  CONFIGURATION c;
  load_text("rotate = 0", &c);
  c.viewonly = true;
  CHECK(conf_save(FILE_PATH, &c));
  CHECK_STR(get(FILE_PATH), "rotate = 0\nviewonly = true\n");
}

static void test_clear_default_app(void) {
  CONFIGURATION c;
  load_text("app = Steam\n", &c);
  c.default_app[0] = 0;
  CHECK(conf_save(FILE_PATH, &c));
  CHECK_STR(get(FILE_PATH), "");
}

static void test_tmp_recovery(void) {
  CONFIGURATION c;
  put("out/recover.conf.tmp", "fps = 60\n");
  conf_defaults(&c);
  CHECK(conf_load("out/recover.conf", &c));
  CHECK_INT(c.stream.fps, 60);
}

static void test_save_failure(void) {
  CONFIGURATION c;
  conf_defaults(&c);
  CHECK(!conf_save("out/missing-dir/test.conf", &c));
  /* a directory in place of the temporary file makes writing impossible */
  put("out/blocked.conf", "fps = 60\n");
  mkdir("out/blocked.conf.tmp", 0755);
  CHECK(!conf_save("out/blocked.conf", &c));
  CHECK_STR(get("out/blocked.conf"), "fps = 60\n");
}

static int bitrate(int w, int h, int fps, int b) {
  CONFIGURATION c;
  conf_defaults(&c);
  c.stream.width = w;
  c.stream.height = h;
  c.stream.fps = fps;
  c.stream.bitrate = b;
  return conf_effective_bitrate(&c);
}

static void test_bitrate(void) {
  CHECK_INT(bitrate(1280, 720, 30, -1), 5000);
  CHECK_INT(bitrate(1280, 720, 60, -1), 10000);
  CHECK_INT(bitrate(854, 480, 30, -1), 1500);
  CHECK_INT(bitrate(1920, 1080, 30, -1), 10000);
  CHECK_INT(bitrate(1280, 720, 30, 7000), 7000);
}

int main(void) {
  RUN(test_defaults);
  RUN(test_missing_file);
  RUN(test_spaces_crlf);
  RUN(test_bool_false);
  RUN(test_invalid_values);
  RUN(test_hosts);
  RUN(test_too_many_hosts);
  RUN(test_reject_host);
  RUN(test_roundtrip);
  RUN(test_preserve);
  RUN(test_keep_unusable_addresses);
  RUN(test_keep_addresses_over_limit);
  RUN(test_no_final_newline);
  RUN(test_clear_default_app);
  RUN(test_tmp_recovery);
  RUN(test_save_failure);
  RUN(test_bitrate);
  return 0;
}
