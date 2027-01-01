// Reads and writes moonlight.conf
#include "conf_store.h"

#include <unistd.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef enum {
  KEY_WIDTH,
  KEY_HEIGHT,
  KEY_FPS,
  KEY_BITRATE,
  KEY_COLOR_RANGE,
  KEY_GAMEPAD_VIDEO,
  KEY_STATS,
  KEY_SURROUND,
  KEY_LOCALAUDIO,
  KEY_AUDIO_OUTPUT,
  KEY_DISABLE_GAMEPAD,
  KEY_SWAP_BUTTONS,
  KEY_RUMBLE,
  KEY_MOUSE_MODE,
  KEY_TOUCH_SENSITIVITY,
  KEY_VIEWONLY,
  KEY_REMOTE,
  KEY_PACKETSIZE,
  KEY_APP_LIMIT,
  KEY_ANIMATIONS,
  KEY_LANGUAGE,
  KEY_AUTO_RETRY,
  KEY_CLOSE_OTHER,
  KEY_APP,
  KEY_AUTOSTREAM,
  KEY_QUITAPPAFTER,
  KEY_LAST_ADDRESS,
  KEY_LAST_APP,
  KEY_COUNT
} conf_key_t;

static const char *const key_names[KEY_COUNT] = {
  [KEY_WIDTH] = "width",
  [KEY_HEIGHT] = "height",
  [KEY_FPS] = "fps",
  [KEY_BITRATE] = "bitrate",
  [KEY_COLOR_RANGE] = "color_range",
  [KEY_GAMEPAD_VIDEO] = "gamepad_video",
  [KEY_STATS] = "stats",
  [KEY_SURROUND] = "surround",
  [KEY_LOCALAUDIO] = "localaudio",
  [KEY_AUDIO_OUTPUT] = "audio_output",
  [KEY_DISABLE_GAMEPAD] = "disable_gamepad",
  [KEY_SWAP_BUTTONS] = "swap_buttons",
  [KEY_RUMBLE] = "rumble",
  [KEY_MOUSE_MODE] = "mouse_mode",
  [KEY_TOUCH_SENSITIVITY] = "touch_sensitivity",
  [KEY_VIEWONLY] = "viewonly",
  [KEY_REMOTE] = "remote",
  [KEY_PACKETSIZE] = "packetsize",
  [KEY_APP_LIMIT] = "app_limit",
  [KEY_ANIMATIONS] = "animations",
  [KEY_LANGUAGE] = "language",
  [KEY_AUTO_RETRY] = "auto_retry",
  [KEY_CLOSE_OTHER] = "close_other",
  [KEY_APP] = "app",
  [KEY_AUTOSTREAM] = "autostream",
  [KEY_QUITAPPAFTER] = "quitappafter",
  [KEY_LAST_ADDRESS] = "last_address",
  [KEY_LAST_APP] = "last_app",
};

static const char *const language_names[LANG_COUNT] = {
  "auto", "en", "pt", "fr", "de", "it", "es", "nl", "ru", "ja", "ko", "zh", "tw",
};

#define VALUE_SIZE 256

static void copy_string(char *dst, size_t size, const char *src) {
  snprintf(dst, size, "%s", src);
}

void conf_defaults(PCONFIGURATION config) {
  memset(config, 0, sizeof(*config));

  config->stream.width = 1280;
  config->stream.height = 720;
  config->stream.fps = 30;
  config->stream.bitrate = -1;
  config->stream.packetSize = 1392;
  config->stream.streamingRemotely = STREAM_CFG_AUTO;
  config->stream.audioConfiguration = AUDIO_CONFIGURATION_STEREO;
  // The shader expects full range
  config->stream.colorRange = COLOR_RANGE_FULL;
  // The Wii U only decodes H264
  config->stream.supportedVideoFormats = VIDEO_FORMAT_H264;
  // TODO test how slow audio encryption is
  config->stream.encryptionFlags = ENCFLG_NONE;

  config->gamepad_video = true;
  config->animations = true;
  config->auto_retry = true;
  config->mouse_mode = MOUSE_MODE_RELATIVE;
  config->touch_sensitivity = 100;
}

static bool valid_ipv4(const char *text) {
  int parts = 0;
  while (true) {
    int digits = 0, value = 0;
    while (isdigit((unsigned char) *text) && digits < 4) {
      value = value * 10 + (*text++ - '0');
      digits++;
    }
    if (digits == 0 || digits > 3 || value > 255)
      return false;
    parts++;
    if (*text == '\0')
      return parts == 4;
    if (*text++ != '.')
      return false;
  }
}

