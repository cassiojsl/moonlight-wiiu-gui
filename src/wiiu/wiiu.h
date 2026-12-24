#pragma once

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#define MOONLIGHT_WIIU_PATH "/vol/external01/wiiu/apps/moonlight"

#include <Limelight.h>
#include <stdint.h>
#include <stdbool.h>
#include "../config.h"
#include "ui_app.h"

#include <gx2/texture.h>

#define FRAME_BUFFER 12

void wiiu_stream_init(void);
// Forgets all queued frames, needed before every new stream
// Has to be called by the main thread before the first frame is drawn
void wiiu_stream_begin(void);
void wiiu_stream_reset(void);
void wiiu_stream_draw(void);
void wiiu_stream_set_gamepad_video(bool enabled);
void wiiu_stream_fini(void);
void wiiu_setup_renderstate(void);

typedef struct {
  GX2Texture yTex;
  GX2Texture uvTex;
} yuv_texture_t;
extern yuv_texture_t textures[];

// Part of the texture which contains the picture, from 0 to 1
float wiiu_decoder_visible_height(void);

// The one to decode to
yuv_texture_t *wiiu_stream_next_frame(void);
void wiiu_stream_add_frame(const yuv_texture_t *frame);

extern AUDIO_RENDERER_CALLBACKS audio_callbacks_wiiu;
void wiiu_audio_init(void);
void wiiu_audio_fini(void);
// Opens and closes the device for the network thread. Only the main thread may call this, and has to while
// a stream starts or ends.
void wiiu_audio_update(void);
void wiiu_audio_set_output(audio_outputs output);
extern DECODER_RENDERER_CALLBACKS decoder_callbacks_wiiu;

// present
bool wiiu_present_init(void);
void wiiu_present_fini(void);
// Shows the interface. Only uploads the rows starting with changed_from, UI_H for none.
void wiiu_present(const ui_app_t *app, int changed_from);

// input
void wiiu_input_init(void);
void wiiu_input_configure(const CONFIGURATION *config);
void wiiu_input_update(void); // this is only relevant while streaming
uint32_t wiiu_input_num_controllers(void);
// Buttons and touches for the interface
void wiiu_input_menu(ui_input_t *input);
// The press of HOME which left the stream must not count again in the menu or open the HOME menu
void wiiu_input_home_wait(void);
bool wiiu_input_home_let_go(void);
// Releases everything on the PC, for when the input thread is stopped but the stream goes on
void wiiu_input_release(void);
// Whether HOME was pressed to open the menu
bool wiiu_input_stop_requested(void);
void start_input_thread(void);
void stop_input_thread(void);

// proc
void wiiu_proc_init(void);
void wiiu_proc_shutdown(void);
void wiiu_proc_register_home_callback(void);
int wiiu_proc_running(void);
void wiiu_proc_stop_running(void);
// Called before the program loses the screen or is closed
void wiiu_proc_set_leave_callback(void (*callback)(void));
void wiiu_proc_set_home_enabled(int enabled);

// net
void wiiu_net_init(void);
void wiiu_net_shutdown(void);
