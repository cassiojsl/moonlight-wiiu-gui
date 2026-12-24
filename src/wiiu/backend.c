#include "backend.h"
#include "wiiu.h"
#include "job_queue.h"
#include "log.h"
#include "net_scan.h"
#include "connection.h"
#include "conf_store.h"
#include "ui_image.h"

#include <client.h>
#include <errors.h>
#include <set_error.h>

#include <curl/curl.h>
#include <nn/ac.h>
#include <coreinit/condition.h>
#include <coreinit/mutex.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>

#include <errno.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STACK_SIZE (4 * 1024 * 1024)

// In seconds
#define TIMEOUT_PROBE 5
#define TIMEOUT_REQUEST 10
#define TIMEOUT_COVER 10
#define TIMEOUT_PAIR 60

typedef struct event_node {
  ui_event_t event;
  struct event_node *next;
} event_node_t;

typedef enum { STREAM_NONE, STREAM_STARTING, STREAM_RUNNING } stream_state_t;

// How long the connection may take to close when the program ends, in milliseconds
#define EXIT_TIMEOUT 4000

static volatile bool closing;
static OSThread thread;
static void *stack;
static bool thread_started;

// Protects everything up to the next comment
static OSMutex mutex;
static OSCondition work_available;
static job_queue_t jobs;
static event_node_t *first_event, *last_event;
static volatile bool quitting;
static bool working;
static job_type_t running_job;
static GS_CLIENT client;
static volatile bool search_cancelled;
static stream_state_t stream_state;
static uint32_t stream_request;
static bool ended_early;
static int early_error;

// Only for the network thread
static SERVER_DATA server;
static char server_address[64];
static bool connection_open;
static bool exit_requested;
static int failed_stage;
static int stage_error;

static char key_path[256];
static char config_path[256];

// Events ------------------------------------------------------------------

static void post_locked(const ui_event_t *event)
{
  event_node_t *node = malloc(sizeof(*node));
  if (node == NULL)
    return;
  node->event = *event;
  node->next = NULL;
  if (last_event != NULL)
    last_event->next = node;
  else
    first_event = node;
  last_event = node;
}

static void post(const ui_event_t *event)
{
  OSLockMutex(&mutex);
  post_locked(event);
  OSUnlockMutex(&mutex);
}

static void post_simple(ui_event_type_t type, uint32_t request)
{
  ui_event_t event = {.type = type, .request = request};
  post(&event);
}

static void post_failure(ui_event_type_t type, uint32_t request, int value)
{
  ui_event_t event = {.type = type, .request = request, .value = value};
  snprintf(event.text, sizeof(event.text), "%s", gs_get_error_message());
  printf("Request failed: %s\n", event.text);
  wiiu_log("Failed (event %d, code %d): %s", type, value, event.text);
  post(&event);
}

bool wiiu_backend_poll(ui_event_t *event)
{
  OSLockMutex(&mutex);
  event_node_t *node = first_event;
  if (node != NULL) {
    first_event = node->next;
    if (first_event == NULL)
      last_event = NULL;
  }
  OSUnlockMutex(&mutex);

  if (node == NULL)
    return false;
  *event = node->event;
  free(node);
  return true;
}

void wiiu_backend_stream_stage(int stage)
{
  wiiu_log("Stage: %s", LiGetStageName(stage));
  ui_event_t event = {
    .type = EV_STAGE,
    .request = stream_request,
    .value = (stage * 8 + (STAGE_MAX - 2)) / (STAGE_MAX - 1),
  };
  post(&event);

  // LiStartConnection forgets interruptions from before it was called
  if (quitting)
    LiInterruptConnection();
}

void wiiu_backend_stream_stage_failed(int stage, int error)
{
  wiiu_log("Stage failed: %s, code %d", LiGetStageName(stage), error);
  failed_stage = stage;
  stage_error = error;
}