static bool valid_address(const char *text) {
  bool has_letter = false;
  if (*text == '\0')
    return false;
  for (const char *p = text; *p; p++) {
    if (isalpha((unsigned char) *p))
      has_letter = true;
    else if (!isdigit((unsigned char) *p) && *p != '.' && *p != '-' && *p != '_')
      return false;
  }
  // Only digits and dots means it was meant to be an IP address
  return has_letter || valid_ipv4(text);
}

bool conf_parse_host(const char *text, HOST_ENTRY *host) {
  HOST_ENTRY result = {.port = DEFAULT_PORT};

  while (isspace((unsigned char) *text))
    text++;

  size_t length = strcspn(text, ": \t\r\n");
  if (length >= sizeof(result.address))
    return false;
  memcpy(result.address, text, length);
  if (!valid_address(result.address))
    return false;
  text += length;

  if (*text == ':') {
    char *end;
    if (!isdigit((unsigned char) *++text))
      return false;
    long port = strtol(text, &end, 10);
    if (port < 1 || port > 65535 || (*end != '\0' && !isspace((unsigned char) *end)))
      return false;
    result.port = (uint16_t) port;
    text = end;
  }

  while (isspace((unsigned char) *text))
    text++;
  copy_string(result.name, sizeof(result.name), text);

  *host = result;
  return true;
}

static void parse_int(const char *value, int min, int max, int *out) {
  char *end;
  long number = strtol(value, &end, 10);
  if (end != value && number >= min && number <= max)
    *out = (int) number;
}

static void parse_bool(const char *value, bool *out) {
  *out = strcasecmp(value, "true") == 0;
}

static void set_value(PCONFIGURATION config, conf_key_t key, const char *value) {
  switch (key) {
  case KEY_WIDTH:
    parse_int(value, 64, 1920, &config->stream.width);
    break;
  case KEY_HEIGHT:
    parse_int(value, 64, 1088, &config->stream.height);
    break;
  case KEY_FPS:
    parse_int(value, 1, 120, &config->stream.fps);
    break;
  case KEY_BITRATE: {
    int bitrate = -1;
    parse_int(value, 100, 500000, &bitrate);
    config->stream.bitrate = bitrate;
    break;
  }
  case KEY_COLOR_RANGE:
    config->stream.colorRange = strcasecmp(value, "limited") == 0 ? COLOR_RANGE_LIMITED : COLOR_RANGE_FULL;
    break;
  case KEY_CLOSE_OTHER:
    parse_bool(value, &config->close_other);
    break;
  case KEY_AUTO_RETRY:
    config->auto_retry = strcasecmp(value, "false") != 0;
    break;
  case KEY_ANIMATIONS:
    config->animations = strcasecmp(value, "false") != 0;
    break;
  case KEY_GAMEPAD_VIDEO:
    config->gamepad_video = strcasecmp(value, "false") != 0;
    break;
  case KEY_LANGUAGE:
    config->language = LANG_AUTO;
    for (int i = 0; i < LANG_COUNT; i++) {
      if (strcasecmp(value, language_names[i]) == 0)
        config->language = i;
    }
    break;
  case KEY_AUDIO_OUTPUT:
    config->audio_output = strcasecmp(value, "tv") == 0        ? AUDIO_OUTPUT_TV
                           : strcasecmp(value, "gamepad") == 0 ? AUDIO_OUTPUT_GAMEPAD
                                                               : AUDIO_OUTPUT_BOTH;
    break;
  case KEY_SURROUND:
    if (strcmp(value, "5.1") == 0)
      config->stream.audioConfiguration = AUDIO_CONFIGURATION_51_SURROUND;
    else if (strcmp(value, "7.1") == 0)
      config->stream.audioConfiguration = AUDIO_CONFIGURATION_71_SURROUND;
    break;
  case KEY_LOCALAUDIO:
    parse_bool(value, &config->localaudio);
    break;
  case KEY_DISABLE_GAMEPAD:
    parse_bool(value, &config->disable_gamepad);
    break;
  case KEY_SWAP_BUTTONS:
    parse_bool(value, &config->swap_buttons);
    break;
  case KEY_RUMBLE:
    parse_bool(value, &config->rumble);
    break;
  case KEY_STATS:
    parse_bool(value, &config->stats);
    break;
  case KEY_MOUSE_MODE:
    if (strcasecmp(value, "relative") == 0)
      config->mouse_mode = MOUSE_MODE_RELATIVE;
    else if (strcasecmp(value, "absolute") == 0)
      config->mouse_mode = MOUSE_MODE_ABSOLUTE;
    else if (strcasecmp(value, "touchscreen") == 0)
      config->mouse_mode = MOUSE_MODE_TOUCHSCREEN;
    break;
  case KEY_APP_LIMIT:
    parse_int(value, 0, 1000, &config->app_limit);
    break;
  case KEY_TOUCH_SENSITIVITY:
    parse_int(value, 25, 300, &config->touch_sensitivity);
    break;
  case KEY_VIEWONLY:
    parse_bool(value, &config->viewonly);
    break;
  case KEY_REMOTE:
    if (strcasecmp(value, "auto") == 0)
      config->stream.streamingRemotely = STREAM_CFG_AUTO;
    else if (strcasecmp(value, "true") == 0 || strcasecmp(value, "yes") == 0)
      config->stream.streamingRemotely = STREAM_CFG_REMOTE;
    else if (strcasecmp(value, "false") == 0 || strcasecmp(value, "no") == 0)
      config->stream.streamingRemotely = STREAM_CFG_LOCAL;
    break;
  case KEY_PACKETSIZE:
    parse_int(value, 256, 9000, &config->stream.packetSize);
    break;
  case KEY_APP:
    copy_string(config->default_app, sizeof(config->default_app), value);
    break;
  case KEY_AUTOSTREAM:
    parse_bool(value, &config->autostream);
    break;
  case KEY_QUITAPPAFTER:
    parse_bool(value, &config->quitappafter);
    break;
  case KEY_LAST_ADDRESS:
    copy_string(config->last_address, sizeof(config->last_address), value);
    break;
  case KEY_LAST_APP:
    copy_string(config->last_app, sizeof(config->last_app), value);
    break;
  case KEY_COUNT:
    break;
  }
}

