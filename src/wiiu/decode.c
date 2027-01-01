#include "wiiu.h"
#include "frame_buffers.h"
#include "log.h"

#include <sps.h>

#include <wut.h>
#include <h264/decode.h>
#include <gx2/utils.h>
#include <gx2/mem.h>
#include <coreinit/cache.h>

#include <unistd.h>
#include <stdbool.h>
#include <malloc.h>
#include <stdio.h>
#include <string.h>

// memory requirement for the maximum supported level (level 42)
#define H264_MEM_REQUIREMENT (0x2200000 + 0x3ff + 0x480000)
#define H264_MEM_ALIGNMENT 0x400
#define H264_FRAME_SIZE(w, h) (((w) * (h) * 3) >> 1)
#define H264_FRAME_PITCH(w) (((w) + 0xff) & ~0xff)
#define H264_FRAME_HEIGHT(h) (((h) + 0xf) & ~0xf)
#define H264_MAX_FRAME_SIZE H264_FRAME_SIZE(H264_FRAME_PITCH(2800), 1408)

// A frame which is encoded without the ones before it can be many times larger than the others
#define DECODER_BUFFER_SIZE (1024 * 1024)

yuv_texture_t textures[FRAME_BUFFERS];

static void* decoder;
static char* decodebuffer;

// For the log
static int decoded_frames, failed_frames, large_frames, largest_frame;

static float visibleHeight = 1.0f;

float wiiu_decoder_visible_height(void)
{
  return visibleHeight;
}

static void frame_callback(H264DecodeOutput *output) { }

static void createYUVTextures(GX2Texture* yPlane, GX2Texture* uvPlane, uint32_t width, uint32_t height)
{
  memset(yPlane, 0, sizeof(GX2Texture));
  memset(uvPlane, 0, sizeof(GX2Texture));

  // make sure the height is aligned properly for the output
  height = H264_FRAME_HEIGHT(height);

  // create Y texture
  yPlane->surface.dim = GX2_SURFACE_DIM_TEXTURE_2D;
  yPlane->surface.use = GX2_SURFACE_USE_TEXTURE;
  yPlane->surface.format = GX2_SURFACE_FORMAT_UNORM_R8;
  yPlane->surface.tileMode = GX2_TILE_MODE_LINEAR_ALIGNED;
  yPlane->surface.depth = 1;
  yPlane->surface.width = width;
  yPlane->surface.height = height;
  yPlane->surface.mipLevels = 1;
  yPlane->viewNumSlices = 1;
  yPlane->viewNumMips = 1;
  yPlane->compMap = GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_0, GX2_SQ_SEL_0, GX2_SQ_SEL_1);
  GX2CalcSurfaceSizeAndAlignment(&yPlane->surface);
  GX2InitTextureRegs(yPlane);

  // create UV texture
  uvPlane->surface.dim = GX2_SURFACE_DIM_TEXTURE_2D;
  uvPlane->surface.use = GX2_SURFACE_USE_TEXTURE;
  uvPlane->surface.format = GX2_SURFACE_FORMAT_UNORM_R8_G8;
  uvPlane->surface.tileMode = GX2_TILE_MODE_LINEAR_ALIGNED;
  uvPlane->surface.depth = 1;
  uvPlane->surface.width = width / 2;
  uvPlane->surface.height = height / 2;
  uvPlane->surface.mipLevels = 1;
  uvPlane->viewNumSlices = 1;
  uvPlane->viewNumMips = 1;
  uvPlane->compMap = GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_G, GX2_SQ_SEL_0, GX2_SQ_SEL_1);
  GX2CalcSurfaceSizeAndAlignment(&uvPlane->surface);
  GX2InitTextureRegs(uvPlane);

  yPlane->surface.image = memalign(H264_MEM_ALIGNMENT, H264_FRAME_SIZE(H264_FRAME_PITCH(width), height));
  // Not GX2Invalidate, which sends commands to the GPU. Only the main thread may do that.
  if (yPlane->surface.image != NULL)
    DCFlushRange(yPlane->surface.image, H264_FRAME_SIZE(H264_FRAME_PITCH(width), height));

  uvPlane->surface.image = yPlane->surface.image + yPlane->surface.imageSize;
}

