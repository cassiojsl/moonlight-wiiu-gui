#pragma once

#include "config.h"

void conf_defaults(PCONFIGURATION config);

// Applies the file on top of the current values. Returns false if there is no file.
bool conf_load(const char *path, PCONFIGURATION config);

// Updates the file in place, keeping comments and unknown keys.
bool conf_save(const char *path, const CONFIGURATION *config);

// Parses "address[:port] name". The address is an IPv4 address or a host name.
bool conf_parse_host(const char *text, HOST_ENTRY *host);

// The bitrate to stream with, resolves the automatic setting.
int conf_effective_bitrate(const CONFIGURATION *config);
