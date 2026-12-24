// Draws every screen to out/screens. Usage: render_screens [font]
#include "test.h"
#include "conf_store.h"
#include "fake_backend.h"
#include "ui_screens.h"
#include "ui_settings.h"

#include <math.h>
#include <png.h>
#include <sys/stat.h>

static CONFIGURATION config;
static ui_app_t app;

static void press(uint32_t button) {
  ui_app_input(&app, &(ui_input_t){.pressed = button});
}

static void send(ui_event_t event) {
  if (event.request == 0)
    event.request = fake.request;
  ui_app_event(&app, &event);
}

// Does the work of the graphics chip
static const uint8_t *with_sprites(void) {
  static uint8_t out[UI_W * UI_H * 4], px[UI_SPRITE_W * UI_SPRITE_H * 4];
  ui_sprite_t sprites[UI_SPRITES_MAX];
  memcpy(out, ui_canvas_pixels(), sizeof(out));
  int count = ui_sprites(&app, sprites);
  for (int i = 0; i < count; i++) {
    const ui_sprite_t *s = &sprites[i];
    ui_draw_sprite(&app, s, px, UI_SPRITE_W);
    for (int y = 0; y < UI_H; y++) {
      for (int x = 0; x < UI_W; x++) {
        float u = (x + 0.5f - s->x) * COVER_W / s->w, v = (y + 0.5f - s->y) * COVER_H / s->h;
        const float c = UI_SPRITE_CORNER;
        if (u < -UI_SPRITE_PAD || v < -UI_SPRITE_PAD || u >= COVER_W + UI_SPRITE_PAD || v >= COVER_H + UI_SPRITE_PAD)
          continue;
        if (s->opacity < 255 && (u < 0 || v < 0 || u >= COVER_W || v >= COVER_H ||
                                 ((u < c || u >= COVER_W - c) && (v < c || v >= COVER_H - c))))
          continue;
        float tx = fmaxf(u + UI_SPRITE_PAD - 0.5f, 0), ty = fmaxf(v + UI_SPRITE_PAD - 0.5f, 0);
        int x0 = tx, y0 = ty, x1 = x0 + 1 < UI_SPRITE_W ? x0 + 1 : x0, y1 = y0 + 1 < UI_SPRITE_H ? y0 + 1 : y0;
        float value[4];
        for (int k = 0; k < 4; k++) {
#define TEXEL(X, Y) px[((Y) * UI_SPRITE_W + (X)) * 4 + k]
          float top = TEXEL(x0, y0) + (TEXEL(x1, y0) - TEXEL(x0, y0)) * (tx - x0);
          float bottom = TEXEL(x0, y1) + (TEXEL(x1, y1) - TEXEL(x0, y1)) * (tx - x0);
          value[k] = top + (bottom - top) * (ty - y0);
        }
        float src = s->opacity / 255.0f, dst = s->opacity < 255 ? 1 - src : 1 - value[3] / 255;
        uint8_t *p = out + (y * UI_W + x) * 4;
        for (int k = 0; k < 3; k++)
          p[k] = fminf(value[k] * src + p[k] * dst, 255);
      }
    }
  }
  return out;
}

static void shot(const char *name) {
  char path[256];
  ui_draw(&app);
  for (int i = 0; i < app.area_count; i++) {
    ui_rect_t r = app.areas[i].rect;
    if (r.x < 0 || r.y < 0 || r.x + r.w > UI_W || r.y + r.h > UI_H) {
      printf("FAIL %s: touch area %d is outside of the screen\n", name, i);
      exit(1);
    }
    // Only the hints belong into the footer
    if (app.areas[i].item >= 0 && r.y + r.h > 648) {
      printf("FAIL %s: item %d covers the footer\n", name, app.areas[i].item);
      exit(1);
    }
  }
  snprintf(path, sizeof(path), "out/screens/%s.png", name);
  png_image image = {.version = PNG_IMAGE_VERSION, .width = UI_W, .height = UI_H, .format = PNG_FORMAT_RGBA};
  CHECK(png_image_write_to_file(&image, path, 0, with_sprites(), 0, NULL));
}

static void begin(void) {
  fake_reset();
  ui_app_fini(&app);
  conf_defaults(&config);
  conf_parse_host("192.168.0.15 PC da sala", &config.hosts[0]);
  conf_parse_host("192.168.0.22 Notebook", &config.hosts[1]);
  conf_parse_host("192.168.0.40 PC do escritório", &config.hosts[2]);
  config.host_count = 3;
  strcpy(config.last_app, "Desktop");
  ui_app_init(&app, &config, &fake_backend);
}

static const char *const NAMES[] = {"Desktop", "Steam Big Picture", "Emuladores", "Jogo de corrida",
                                    "Jogo de aventura", "Outro jogo"};

