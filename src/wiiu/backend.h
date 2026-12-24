// Talks to the PC on a separate thread, so that the interface never stops
#pragma once

#include "ui_app.h"

bool wiiu_backend_init(const char *key_dir, const char *conf_path);
// Returns false if the network thread is stuck. Nothing it uses may be freed then.
bool wiiu_backend_fini(void);
// Whether the user wants to close the program
bool wiiu_backend_exit_requested(void);
// Whether the connection is being closed, which is written to the log step by step
bool wiiu_backend_closing(void);

const ui_backend_t *wiiu_backend(void);

// Returns false if there is no event. Only for the main thread.
bool wiiu_backend_poll(ui_event_t *event);

// Ends the connection after a stream. Nothing may use the frames of the stream anymore.
void wiiu_backend_stop_stream(bool quit_app);

// Reports from the connection, can be called from any thread
void wiiu_backend_stream_stage(int stage);
void wiiu_backend_stream_stage_failed(int stage, int error);
// Does nothing if there is no stream, 0 is a normal end
void wiiu_backend_stream_ended(int error);
