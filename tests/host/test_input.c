#include "test.h"
#include "input_logic.h"

#define A 1
#define DOWN 2

static void test_press_once(void) {
  menu_repeat_t state = {0};
  CHECK_INT(menu_repeat(&state, A, A, DOWN, 1000), A);
  CHECK_INT(menu_repeat(&state, A, 0, DOWN, 1016), 0);
  CHECK_INT(menu_repeat(&state, A, 0, DOWN, 9000), 0);
  CHECK_INT(menu_repeat(&state, 0, 0, DOWN, 9016), 0);
  CHECK_INT(menu_repeat(&state, A, 0, DOWN, 9032), A); // a stick has no trigger
}

static void test_short_press(void) {
  menu_repeat_t state = {0};
  CHECK_INT(menu_repeat(&state, 0, A, DOWN, 1000), A);
  CHECK_INT(menu_repeat(&state, 0, 0, DOWN, 1016), 0);
}

static void test_repeat(void) {
  menu_repeat_t state = {0};
  CHECK_INT(menu_repeat(&state, DOWN, DOWN, DOWN, 1000), DOWN);
  CHECK_INT(menu_repeat(&state, DOWN, 0, DOWN, 1399), 0);
  CHECK_INT(menu_repeat(&state, DOWN, 0, DOWN, 1400), DOWN);
  CHECK_INT(menu_repeat(&state, DOWN, 0, DOWN, 1450), 0);
  CHECK_INT(menu_repeat(&state, DOWN, 0, DOWN, 1500), DOWN);
  // a pause doesn't cause a burst
  CHECK_INT(menu_repeat(&state, DOWN, 0, DOWN, 5000), DOWN);
  CHECK_INT(menu_repeat(&state, DOWN, 0, DOWN, 5016), 0);
  // released
  CHECK_INT(menu_repeat(&state, 0, 0, DOWN, 5100), 0);
  CHECK_INT(menu_repeat(&state, DOWN, DOWN, DOWN, 5116), DOWN);
  CHECK_INT(menu_repeat(&state, DOWN, 0, DOWN, 5500), 0);
}

static void test_scale(void) {
  int rest = 0;
  CHECK_INT(scale_movement(7, 100, &rest), 7);
  CHECK_INT(scale_movement(-7, 300, &rest), -21);
  CHECK_INT(rest, 0);
  int sum = 0;
  for (int i = 0; i < 40; i++)
    sum += scale_movement(1, 25, &rest);
  CHECK_INT(sum, 10);
  sum = 0;
  for (int i = 0; i < 40; i++)
    sum += scale_movement(-1, 25, &rest);
  CHECK_INT(sum, -10);
}

static void test_home_once(void) {
  home_button_t home = {0};
  CHECK(!home_pressed(&home, true)); // still held from before the stream
  CHECK(!home_pressed(&home, true));
  CHECK(!home_pressed(&home, false));
  CHECK(home_pressed(&home, true)); // a short press is enough
}

static void test_home_short_press(void) {
  home_stream_t home = {0};
  CHECK_INT(home_stream(&home, false, 1000), HOME_NONE);
  CHECK_INT(home_stream(&home, true, 1016), HOME_NONE); // could still become a long press
  CHECK_INT(home_stream(&home, true, 1015 + HOME_HOLD), HOME_NONE);
  CHECK_INT(home_stream(&home, false, 2000), HOME_GUIDE);
  CHECK_INT(home_stream(&home, false, 1999 + GUIDE_TIME), HOME_GUIDE);
  CHECK_INT(home_stream(&home, false, 2000 + GUIDE_TIME), HOME_NONE);
}

static void test_home_two_short_presses(void) {
  home_stream_t home = {0};
  home_stream(&home, false, 1000);
  home_stream(&home, true, 1016);
  CHECK_INT(home_stream(&home, false, 1032), HOME_GUIDE);
  CHECK_INT(home_stream(&home, true, 1048), HOME_NONE); // the PC has to see two presses
  CHECK_INT(home_stream(&home, false, 1064), HOME_GUIDE);
}

static void test_home_long_press(void) {
  home_stream_t home = {0};
  home_stream(&home, false, 1000);
  CHECK_INT(home_stream(&home, true, 1016), HOME_NONE);
  CHECK_INT(home_stream(&home, true, 1016 + HOME_HOLD), HOME_MENU);
  // Only once, and letting go doesn't reach the PC
  CHECK_INT(home_stream(&home, true, 1032 + HOME_HOLD), HOME_NONE);
  CHECK_INT(home_stream(&home, false, 1048 + HOME_HOLD), HOME_NONE);
}

static void test_home_held_at_start(void) {
  home_stream_t home = {0};
  // The press which closed the menu
  CHECK_INT(home_stream(&home, true, 1000), HOME_NONE);
  CHECK_INT(home_stream(&home, true, 1000 + 2 * HOME_HOLD), HOME_NONE);
  CHECK_INT(home_stream(&home, false, 5000), HOME_NONE);
  CHECK_INT(home_stream(&home, true, 5016), HOME_NONE);
  CHECK_INT(home_stream(&home, false, 5032), HOME_GUIDE);
}