static void home(int current_game) {
  begin();
  ui_app_entry_t *apps = calloc(6, sizeof(*apps));
  for (int i = 0; i < 6; i++) {
    apps[i].id = i + 1;
    strcpy(apps[i].name, NAMES[i]);
  }
  send((ui_event_t){.type = EV_CONNECTED, .status = HOST_READY, .text = "PC da sala", .apps = apps,
                    .app_count = 6, .current_game = current_game});
}

static void moving(void) {
  static uint8_t quick[UI_W * UI_H * 4];
  home(0);
  press(UI_RIGHT);
  ui_app_tick(&app, 60);
  for (int id = 1; id <= 5; id++) {
    uint8_t *px = malloc(20 * 30 * 4);
    for (int i = 0; i < 20 * 30; i++) {
      px[i * 4] = i % 20 * 12;
      px[i * 4 + 1] = i / 20 * 8;
      px[i * 4 + 2] = id * 50;
      px[i * 4 + 3] = 255;
    }
    send((ui_event_t){.type = EV_COVER, .request = fake.cover_request, .value = id, .cover = {px, 20, 30}});
  }
  ui_app_tick(&app, 60);
  ui_app_tick(&app, 60);
  shot("x30-cover-fading");
  while (ui_app_tick(&app, 60))
    ;
  shot("x31-covers");

  // Drawing only a part has to end up with the same as drawing everything
  press(UI_RIGHT);
  ui_draw_selected(&app);
  memcpy(quick, ui_canvas_pixels(), sizeof(quick));
  ui_draw(&app);
  CHECK(memcmp(quick, ui_canvas_pixels(), sizeof(quick)) == 0);
  for (int step = 0; ui_app_tick(&app, 1000 / 60.0f); step++) {
    char name[32];
    sprintf(name, "x32-moving-%02d", step);
    if (step < 9 && step % 3 == 0)
      shot(name);
  }
  for (int i = 0; i < 3; i++)
    press(UI_RIGHT);
  while (ui_app_tick(&app, 60))
    ;
  shot("x33-scrolled");
}

static void statuses(void) {
  send((ui_event_t){.type = EV_PROBED, .request = fake.probe_request, .value = 0, .status = HOST_READY});
  send((ui_event_t){.type = EV_PROBED, .request = fake.probe_request, .value = 1, .status = HOST_NEEDS_PAIRING});
  send((ui_event_t){.type = EV_PROBED, .request = fake.probe_request, .value = 2, .status = HOST_OFFLINE});
}

static void settings(int section, int down, const char *name) {
  home(0);
  press(UI_PLUS);
  while (section-- > 0)
    press(UI_R);
  while (down-- > 0)
    press(UI_DOWN);
  shot(name);
}

static void approved_screens(void) {
  home(0);
  shot("1-inicio");
  press(UI_X);
  statuses();
  shot("2-computadores");

  for (int i = 0; i < 4; i++)
    press(UI_DOWN);
  press(UI_A);
  strcpy(app.input, "192.168.0.1");
  app.selected_key = 4;
  shot("3-adicionar");

  begin();
  send((ui_event_t){.type = EV_CONNECTED, .status = HOST_NEEDS_PAIRING, .text = "PC da sala"});
  strcpy(app.pin, "4827");
  shot("4-pareamento");

  home(0);
  press(UI_A);
  send((ui_event_t){.type = EV_STAGE, .value = 5});
  shot("5-conectando");

  moving();
  settings(SEC_VIDEO, 2, "6-config-video");
  settings(SEC_AUDIO, 0, "7-config-audio");
  settings(SEC_CONTROLS, 2, "8-config-controles");
  settings(SEC_NETWORK, 0, "9-config-conexao");
  settings(SEC_SESSION, 0, "10-config-sessao");

  home(0);
  press(UI_X);
  press(UI_Y);
  shot("11-editar-computador");

  home(2);
  press(UI_A);
  send((ui_event_t){.type = EV_APP_RUNNING, .value = 2});
  shot("12-app-aberto");

  home(0);
  config.stream.bitrate = 10000;
  press(UI_A);
  send((ui_event_t){.type = EV_STREAM_ENDED, .value = -101});
  shot("13-erro");
}

