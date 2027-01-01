#include "../config.h"
#include "wiiu.h"
#include "input_logic.h"
#include "../connection.h"

#include <malloc.h>
#include <string.h>

#include <vpad/input.h>
#include <padscore/kpad.h>
#include <padscore/wpad.h>
#include <coreinit/time.h>
#include <coreinit/alarm.h>
#include <coreinit/thread.h>

#define millis() OSTicksToMilliseconds(OSGetTime())

static bool disable_gamepad = false;
static bool swap_buttons = false;
static mouse_modes mouse_mode = MOUSE_MODE_RELATIVE;
static int touch_sensitivity = 100;
static bool view_only = false;
static bool rumble = false;

// What the PC wants, written by the thread of the connection
static volatile uint16_t rumble_low[4], rumble_high[4];
// What the motors do
static int gamepad_level;
static uint64_t gamepad_sent;
static bool motor_on[4];

static int move_rest_x = 0;
static int move_rest_y = 0;

// The input is read inside of an alarm, where nothing is allowed to wait
static volatile bool stop_requested = false;
static home_stream_t vpad_stream_home, kpad_stream_home[4];

static char lastTouched = 0;
static char touched = 0;

static uint16_t last_x = 0;
static uint16_t last_y = 0;

#define TAP_MILLIS 100
#define DRAG_DISTANCE 10
static uint64_t touchDownMillis = 0;

static touch_gesture_t gesture;

static volatile int thread_running;
static OSThread inputThread;
static OSAlarm inputAlarm;

// ~60 Hz
#define INPUT_UPDATE_RATE OSMillisecondsToTicks(16)

static void click(int button)
{
  LiSendMouseButtonEvent(BUTTON_ACTION_PRESS, button);
  LiSendMouseButtonEvent(BUTTON_ACTION_RELEASE, button);
}

void handleTouch(VPADTouchData touch) {
  touch_action_t action = {0};
  // The PC has its own gestures for a touch screen
  if (mouse_mode != MOUSE_MODE_TOUCHSCREEN) {
    action = touch_gesture(&gesture, touch.touched, touch.x, touch.y, millis());
    if (action.scroll != 0)
      LiSendHighResScrollEvent(action.scroll);
  }

  if (mouse_mode == MOUSE_MODE_ABSOLUTE) {
    if (touch.touched) {
      // The button is only pressed once it is clear that the finger doesn't scroll
      if (gesture.samples < TOUCH_SETTLE || gesture.edge)
        return;
      LiSendMousePositionEvent(touch.x, touch.y, TOUCH_WIDTH, TOUCH_HEIGHT);

      if (!touched) {
        LiSendMouseButtonEvent(BUTTON_ACTION_PRESS, BUTTON_LEFT);
        touched = 1;
      }
    }
    else if (touched) {
      LiSendMouseButtonEvent(BUTTON_ACTION_RELEASE, BUTTON_LEFT);
      touched = 0;
    }
    else if (action.tap) {
      LiSendMousePositionEvent(gesture.start_x, gesture.start_y, TOUCH_WIDTH, TOUCH_HEIGHT);
      click(BUTTON_LEFT);
    }
  }
  else if (mouse_mode == MOUSE_MODE_TOUCHSCREEN) {
    if (touch.touched) {
      if (!touched) {
        LiSendTouchEvent(LI_TOUCH_EVENT_DOWN, 0, (float) touch.x / TOUCH_WIDTH, (float) touch.y / TOUCH_HEIGHT, 0.0, 0.0, 0.0, 0.0);
        touched = 1;
      } else {
        LiSendTouchEvent(LI_TOUCH_EVENT_MOVE, 0, (float) touch.x / TOUCH_WIDTH, (float) touch.y / TOUCH_HEIGHT, 0.0, 0.0, 0.0, 0.0);
      }
    }
    else if (touched) {
      LiSendTouchEvent(LI_TOUCH_EVENT_UP, 0, (float) touch.x / TOUCH_WIDTH, (float) touch.y / TOUCH_HEIGHT, 0.0, 0.0, 0.0, 0.0);
      touched = 0;
    }
  }
  else {
    if (action.right_click)
      click(BUTTON_RIGHT);

    // Just pressed (run this twice to allow touch position to settle)
    if (lastTouched < 2 && touch.touched) {
      touchDownMillis = millis();
      last_x = touch.x;
      last_y = touch.y;
      move_rest_x = 0;
      move_rest_y = 0;

      lastTouched++;
      return; // We can't do much until we wait for a few hundred milliseconds
              // since we don't know if it's a tap, a tap-and-hold, or a drag
    }

    // Just released
    if (lastTouched && !touch.touched) {
      if (action.tap && millis() - touchDownMillis < TAP_MILLIS)
        click(BUTTON_LEFT);
    }

    if (touch.touched && !gesture.edge) {
      // Holding & dragging screen, not just tapping
      if (millis() - touchDownMillis > TAP_MILLIS || touchDownMillis == 0) {
        int move_x = scale_movement(touch.x - last_x, touch_sensitivity, &move_rest_x);
        int move_y = scale_movement(touch.y - last_y, touch_sensitivity, &move_rest_y);
        if (move_x != 0 || move_y != 0) // Don't send extra data if we don't need to
          LiSendMouseMoveEvent(move_x, move_y);
        last_x = touch.x;
        last_y = touch.y;
      } else {
        if (touch.x - last_x < -10 || touch.x - last_x > 10) touchDownMillis=0;
        if (touch.y - last_y < -10 || touch.y - last_y > 10) touchDownMillis=0;
        int16_t diff_x = touch.x - last_x;
        int16_t diff_y = touch.y - last_y;
        if (diff_x < 0) diff_x = -diff_x;
        if (diff_y < 0) diff_y = -diff_y;
        if (diff_x + diff_y > DRAG_DISTANCE) touchDownMillis = 0;
      }
    }

    lastTouched = touch.touched ? lastTouched : 0; // Keep value unless released
  }
}

