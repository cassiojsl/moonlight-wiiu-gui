#include "fake_backend.h"
#include "conf_store.h"

#include <string.h>

fake_t fake;

static void probe(uint32_t request, int index, const HOST_ENTRY *host) {
  fake.probes++;
  fake.probe_request = request;
}

static void connect(uint32_t request, const HOST_ENTRY *host) {
  fake.connects++;
  fake.request = request;
  fake.host = *host;
}

static void pair(uint32_t request, const char pin[5]) {
  fake.pairs++;
  fake.request = request;
  memcpy(fake.pin, pin, 5);
}

static void cancel(void) {
  fake.cancels++;
}

static void start(uint32_t request, int app_id, const CONFIGURATION *config) {
  fake.starts++;
  fake.request = request;
  fake.app_id = app_id;
  fake.bitrate = conf_effective_bitrate(config);
}

static void quit_app(uint32_t request) {
  fake.quits++;
  fake.request = request;
}

static void fetch_cover(uint32_t request, int app_id) {
  fake.cover_request = request;
  fake.cover_ids[fake.covers++] = app_id;
}

static void reset_keys(uint32_t request) {
  fake.resets++;
  fake.request = request;
}

static void search(uint32_t request) {
  fake.searches++;
  fake.request = request;
}

static void end_stream(void) {
  fake.ends++;
}

static void exit_program(void) {
  fake.exits++;
}

static bool save(const CONFIGURATION *config) {
  fake.saves++;
  fake.saved = *config;
  return !fake.save_fails;
}

static uint32_t get_random(void) {
  fake.random = fake.random * 1103515245 + 12345;
  return fake.random >> 8;
}

const ui_backend_t fake_backend = {
  probe, connect, pair, cancel, start, quit_app, fetch_cover, reset_keys, search, end_stream, exit_program, save, get_random,
};

void fake_reset(void) {
  memset(&fake, 0, sizeof(fake));
  fake.random = 42;
}