static int wiiu_decoder_setup(int videoFormat, int width, int height, int redrawRate, void* context, int drFlags) {
  if (videoFormat != VIDEO_FORMAT_H264) {
    printf("Invalid video format\n");
    return -1;
  }

  decoder = memalign(H264_MEM_ALIGNMENT, H264_MEM_REQUIREMENT);
  if (decoder == NULL) {
    fprintf(stderr, "Not enough memory\n");
    return -1;
  }

  int res = H264DECCheckMemSegmentation(decoder, H264_MEM_REQUIREMENT);
  if (res != 0) {
    printf("h264_wiiu: Invalid memory segmentation 0x%07X\n", res);
    return -1;
  }

  res = H264DECInitParam(H264_MEM_REQUIREMENT, decoder);
  if (res != 0) {
    printf("h264_wiiu: Error initializing decoder 0x%07X\n", res);
    return -1;
  }

  res = H264DECSetParam_FPTR_OUTPUT(decoder, frame_callback);
  if (res != 0) {
    printf("h264_wiiu: Error setting callback 0x%07X\n", res);
    return -1;
  }

  res = H264DECSetParam_OUTPUT_PER_FRAME(decoder, 1);
  if (res != 0) {
    printf("h264_wiiu: Error setting OUTPUT_PER_FRAME 0x%07X\n", res);
    return -1;
  }

  res = H264DECOpen(decoder);
  if (res != 0) {
    printf("h264_wiiu: Error opening decoder 0x%07X\n", res);
    return -1;
  }

  res = H264DECBegin(decoder);
  if (res != 0) {
    printf("h264_wiiu: Error preparing decoder 0x%07X\n", res);
    return -1;
  }

  for (int i = 0; i < FRAME_BUFFERS; i++) {
    createYUVTextures(&textures[i].yTex, &textures[i].uvTex, width, height);
    if (textures[i].yTex.surface.image == NULL) {
      fprintf(stderr, "Not enough memory\n");
      return -1;
    }

    res = H264DECCheckMemSegmentation(textures[i].yTex.surface.image, H264_FRAME_SIZE(H264_FRAME_PITCH(width), height));
    if (res != 0) {
      printf("h264_wiiu: Invalid texture memory segmentation 0x%07X\n", res);
      return -1;
    }
  }
  wiiu_stats_reset();
  decoded_frames = failed_frames = large_frames = largest_frame = 0;
  visibleHeight = (float) height / H264_FRAME_HEIGHT(height);

  decodebuffer = memalign(H264_MEM_ALIGNMENT, DECODER_BUFFER_SIZE + 64);
  if (decodebuffer == NULL) {
    fprintf(stderr, "Not enough memory\n");
    return -1;
  }

  return 0;
}

static void wiiu_decoder_cleanup() {
  wiiu_log("Decoded %d frames, %d failed, %d too large, largest: %d bytes", decoded_frames, failed_frames,
           large_frames, largest_frame);
  H264DECFlush(decoder);
  H264DECEnd(decoder);
  H264DECClose(decoder);

  free(decoder);
  decoder = NULL;
  free(decodebuffer);
  decodebuffer = NULL;

  for (int i = 0; i < FRAME_BUFFERS; i++) {
    free(textures[i].yTex.surface.image);
    textures[i].yTex.surface.image = NULL;
  }
}

static int wiiu_decoder_submit_decode_unit(PDECODE_UNIT decodeUnit) {
  wiiu_stats_frame(decodeUnit->frameNumber, decodeUnit->fullLength);
  if (decodeUnit->fullLength > largest_frame)
    largest_frame = decodeUnit->fullLength;
  if (decodeUnit->fullLength > DECODER_BUFFER_SIZE) {
    fprintf(stderr, "Video decode buffer too small\n");
    large_frames++;
    // The next frames build upon this one, without a new start they would show errors
    return DR_NEED_IDR;
  }

  PLENTRY entry = decodeUnit->bufferList;
  int length = 0;
  while (entry != NULL) {
    memcpy(decodebuffer+length, entry->data, entry->length);
    length += entry->length;
    entry = entry->next;
  }

  int res = H264DECSetBitstream(decoder, decodebuffer, length, 0);
  if (res != 0) {
    printf("h264_wiiu: Error setting bitstream 0x%07X\n", res);
    failed_frames++;
    return DR_NEED_IDR;
  }

  yuv_texture_t *tex = wiiu_stream_next_frame();

  res = H264DECExecute(decoder, tex->yTex.surface.image);
  if ((res & ~0xff) != 0) {
    printf("h264_wiiu: Error decoding frame 0x%07X\n", res);
    failed_frames++;
    return DR_NEED_IDR;
  }

  decoded_frames++;
  wiiu_stream_add_frame(tex);

  return DR_OK;
}

DECODER_RENDERER_CALLBACKS decoder_callbacks_wiiu = {
  .setup = wiiu_decoder_setup,
  .cleanup = wiiu_decoder_cleanup,
  .submitDecodeUnit = wiiu_decoder_submit_decode_unit,
  .capabilities = 0,
};