void wiiu_input_configure(const CONFIGURATION *config)
{
  disable_gamepad = config->disable_gamepad;
  swap_buttons = config->swap_buttons;
  mouse_mode = config->mouse_mode;
  touch_sensitivity = config->touch_sensitivity;
  view_only = config->viewonly;
  rumble = config->rumble;
}

static void receive_rumble(unsigned short controller, unsigned short low, unsigned short high)
{
  if (controller >= 4)
    return;
  rumble_low[controller] = low;
  rumble_high[controller] = high;
}

void wiiu_input_rumble_reset(void)
{
  for (int i = 0; i < 4; i++)
    rumble_low[i] = rumble_high[i] = 0;
}

void wiiu_input_init(void)
{
  rumble_handler = receive_rumble;
	KPADInit();
	WPADEnableURCC(1);
}

// Returns true while the guide button is pressed on the PC
static bool update_home(home_stream_t *state, bool held)
{
  home_action_t action = home_stream(state, held, millis());
  if (action == HOME_MENU)
    stop_requested = true;
  return action == HOME_GUIDE;
}

void wiiu_input_update(void) {
  bool vpad_guide = false;
  short controllerNumber = 0;
  short gamepad_mask = 0;

  for (int i = 0; i < wiiu_input_num_controllers(); i++)
    gamepad_mask |= 1 << i;

  VPADStatus vpad;
  VPADReadError err;
  VPADRead(VPAD_CHAN_0, &vpad, 1, &err);
  if (err == VPAD_READ_SUCCESS) {
    // This has to work even if the GamePad isn't used as a controller
    vpad_guide = update_home(&vpad_stream_home, vpad.hold & VPAD_BUTTON_HOME);
  } else if (err != VPAD_READ_NO_SAMPLES) {
    memset(&vpad_stream_home, 0, sizeof(vpad_stream_home));
  }
  if (err == VPAD_READ_SUCCESS && !disable_gamepad && !view_only) {
    uint32_t btns = vpad.hold;
    short buttonFlags = 0;
#define CHECKBTN(v, f) if (btns & v) buttonFlags |= f;
    if (swap_buttons) {
      CHECKBTN(VPAD_BUTTON_A,       B_FLAG);
      CHECKBTN(VPAD_BUTTON_B,       A_FLAG);
      CHECKBTN(VPAD_BUTTON_X,       Y_FLAG);
      CHECKBTN(VPAD_BUTTON_Y,       X_FLAG);
    }
    else {
      CHECKBTN(VPAD_BUTTON_A,       A_FLAG);
      CHECKBTN(VPAD_BUTTON_B,       B_FLAG);
      CHECKBTN(VPAD_BUTTON_X,       X_FLAG);
      CHECKBTN(VPAD_BUTTON_Y,       Y_FLAG);
    }
    CHECKBTN(VPAD_BUTTON_UP,      UP_FLAG);
    CHECKBTN(VPAD_BUTTON_DOWN,    DOWN_FLAG);
    CHECKBTN(VPAD_BUTTON_LEFT,    LEFT_FLAG);
    CHECKBTN(VPAD_BUTTON_RIGHT,   RIGHT_FLAG);
    CHECKBTN(VPAD_BUTTON_L,       LB_FLAG);
    CHECKBTN(VPAD_BUTTON_R,       RB_FLAG);
    CHECKBTN(VPAD_BUTTON_STICK_L, LS_CLK_FLAG);
    CHECKBTN(VPAD_BUTTON_STICK_R, RS_CLK_FLAG);
    CHECKBTN(VPAD_BUTTON_PLUS,    PLAY_FLAG);
    CHECKBTN(VPAD_BUTTON_MINUS,   BACK_FLAG);
#undef CHECKBTN
    if (vpad_guide)
      buttonFlags |= SPECIAL_FLAG;

    LiSendMultiControllerEvent(controllerNumber++, gamepad_mask, buttonFlags,
      (vpad.hold & VPAD_BUTTON_ZL) ? 0xFF : 0,
      (vpad.hold & VPAD_BUTTON_ZR) ? 0xFF : 0,
      vpad.leftStick.x * INT16_MAX, vpad.leftStick.y * INT16_MAX,
      vpad.rightStick.x * INT16_MAX, vpad.rightStick.y * INT16_MAX);

    VPADTouchData touch;
    VPADGetTPCalibratedPoint(VPAD_CHAN_0, &touch, &vpad.tpNormal);
    handleTouch(touch);
  }

  KPADStatus kpad_data = {0};
	int32_t kpad_err = -1;
	for (int i = 0; i < 4; i++) {
		KPADReadEx((KPADChan) i, &kpad_data, 1, &kpad_err);
		if (kpad_err == KPAD_ERROR_OK && controllerNumber < 4) {
      if (kpad_data.extensionType == WPAD_EXT_PRO_CONTROLLER) {
        uint32_t btns = kpad_data.pro.hold;
        short buttonFlags = 0;
#define CHECKBTN(v, f) if (btns & v) buttonFlags |= f;
        if (swap_buttons) {
          CHECKBTN(WPAD_PRO_BUTTON_A,       B_FLAG);
          CHECKBTN(WPAD_PRO_BUTTON_B,       A_FLAG);
          CHECKBTN(WPAD_PRO_BUTTON_X,       Y_FLAG);
          CHECKBTN(WPAD_PRO_BUTTON_Y,       X_FLAG);
        }
        else {
          CHECKBTN(WPAD_PRO_BUTTON_A,       A_FLAG);
          CHECKBTN(WPAD_PRO_BUTTON_B,       B_FLAG);
          CHECKBTN(WPAD_PRO_BUTTON_X,       X_FLAG);
          CHECKBTN(WPAD_PRO_BUTTON_Y,       Y_FLAG);
        }
        CHECKBTN(WPAD_PRO_BUTTON_UP,      UP_FLAG);
        CHECKBTN(WPAD_PRO_BUTTON_DOWN,    DOWN_FLAG);
        CHECKBTN(WPAD_PRO_BUTTON_LEFT,    LEFT_FLAG);
        CHECKBTN(WPAD_PRO_BUTTON_RIGHT,   RIGHT_FLAG);
        CHECKBTN(WPAD_PRO_TRIGGER_L,      LB_FLAG);
        CHECKBTN(WPAD_PRO_TRIGGER_R,      RB_FLAG);
        CHECKBTN(WPAD_PRO_BUTTON_STICK_L, LS_CLK_FLAG);
        CHECKBTN(WPAD_PRO_BUTTON_STICK_R, RS_CLK_FLAG);
        CHECKBTN(WPAD_PRO_BUTTON_PLUS,    PLAY_FLAG);
        CHECKBTN(WPAD_PRO_BUTTON_MINUS,   BACK_FLAG);
#undef CHECKBTN

        if (update_home(&kpad_stream_home[i], btns & WPAD_PRO_BUTTON_HOME))
          buttonFlags |= SPECIAL_FLAG;

        if (view_only) {
          controllerNumber++;
          continue;
        }

        LiSendMultiControllerEvent(controllerNumber++, gamepad_mask, buttonFlags,
          (kpad_data.pro.hold & WPAD_PRO_TRIGGER_ZL) ? 0xFF : 0,
          (kpad_data.pro.hold & WPAD_PRO_TRIGGER_ZR) ? 0xFF : 0,
          kpad_data.pro.leftStick.x * INT16_MAX, kpad_data.pro.leftStick.y * INT16_MAX,
          kpad_data.pro.rightStick.x * INT16_MAX, kpad_data.pro.rightStick.y * INT16_MAX);
      }
      else if (kpad_data.extensionType == WPAD_EXT_CLASSIC || kpad_data.extensionType == WPAD_EXT_MPLUS_CLASSIC) {
        uint32_t btns = kpad_data.classic.hold;
        short buttonFlags = 0;
#define CHECKBTN(v, f) if (btns & v) buttonFlags |= f;
        if (swap_buttons) {
          CHECKBTN(WPAD_CLASSIC_BUTTON_A,       B_FLAG);
          CHECKBTN(WPAD_CLASSIC_BUTTON_B,       A_FLAG);
          CHECKBTN(WPAD_CLASSIC_BUTTON_X,       Y_FLAG);
          CHECKBTN(WPAD_CLASSIC_BUTTON_Y,       X_FLAG);
        }
        else {
          CHECKBTN(WPAD_CLASSIC_BUTTON_A,       A_FLAG);
          CHECKBTN(WPAD_CLASSIC_BUTTON_B,       B_FLAG);
          CHECKBTN(WPAD_CLASSIC_BUTTON_X,       X_FLAG);
          CHECKBTN(WPAD_CLASSIC_BUTTON_Y,       Y_FLAG);
        }
        CHECKBTN(WPAD_CLASSIC_BUTTON_UP,      UP_FLAG);
        CHECKBTN(WPAD_CLASSIC_BUTTON_DOWN,    DOWN_FLAG);
        CHECKBTN(WPAD_CLASSIC_BUTTON_LEFT,    LEFT_FLAG);
        CHECKBTN(WPAD_CLASSIC_BUTTON_RIGHT,   RIGHT_FLAG);
        CHECKBTN(WPAD_CLASSIC_BUTTON_L,       LB_FLAG);
        CHECKBTN(WPAD_CLASSIC_BUTTON_R,       RB_FLAG);
        // don't have stick buttons on a classic controller
        // CHECKBTN(WPAD_CLASSIC_BUTTON_STICK_L, LS_CLK_FLAG);
        // CHECKBTN(WPAD_CLASSIC_BUTTON_STICK_R, RS_CLK_FLAG);
        CHECKBTN(WPAD_CLASSIC_BUTTON_PLUS,    PLAY_FLAG);
        CHECKBTN(WPAD_CLASSIC_BUTTON_MINUS,   BACK_FLAG);
#undef CHECKBTN

        if (update_home(&kpad_stream_home[i], btns & WPAD_CLASSIC_BUTTON_HOME))
          buttonFlags |= SPECIAL_FLAG;

        if (view_only) {
          controllerNumber++;
          continue;
        }

        LiSendMultiControllerEvent(controllerNumber++, gamepad_mask, buttonFlags,
          (kpad_data.classic.hold & WPAD_CLASSIC_BUTTON_ZL) ? 0xFF : 0x00,
          (kpad_data.classic.hold & WPAD_CLASSIC_BUTTON_ZR) ? 0xFF : 0x00,
          kpad_data.classic.leftStick.x * INT16_MAX, kpad_data.classic.leftStick.y * INT16_MAX,
          kpad_data.classic.rightStick.x * INT16_MAX, kpad_data.classic.rightStick.y * INT16_MAX);
      }
    }
    else if (kpad_err != KPAD_ERROR_OK && kpad_err != KPAD_ERROR_NO_SAMPLES) {
      memset(&kpad_stream_home[i], 0, sizeof(kpad_stream_home[i]));
    }
  }
}