// Writes the value of a key, empty if the key shouldn't be in the file
static void format_value(const CONFIGURATION *config, conf_key_t key, char out[VALUE_SIZE]) {
  const char *text = "";
  int number = 0;
  bool is_number = false;

  switch (key) {
  case KEY_WIDTH:
    is_number = true;
    number = config->stream.width;
    break;
  case KEY_HEIGHT:
    is_number = true;
    number = config->stream.height;
    break;
  case KEY_FPS:
    is_number = true;
    number = config->stream.fps;
    break;
  case KEY_BITRATE:
    is_number = true;
    number = config->stream.bitrate;
    break;
  case KEY_PACKETSIZE:
    is_number = true;
    number = config->stream.packetSize;
    break;
  case KEY_APP_LIMIT:
    is_number = true;
    number = config->app_limit;
    break;
  case KEY_TOUCH_SENSITIVITY:
    is_number = true;
    number = config->touch_sensitivity;
    break;
  case KEY_COLOR_RANGE:
    text = config->stream.colorRange == COLOR_RANGE_FULL ? "full" : "limited";
    break;
  case KEY_CLOSE_OTHER:
    text = config->close_other ? "true" : "false";
    break;
  case KEY_AUTO_RETRY:
    text = config->auto_retry ? "true" : "false";
    break;
  case KEY_ANIMATIONS:
    text = config->animations ? "true" : "false";
    break;
  case KEY_GAMEPAD_VIDEO:
    text = config->gamepad_video ? "true" : "false";
    break;
  case KEY_LANGUAGE:
    text = language_names[config->language];
    break;
  case KEY_AUDIO_OUTPUT:
    text = config->audio_output == AUDIO_OUTPUT_TV        ? "tv"
           : config->audio_output == AUDIO_OUTPUT_GAMEPAD ? "gamepad"
                                                          : "both";
    break;
  case KEY_SURROUND:
    if (config->stream.audioConfiguration == AUDIO_CONFIGURATION_51_SURROUND)
      text = "5.1";
    else if (config->stream.audioConfiguration == AUDIO_CONFIGURATION_71_SURROUND)
      text = "7.1";
    break;
  case KEY_LOCALAUDIO:
    text = config->localaudio ? "true" : "false";
    break;
  case KEY_DISABLE_GAMEPAD:
    text = config->disable_gamepad ? "true" : "false";
    break;
  case KEY_SWAP_BUTTONS:
    text = config->swap_buttons ? "true" : "false";
    break;
  case KEY_RUMBLE:
    text = config->rumble ? "true" : "false";
    break;
  case KEY_STATS:
    text = config->stats ? "true" : "false";
    break;
  case KEY_MOUSE_MODE:
    text = config->mouse_mode == MOUSE_MODE_ABSOLUTE ? "absolute" :
           config->mouse_mode == MOUSE_MODE_TOUCHSCREEN ? "touchscreen" : "relative";
    break;
  case KEY_VIEWONLY:
    text = config->viewonly ? "true" : "false";
    break;
  case KEY_REMOTE:
    text = config->stream.streamingRemotely == STREAM_CFG_REMOTE ? "yes" :
           config->stream.streamingRemotely == STREAM_CFG_LOCAL ? "no" : "auto";
    break;
  case KEY_APP:
    text = config->default_app;
    break;
  case KEY_AUTOSTREAM:
    text = config->autostream ? "true" : "false";
    break;
  case KEY_QUITAPPAFTER:
    text = config->quitappafter ? "true" : "false";
    break;
  case KEY_LAST_ADDRESS:
    text = config->last_address;
    break;
  case KEY_LAST_APP:
    text = config->last_app;
    break;
  case KEY_COUNT:
    break;
  }

  if (is_number)
    snprintf(out, VALUE_SIZE, "%d", number);
  else
    copy_string(out, VALUE_SIZE, text);
}