static void post_ended_locked(int error)
{
  ui_event_t event = {.type = EV_STREAM_ENDED, .request = stream_request, .value = error};
  stream_state = STREAM_NONE;
  post_locked(&event);
}

void wiiu_backend_stream_ended(int error)
{
  if (error != 0)
    wiiu_log("Connection lost, code %d", error);
  OSLockMutex(&mutex);
  if (stream_state == STREAM_RUNNING) {
    post_ended_locked(error);
  } else if (stream_state == STREAM_STARTING && !ended_early) {
    // Has to arrive after EV_STREAM_STARTED
    ended_early = true;
    early_error = error;
  }
  OSUnlockMutex(&mutex);
}

// Jobs --------------------------------------------------------------------

static void set_client(GS_CLIENT new_client)
{
  OSLockMutex(&mutex);
  client = new_client;
  OSUnlockMutex(&mutex);
}

// Creating the keys takes a moment, so this isn't part of the initialization
static bool ensure_client(void)
{
  if (client != NULL)
    return true;

  GS_CLIENT new_client = gs_new(key_path);
  if (new_client == NULL)
    wiiu_log("Can't load the keys: %s", gs_get_error_message());
  if (new_client == NULL && gs_get_error(NULL) == GS_BAD_CONF && gs_conf_init(key_path) == GS_OK)
    new_client = gs_new(key_path);
  set_client(new_client);
  return new_client != NULL;
}

static host_status_t status_of(int result, const SERVER_DATA *data)
{
  if (result != GS_OK)
    return HOST_OFFLINE;
  return data->paired ? HOST_READY : HOST_NEEDS_PAIRING;
}

static void run_probe(const job_t *job)
{
  SERVER_DATA probed = {0};
  ui_event_t event = {.type = EV_PROBED, .request = job->request, .value = job->value};

  gs_set_timeout(client, TIMEOUT_PROBE);
  int result = gs_get_status(client, &probed, job->host.address, job->host.port, true);
  event.status = status_of(result, &probed);
  if (result == GS_OK && probed.hostname != NULL)
    snprintf(event.text, sizeof(event.text), "%s", probed.hostname);
  gs_free_status(&probed);
  post(&event);
}

static ui_app_entry_t *convert_apps(PAPP_LIST list, int *count)
{
  int n = 0;
  for (PAPP_LIST app = list; app != NULL; app = app->next)
    n++;
  ui_app_entry_t *apps = calloc(n > 0 ? n : 1, sizeof(*apps));
  *count = 0;
  for (PAPP_LIST app = list; apps != NULL && app != NULL; app = app->next) {
    ui_app_entry_t *entry = &apps[*count];
    // 0 means that no app is running
    if (app->id == 0 || app->name == NULL)
      continue;
    entry->id = app->id;
    snprintf(entry->name, sizeof(entry->name), "%s", app->name);
    (*count)++;
  }
  return apps;
}

static void search_found(void *context, const char *address)
{
  const job_t *job = context;
  ui_event_t event = {.type = EV_FOUND, .request = job->request};
  char *name = NULL;
  // Something else could use the port as well
  int result = gs_get_hostname(address, DEFAULT_PORT, 2, &name);
  if (result == GS_OK && name != NULL) {
    snprintf(event.address, sizeof(event.address), "%s", address);
    snprintf(event.text, sizeof(event.text), "%s", name);
    post(&event);
  } else {
    wiiu_log("Ignored a device: %s", gs_get_error_message());
  }
  free(name);
}

static bool search_progress(void *context, int percent)
{
  const job_t *job = context;
  ui_event_t event = {.type = EV_SEARCH_PROGRESS, .request = job->request, .value = percent};
  post(&event);
  return !search_cancelled;
}