static bool is_controller(WPADExtensionType type)
{
  return type == WPAD_EXT_PRO_CONTROLLER || type == WPAD_EXT_CLASSIC || type == WPAD_EXT_MPLUS_CLASSIC;
}

// A pattern of the GamePad has up to 120 steps, which take about a second
#define PATTERN_STEPS 120
// It is sent again before it is over
#define PATTERN_REPEAT 500

static void rumble_gamepad(int level)
{
  static uint8_t pattern[PATTERN_STEPS];
  if (level == 0) {
    if (gamepad_level != 0)
      VPADStopMotor(VPAD_CHAN_0);
    gamepad_level = 0;
    return;
  }
  uint64_t now = millis();
  if (level == gamepad_level && now - gamepad_sent < PATTERN_REPEAT)
    return;
  memset(pattern, rumble_pattern(level), sizeof(pattern));
  VPADControlMotor(VPAD_CHAN_0, pattern, PATTERN_STEPS);
  gamepad_level = level;
  gamepad_sent = now;
}

// The controllers have the same order as for the input
static void update_rumble(void)
{
  if (!rumble || view_only)
    return;
  int levels[4];
  for (int i = 0; i < 4; i++)
    levels[i] = rumble_level(rumble_low[i], rumble_high[i]);

  int number = 0;
  if (!disable_gamepad)
    rumble_gamepad(levels[number++]);
  for (int i = 0; i < 4; i++) {
    WPADExtensionType type;
    if (WPADProbe((WPADChan) i, &type) != 0 || !is_controller(type)) {
      motor_on[i] = false;
      continue;
    }
    bool on = number < 4 && levels[number] >= RUMBLE_SIMPLE_MIN;
    number++;
    if (on != motor_on[i])
      WPADControlMotor((WPADChan) i, on);
    motor_on[i] = on;
  }
}

