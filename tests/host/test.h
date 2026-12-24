#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s: %s\n", __FILE__, __LINE__, __func__, #c); exit(1); } } while (0)
#define CHECK_INT(a, b) do { long _a = (long)(a), _b = (long)(b); if (_a != _b) { \
  printf("FAIL %s:%d %s: %s = %ld, expected %ld\n", __FILE__, __LINE__, __func__, #a, _a, _b); exit(1); } } while (0)
#define CHECK_STR(a, b) do { const char *_a = (a), *_b = (b); if (strcmp(_a, _b)) { \
  printf("FAIL %s:%d %s: %s = \"%s\", expected \"%s\"\n", __FILE__, __LINE__, __func__, #a, _a, _b); exit(1); } } while (0)
#define RUN(t) do { t(); printf("ok %s\n", #t); } while (0)