static void run_search(job_t *job)
{
  ui_event_t event = {.type = EV_SEARCH_DONE, .request = job->request};
  uint32_t address = 0;
  // Big endian, so this is the host byte order
  if (NNResult_IsFailure(ACGetAssignedAddress(&address)) || address == 0)
    event.value = 1;
  else
    net_scan(address, DEFAULT_PORT, search_found, search_progress, job);
  wiiu_log("Search finished, network: %d, cancelled: %d", event.value == 0, search_cancelled);
  post(&event);
}

static void run_connect(const job_t *job)
{
  ui_event_t event = {.type = EV_CONNECTED, .request = job->request};

  gs_set_timeout(client, TIMEOUT_REQUEST);
  snprintf(server_address, sizeof(server_address), "%s", job->host.address);
  if (gs_get_status(client, &server, server_address, job->host.port, true) != GS_OK) {
    post_failure(EV_CONNECT_FAILED, job->request, 0);
    return;
  }

  event.status = status_of(GS_OK, &server);
  wiiu_log("Connected, paired: %d, open on the PC: %d", server.paired, server.currentGame);
  if (!server.paired)
    wiiu_log("Reason: %s", gs_get_error_message());
  event.current_game = server.currentGame;
  if (server.hostname != NULL)
    snprintf(event.text, sizeof(event.text), "%s", server.hostname);

  if (server.paired) {
    PAPP_LIST list = NULL;
    if (gs_applist(client, &server, &list) != GS_OK) {
      post_failure(EV_CONNECT_FAILED, job->request, 0);
      return;
    }
    event.apps = convert_apps(list, &event.app_count);
    xml_applist_free(list);
  }
  post(&event);
}

static void run_pair(const job_t *job)
{
  gs_set_timeout(client, TIMEOUT_PAIR);
  if (gs_pair(client, &server, job->pin) == GS_OK) {
    wiiu_log("Paired");
    post_simple(EV_PAIRED, job->request);
  }
  else
    post_failure(EV_PAIR_FAILED, job->request, 0);
}

static void run_cover(const job_t *job)
{
  ui_event_t event = {.type = EV_COVER, .request = job->request, .value = job->value};
  void *data = NULL;
  size_t size = 0;

  gs_set_timeout(client, TIMEOUT_COVER);
  if (gs_get_cover(client, &server, job->value, &data, &size) == GS_OK) {
    if (!ui_image_from_png(data, size, COVER_W, COVER_H, &event.cover))
      memset(&event.cover, 0, sizeof(event.cover));
    free(data);
  }
  post(&event);
}

static void run_start(job_t *job)
{
  STREAM_CONFIGURATION *stream = &job->config.stream;
  int gamepad_mask = (1 << wiiu_input_num_controllers()) - 1;

  // The Wii U only decodes H.264
  stream->supportedVideoFormats = VIDEO_FORMAT_H264;
  stream->bitrate = conf_effective_bitrate(&job->config);

  OSLockMutex(&mutex);
  stream_state = STREAM_STARTING;
  stream_request = job->request;
  ended_early = false;
  OSUnlockMutex(&mutex);

  wiiu_log("Start: %dx%d, %d fps, %d kbps, color range %d", stream->width, stream->height, stream->fps,
           stream->bitrate, stream->colorRange);
  // Whether to launch or to resume depends on what is running now, not on what was running earlier
  gs_set_timeout(client, TIMEOUT_REQUEST);
  int result = gs_get_status(client, &server, server_address, server.port, true);
  wiiu_log("Status %d, open on the PC: %d, wanted: %d", result, server.currentGame, job->value);
  if (result == GS_OK && server.currentGame != 0 && server.currentGame != job->value) {
    ui_event_t event = {.type = EV_APP_RUNNING, .request = job->request, .value = server.currentGame};
    OSLockMutex(&mutex);
    stream_state = STREAM_NONE;
    OSUnlockMutex(&mutex);
    post(&event);
    return;
  }
  if (result == GS_OK)
    result = gs_start_app(client, &server, stream, job->value, server.isGfe, false,
                          job->config.localaudio, gamepad_mask);
  wiiu_log("PC answered with %d", result);
  if (result == GS_OK && !quitting) {
    wiiu_stream_reset();
    failed_stage = STAGE_NONE;
    stage_error = 0;
    wiiu_audio_set_output(job->config.audio_output);
    // The sound and the video are opened and closed on the core which the main program uses
    OSSetThreadAffinity(&thread, OS_THREAD_ATTRIB_AFFINITY_CPU1);
    result = LiStartConnection(&server.serverInfo, stream, &connection_callbacks, &decoder_callbacks_wiiu,
                               &audio_callbacks_wiiu, NULL, 0, NULL, 0);
    OSSetThreadAffinity(&thread, OS_THREAD_ATTRIB_AFFINITY_ANY);
    if (result == 0) {
      ui_event_t event = {.type = EV_STREAM_STARTED, .request = job->request};
      connection_open = true;
      OSLockMutex(&mutex);
      stream_state = STREAM_RUNNING;
      post_locked(&event);
      if (ended_early)
        post_ended_locked(early_error);
      OSUnlockMutex(&mutex);
      return;
    }
    if (stage_error != 0)
      result = stage_error;
    gs_set_error(GS_FAILED, "%s", LiGetStageName(failed_stage));
  }

  OSLockMutex(&mutex);
  stream_state = STREAM_NONE;
  OSUnlockMutex(&mutex);
  post_failure(EV_START_FAILED, job->request, result);
}