static void stop_rumble(void)
{
  rumble_gamepad(0);
  for (int i = 0; i < 4; i++) {
    if (motor_on[i])
      WPADControlMotor((WPADChan) i, FALSE);
    motor_on[i] = false;
  }
}

uint32_t wiiu_input_num_controllers(void)
{
  uint32_t numControllers = !disable_gamepad;

  WPADExtensionType type;
  for (int i = 0; i < 4; i++) {
    if (WPADProbe((WPADChan) i, &type) == 0) {
      if (is_controller(type))
        numControllers++;
    }
  }

  if (numControllers > 4) {
    numControllers = 4;
  }

  return numControllers;
}

#define MENU_SAMPLES 16
#define STICK_THRESHOLD 0.6f
// The position isn't reliable right after the screen is touched
#define TOUCH_SAMPLES 3

static uint32_t stick_direction(float x, float y)
{
  float abs_x = x < 0 ? -x : x;
  float abs_y = y < 0 ? -y : y;
  if (abs_x < STICK_THRESHOLD && abs_y < STICK_THRESHOLD)
    return 0;
  if (abs_x > abs_y)
    return x > 0 ? UI_RIGHT : UI_LEFT;
  return y > 0 ? UI_UP : UI_DOWN;
}

typedef struct {
  uint32_t button;
  uint32_t action;
} button_map_t;

