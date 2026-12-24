// procui implementation based on <https://github.com/devkitPro/wut/blob/master/libraries/libwhb/src/proc.c>
// we need to use a custom one to handle home button input properly

#include "wiiu.h"
#include "log.h"
#include "watchdog.h"

#include <coreinit/foreground.h>
#include <coreinit/title.h>
#include <coreinit/systeminfo.h>
#include <proc_ui/procui.h>
#include <sysapp/launch.h>

#define HBL_TITLE_ID (0x0005000013374842)
#define MII_MAKER_JPN_TITLE_ID (0x000500101004A000)
#define MII_MAKER_USA_TITLE_ID (0x000500101004A100)
#define MII_MAKER_EUR_TITLE_ID (0x000500101004A200)

static int running = 0;
static int closing = 0;
static int fromHBL = 0;
static int homeEnabled = 1;
static void (*leaveCallback)(void) = NULL;

static uint32_t procSaveCallback(void* context)
{
   OSSavesDone_ReadyToRelease();
   return 0;
}

static uint32_t procHomeButtonDenied(void* context)
{
    if (fromHBL && homeEnabled) {
        wiiu_proc_stop_running();
    }

    return 0;
}

void wiiu_proc_init(void)
{
    uint64_t titleID = OSGetTitleID();
    if (titleID == HBL_TITLE_ID ||
        titleID == MII_MAKER_JPN_TITLE_ID ||
        titleID == MII_MAKER_USA_TITLE_ID ||
        titleID == MII_MAKER_EUR_TITLE_ID) {
        fromHBL = 1;
        OSEnableHomeButtonMenu(FALSE);
    }

    running = 1;
    ProcUIInitEx(&procSaveCallback, NULL);

    wiiu_proc_register_home_callback();
}

void wiiu_proc_shutdown(void)
{
    running = 0;

    // If we're running from Homebrew Launcher we must do a SYSRelaunchTitle to
    // correctly return to HBL.
    if (fromHBL) {
        SYSRelaunchTitle(0, NULL);
    }
}

void wiiu_proc_register_home_callback(void)
{
    if (fromHBL) {
        ProcUIRegisterCallback(PROCUI_CALLBACK_HOME_BUTTON_DENIED, &procHomeButtonDenied, NULL, 100);
    }
}

int wiiu_proc_running(void)
{
    ProcUIStatus status;

    // Nothing may be drawn between releasing the screen and getting it back, so don't return in the meantime
    while ((status = ProcUIProcessMessages(TRUE)) == PROCUI_STATUS_RELEASE_FOREGROUND) {
        wiiu_log("Asked to release the screen");
        wiiu_watchdog_arm(5);
        // The program could be closed without coming back
        if (leaveCallback) {
            leaveCallback();
        }
        ProcUIDrawDoneRelease();
        wiiu_log("Screen released");
        // Could stay in the background for as long as the user wants, unless the program is closing
        if (!closing) {
            wiiu_watchdog_disarm();
        }
    }
    if (status == PROCUI_STATUS_EXITING) {
        wiiu_log("Asked to exit");
        running = false;
    }

    if (!running) {
        if (leaveCallback) {
            leaveCallback();
        }
        ProcUIShutdown();
    }

    return running;
}

void wiiu_proc_set_leave_callback(void (*callback)(void))
{
    leaveCallback = callback;
}

void wiiu_proc_stop_running(void)
{
    closing = 1;
    if (fromHBL) {
        running = false;
    }
    else {
        SYSLaunchMenu();
    }
}

void wiiu_proc_set_home_enabled(int enabled)
{
    if (fromHBL) {
        homeEnabled = enabled;
    }
    else {
        OSEnableHomeButtonMenu(enabled);
    }
}
