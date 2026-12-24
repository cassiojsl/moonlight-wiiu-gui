#pragma once
#include "ui_app.h"

typedef struct {
  int probes, connects, pairs, cancels, starts, quits, covers, resets, saves, searches, exits, ends;
  uint32_t request;       // of the last call other than probe and fetch_cover
  uint32_t probe_request, cover_request;
  HOST_ENTRY host;
  char pin[5];
  int app_id;
  int bitrate;
  int cover_ids[1024];
  CONFIGURATION saved;
  bool save_fails;
  uint32_t random;
} fake_t;

extern fake_t fake;
extern const ui_backend_t fake_backend;

void fake_reset(void);
