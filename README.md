# Moonlight Wii U

Moonlight Wii U is a port of [Moonlight Embedded](https://github.com/moonlight-stream/moonlight-embedded), which is an open source client for [Sunshine](https://github.com/LizardByte/Sunshine) and NVIDIA GameStream. Moonlight allows you to stream your full collection of games and applications from your PC to other devices to play them remotely.

## Quick Start

> :information_source: A Wii U LAN Adapter is recommended!

* Grab the latest version from the [releases page](https://github.com/GaryOderNichts/moonlight-wiiu/releases) and extract it to the root of your SD Card.
* Ensure your Sunshine/GFE server and Wii U are on the same network.
* If using GFE, turn on Shield Streaming in the GFE settings.
* Start Moonlight on the Wii U. It searches your network, choose your PC once it shows up. If it isn't found, enter its IP address.
* Enter the PIN shown on the Wii U on your PC. In Sunshine, open the configuration page and go to the PIN tab.
* Choose an application and press A.
* Press HOME to open the menu, where you can go back to the stream or end it.
* Play games!

## Using the interface

The interface works with the buttons of the GamePad, the touch screen, Wii U Pro Controllers and Classic Controllers (Pro). It is available in English and Portuguese and follows the language of the console.

* **Start screen**: lists the applications of the PC. The default application or the last used one is already selected. Press Y to make the selected application the default and - to close Moonlight.
* **Computers** (X): search the network, add, edit and remove up to 16 PCs. The search finds PCs which use the default port. The port only needs to be changed if you changed it in Sunshine.
* **Settings** (+): video, audio, controls, connection and session. Press Y to restore the defaults of a section.

## Configuration file

Everything in the settings is stored in the `moonlight.conf` file located at `sd:/wiiu/apps/moonlight`. Existing files keep working and you can still edit the file on your PC. Comments and unknown options stay in place when Moonlight saves.

## Supported controllers

* Gamepad (can be disabled in the controls settings).
* Up to 4 Wii U Pro Controllers and Wii Classic Controllers (Pro).  
  The Gamepad needs to be disabled to use the 4th controller.

## Troubleshooting
### Input doesn't work when using Sunshine
Verify that you've installed [Nefarius Virtual Gamepad](https://github.com/nefarius/ViGEmBus/releases/latest) and restarted your PC after the installation.

### The stream disconnects frequently/immediately
Depending on your network connection you need to find a stable bitrate and resolution in the video settings.
Start with 480p, 30 fps and 1.5 Mbps, then slowly increase the bitrate until the stream is no longer stable.

### The picture looks washed out
Make sure that the color range in the video settings is set to full, which is the default.

### Moonlight freezes or shows an error
Moonlight writes a short log to `log.txt` in `sd:/wiiu/apps/moonlight`. The log of the previous start is kept as `log-old.txt`. Attach both when reporting a problem.

### Pairing doesn't work anymore
Use "Reset pairing" in the connection settings. Every PC has to be paired again afterwards.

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

### Running the tests
The configuration and the interface can be tested on Linux. This needs gcc, make, pkg-config, freetype, libpng, expat and the DejaVu fonts.  
Run `make -C tests/host`. The screens are written to `tests/host/out/screens`.
