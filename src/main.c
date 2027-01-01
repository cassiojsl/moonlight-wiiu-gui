/*
 * This file is part of Moonlight Embedded.
 *
 * Copyright (C) 2015-2019 Iwan Timmer
 *
 * Moonlight is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * Moonlight is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Moonlight; if not, see <http://www.gnu.org/licenses/>.
 */

#include "conf_store.h"
#include "ui_app.h"
#include "ui_screens.h"
#include "version.h"
#include "wiiu/backend.h"
#include "wiiu/log.h"
#include "wiiu/watchdog.h"
#include "wiiu/wiiu.h"

#include <coreinit/time.h>

#include <coreinit/exit.h>
#include <coreinit/memory.h>
#include <coreinit/userconfig.h>
#include <gx2/event.h>
#include <whb/gfx.h>

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#ifdef DEBUG
void Debug_Init();
#endif


static CONFIGURATION config;
static ui_app_t app;
static bool streaming;
static bool home_locked;
static bool paused;

static ui_lang_t system_language(void) {
  uint32_t language = 0;
  UCHandle handle = UCOpen();
  if (handle < 0)
    return LANG_EN;

  UCSysConfig setting __attribute__((aligned(0x40))) = {
    .name = "cafe.language",
    .access = 0x777,
    .dataType = UC_DATATYPE_UNSIGNED_INT,
    .error = UC_ERROR_OK,
    .dataSize = sizeof(language),
    .data = &language,
  };
  UCError error = UCReadSysConfig(handle, 1, &setting);
  UCClose(handle);

  // In the order of the console
  static const ui_lang_t languages[] = {
    LANG_JA, LANG_EN, LANG_FR, LANG_DE, LANG_IT, LANG_ES, LANG_ZH, LANG_KO, LANG_NL, LANG_PT, LANG_RU, LANG_TW,
  };
  if (error != UC_ERROR_OK || language >= sizeof(languages) / sizeof(*languages))
    return LANG_EN;
  return languages[language];
}

static void add_font(ui_font_t slot, OSSharedDataType type) {
  void *font = NULL;
  uint32_t size = 0;
  if (!OSGetSharedData(type, 0, &font, &size) || !ui_canvas_add_font(slot, font, size))
    wiiu_log("Font %d is missing", slot);
}

static void begin_stream(void) {
  paused = false;
  streaming = true;
  home_locked = false;
  wiiu_proc_set_home_enabled(0);
  wiiu_stream_begin();
  wiiu_stats_begin(config.stats);
  wiiu_input_rumble_reset();
  start_input_thread();
  wiiu_log("Streaming");
}

static void end_stream(void) {
  streaming = false;
  wiiu_log("Leaving the stream");
  if (!paused)
    stop_input_thread();
  paused = false;
  // The frames are gone once the connection is closed
  GX2DrawDone();
  wiiu_backend_stop_stream(config.quitappafter);
  home_locked = true;
  wiiu_input_home_wait();
}

// The connection stays open, the video just isn't shown
static void pause_stream(void) {
  wiiu_log("Menu opened");
  stop_input_thread();
  wiiu_input_release();
  wiiu_input_home_wait();
  paused = true;
  ui_app_pause(&app);
}

static void resume_stream(void) {
  wiiu_log("Back to the stream");
  paused = false;
  wiiu_stats_begin(config.stats);
  start_input_thread();
}

static void handle_events(void) {
  ui_event_t event;
  while (wiiu_backend_poll(&event)) {
    if (event.type == EV_STREAM_STARTED && !streaming)
      begin_stream();
    else if (event.type == EV_STREAM_ENDED && streaming)
      end_stream();
    ui_app_event(&app, &event);
  }
}

static void save_changes(void) {
  ui_app_save_changes(&app);
}

