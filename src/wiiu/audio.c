/*
 * This file is part of Moonlight Embedded.
 *
 * Copyright (C) 2015-2017 Iwan Timmer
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

#include "wiiu.h"
#include "log.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_audio.h>
#include <coreinit/cache.h>
#include <coreinit/core.h>
#include <coreinit/event.h>
#include <coreinit/thread.h>
#include <sndcore2/core.h>
#include <sndcore2/device.h>

#include <stdio.h>
#include <string.h>
#include <opus/opus_multistream.h>

static OpusMSDecoder* decoder;
static short* pcmBuffer;
static int samplesPerFrame;
static SDL_AudioDeviceID dev;
static int channelCount;
static audio_outputs audioOutput = AUDIO_OUTPUT_BOTH;

#define FULL_VOLUME 0x8000

void wiiu_audio_set_output(audio_outputs output)
{
  audioOutput = output;
}

// The sound library belongs to the core which starts it. If another one stops it, a part of it keeps
// running and the console freezes when the program closes. Changing the affinity of a thread doesn't
// always move it right away, so only the main thread, which never leaves its core, opens and closes the
// device. The network thread asks for it and waits.
enum { REQUEST_NONE, REQUEST_OPEN, REQUEST_CLOSE };
static volatile int request;
static OSEvent requestDone;
static SDL_AudioSpec wanted;

// SDL sends the sound to both devices, this decides which of them play it
static void apply_output(void)
{
  AXResult tv = AXSetDeviceVolume(AX_DEVICE_TYPE_TV, 0, audioOutput == AUDIO_OUTPUT_GAMEPAD ? 0 : FULL_VOLUME);
  AXResult gamepad = AXSetDeviceVolume(AX_DEVICE_TYPE_DRC, 0, audioOutput == AUDIO_OUTPUT_TV ? 0 : FULL_VOLUME);
  wiiu_log("Sound output %d, TV: %d, GamePad: %d", audioOutput, (int) tv, (int) gamepad);
}

void wiiu_audio_init(void)
{
  OSInitEvent(&requestDone, FALSE, OS_EVENT_MODE_AUTO);
  SDL_InitSubSystem(SDL_INIT_AUDIO);
}

void wiiu_audio_update(void)
{
  if (request == REQUEST_NONE)
    return;
  OSMemoryBarrier();
  if (request == REQUEST_OPEN) {
    SDL_AudioSpec have;
    dev = SDL_OpenAudioDevice(NULL, 0, &wanted, &have, SDL_AUDIO_ALLOW_FORMAT_CHANGE);
    if (dev == 0) {
      wiiu_log("Failed to open the sound: %s", SDL_GetError());
    } else {
      apply_output();
      SDL_PauseAudioDevice(dev, 0);  // start audio playing.
    }
  } else if (dev != 0) {
    SDL_CloseAudioDevice(dev);
    dev = 0;
    wiiu_log("Sound closed on core %d, still on: %d", (int) OSGetCoreId(), AXIsInit());
  }
  OSMemoryBarrier();
  request = REQUEST_NONE;
  OSSignalEvent(&requestDone);
}

static void ask_main_thread(int what)
{
  // The other core has to see the wanted format before the request
  OSMemoryBarrier();
  request = what;
  OSWaitEvent(&requestDone);
}

// The thread of the sound library is what keeps the console from closing the program
static bool sound_thread_left(void)
{
  OSThreadLink link;
  OSThread *thread = OSGetCurrentThread();
  for (int i = 0; i < 100; i++) {
    OSGetActiveThreadLink(thread, &link);
    if (link.prev == NULL)
      break;
    thread = link.prev;
  }
  for (int i = 0; i < 100 && thread != NULL; i++) {
    const char *name = OSGetThreadName(thread);
    if (name != NULL && strstr(name, "AX IST") != NULL)
      return true;
    OSGetActiveThreadLink(thread, &link);
    thread = link.next;
  }
  return false;
}

void wiiu_audio_fini(void)
{
  SDL_QuitSubSystem(SDL_INIT_AUDIO);
  if (AXIsInit()) {
    wiiu_log("The sound was still on");
    AXQuit();
  }
  wiiu_log("Sound thread left: %d", sound_thread_left());
}

static int sdl_renderer_init(int audioConfiguration, POPUS_MULTISTREAM_CONFIGURATION opusConfig, void* context, int arFlags) {
  int rc;
  decoder = opus_multistream_decoder_create(opusConfig->sampleRate, opusConfig->channelCount, opusConfig->streams, opusConfig->coupledStreams, opusConfig->mapping, &rc);

  channelCount = opusConfig->channelCount;
  samplesPerFrame = opusConfig->samplesPerFrame;
  pcmBuffer = malloc(sizeof(short) * channelCount * samplesPerFrame);
  if (pcmBuffer == NULL)
    return -1;

  SDL_zero(wanted);
  wanted.freq = opusConfig->sampleRate;
  wanted.format = AUDIO_S16LSB;
  wanted.channels = opusConfig->channelCount;
  wanted.samples = 4096;

  ask_main_thread(REQUEST_OPEN);
  if (dev == 0)
    return -1;

  return 0;
}

static void sdl_renderer_cleanup() {
  if (decoder != NULL) {
    opus_multistream_decoder_destroy(decoder);
    decoder = NULL;
  }

  if (pcmBuffer != NULL) {
    free(pcmBuffer);
    pcmBuffer = NULL;
  }

  if (dev != 0)
    ask_main_thread(REQUEST_CLOSE);
}

static void sdl_renderer_decode_and_play_sample(char* data, int length) {
  int decodeLen = opus_multistream_decode(decoder, data, length, pcmBuffer, samplesPerFrame, 0);
  if (decodeLen > 0) {
    SDL_QueueAudio(dev, pcmBuffer, decodeLen * channelCount * sizeof(short));
  } else {
    printf("Opus error from decode: %d\n", decodeLen);
  }
}

AUDIO_RENDERER_CALLBACKS audio_callbacks_wiiu = {
  .init = sdl_renderer_init,
  .cleanup = sdl_renderer_cleanup,
  .decodeAndPlaySample = sdl_renderer_decode_and_play_sample,
  .capabilities = CAPABILITY_SUPPORTS_ARBITRARY_AUDIO_DURATION,
};
