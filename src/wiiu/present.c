// Shows the image of the interface on the TV and the GamePad
#include "wiiu.h"
#include "ui_screens.h"

#include <string.h>

#include <gx2/draw.h>
#include <gx2/event.h>
#include <gx2/mem.h>
#include <gx2/registers.h>
#include <gx2/utils.h>
#include <gx2r/draw.h>
#include <gx2r/surface.h>
#include <whb/gfx.h>

#include "shaders/font_texture.h"

static WHBGfxShaderGroup shader;
static GX2Texture texture;
static GX2Sampler sampler;

// The images of the sprites, more than can be visible at the same time
#define SPRITE_TEXTURES 24
typedef struct {
  GX2Texture texture;
  bool created;
  // What it shows
  ui_sprite_type_t type;
  uint32_t request;
  int app_id;
  uint32_t used; // the last frame which needed it, 0 for never
} sprite_texture_t;
static sprite_texture_t sprite_textures[SPRITE_TEXTURES];
static uint32_t frame;

typedef struct {
  GX2Texture *texture;
  int first, count; // vertices
  int opacity;
} draw_t;
static draw_t draws[UI_SPRITES_MAX];
static int draw_count;

typedef struct { float x, y, u, v; } vertex_t;
// The first ones are for the whole screen, a sprite needs up to three rects
#define VERTICES_MAX (4 + UI_SPRITES_MAX * 12)
static vertex_t vertices[VERTICES_MAX] __attribute__ ((aligned (GX2_VERTEX_BUFFER_ALIGNMENT))) = {
  {-1.0f, -1.0f, 0.0f, 1.0f},
  { 1.0f, -1.0f, 1.0f, 1.0f},
  { 1.0f,  1.0f, 1.0f, 0.0f},
  {-1.0f,  1.0f, 0.0f, 0.0f},
};
static int vertex_count = 4;

static bool create_texture(GX2Texture *texture, int w, int h)
{
  memset(texture, 0, sizeof(*texture));
  texture->surface.dim = GX2_SURFACE_DIM_TEXTURE_2D;
  texture->surface.use = GX2_SURFACE_USE_TEXTURE;
  texture->surface.format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8;
  texture->surface.tileMode = GX2_TILE_MODE_LINEAR_ALIGNED;
  texture->surface.depth = 1;
  texture->surface.width = w;
  texture->surface.height = h;
  texture->surface.mipLevels = 1;
  texture->viewNumSlices = 1;
  texture->viewNumMips = 1;
  texture->compMap = GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_G, GX2_SQ_SEL_B, GX2_SQ_SEL_A);
  if (!GX2RCreateSurface(&texture->surface, GX2R_RESOURCE_BIND_TEXTURE | GX2R_RESOURCE_USAGE_CPU_WRITE |
                                            GX2R_RESOURCE_USAGE_CPU_READ | GX2R_RESOURCE_USAGE_GPU_READ))
    return false;
  GX2InitTextureRegs(texture);
  return true;
}

bool wiiu_present_init(void)
{
  if (!WHBGfxLoadGFDShaderGroup(&shader, 0, font_texture_gsh))
    return false;
  WHBGfxInitShaderAttribute(&shader, "in_pos", 0, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32);
  WHBGfxInitShaderAttribute(&shader, "in_texCoord", 0, 8, GX2_ATTRIB_FORMAT_FLOAT_32_32);
  if (!WHBGfxInitFetchShader(&shader))
    return false;

  if (!create_texture(&texture, UI_W, UI_H))
    return false;

  GX2InitSampler(&sampler, GX2_TEX_CLAMP_MODE_CLAMP, GX2_TEX_XY_FILTER_MODE_LINEAR);
  return true;
}

void wiiu_present_fini(void)
{
  WHBGfxFreeShaderGroup(&shader);
  GX2RDestroySurfaceEx(&texture.surface, GX2R_RESOURCE_BIND_NONE);
  for (int i = 0; i < SPRITE_TEXTURES; i++) {
    if (sprite_textures[i].created)
      GX2RDestroySurfaceEx(&sprite_textures[i].texture.surface, GX2R_RESOURCE_BIND_NONE);
    sprite_textures[i].created = false;
  }
}

// Draws the image if there is no texture with it yet
static GX2Texture *sprite_texture(const ui_app_t *app, const ui_sprite_t *sprite)
{
  // All frames look the same
  bool is_frame = sprite->type == SPRITE_FRAME;
  uint32_t request = is_frame ? 0 : app->apps_request;
  int app_id = is_frame ? 0 : app->apps[sprite->app].id;
  sprite_texture_t *oldest = &sprite_textures[0];
  for (int i = 0; i < SPRITE_TEXTURES; i++) {
    sprite_texture_t *t = &sprite_textures[i];
    if (t->used != 0 && t->type == sprite->type && t->request == request && t->app_id == app_id) {
      t->used = frame;
      return &t->texture;
    }
    if (t->used < oldest->used)
      oldest = t;
  }
  if (oldest->used == frame)
    return NULL;
  if (!oldest->created && !create_texture(&oldest->texture, UI_SPRITE_W, UI_SPRITE_H))
    return NULL;
  oldest->created = true;

  uint8_t *px = GX2RLockSurfaceEx(&oldest->texture.surface, 0, GX2R_RESOURCE_BIND_NONE);
  if (px == NULL)
    return NULL;
  ui_draw_sprite(app, sprite, px, oldest->texture.surface.pitch);
  GX2RUnlockSurfaceEx(&oldest->texture.surface, 0, GX2R_RESOURCE_BIND_NONE);
  oldest->type = sprite->type;
  oldest->request = request;
  oldest->app_id = app_id;
  oldest->used = frame;
  return &oldest->texture;
}

