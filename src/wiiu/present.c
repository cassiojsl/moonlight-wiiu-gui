// Shows the image of the interface on the TV and the GamePad
#include "wiiu.h"
#include "ui_canvas.h"

#include <string.h>

#include <gx2/draw.h>
#include <gx2/event.h>
#include <gx2/registers.h>
#include <gx2/utils.h>
#include <gx2r/draw.h>
#include <gx2r/surface.h>
#include <whb/gfx.h>

#include "shaders/font_texture.h"

static WHBGfxShaderGroup shader;
static GX2Texture texture;
static GX2Sampler sampler;

static const float vertices[] __attribute__ ((aligned (GX2_VERTEX_BUFFER_ALIGNMENT))) = {
  -1.0f, -1.0f,  0.0f, 1.0f,
   1.0f, -1.0f,  1.0f, 1.0f,
   1.0f,  1.0f,  1.0f, 0.0f,
  -1.0f,  1.0f,  0.0f, 0.0f,
};

bool wiiu_present_init(void)
{
  if (!WHBGfxLoadGFDShaderGroup(&shader, 0, font_texture_gsh))
    return false;
  WHBGfxInitShaderAttribute(&shader, "in_pos", 0, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32);
  WHBGfxInitShaderAttribute(&shader, "in_texCoord", 0, 8, GX2_ATTRIB_FORMAT_FLOAT_32_32);
  if (!WHBGfxInitFetchShader(&shader))
    return false;

  texture.surface.dim = GX2_SURFACE_DIM_TEXTURE_2D;
  texture.surface.use = GX2_SURFACE_USE_TEXTURE;
  texture.surface.format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8;
  texture.surface.tileMode = GX2_TILE_MODE_LINEAR_ALIGNED;
  texture.surface.depth = 1;
  texture.surface.width = UI_W;
  texture.surface.height = UI_H;
  texture.surface.mipLevels = 1;
  texture.viewNumSlices = 1;
  texture.viewNumMips = 1;
  texture.compMap = GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_G, GX2_SQ_SEL_B, GX2_SQ_SEL_A);
  if (!GX2RCreateSurface(&texture.surface, GX2R_RESOURCE_BIND_TEXTURE | GX2R_RESOURCE_USAGE_CPU_WRITE |
                                           GX2R_RESOURCE_USAGE_GPU_READ))
    return false;
  GX2InitTextureRegs(&texture);

  GX2InitSampler(&sampler, GX2_TEX_CLAMP_MODE_CLAMP, GX2_TEX_XY_FILTER_MODE_LINEAR);
  return true;
}

void wiiu_present_fini(void)
{
  WHBGfxFreeShaderGroup(&shader);
  GX2RDestroySurfaceEx(&texture.surface, GX2R_RESOURCE_BIND_NONE);
}

static void draw(void)
{
  WHBGfxClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  GX2SetFetchShader(&shader.fetchShader);
  GX2SetVertexShader(shader.vertexShader);
  GX2SetPixelShader(shader.pixelShader);
  GX2SetPixelTexture(&texture, 0);
  GX2SetPixelSampler(&sampler, 0);
  GX2SetAttribBuffer(0, sizeof(vertices), 4 * sizeof(float), vertices);
  GX2DrawEx(GX2_PRIMITIVE_MODE_QUADS, 4, 0, 1);
}

void wiiu_present(const uint8_t *rgba, bool changed)
{
  if (changed) {
    // The last image could still be in use
    GX2DrawDone();
    uint8_t *dst = GX2RLockSurfaceEx(&texture.surface, 0, GX2R_RESOURCE_BIND_NONE);
    for (int y = 0; y < UI_H; y++)
      memcpy(dst + y * texture.surface.pitch * 4, rgba + y * UI_W * 4, UI_W * 4);
    GX2RUnlockSurfaceEx(&texture.surface, 0, GX2R_RESOURCE_BIND_NONE);
  }

  WHBGfxBeginRender();
  WHBGfxBeginRenderTV();
  draw();
  WHBGfxFinishRenderTV();
  WHBGfxBeginRenderDRC();
  draw();
  WHBGfxFinishRenderDRC();
  WHBGfxFinishRender();
}
