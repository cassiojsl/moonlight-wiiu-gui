// Looks for computers in the local network which accept connections
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef void (*net_scan_found_t)(void *context, const char *address);
// Returns false to stop
typedef bool (*net_scan_progress_t)(void *context, int percent);

// Tries the 254 addresses next to the own one, which isn't tried itself. The address is in host byte order.
void net_scan(uint32_t own_address, uint16_t port, net_scan_found_t found, net_scan_progress_t progress, void *context);