static void run_stop(const job_t *job)
{
  if (!connection_open)
    return;
  wiiu_log("Closing the connection");
  OSSetThreadAffinity(&thread, OS_THREAD_ATTRIB_AFFINITY_CPU1);
  closing = true;
  LiStopConnection();
  closing = false;
  OSSetThreadAffinity(&thread, OS_THREAD_ATTRIB_AFFINITY_ANY);
  wiiu_log("Connection closed");
  connection_open = false;
  wiiu_stream_reset();
  if (job->value) {
    gs_set_timeout(client, TIMEOUT_REQUEST);
    if (gs_quit_app(client, &server) != GS_OK)
      printf("Can't quit the app: %s\n", gs_get_error_message());
  }
}

static void run_quit_app(const job_t *job)
{
  // Closing a game can take a while
  gs_set_timeout(client, 30);
  wiiu_log("Closing the application on the PC: %d", server.currentGame);
  if (gs_quit_app(client, &server) == GS_OK)
    post_simple(EV_APP_QUIT, job->request);
  else
    post_failure(EV_QUIT_FAILED, job->request, 0);
}

static bool remove_key_file(const char *name)
{
  char path[320];
  snprintf(path, sizeof(path), "%s/%s", key_path, name);
  return remove(path) == 0 || errno == ENOENT;
}

static void run_reset_keys(const job_t *job)
{
  bool removed = remove_key_file("client.pem");
  removed = remove_key_file("key.pem") && removed;
  removed = remove_key_file("uniqueid.dat") && removed;

  GS_CLIENT old_client = client;
  set_client(NULL);
  if (old_client != NULL)
    gs_destroy(old_client);

  // Creates new keys
  if (ensure_client() && removed)
    post_simple(EV_KEYS_RESET, job->request);
  else
    post_failure(EV_KEYS_FAILED, job->request, 0);
}

static void fail_without_client(const job_t *job)
{
  ui_event_t event = {.type = EV_PROBED, .request = job->request, .value = job->value, .status = HOST_UNKNOWN};
  switch (job->type) {
  case JOB_PROBE:
    post(&event);
    break;
  case JOB_CONNECT:
    post_failure(EV_CONNECT_FAILED, job->request, 1);
    break;
  case JOB_PAIR:
    post_failure(EV_PAIR_FAILED, job->request, 0);
    break;
  case JOB_START:
    post_failure(EV_START_FAILED, job->request, GS_BAD_CONF);
    break;
  case JOB_QUIT_APP:
    post_failure(EV_QUIT_FAILED, job->request, 0);
    break;
  case JOB_COVER:
  case JOB_STOP:
  case JOB_RESET_KEYS:
  case JOB_SEARCH:
    break;
  }
}

