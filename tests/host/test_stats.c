#include "test.h"
#include "stream_stats.h"

static void test_numbers(void) {
  stream_stats_t state = {0};
  ui_stats_t out = {0};
  stream_totals_t totals = {100, 5000, 7}; // what came before doesn't count
  CHECK(!stream_stats_update(&state, &totals, 5000, &out));
  totals = (stream_totals_t){160, 5000 + 1250000, 7};
  CHECK(!stream_stats_update(&state, &totals, 5999, &out));
  CHECK(stream_stats_update(&state, &totals, 6000, &out));
  CHECK_INT(out.fps, 60);
  CHECK_INT(out.kbps, 10000);
  CHECK_INT(out.lost_permille, 0);
  // A longer interval has the same result
  totals.frames += 90;
  CHECK(stream_stats_update(&state, &totals, 7500, &out));
  CHECK_INT(out.fps, 60);
  CHECK_INT(out.kbps, 0);
}

static void test_loss(void) {
  stream_stats_t state = {0};
  ui_stats_t out = {0};
  stream_totals_t totals = {0};
  stream_stats_update(&state, &totals, 0, &out);
  totals = (stream_totals_t){45, 0, 15};
  CHECK(stream_stats_update(&state, &totals, 1000, &out));
  CHECK_INT(out.lost_permille, 250);
  for (int i = 2; i <= STATS_WINDOW; i++) {
    totals.frames += 60;
    CHECK(stream_stats_update(&state, &totals, i * 1000, &out));
  }
  CHECK_INT(out.lost_permille, 25);
  totals.frames += 60;
  CHECK(stream_stats_update(&state, &totals, 11000, &out));
  CHECK_INT(out.lost_permille, 0); // forgotten
  CHECK(stream_stats_update(&state, &totals, 12000, &out)); // nothing arrives
  CHECK_INT(out.fps, 0);
}

static void test_overflow(void) {
  stream_stats_t state = {0};
  ui_stats_t out = {0};
  stream_totals_t totals = {0, UINT32_MAX - 499999, 0};
  stream_stats_update(&state, &totals, 0, &out);
  totals.bytes += 1000000;
  CHECK(stream_stats_update(&state, &totals, 1000, &out));
  CHECK_INT(out.kbps, 8000);
}

int main(void) {
  RUN(test_numbers);
  RUN(test_loss);
  RUN(test_overflow);
  return 0;
}
