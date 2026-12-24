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
#include <coreinit/thread.h>
#include <sndcore2/device.h>

#include <stdio.h>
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

// SDL sends the sound to both devices, this decides which of them play it
static void apply_output(void)
{
  // The sound library belongs to this core, see sdl_renderer_cleanup
  OSThread *thread = OSGetCurrentThread();
  uint32_t affinity = OSGetThreadAffinity(thread);
  OSSetThreadAffinity(thread, OS_THREAD_ATTRIB_AFFINITY_CPU1);
  AXResult tv = AXSetDeviceVolume(AX_DEVICE_TYPE_TV, 0, audioOutput == AUDIO_OUTPUT_GAMEPAD ? 0 : FULL_VOLUME);
  AXResult gamepad = AXSetDeviceVolume(AX_DEVICE_TYPE_DRC, 0, audioOutput == AUDIO_OUTPUT_TV ? 0 : FULL_VOLUME);
  OSSetThreadAffinity(thread, affinity);
  wiiu_log("Sound output %d, TV: %d, GamePad: %d", audioOutput, (int) tv, (int) gamepad);
}

static int sdl_renderer_init(int audioConfiguration, POPUS_MULTISTREAM_CONFIGURATION opusConfig, void* context, int arFlags) {
  int rc;
  decoder = opus_multistream_decoder_create(opusConfig->sampleRate, opusConfig->channelCount, opusConfig->streams, opusConfig->coupledStreams, opusConfig->mapping, &rc);

  channelCount = opusConfig->channelCount;
  samplesPerFrame = opusConfig->samplesPerFrame;
  pcmBuffer = malloc(sizeof(short) * channelCount * samplesPerFrame);
  if (pcmBuffer == NULL)
    return -1;

  SDL_AudioSpec want, have;
  SDL_zero(want);
  want.freq = opusConfig->sampleRate;
  want.format = AUDIO_S16LSB;
  want.channels = opusConfig->channelCount;
  want.samples = 4096;

  dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, SDL_AUDIO_ALLOW_FORMAT_CHANGE);
  if (dev == 0) {
    printf("Failed to open audio: %s\n", SDL_GetError());
    return -1;
  } else {
    apply_output();
    SDL_PauseAudioDevice(dev, 0);  // start audio playing.
  }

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

  if (dev != 0) {
    // SDL opens the device on this core but doesn't take care of it when closing.
    // Closing it on another one can freeze the console.
    OSThread *thread = OSGetCurrentThread();
    uint32_t affinity = OSGetThreadAffinity(thread);
    OSSetThreadAffinity(thread, OS_THREAD_ATTRIB_AFFINITY_CPU1);
    SDL_CloseAudioDevice(dev);
    OSSetThreadAffinity(thread, affinity);
    dev = 0;
  }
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