static void run_job(job_t *job)
{
  if (job->type == JOB_RESET_KEYS) {
    run_reset_keys(job);
    return;
  }
  if (job->type == JOB_SEARCH) {
    // Doesn't have to wait for the keys
    run_search(job);
    return;
  }
  if (!ensure_client()) {
    fail_without_client(job);
    return;
  }

  switch (job->type) {
  case JOB_PROBE:
    run_probe(job);
    break;
  case JOB_COVER:
    run_cover(job);
    break;
  case JOB_CONNECT:
    run_connect(job);
    break;
  case JOB_PAIR:
    run_pair(job);
    break;
  case JOB_START:
    run_start(job);
    break;
  case JOB_QUIT_APP:
    run_quit_app(job);
    break;
  case JOB_STOP:
    run_stop(job);
    break;
  case JOB_SEARCH:
  case JOB_RESET_KEYS:
    break;
  }
}

static int network_thread(int argc, const char **argv)
{
  while (true) {
    OSLockMutex(&mutex);
    working = false;
    while (jobs.first == NULL && !quitting)
      OSWaitCond(&work_available, &mutex);
    job_t *job = job_queue_pop(&jobs);
    if (job != NULL) {
      working = true;
      running_job = job->type;
      search_cancelled = false;
      if (client != NULL)
        gs_set_cancelled(client, false);
    }
    OSUnlockMutex(&mutex);

    if (job == NULL)
      break; // quitting and everything is done
    run_job(job);
    free(job);
  }

  gs_free_status(&server);
  if (client != NULL)
    gs_destroy(client);
  client = NULL;
  return 0;
}

static void push_locked(job_t *job)
{
  if (quitting) {
    free(job);
    return;
  }
  // Don't let the user wait for something in the background
  if (working && client != NULL && job_is_background(running_job) && !job_is_background(job->type))
    gs_set_cancelled(client, true);
  job_queue_push(&jobs, job);
  OSSignalCond(&work_available);
}

static void push(job_type_t type, uint32_t request, int value, const HOST_ENTRY *host, const char *pin,
                 const CONFIGURATION *config)
{
  job_t *job = calloc(1, sizeof(*job));
  if (job == NULL)
    return;
  job->type = type;
  job->request = request;
  job->value = value;
  if (host != NULL)
    job->host = *host;
  if (pin != NULL)
    memcpy(job->pin, pin, sizeof(job->pin));
  if (config != NULL)
    job->config = *config;

  OSLockMutex(&mutex);
  push_locked(job);
  OSUnlockMutex(&mutex);
}

// Called by the interface -------------------------------------------------

static void backend_probe(uint32_t request, int index, const HOST_ENTRY *host)
{
  push(JOB_PROBE, request, index, host, NULL, NULL);
}

static void backend_connect(uint32_t request, const HOST_ENTRY *host)
{
  push(JOB_CONNECT, request, 0, host, NULL, NULL);
}

static void backend_pair(uint32_t request, const char pin[5])
{
  push(JOB_PAIR, request, 0, NULL, pin, NULL);
}

static void cancel_locked(void)
{
  search_cancelled = true;
  job_queue_cancel(&jobs);
  if (working && client != NULL && job_is_cancellable(running_job))
    gs_set_cancelled(client, true);
}

static void backend_cancel(void)
{
  OSLockMutex(&mutex);
  cancel_locked();
  OSUnlockMutex(&mutex);
}

static void backend_start(uint32_t request, int app_id, const CONFIGURATION *config)
{
  push(JOB_START, request, app_id, NULL, NULL, config);
}

static void backend_quit_app(uint32_t request)
{
  push(JOB_QUIT_APP, request, 0, NULL, NULL, NULL);
}