// Reads the file into memory, falls back to the temporary file of an interrupted save
static char *read_config_file(const char *path) {
  char tmp_path[512];
  snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);

  FILE *file = fopen(path, "rb");
  if (file == NULL)
    file = fopen(tmp_path, "rb");
  if (file == NULL)
    return NULL;

  size_t size = 0, capacity = 4096;
  char *data = malloc(capacity);
  while (data != NULL) {
    size += fread(data + size, 1, capacity - size - 1, file);
    if (size < capacity - 1)
      break;
    capacity *= 2;
    char *grown = realloc(data, capacity);
    if (grown == NULL)
      free(data);
    data = grown;
  }
  if (data != NULL && ferror(file)) {
    free(data);
    data = NULL;
  }
  fclose(file);
  if (data != NULL)
    data[size] = '\0';
  return data;
}

// Cuts the next line out of the text, returns NULL at the end
static char *next_line(char **text) {
  char *line = *text;
  if (*line == '\0')
    return NULL;
  char *end = line + strcspn(line, "\n");
  if (*end == '\n')
    *end++ = '\0';
  *text = end;
  size_t length = strlen(line);
  if (length > 0 && line[length - 1] == '\r')
    line[length - 1] = '\0';
  return line;
}

// Splits "key = value", returns false for comments and anything else
static bool split_line(const char *line, char key[64], char value[VALUE_SIZE]) {
  while (isspace((unsigned char) *line))
    line++;
  size_t length = strcspn(line, " \t=");
  if (*line == '#' || length == 0 || length >= 64)
    return false;
  memcpy(key, line, length);
  key[length] = '\0';

  line += length;
  while (*line == ' ' || *line == '\t')
    line++;
  if (*line++ != '=')
    return false;
  while (isspace((unsigned char) *line))
    line++;
  copy_string(value, VALUE_SIZE, line);
  length = strlen(value);
  while (length > 0 && isspace((unsigned char) value[length - 1]))
    value[--length] = '\0';
  return true;
}

static char *skip_bom(char *text) {
  return strncmp(text, "\xef\xbb\xbf", 3) == 0 ? text + 3 : text;
}

static int find_key(const char *name) {
  for (int i = 0; i < KEY_COUNT; i++) {
    if (strcmp(key_names[i], name) == 0)
      return i;
  }
  return -1;
}

bool conf_load(const char *path, PCONFIGURATION config) {
  char *data = read_config_file(path);
  if (data == NULL)
    return false;

  char *text = skip_bom(data), *line;
  char key[64], value[VALUE_SIZE];
  HOST_ENTRY host;
  while ((line = next_line(&text)) != NULL) {
    if (!split_line(line, key, value))
      continue;

    int known = find_key(key);
    if (known >= 0) {
      set_value(config, (conf_key_t) known, value);
    } else if (strcmp(key, "address") == 0) {
      if (!conf_parse_host(value, &host))
        continue;
      if (config->host_count < HOST_MAX)
        config->hosts[config->host_count++] = host;
      else
        config->skipped_hosts++;
    } else if (strcmp(key, "verbose") == 0 && strcmp(value, "true") == 0) {
      config->debug_level = 1;
    } else if (strcmp(key, "debug") == 0 && strcmp(value, "true") == 0) {
      config->debug_level = 2;
    }
  }

  free(data);
  return true;
}