static void test_home_menu_waits(void) {
  home_button_t home = {0};
  // The press which ended the stream must not open the HOME menu as well
  CHECK(!home_let_go(&home, true, 1000));
  CHECK(!home_let_go(&home, true, 3000));
  CHECK(!home_let_go(&home, false, 3016));
  CHECK(!home_let_go(&home, false, 3200));
  CHECK(!home_let_go(&home, true, 3300)); // pressed again
  CHECK(!home_let_go(&home, false, 3700));
  CHECK(home_let_go(&home, false, 3700 + HOME_DELAY));
}

static touch_gesture_t gesture;

// Puts the finger down and waits until the position is reliable at 1000
static void finger_down(int x, int y) {
  gesture = (touch_gesture_t){0};
  touch_action_t action = touch_gesture(&gesture, true, x + 50, y + 50, 984);
  CHECK(!action.tap && !action.right_click && !action.scroll);
  action = touch_gesture(&gesture, true, x, y, 1000);
  CHECK(!action.tap && !action.right_click && !action.scroll);
}

static void test_touch_tap(void) {
  finger_down(400, 300);
  CHECK(!gesture.edge);
  CHECK(touch_gesture(&gesture, false, 0, 0, 1050).tap);
  CHECK(!touch_gesture(&gesture, false, 0, 0, 1066).tap);
  // Lifted before the position was reliable
  touch_gesture(&gesture, true, 400, 300, 2000);
  CHECK(touch_gesture(&gesture, false, 0, 0, 2016).tap);
}

static void test_touch_right_click(void) {
  finger_down(400, 300);
  CHECK(!touch_gesture(&gesture, true, 400 + TOUCH_REST, 300, 999 + TOUCH_HOLD).right_click);
  CHECK(touch_gesture(&gesture, true, 400, 300 - TOUCH_REST, 1000 + TOUCH_HOLD).right_click);
  CHECK(!touch_gesture(&gesture, true, 400, 300, 5000).right_click); // only once
}

static void test_touch_drag(void) {
  finger_down(400, 300);
  touch_action_t action = touch_gesture(&gesture, true, 401 + TOUCH_REST, 300, 1016);
  CHECK(!action.scroll);
  // Coming back or passing the edge changes nothing
  CHECK(!touch_gesture(&gesture, true, 400, 300, 5000).right_click);
  CHECK_INT(touch_gesture(&gesture, true, 1270, 500, 5016).scroll, 0);
  CHECK(!gesture.edge);
  CHECK(!touch_gesture(&gesture, false, 0, 0, 5032).tap);
}

static void test_touch_scroll(void) {
  finger_down(TOUCH_EDGE, 300);
  CHECK(gesture.edge);
  CHECK_INT(touch_gesture(&gesture, true, TOUCH_EDGE, 300 + TOUCH_REST, 1016).scroll, 0);
  CHECK_INT(touch_gesture(&gesture, true, TOUCH_EDGE, 340, 1032).scroll, 120); // nothing is lost
  CHECK_INT(touch_gesture(&gesture, true, 200, 340, 1048).scroll, 0);
  CHECK_INT(touch_gesture(&gesture, true, 200, 300, 1064).scroll, -120);
  CHECK(!touch_gesture(&gesture, true, 200, 300, 9000).right_click);
  CHECK(!touch_gesture(&gesture, false, 0, 0, 9016).tap);
}

static void test_rumble(void) {
  CHECK_INT(rumble_level(0, 0), 0);
  CHECK_INT(rumble_level(1000, 0), 0);
  CHECK_INT(rumble_level(5000, 0), RUMBLE_MIN);
  CHECK_INT(rumble_level(0, 32768), 4);
  CHECK_INT(rumble_level(65535, 0), RUMBLE_LEVELS);
  CHECK_INT(rumble_pattern(0), 0);
  CHECK_INT(rumble_pattern(2), 0x88);
  CHECK_INT(rumble_pattern(4), 0xaa);
  CHECK_INT(rumble_pattern(RUMBLE_LEVELS), 0xff);
  for (int level = 0; level <= RUMBLE_LEVELS; level++)
    CHECK_INT(__builtin_popcount(rumble_pattern(level)), level);
}

int main(void) {
  RUN(test_press_once);
  RUN(test_short_press);
  RUN(test_repeat);
  RUN(test_scale);
  RUN(test_home_once);
  RUN(test_home_short_press);
  RUN(test_home_two_short_presses);
  RUN(test_home_long_press);
  RUN(test_home_held_at_start);
  RUN(test_home_menu_waits);
  RUN(test_rumble);
  RUN(test_touch_tap);
  RUN(test_touch_right_click);
  RUN(test_touch_drag);
  RUN(test_touch_scroll);
  return 0;
}