#define BUTTON_MAP(name, prefix, l, r) \
  static const button_map_t name[] = { \
    {prefix##_BUTTON_A, UI_A}, {prefix##_BUTTON_B, UI_B}, {prefix##_BUTTON_X, UI_X}, {prefix##_BUTTON_Y, UI_Y}, \
    {prefix##_BUTTON_UP, UI_UP}, {prefix##_BUTTON_DOWN, UI_DOWN}, \
    {prefix##_BUTTON_LEFT, UI_LEFT}, {prefix##_BUTTON_RIGHT, UI_RIGHT}, \
    {l, UI_L}, {r, UI_R}, {prefix##_BUTTON_PLUS, UI_PLUS}, {prefix##_BUTTON_MINUS, UI_MINUS}, \
  }

BUTTON_MAP(vpad_map, VPAD, VPAD_BUTTON_L, VPAD_BUTTON_R);
BUTTON_MAP(pro_map, WPAD_PRO, WPAD_PRO_TRIGGER_L, WPAD_PRO_TRIGGER_R);
BUTTON_MAP(classic_map, WPAD_CLASSIC, WPAD_CLASSIC_BUTTON_L, WPAD_CLASSIC_BUTTON_R);

static uint32_t map_buttons(const button_map_t map[12], uint32_t buttons)
{
  uint32_t actions = 0;
  for (int i = 0; i < 12; i++) {
    if (buttons & map[i].button)
      actions |= map[i].action;
  }
  return actions;
}

static bool menu_home_held;
static home_button_t menu_home, pause_home;

void wiiu_input_menu(ui_input_t *input)
{
  static menu_repeat_t repeat;
  static uint32_t vpad_held, kpad_held[4];
  static bool vpad_home, kpad_home[4];
  static int touch_count;

  uint32_t triggered = 0;
  input->tapped = false;

  // Drawing takes longer than one sample, so look at all of them to not miss anything
  VPADStatus vpad[MENU_SAMPLES];
  VPADReadError err;
  int count = VPADRead(VPAD_CHAN_0, vpad, MENU_SAMPLES, &err);
  if (err == VPAD_READ_SUCCESS && count > 0) {
    for (int i = count - 1; i >= 0; i--) { // the newest one is the first
      triggered |= map_buttons(vpad_map, vpad[i].trigger);

      if (!vpad[i].tpNormal.touched) {
        touch_count = 0;
      } else if (touch_count < TOUCH_SAMPLES && ++touch_count == TOUCH_SAMPLES) {
        VPADTouchData touch;
        VPADGetTPCalibratedPoint(VPAD_CHAN_0, &touch, &vpad[i].tpNormal);
        input->tapped = true;
        input->x = touch.x;
        input->y = touch.y;
      }
    }
    vpad_home = vpad[0].hold & VPAD_BUTTON_HOME;
    vpad_held = map_buttons(vpad_map, vpad[0].hold) | stick_direction(vpad[0].leftStick.x, vpad[0].leftStick.y);
  } else if (err != VPAD_READ_NO_SAMPLES) {
    vpad_held = 0;
    vpad_home = false;
    touch_count = 0;
  }

  uint32_t held = vpad_held;
  menu_home_held = vpad_home;
  for (int chan = 0; chan < 4; chan++) {
    KPADStatus kpad[MENU_SAMPLES];
    int32_t kpad_err = -1;
    count = KPADReadEx((KPADChan) chan, kpad, MENU_SAMPLES, &kpad_err);
    if (kpad_err == KPAD_ERROR_OK && count > 0) {
      const KPADStatus *newest = &kpad[0];
      kpad_held[chan] = 0;
      kpad_home[chan] = false;
      if (newest->extensionType == WPAD_EXT_PRO_CONTROLLER) {
        for (int i = 0; i < count; i++)
          triggered |= map_buttons(pro_map, kpad[i].pro.trigger);
        kpad_home[chan] = newest->pro.hold & WPAD_PRO_BUTTON_HOME;
        kpad_held[chan] = map_buttons(pro_map, newest->pro.hold) |
                          stick_direction(newest->pro.leftStick.x, newest->pro.leftStick.y);
      } else if (newest->extensionType == WPAD_EXT_CLASSIC || newest->extensionType == WPAD_EXT_MPLUS_CLASSIC) {
        for (int i = 0; i < count; i++)
          triggered |= map_buttons(classic_map, kpad[i].classic.trigger);
        kpad_home[chan] = newest->classic.hold & WPAD_CLASSIC_BUTTON_HOME;
        kpad_held[chan] = map_buttons(classic_map, newest->classic.hold) |
                          stick_direction(newest->classic.leftStick.x, newest->classic.leftStick.y);
      }
    } else if (kpad_err != KPAD_ERROR_NO_SAMPLES) {
      kpad_held[chan] = 0;
      kpad_home[chan] = false;
    }
    held |= kpad_held[chan];
    menu_home_held |= kpad_home[chan];
  }

  input->pressed = menu_repeat(&repeat, held, triggered, UI_UP | UI_DOWN | UI_LEFT | UI_RIGHT, millis());
  if (home_pressed(&pause_home, menu_home_held))
    input->pressed |= UI_HOME;
}

void wiiu_input_home_wait(void)
{
  memset(&menu_home, 0, sizeof(menu_home));
  memset(&pause_home, 0, sizeof(pause_home));
}

bool wiiu_input_home_let_go(void)
{
  return home_let_go(&menu_home, menu_home_held, millis());
}

void wiiu_input_release(void)
{
  if (view_only)
    return;
  // Lifts the finger, which must not count as a tap
  memset(&gesture, 0, sizeof(gesture));
  VPADTouchData touch = {0};
  if (!disable_gamepad)
    handleTouch(touch);

  int controllers = wiiu_input_num_controllers();
  for (int i = 0; i < controllers; i++)
    LiSendMultiControllerEvent(i, (1 << controllers) - 1, 0, 0, 0, 0, 0, 0, 0);
}

bool wiiu_input_stop_requested(void)
{
  return stop_requested;
}

static void alarm_callback(OSAlarm* alarm, OSContext* ctx)
{
  wiiu_input_update();
}

static int input_thread_proc(int argc, const char **argv)
{
  while (thread_running) {
    OSWaitAlarm(&inputAlarm);
    if (thread_running)
      update_rumble();
  }

  return 0;
}

static void thread_deallocator(OSThread *thread, void *stack)
{
  free(stack);
}

void start_input_thread(void)
{
  const int stack_size = 4 * 1024 * 1024;
  uint8_t* stack = (uint8_t*)memalign(16, stack_size);
  if (!stack) {
    return;
  }

  if (!OSCreateThread(&inputThread,
                      input_thread_proc,
                      0, NULL,
                      stack + stack_size, stack_size,
                      0x10, OS_THREAD_ATTRIB_AFFINITY_ANY))
  {
    free(stack);
    return;
  }

  thread_running = 1;
  stop_requested = false;
  memset(&vpad_stream_home, 0, sizeof(vpad_stream_home));
  memset(kpad_stream_home, 0, sizeof(kpad_stream_home));
  // A finger could have been on the screen when the last stream ended
  touched = 0;
  lastTouched = 0;
  memset(&gesture, 0, sizeof(gesture));

  OSSetThreadName(&inputThread, "PadInput");
  OSSetThreadDeallocator(&inputThread, thread_deallocator);

  // Not in the thread, which could still be starting when it is stopped
  OSCreateAlarm(&inputAlarm);
  OSSetPeriodicAlarm(&inputAlarm, 0, INPUT_UPDATE_RATE, alarm_callback);
  OSResumeThread(&inputThread);
}

void stop_input_thread(void)
{
  if (!thread_running)
    return;
  thread_running = 0;
  OSCancelAlarm(&inputAlarm);
  OSJoinThread(&inputThread, NULL);
  stop_rumble();
}
