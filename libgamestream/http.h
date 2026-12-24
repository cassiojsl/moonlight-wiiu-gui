/*
 * This file is part of Moonlight Embedded.
 *
 * Copyright (C) 2015 Iwan Timmer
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

#include <stdbool.h>
#include <stddef.h>

#define CERTIFICATE_FILE_NAME "client.pem"
#define KEY_FILE_NAME "key.pem"

typedef struct HTTP_T HTTP;

typedef struct _HTTP_DATA {
    char *memory;
    size_t size;
} HTTP_DATA;

HTTP *http_create(const char *keydir);

int http_request(HTTP *http, char *url, HTTP_DATA * data);

void http_destroy(HTTP *http);

void http_set_timeout(HTTP *http, int timeout);

// Whether the last request got no answer at all, unlike one that was rejected
bool http_no_answer(const HTTP *http);

// Whether the last request never reached the host
bool http_is_unreachable(const HTTP *http);

void http_set_cancelled(HTTP *http, bool cancelled);

HTTP_DATA * http_data_alloc();

void http_data_free(HTTP_DATA * data);