static void write_hosts(FILE *file, const CONFIGURATION *config) {
  for (int i = 0; i < config->host_count; i++) {
    const HOST_ENTRY *host = &config->hosts[i];
    fprintf(file, "address = %s", host->address);
    if (host->port != DEFAULT_PORT)
      fprintf(file, ":%u", host->port);
    if (host->name[0] != '\0')
      fprintf(file, " %s", host->name);
    fputc('\n', file);
  }
}

static int count_hosts(const char *data) {
  int count = 0;
  char *copy = data != NULL ? strdup(data) : NULL;
  if (copy == NULL)
    return 0;
  char *text = skip_bom(copy), *line;
  char key[64], value[VALUE_SIZE];
  HOST_ENTRY host;
  while ((line = next_line(&text)) != NULL) {
    if (split_line(line, key, value) && strcmp(key, "address") == 0 && conf_parse_host(value, &host))
      count++;
  }
  free(copy);
  return count;
}

bool conf_save(const char *path, const CONFIGURATION *config) {
  char tmp_path[512];
  char *data = read_config_file(path);
  snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);

  // Don't replace a file which exists but couldn't be read
  FILE *file = NULL;
  if (data != NULL || (file = fopen(path, "rb")) == NULL)
    file = fopen(tmp_path, "wb");
  else {
    fclose(file);
    return false;
  }
  if (file == NULL) {
    free(data);
    return false;
  }

  bool written[KEY_COUNT] = {false};
  bool hosts_written = false;
  // The last ones are those which didn't fit
  int replaced_hosts = count_hosts(data) - config->skipped_hosts;
  HOST_ENTRY host;
  char key[64], value[VALUE_SIZE], current[VALUE_SIZE];

  char *text = data != NULL ? skip_bom(data) : NULL, *line;
  while (text != NULL && (line = next_line(&text)) != NULL) {
    int known = -1;
    bool is_host = false;
    if (split_line(line, key, value)) {
      known = find_key(key);
      is_host = strcmp(key, "address") == 0;
    }

    if (is_host) {
      if (!hosts_written)
        write_hosts(file, config);
      hosts_written = true;
      // Keep what couldn't be used, it still belongs to the user
      if (!conf_parse_host(value, &host) || replaced_hosts-- <= 0)
        fprintf(file, "%s\n", line);
    } else if (known >= 0) {
      format_value(config, (conf_key_t) known, current);
      if (!written[known] && current[0] != '\0')
        fprintf(file, "%s = %s\n", key_names[known], current);
      written[known] = true;
    } else {
      fprintf(file, "%s\n", line);
    }
  }

  if (!hosts_written)
    write_hosts(file, config);

  CONFIGURATION defaults;
  conf_defaults(&defaults);
  for (int i = 0; i < KEY_COUNT; i++) {
    format_value(&defaults, (conf_key_t) i, value);
    format_value(config, (conf_key_t) i, current);
    if (!written[i] && strcmp(value, current) != 0)
      fprintf(file, "%s = %s\n", key_names[i], current);
  }

  free(data);
  // Has to be on the card before the old file is replaced
  bool ok = fflush(file) == 0 && !ferror(file);
  fsync(fileno(file));
  ok = fclose(file) == 0 && ok;
  if (!ok)
    return false;

  // Not every file system replaces the target of a rename
  if (rename(tmp_path, path) == 0)
    return true;
  remove(path);
  return rename(tmp_path, path) == 0;
}

int conf_effective_bitrate(const CONFIGURATION *config) {
  if (config->stream.bitrate > 0)
    return config->stream.bitrate;

  // This table prefers 16:10 resolutions because they are
  // only slightly more pixels than the 16:9 equivalents, so
  // we don't want to bump those 16:10 resolutions up to the
  // next 16:9 slot.
  int pixels = config->stream.width * config->stream.height;
  int base = 20000;
  if (pixels <= 640 * 360)
    base = 1000;
  else if (pixels <= 854 * 480)
    base = 1500;
  else if (pixels <= 1366 * 768)
    base = 5000;
  else if (pixels <= 1920 * 1200)
    base = 10000;
  return base * config->stream.fps / 30;
}