static void other_screens(const char *suffix) {
  char name[64];
#define SHOT(text) do { snprintf(name, sizeof(name), "%s-%s", text, suffix); shot(name); } while (0)
  begin();
  SHOT("x1-connecting");
  send((ui_event_t){.type = EV_CONNECT_FAILED});
  SHOT("x2-connect-failed");

  home(0);
  char longest[128];
  memset(longest, 'W', 120);
  longest[120] = 0;
  for (int i = 20; i < 120; i += 21)
    longest[i] = ' ';
  strcpy(app.apps[0].name, longest);
  strcpy(app.apps[1].name, longest);
  press(UI_RIGHT);
  SHOT("x3-long-name");
  app.current_game = 1;
  press(UI_A);
  SHOT("x4-long-dialog");
  press(UI_DOWN);
  press(UI_A);
  SHOT("x5-closing");
  send((ui_event_t){.type = EV_APP_QUIT});
  send((ui_event_t){.type = EV_START_FAILED, .value = -5, .text = "cURL error: Timeout was reached"});
  SHOT("x6-start-failed");

  begin();
  config.host_count = 16;
  for (int i = 0; i < 16; i++) {
    char text[64];
    sprintf(text, "192.168.0.%d:48000 Computador %d", 10 + i, i);
    conf_parse_host(text, &config.hosts[i]);
  }
  press(UI_B);
  for (int i = 0; i < 16; i++)
    press(UI_DOWN);
  press(UI_A);
  SHOT("x7-hosts-full");

  begin();
  send((ui_event_t){.type = EV_CONNECTED, .status = HOST_READY, .text = "PC"});
  SHOT("x8-no-apps");

  home(0);
  fake.save_fails = true;
  press(UI_PLUS);
  press(UI_B);
  SHOT("x9-save-failed");
  press(UI_PLUS);
  for (int i = 0; i < 3; i++)
    press(UI_R);
  press(UI_DOWN);
  press(UI_DOWN);
  press(UI_DOWN);
  SHOT("x10-reset-row");
  press(UI_A);
  SHOT("x11-reset-dialog");
  press(UI_A);
  SHOT("x20-reset-busy");
  send((ui_event_t){.type = EV_KEYS_FAILED});
  SHOT("x12-reset-failed");

  home(0);
  press(UI_X);
  press(UI_Y);
  press(UI_DOWN);
  press(UI_A);
  strcpy(app.input, "99999");
  press(UI_PLUS);
  SHOT("x13-port-error");
  press(UI_B);
  press(UI_B);
  press(UI_MINUS);
  SHOT("x14-remove");

  begin();
  send((ui_event_t){.type = EV_CONNECTED, .status = HOST_NEEDS_PAIRING, .text = "PC"});
  SHOT("x15-pairing");
  send((ui_event_t){.type = EV_PAIR_FAILED, .text = "Pairing failed"});
  SHOT("x16-pair-failed");
  begin();
  send((ui_event_t){.type = EV_CONNECTED, .status = HOST_NEEDS_PAIRING, .text = "PC", .current_game = 5});
  SHOT("x21-pair-busy");
  home(1);
  press(UI_A);
  send((ui_event_t){.type = EV_START_FAILED, .value = -5, .text = "Bad status 503: Failed to initialize video capture/encoding. Is a display connected?"});
  SHOT("x22-resume-failed");
  begin();
  config.host_count = 1;
  press(UI_B);
  press(UI_DOWN);
  SHOT("x23-hosts-search");
  press(UI_A);
  send((ui_event_t){.type = EV_SEARCH_PROGRESS, .value = 45});
  send((ui_event_t){.type = EV_FOUND, .address = "192.168.0.9", .text = "Notebook"});
  SHOT("x24-searching");
  send((ui_event_t){.type = EV_FOUND, .address = "192.168.0.15", .text = "PC da sala"});
  send((ui_event_t){.type = EV_SEARCH_DONE});
  SHOT("x25-found");
  press(UI_Y);
  send((ui_event_t){.type = EV_SEARCH_DONE});
  SHOT("x26-nothing");
  press(UI_Y);
  send((ui_event_t){.type = EV_SEARCH_DONE, .value = 1});
  SHOT("x27-no-network");
  begin();
  press(UI_A);
  send((ui_event_t){.type = EV_STREAM_STARTED});
  ui_app_pause(&app);
  SHOT("x28-paused");
  press(UI_DOWN);
  press(UI_A);
  SHOT("x29-ending");
  settings(SEC_VIDEO, 2, "x0-unused");
  SHOT("x17-video");
  settings(SEC_CONTROLS, 2, "x0-unused");
  SHOT("x18-controls");
  settings(SEC_SESSION, 0, "x0-unused");
  SHOT("x19-session");
}

int main(int argc, char **argv) {
  static uint8_t font[4000000];
  FILE *f = fopen(argc > 1 ? argv[1] : "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "rb");
  CHECK(f != NULL);
  size_t size = fread(font, 1, sizeof(font), f);
  fclose(f);
  CHECK(ui_canvas_init(font, size));
  mkdir("out", 0755);
  mkdir("out/screens", 0755);

  ui_set_language(LANG_PT);
  approved_screens();
  other_screens("pt");
  ui_set_language(LANG_EN);
  other_screens("en");
  ui_app_fini(&app);
  ui_canvas_fini();
  printf("ok render_screens\n");
  return 0;
}
