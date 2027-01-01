// Texts of the interface. The English ones are here, the others in the lang folder.
#pragma once

#include "config.h"

#define UI_STRINGS(X) \
  X(STR_COMPUTERS, "Computers") \
  X(STR_SETTINGS, "Settings") \
  X(STR_SEARCH, "Search the network") \
  X(STR_SEARCH_HELP, "Finds PCs with Sunshine") \
  X(STR_SEARCHING, "Searching for computers… %d%%") \
  X(STR_SEARCH_FOUND, "Choose your PC.") \
  X(STR_SEARCH_NOTHING, "No PC found. Check that Sunshine is open and that the PC is on the same network.") \
  X(STR_SEARCH_NO_NETWORK, "The Wii U isn't connected to a network. Check the internet settings of the console.") \
  X(STR_SEARCH_AGAIN, "Search again") \
  X(STR_IN_LIST, "In the list") \
  X(STR_ENTER_ADDRESS, "Enter the IP address") \
  X(STR_ADD_COMPUTER, "Add computer") \
  X(STR_ADD_COMPUTER_HELP, "Enter the IP address shown on the PC") \
  X(STR_EDIT_COMPUTER, "Edit %s") \
  X(STR_REMOVE_COMPUTER, "Remove computer") \
  X(STR_REMOVE_COMPUTER_HELP, "Takes this PC off the list") \
  X(STR_REMOVE_TITLE, "Remove %s?") \
  X(STR_REMOVE_BODY, "You can add it again later with its IP address.") \
  X(STR_REMOVE, "Remove") \
  X(STR_HOST_CHECKING, "Checking") \
  X(STR_HOST_READY, "Ready") \
  X(STR_HOST_UNPAIRED, "Needs pairing") \
  X(STR_HOST_OFFLINE, "Off or not on this network") \
  X(STR_HOSTS_FULL, "The list is full. Remove a computer first.") \
  X(STR_IP_ADDRESS, "IP address") \
  X(STR_IP_ADDRESS_OF_PC, "IP address of the PC") \
  X(STR_IP_ADDRESS_HELP, "The number shown on the PC") \
  X(STR_IP_HELP, "On Windows, open the Command Prompt and type ipconfig. Use the number on the “IPv4 Address” line.") \
  X(STR_IP_INVALID, "This address is not complete. It has four numbers from 0 to 255, like 192.168.0.15.") \
  X(STR_PORT, "Port") \
  X(STR_PORT_HELP, "Only change this if you changed the port in Sunshine") \
  X(STR_PORT_DEFAULT, "%d (default)") \
  X(STR_PORT_INVALID, "Use a number from 6 to 65535.") \
  X(STR_CONNECT, "Connect") \
  X(STR_SAVE, "Save") \
  X(STR_CONNECTING, "Connecting to %s") \
  X(STR_CONNECTING_BODY, "Looking for the PC on the network") \
  X(STR_CONNECT_FAILED, "Can't connect to %s. Check that the PC is on, Sunshine is running and both are on the same network.") \
  X(STR_KEYS_BROKEN, "The keys on the SD card can't be used. Reset the pairing in the connection settings.") \
  X(STR_PAIR_TITLE, "Enter this PIN on the PC") \
  X(STR_PAIR_BODY, "In Sunshine, open the configuration page, go to the PIN tab and enter the number. This screen moves on once the PC accepts it.") \
  X(STR_PAIRING_WITH, "Pairing with %s, %s") \
  X(STR_PAIR_BUSY, "Close the game on the PC first") \
  X(STR_PAIR_BUSY_BODY, "The PC can't be paired while an application is open. Close it on the PC and try again.") \
  X(STR_PAIR_FAILED, "Pairing didn't work") \
  X(STR_PAIR_FAILED_BODY, "The PC didn't accept the PIN in time. A new number is created when you try again.") \
  X(STR_OPENING, "Opening %s") \
  X(STR_CLOSING, "Closing %s") \
  X(STR_STARTING_VIDEO, "Starting the video from %s") \
  X(STR_PAUSED_TITLE, "The stream is still running") \
  X(STR_PAUSED_BODY, "The game on the PC isn't paused. Press HOME or B to go back to it.") \
  X(STR_SHOW_STATS, "Show statistics") \
  X(STR_HIDE_STATS, "Hide statistics") \
  X(STR_STATS_LINE, "%s · %d fps · %s · network %s ms · %s%% lost") \
  X(STR_RESUME, "Back to the stream") \
  X(STR_END_STREAM, "End the stream") \
  X(STR_ENDING, "Ending the stream…") \
  X(STR_HOME_HINT, "Hold HOME during the stream to open the menu.") \
  X(STR_NO_APPS, "This PC has no applications") \
  X(STR_NO_APPS_BODY, "Add one in Sunshine, on the Applications tab, and connect again.") \
  X(STR_LAST_USED_INFO, "Used last time. %s") \
  X(STR_DEFAULT_INFO, "Default application. %s") \
  X(STR_RUNNING_INFO, "Open on the PC. %s") \
  X(STR_STREAM_INFO, "%s, %d fps, %s") \
  X(STR_DEFAULT_SET, "%s is now the default application.") \
  X(STR_DEFAULT_MISSING, "%s wasn't found on this PC. Choose another application.") \
  X(STR_OTHER_APP, "Another application") \
  X(STR_RUNNING_TITLE, "%s is still open on the PC") \
  X(STR_RUNNING_BODY, "To open %s, the current application has to be closed. Anything not saved in it will be lost.") \
  X(STR_CONTINUE_APP, "Continue %s") \
  X(STR_CLOSE_AND_RETRY, "Close it on the PC and open it again") \
  X(STR_CLOSE_AND_OPEN, "Close it and open %s") \
  X(STR_QUIT_FAILED, "The PC didn't close %s") \
  X(STR_QUIT_FAILED_BODY, "It may have been opened by another device. Close it on the PC and try again.") \
  X(STR_ERR_NETWORK, "The network couldn't keep up with the video") \
  X(STR_ERR_NETWORK_BODY, "The stream used %s and the picture stopped arriving. A lower bitrate usually helps.") \
  X(STR_ERR_NO_VIDEO, "No video arrived from the PC") \
  X(STR_ERR_NO_VIDEO_BODY, "The firewall on the PC may be blocking it. Allow Sunshine in the firewall and try again.") \
  X(STR_ERR_CAPTURE, "The PC couldn't capture the screen") \
  X(STR_ERR_CAPTURE_BODY, "Check that a monitor is on and that no protected video is playing on the PC.") \
  X(STR_ERR_LOST, "The connection was lost") \
  X(STR_ERR_LOST_BODY, "If it happens again, choose a lower bitrate in the video settings.") \
  X(STR_ERR_START, "Can't open %s") \
  X(STR_ERR_START_BODY, "Check on the PC that the application still exists and that Sunshine shows no error.") \
  X(STR_ERROR_CODE, "Error code: %d") \
  X(STR_RETRY, "Try again") \
  X(STR_RETRY_WITH, "Try again with %s") \
  X(STR_OPEN_VIDEO_SETTINGS, "Open video settings") \
  X(STR_BACK_HOME, "Back to start") \
  X(STR_BACK_COMPUTERS, "Back to computers") \
  X(STR_SAVE_FAILED, "The settings couldn't be saved to the SD card. They work until you close Moonlight.") \
  X(STR_CANCEL, "Cancel") \
  X(STR_HINT_START, "Start") \
  X(STR_HINT_EXIT, "Close") \
  X(STR_HINT_SET_DEFAULT, "Set as default") \
  X(STR_HINT_EDIT, "Edit") \
  X(STR_HINT_BACK, "Back") \
  X(STR_HINT_TYPE, "Type") \
  X(STR_HINT_DELETE, "Delete") \
  X(STR_HINT_CHANGE, "Change") \
  X(STR_HINT_SECTION, "Switch section") \
  X(STR_HINT_RESET, "Restore defaults") \
  X(STR_HINT_CHOOSE, "Choose") \
  X(STR_VIDEO, "Video") \
  X(STR_AUDIO, "Audio") \
  X(STR_CONTROLS, "Controls") \
  X(STR_NETWORK, "Connection") \
  X(STR_SESSION, "Session") \
  X(STR_ON, "On") \
  X(STR_OFF, "Off") \
  X(STR_AUTOMATIC, "Automatic") \
  X(STR_RESOLUTION, "Resolution") \
  X(STR_RESOLUTION_HELP, "1080p needs more from the network") \
  X(STR_FPS, "Frames per second") \
  X(STR_FPS_HELP, "60 fps needs a faster network") \
  X(STR_BITRATE, "Bitrate") \
  X(STR_BITRATE_HELP, "Lower it if the picture stutters") \
  X(STR_BITRATE_AUTO, "Automatic (%s)") \
  X(STR_COLOR_RANGE, "Color range") \
  X(STR_COLOR_RANGE_HELP, "Try limited if dark areas lose detail") \
  X(STR_LIMITED, "Limited") \
  X(STR_FULL, "Full") \
  X(STR_GAMEPAD_VIDEO, "Video on the GamePad") \
  X(STR_GAMEPAD_VIDEO_HELP, "Turn off to play only on the TV") \
  X(STR_LAN_TIP, "Tip: for a steadier picture, connect the Wii U by cable with a USB LAN adapter (Ethernet) instead of Wi-Fi.") \
  X(STR_VIDEO_TIP, "Recommended starting point: 720p, 30 fps and 5 Mbps.") \
  X(STR_STATS, "Statistics") \
  X(STR_STATS_HELP, "In a corner during the stream") \
  X(STR_AUDIO_OUTPUT, "Sound output") \
  X(STR_AUDIO_OUTPUT_HELP, "Where the sound of the game plays") \
  X(STR_OUTPUT_BOTH, "TV and GamePad") \
  X(STR_OUTPUT_TV, "TV only") \
  X(STR_OUTPUT_GAMEPAD, "GamePad only") \
  X(STR_SURROUND, "Sound channels") \
  X(STR_SURROUND_HELP, "5.1 and 7.1 need a compatible receiver") \
  X(STR_STEREO, "Stereo") \
  X(STR_LOCALAUDIO, "Sound on the PC") \
  X(STR_LOCALAUDIO_HELP, "Keeps the sound playing on the PC too") \
  X(STR_GAMEPAD_CONTROL, "GamePad as controller") \
  X(STR_GAMEPAD_CONTROL_HELP, "Turn off to use four Pro Controllers") \
  X(STR_LAYOUT, "Button layout") \
  X(STR_LAYOUT_HELP, "Same as the Wii U or same as the Xbox") \
  X(STR_TOUCH, "Touch screen") \
  X(STR_TOUCH_HELP, "What touch does on the PC") \
  X(STR_TOUCH_RELATIVE, "Mouse, like a touchpad") \
  X(STR_TOUCH_ABSOLUTE, "Mouse, where you touch") \
  X(STR_TOUCH_SCREEN, "Touch screen") \
  X(STR_TOUCHPAD_TIP, "Hold still to right-click, drag along the right edge to scroll.") \
  X(STR_TOUCH_EDGE_TIP, "Drag along the right edge to scroll.") \
  X(STR_SENSITIVITY, "Touch sensitivity") \
  X(STR_SENSITIVITY_HELP, "Mouse speed in touchpad mode") \
  X(STR_RUMBLE, "Vibration") \
  X(STR_RUMBLE_HELP, "Controllers vibrate with the game") \
  X(STR_VIEWONLY, "Watch only") \
  X(STR_VIEWONLY_HELP, "Sends no input to the PC") \
  X(STR_REMOTE, "Network type") \
  X(STR_REMOTE_HELP, "Automatic, local network or internet") \
  X(STR_REMOTE_LOCAL, "Local network") \
  X(STR_REMOTE_INTERNET, "Internet") \
  X(STR_PACKET, "Packet size") \
  X(STR_PACKET_HELP, "Lower it if you see error 122") \
  X(STR_REPAIR, "Reset pairing") \
  X(STR_REPAIR_HELP, "Deletes the keys of this Wii U. Every PC has to be paired again.") \
  X(STR_REPAIR_TITLE, "Reset pairing?") \
  X(STR_REPAIR_CONFIRM, "Delete the keys") \
  X(STR_REPAIR_BUSY, "Creating new keys. This can take a few seconds.") \
  X(STR_REPAIR_DONE, "The keys were deleted. Choose a computer to pair again.") \
  X(STR_REPAIR_FAILED, "The keys couldn't be deleted. Check the SD card.") \
  X(STR_DEFAULT_APP, "Default application") \
  X(STR_DEFAULT_APP_HELP, "Already selected on the start screen") \
  X(STR_LAST_USED, "Last used") \
  X(STR_APP_LIMIT, "Applications shown") \
  X(STR_APP_LIMIT_HELP, "Default, last used and open ones always appear") \
  X(STR_ALL, "All") \
  X(STR_AUTO_RETRY, "Try again by itself") \
  X(STR_AUTO_RETRY_HELP, "Up to 3 times when a stream fails") \
  X(STR_RETRYING, "Trying again in %d s (%d of %d)") \
  X(STR_ANIMATIONS, "Animations") \
  X(STR_ANIMATIONS_HELP, "Movement and fading on the start screen") \
  X(STR_AUTOSTREAM, "Start on its own") \
  X(STR_AUTOSTREAM_HELP, "Opens the default application when Moonlight starts") \
  X(STR_CLOSE_OTHER, "If another app is open") \
  X(STR_CLOSE_OTHER_HELP, "Anything not saved in it will be lost") \
  X(STR_ASK, "Ask") \
  X(STR_CLOSE_IT, "Close it") \
  X(STR_QUIT_AFTER, "Close the app when leaving") \
  X(STR_QUIT_AFTER_HELP, "Closes the app on the PC when the stream ends") \
  X(STR_INTERFACE, "Interface") \
  X(STR_LANGUAGE, "Language") \
  X(STR_LANGUAGE_HELP, "Automatic follows the console")

typedef enum {
#define X(id, en) id,
  UI_STRINGS(X)
#undef X
  STR_COUNT
} ui_string_id_t;

// The one which is used for LANG_AUTO, English until this is called
void ui_set_console_language(ui_lang_t language);
void ui_set_language(ui_lang_t language);
// Never LANG_AUTO
ui_lang_t ui_get_language(void);
// The name of a language in that language
const char *ui_language_name(ui_lang_t language);
const char *ui_str(ui_string_id_t id);