static void backend_fetch_cover(uint32_t request, int app_id)
{
  push(JOB_COVER, request, app_id, NULL, NULL, NULL);
}

static void backend_reset_keys(uint32_t request)
{
  push(JOB_RESET_KEYS, request, 0, NULL, NULL, NULL);
}

static void backend_search(uint32_t request)
{
  push(JOB_SEARCH, request, 0, NULL, NULL, NULL);
}

static void backend_end_stream(void)
{
  wiiu_backend_stream_ended(0);
}

static void backend_exit(void)
{
  exit_requested = true;
}

static bool backend_save(const CONFIGURATION *config)
{
  return conf_save(config_path, config);
}

static uint32_t backend_random(void)
{
  return (uint32_t) random() ^ OSGetSystemTick();
}

static const ui_backend_t backend = {
  .probe = backend_probe,
  .connect = backend_connect,
  .pair = backend_pair,
  .cancel = backend_cancel,
  .start = backend_start,
  .quit_app = backend_quit_app,
  .fetch_cover = backend_fetch_cover,
  .reset_keys = backend_reset_keys,
  .search = backend_search,
  .end_stream = backend_end_stream,
  .exit = backend_exit,
  .save = backend_save,
  .random = backend_random,
};

const ui_backend_t *wiiu_backend(void)
{
  return &backend;
}

void wiiu_backend_stop_stream(bool quit_app)
{
  push(JOB_STOP, 0, quit_app, NULL, NULL, NULL);
}

bool wiiu_backend_init(const char *key_dir, const char *conf_path)
{
  snprintf(key_path, sizeof(key_path), "%s", key_dir);
  snprintf(config_path, sizeof(config_path), "%s", conf_path);
  srandom((unsigned) OSGetTime());
  curl_global_init(CURL_GLOBAL_DEFAULT);
  OSInitMutex(&mutex);
  OSInitCond(&work_available);

  stack = memalign(16, STACK_SIZE);
  if (stack == NULL)
    return false;
  if (!OSCreateThread(&thread, network_thread, 0, NULL, (uint8_t *) stack + STACK_SIZE, STACK_SIZE,
                      0x10, OS_THREAD_ATTRIB_AFFINITY_ANY)) {
    free(stack);
    stack = NULL;
    return false;
  }
  OSSetThreadName(&thread, "Network");
  OSResumeThread(&thread);
  thread_started = true;
  return true;
}

bool wiiu_backend_exit_requested(void)
{
  return exit_requested;
}

bool wiiu_backend_closing(void)
{
  return closing;
}

bool wiiu_backend_fini(void)
{
  if (!thread_started)
    return true;

  OSLockMutex(&mutex);
  cancel_locked();
  // Nobody waits for the result anymore
  if (working && client != NULL)
    gs_set_cancelled(client, true);
  bool starting = stream_state == STREAM_STARTING;
  // Also closes a connection which is still being opened
  job_t *job = calloc(1, sizeof(*job));
  if (job != NULL) {
    job->type = JOB_STOP;
    push_locked(job);
  }
  quitting = true;
  OSSignalCond(&work_available);
  OSUnlockMutex(&mutex);

  if (starting)
    LiInterruptConnection();
  int waited = 0;
  while (!OSIsThreadTerminated(&thread)) {
    if (waited >= EXIT_TIMEOUT)
      return false;
    // The thread can't close the sound without this
    wiiu_audio_update();
    OSSleepTicks(OSMillisecondsToTicks(20));
    waited += 20;
  }
  OSJoinThread(&thread, NULL);
  free(stack);
  thread_started = false;

  ui_event_t event;
  while (wiiu_backend_poll(&event)) {
    for (int i = 0; i < event.app_count; i++)
      ui_image_free(&event.apps[i].cover);
    free(event.apps);
    ui_image_free(&event.cover);
  }
  curl_global_cleanup();
  return true;
}