static void run(void) {
  OSTime last_tick = OSGetTime();
  while (wiiu_proc_running()) {
    wiiu_audio_update();
    handle_events();

    OSTime now = OSGetTime();
    ui_app_tick(&app, OSTicksToMicroseconds(now - last_tick) / 1000.0f);
    last_tick = now;

    if (streaming && !paused) {
      if (wiiu_input_stop_requested()) {
        pause_stream();
      } else {
        wiiu_stats_update(&config);
        wiiu_stream_draw();
      }
      continue;
    }

    ui_input_t input = {0};
    wiiu_input_menu(&input);
    if (home_locked && wiiu_input_home_let_go()) {
      home_locked = false;
      wiiu_proc_set_home_enabled(1);
    }
    ui_app_input(&app, &input);
    if (streaming && app.screen == SCR_STREAMING) {
      resume_stream();
      continue;
    }
    if (wiiu_backend_exit_requested())
      break;
    // The stream could start with the next event
    wiiu_input_configure(&config);
    wiiu_stream_set_gamepad_video(config.gamepad_video);

    int changed_from = UI_H;
    if (ui_app_take_dirty(&app)) {
      ui_draw(&app);
      changed_from = 0;
    } else if (ui_app_take_selection_dirty(&app)) {
      ui_draw_selected(&app);
      changed_from = UI_SELECTED_Y;
    }
    wiiu_present(&app, changed_from);
  }
}

int main(int argc, char* argv[]) {
  wiiu_proc_init();
  wiiu_watchdog_init();

#ifdef DEBUG
  Debug_Init();
#endif
  printf("Moonlight Wii U %s started\n", VERSION_STRING);

  WHBGfxInit();
  wiiu_setup_renderstate();
  wiiu_audio_init();
  wiiu_net_init();
  wiiu_input_init();
  wiiu_stream_init();

  void *font = NULL;
  uint32_t font_size = 0;
  OSGetSharedData(OS_SHAREDDATATYPE_FONT_STANDARD, 0, &font, &font_size);
  ui_set_console_language(system_language());

  // The app can be installed without this folder
  mkdir(MOONLIGHT_WIIU_PATH, 0777);
  wiiu_log_init(MOONLIGHT_WIIU_PATH);
  wiiu_log("Moonlight %s", VERSION_STRING);
  conf_defaults(&config);
  conf_load(MOONLIGHT_WIIU_PATH "/moonlight.conf", &config);

  bool network_done = true;
  bool ready = wiiu_present_init();
  ready = ui_canvas_init(font, font_size) && ready;
  if (ready) {
    add_font(UI_FONT_CHINESE, OS_SHAREDDATATYPE_FONT_CHINESE);
    add_font(UI_FONT_KOREAN, OS_SHAREDDATATYPE_FONT_KOREAN);
    add_font(UI_FONT_TAIWANESE, OS_SHAREDDATATYPE_FONT_TAIWANESE);
  }
  ready = wiiu_backend_init(MOONLIGHT_WIIU_PATH "/keys", MOONLIGHT_WIIU_PATH "/moonlight.conf") && ready;
  if (ready) {
    ui_app_init(&app, &config, wiiu_backend());
    wiiu_proc_set_leave_callback(save_changes);
    run();
    if (wiiu_backend_exit_requested()) {
      // Finish everything while the program still owns the screen, then ask for the Wii U Menu once
      wiiu_log("Closing by the menu");
      network_done = wiiu_backend_fini();
      wiiu_log("Network finished: %d", network_done);
      if (network_done) {
        wiiu_audio_fini();
        wiiu_log("Sound finished");
      }
      wiiu_watchdog_arm(5);
      wiiu_proc_stop_running();
      while (wiiu_proc_running())
        wiiu_present(&app, UI_H);
    }
  } else {
    fprintf(stderr, "Failed to initialize\n");
    wiiu_proc_stop_running();
    while (wiiu_proc_running())
      ;
  }

  wiiu_log("Closing");
  wiiu_watchdog_arm(5);
  if (streaming && !paused)
    stop_input_thread();
  if (!network_done || !wiiu_backend_fini()) {
    // Waiting any longer would freeze the console, and nothing which the thread uses can be freed
    wiiu_log("The network thread doesn't end, closing anyway");
    wiiu_proc_shutdown();
    _Exit(0);
  }
  wiiu_log("Freeing the interface");
  ui_app_fini(&app);
  ui_canvas_fini();
  wiiu_present_fini();
  wiiu_stream_fini();
  wiiu_net_shutdown();
  wiiu_log("Closing the sound");
  wiiu_audio_fini();
  wiiu_log("Closing the graphics");
  WHBGfxShutdown();
  wiiu_log("Closed");
  wiiu_proc_shutdown();

  return 0;
}