// A part of a sprite, in pixels of its image without the border
static void add_rect(const ui_sprite_t *sprite, float left, float top, float right, float bottom)
{
  const float corners[4][2] = {{left, bottom}, {right, bottom}, {right, top}, {left, top}};
  for (int i = 0; i < 4; i++) {
    float x = sprite->x + corners[i][0] * sprite->w / COVER_W;
    float y = sprite->y + corners[i][1] * sprite->h / COVER_H;
    vertices[vertex_count++] = (vertex_t){
      x * 2 / UI_W - 1, 1 - y * 2 / UI_H,
      (corners[i][0] + UI_SPRITE_PAD) / UI_SPRITE_W, (corners[i][1] + UI_SPRITE_PAD) / UI_SPRITE_H,
    };
  }
}

static void prepare_sprites(const ui_app_t *app)
{
  ui_sprite_t sprites[UI_SPRITES_MAX];
  int count = ui_sprites(app, sprites);
  frame++;
  draw_count = 0;
  vertex_count = 4;
  for (int i = 0; i < count; i++) {
    const ui_sprite_t *sprite = &sprites[i];
    GX2Texture *image = sprite_texture(app, sprite);
    if (image == NULL)
      continue;
    int first = vertex_count;
    if (sprite->opacity == 255) {
      add_rect(sprite, -UI_SPRITE_PAD, -UI_SPRITE_PAD, COVER_W + UI_SPRITE_PAD, COVER_H + UI_SPRITE_PAD);
    } else {
      // The constant opacity replaces the one of the image, so only use what isn't transparent
      const float c = UI_SPRITE_CORNER;
      add_rect(sprite, c, 0, COVER_W - c, c);
      add_rect(sprite, 0, c, COVER_W, COVER_H - c);
      add_rect(sprite, c, COVER_H - c, COVER_W - c, COVER_H);
    }
    draws[draw_count++] = (draw_t){image, first, vertex_count - first, sprite->opacity};
  }
  GX2Invalidate(GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER, vertices, vertex_count * sizeof(*vertices));
}

static void draw(void)
{
  WHBGfxClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  GX2SetFetchShader(&shader.fetchShader);
  GX2SetVertexShader(shader.vertexShader);
  GX2SetPixelShader(shader.pixelShader);
  GX2SetPixelTexture(&texture, 0);
  GX2SetPixelSampler(&sampler, 0);
  GX2SetAttribBuffer(0, sizeof(vertices), sizeof(*vertices), vertices);
  GX2SetColorControl(GX2_LOGIC_OP_COPY, 0, FALSE, TRUE);
  GX2DrawEx(GX2_PRIMITIVE_MODE_QUADS, 4, 0, 1);

  if (draw_count == 0)
    return;
  GX2SetColorControl(GX2_LOGIC_OP_COPY, 1, FALSE, TRUE);
  for (int i = 0; i < draw_count; i++) {
    const draw_t *d = &draws[i];
    // The colors are already multiplied with alpha
    GX2BlendMode src = GX2_BLEND_MODE_ONE, dst = GX2_BLEND_MODE_INV_SRC_ALPHA;
    if (d->opacity < 255) {
      float opacity = d->opacity / 255.0f;
      GX2SetBlendConstantColor(opacity, opacity, opacity, opacity);
      src = GX2_BLEND_MODE_BLEND_FACTOR;
      dst = GX2_BLEND_MODE_INV_BLEND_FACTOR;
    }
    GX2SetBlendControl(GX2_RENDER_TARGET_0, src, dst, GX2_BLEND_COMBINE_MODE_ADD, FALSE, src, dst,
                       GX2_BLEND_COMBINE_MODE_ADD);
    GX2SetPixelTexture(d->texture, 0);
    GX2DrawEx(GX2_PRIMITIVE_MODE_QUADS, d->count, d->first, 1);
  }
  // The stream doesn't need it
  GX2SetColorControl(GX2_LOGIC_OP_COPY, 0, FALSE, TRUE);
}

void wiiu_present(const ui_app_t *app, int changed_from)
{
  // The last images could still be in use
  GX2DrawDone();
  if (changed_from < UI_H) {
    const uint8_t *rgba = ui_canvas_pixels();
    uint8_t *dst = GX2RLockSurfaceEx(&texture.surface, 0, GX2R_RESOURCE_BIND_NONE);
    for (int y = changed_from; y < UI_H; y++)
      memcpy(dst + y * texture.surface.pitch * 4, rgba + y * UI_W * 4, UI_W * 4);
    GX2RUnlockSurfaceEx(&texture.surface, 0, GX2R_RESOURCE_BIND_NONE);
  }
  prepare_sprites(app);

  WHBGfxBeginRender();
  WHBGfxBeginRenderTV();
  draw();
  WHBGfxFinishRenderTV();
  WHBGfxBeginRenderDRC();
  draw();
  WHBGfxFinishRenderDRC();
  WHBGfxFinishRender();
}
