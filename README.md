This is a fork of [Moonlight Wii U](https://github.com/GaryOderNichts/moonlight-wiiu) by [GaryOderNichts](https://github.com/GaryOderNichts). It adds an interface to choose applications and to change every setting on the console, without editing `moonlight.conf` on a PC.

**All credit for Moonlight Wii U goes to [GaryOderNichts](https://github.com/GaryOderNichts)**, who ported Moonlight to the Wii U and wrote the video, sound and input code which this version builds upon. If you like it, please support the [original project](https://github.com/GaryOderNichts/moonlight-wiiu).

Thanks also to the [Moonlight](https://github.com/moonlight-stream) team for [Moonlight Embedded](https://github.com/moonlight-stream/moonlight-embedded) and [moonlight-common-c](https://github.com/moonlight-stream/moonlight-common-c), and to everyone who contributed to these projects. Like the original, this version is licensed under the [GPLv3](LICENSE).

This is an unofficial version. Please don't report problems with it on the original project.

## Screens

| | |
|---|---|
| ![Start screen with the applications of the PC](images/start.png) | ![Searching the network](images/search.png) |
| Choose an application | Search the network |
| ![Pairing with a PIN](images/pairing.png) | ![List of computers](images/computers.png) |
| Pair with a PIN | Saved computers |
| ![Menu during the stream](images/menu.png) | ![Error with a suggestion](images/error.png) |
| Menu during the stream (hold HOME) | Errors suggest what to do |
| ![Video settings](images/settings-video.png) | ![Session settings](images/settings-session.png) |
| Video settings | Session settings |

The names are examples, and the font on the console looks a little different.

## What is different

The stream itself still works like in the original. This version changes what happens around it:

* **Choose what to stream**: the start screen shows the applications of the PC with their covers, so nothing depends on an application called "Steam" anymore.
* **Find PCs automatically**: search the network instead of typing an IP address. Up to 16 PCs can be saved.
* **All settings on the console**: the SD card stays in the Wii U, and changes can be tried right away.
* **HOME does two things**: a short press is the Xbox button on the PC. Hold it for a second to open a menu, where you can go back to the stream, show the statistics or end the stream.
* **Vibration**: the GamePad, Wii U Pro Controllers and Wii Remotes with a Classic Controller vibrate with the game. Turn it on in the controls settings.
* **Statistics**: see the frames per second, bitrate, latency and lost frames in a corner while you play. Turn them on in the video settings or in the menu during the stream.
* **More than a left click**: right-click and scroll with the touch screen of the GamePad, see [the gestures](#touch-screen-during-the-stream).
* **Errors which help**: they explain what happened, and a stream which fails can start again by itself.
* **Sound where you want it**: on the TV, the GamePad or both.
* **Twelve languages**: English, Portuguese, French, German, Italian, Spanish, Dutch, Russian, Japanese, Korean, and simplified and traditional Chinese. It follows the language of the console, and another one can be chosen in the settings.

### More options

* No video on the GamePad, for playing only on the TV
* Touch sensitivity
* Full or limited color range
* Port of the PC, for when it was changed in Sunshine
* View only, without sending any input
* Limit for the number of applications shown
* Start again after an error and animations, both can be turned off

### Fixes

* **No video after connecting a second time**: the frame counters start over with every stream.
* **Torn pictures**: a frame isn't overwritten anymore while it is being drawn.
* **Rough picture on the GamePad**: the video is smoothed when it is scaled down.
* **Washed out colors**: the PC is asked for the full color range by default, which is what the console expects.
* **Names with spaces**: applications like "Steam Big Picture" work in `moonlight.conf`.
* **Pairing**: the keys are kept when the PC doesn't answer in time.

### What stays the same

* Existing `moonlight.conf` files keep working, and the file can still be edited on a PC.
* The Wii U decodes H.264 only, so there is no HDR, HEVC or AV1.
* A good network is still the most important thing for a stable stream.

## Quick start

> :information_source: A Wii U LAN Adapter is recommended!

1. Download the zip file from the [releases page](https://github.com/cassiojsl/moonlight-wiiu/releases/latest) and extract it to the root of your SD card. Your settings are kept when you update.
2. Make sure that [Sunshine](https://github.com/LizardByte/Sunshine) is running and that the PC and the Wii U are on the same network.
3. Start Moonlight. It searches the network, choose your PC once it shows up. If it isn't found, enter its IP address.
4. Enter the PIN shown on the Wii U on your PC. In Sunshine, open the configuration page and go to the PIN tab.
5. Choose an application and press A.

## Buttons

| Button | Start screen |
|---|---|
| A | Start the application |
| Y | Make it the default application |
| X | Computers |
| + | Settings |
| - | Close Moonlight |

During the stream, a short press of HOME is the Xbox button on the PC, and holding it for a second opens the menu. The interface also works with the touch screen, Wii U Pro Controllers and Classic Controllers (Pro).

### Touch screen during the stream

| Gesture | Mouse, like a touchpad | Mouse, where you touch |
|---|---|---|
| Tap | Left click | Left click |
| Drag | Move the mouse | Drag with the left button |
| Rest for half a second | Right click | |
| Drag up or down from the right edge | Scroll | Scroll |

## Troubleshooting

* **The stream disconnects or stutters**: start with 480p, 30 fps and 1.5 Mbps in the video settings, then slowly increase the bitrate until the stream is no longer stable. The statistics show how many frames are lost.
* **The picture looks washed out**: set the color range in the video settings to full, which is the default.
* **Pairing doesn't work anymore**: use "Reset pairing" in the connection settings. Every PC has to be paired again afterwards.
* **It says that an application is still open on the PC**: Sunshine doesn't always notice when a game is closed. Set "If another app is open" in the session settings to "Close it".
* **Moonlight freezes or shows an error**: attach `log.txt` and `log-old.txt` from `sd:/wiiu/apps/moonlight` when reporting it.

## Running the tests

The configuration and the interface can be tested on Linux. This needs gcc, make, pkg-config, freetype, libpng, expat and the DejaVu fonts. Noto Sans CJK is used for Chinese, Japanese and Korean if it is installed.  
Run `make -C tests/host`. The screens are written to `tests/host/out/screens`.

---

# Original README

*Below is the README of the original project, unchanged. Where it describes editing `moonlight.conf` or the application "Steam", the interface of this version does that for you.*

# Moonlight Wii U

Moonlight Wii U is a port of [Moonlight Embedded](https://github.com/moonlight-stream/moonlight-embedded), which is an open source client for [Sunshine](https://github.com/LizardByte/Sunshine) and NVIDIA GameStream. Moonlight allows you to stream your full collection of games and applications from your PC to other devices to play them remotely.

## Quick Start

> :information_source: A Wii U LAN Adapter is recommended!

* Grab the latest version from the [releases page](https://github.com/GaryOderNichts/moonlight-wiiu/releases) and extract it to the root of your SD Card.
* Enter the IP of your Sunshine/GFE server in the `moonlight.conf` file located at `sd:/wiiu/apps/moonlight`.
* Ensure your Sunshine/GFE server and Wii U are on the same network.
* If using GFE, turn on Shield Streaming in the GFE settings.
* Pair Moonlight Wii U with the server.
* Accept the pairing confirmation on your PC.
* Connect to the server with Moonlight Wii U.
* Play games!

## Configuration

You can configure all of the documented settings in the `moonlight.conf` file located at `sd:/wiiu/apps/moonlight`.  
Note that a lot of option are commented out by default, to edit them you need to remove the `#` in front of them.

## Supported controllers

* Gamepad (can be disabled with the `disable_gamepad` option).
* Up to 4 Wii U Pro Controllers and Wii Classic Controllers (Pro).  
  The Gamepad needs to be disabled to use the 4th controller.

## Troubleshooting
### Input doesn't work when using Sunshine
Verify that you've installed [Nefarius Virtual Gamepad](https://github.com/nefarius/ViGEmBus/releases/latest) and restarted your PC after the installation.

### The stream disconnects frequently/immediately
Depending on your network connection you need to adjust the configuration to find a stable bitrate and resolution.
Try something like this to get started:
```
width = 854
height = 480
fps = 30
```
```
bitrate = 1500
```
Then slowly increase the bitrate until the stream is no longer stable.

### Can't find app Steam
Moonlight Wii U tries to start the app "Steam" by default, but sunshine does not have a default Application called "Steam".  
You can either rename the app in the `moonlight.conf` to
```
app = Steam Big Picture
```
which is a default option in sunshine or add a new application called "Steam" in the sunshine configuration.

## See also

[Moonlight-common-c](https://github.com/moonlight-stream/moonlight-common-c) is the shared codebase between different Moonlight implementations

## Contribute

1. Fork us
2. Write code
3. Send Pull Requests

## Building from source
Install the required dependencies: `(dkp-)pacman -S --needed wiiu-dev wiiu-sdl2 wiiu-curl wiiu-mbedtls ppc-freetype ppc-libopus ppc-libexpat`.  
Run `make` to build moonlight.

### Using docker
You can also build moonlight-wiiu using the provided Dockerfile.  
Use `docker build -t moonlightbuilder .` to build the container.  
Then use `docker run -it --rm -v ${PWD}:/project moonlightbuilder make` to build moonlight.  
