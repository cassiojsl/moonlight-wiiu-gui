/*
 * This file is part of Moonlight Embedded.
 *
 * Copyright (C) 2015-2017 Iwan Timmer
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
#pragma once

#include <Limelight.h>

#include <stdbool.h>
#include <stdint.h>

#define HOST_MAX 16
#define DEFAULT_PORT 47989

typedef enum mouse_modes {
  MOUSE_MODE_RELATIVE,
  MOUSE_MODE_ABSOLUTE,
  MOUSE_MODE_TOUCHSCREEN
} mouse_modes;

typedef struct {
  char address[64];
  uint16_t port;
  char name[64];
} HOST_ENTRY;

typedef enum {
  AUDIO_OUTPUT_BOTH,
  AUDIO_OUTPUT_TV,
  AUDIO_OUTPUT_GAMEPAD,
} audio_outputs;

// The names in the configuration file have the same order
typedef enum {
  LANG_AUTO, // like the console
  LANG_EN,
  LANG_PT,
  LANG_FR,
  LANG_DE,
  LANG_IT,
  LANG_ES,
  LANG_NL,
  LANG_RU,
  LANG_JA,
  LANG_KO,
  LANG_ZH, // simplified
  LANG_TW, // traditional
  LANG_COUNT
} ui_lang_t;

typedef struct _CONFIGURATION {
  // bitrate stays -1 while automatic, see conf_effective_bitrate()
  STREAM_CONFIGURATION stream;
  HOST_ENTRY hosts[HOST_MAX];
  int host_count;
  int skipped_hosts; // valid entries of the file which didn't fit
  char last_address[64];
  char last_app[128];
  char default_app[128]; // empty: preselect the last used app
  int debug_level;
  bool localaudio;
  audio_outputs audio_output;
  int app_limit; // on the start screen, 0 for all
  bool animations;
  ui_lang_t language;
  bool auto_retry; // when a stream fails
  bool close_other; // app which is open on the PC, without asking
  bool quitappafter;
  bool viewonly;
  bool autostream;
  bool gamepad_video;
  bool stats; // on top of the stream
  bool disable_gamepad;
  bool swap_buttons;
  bool rumble;
  mouse_modes mouse_mode;
  int touch_sensitivity; // percent
} CONFIGURATION, *PCONFIGURATION;
