// banjo-nx (2026-10-21, internal resolution, the user's request: 648p handheld, 900p docked, the HUD at the display's
// resolution; sa2-nx and Peggle 2 switch their resolution by the console's mode too).
//
// An emulator trace of a gameplay frame: the 3D scene into a 1280x720 target, depth of field into a second one, the bloom
// chain, the final composite (pixel shader 981A6A58F2ABFA42) into that second target, then the HUD over it (alpha-blended
// quads without the depth or stencil test) and its resolve to the front buffer. Every target of the frame is drawn at the
// internal resolution (surfaces.cpp, LatchResolutionScaleLocked; the post-processing buffers and shadow maps keep the
// console's sizes); right after the composite and SMAA (render/smaa.cpp) one full-screen pass scales the composite's
// target into its UI target at the display's resolution (shaders/host/ui_upscale_ps.hlsl: bilinear, one sample a pixel,
// the user's choice in every config; ui_upscale_bicubic_ps.hlsl with banjo_renut_upscale_filter 1), and the rest of the
// frame's lookups of that target answer the UI target
// (RedirectToUiSurfaceLocked): the HUD, its clears and the resolve to the front buffer, which the present shows as it is.
// Recorded like render/smaa.cpp: the utility layout, its bindless tables and push block.
#include "renut_engine/gpu/render/ui_scale.h"

#include <memory>
#include <unordered_map>

#include <plume_render_interface.h>

#include "renut_engine/gpu/backend/backend.h"
#include "renut_engine/gpu/backend/gpu_profile.h"
#include "renut_engine/gpu/backend/video.h"
#include "renut_engine/gpu/banjo_renut_tuning.h"
#include "renut_engine/gpu/log.h"
#include "renut_engine/gpu/render/surfaces.h"
#include "renut_engine/gpu/render/textures.h"  // f3-nx: F3SceneDepthHandoffLocked

#include "host_shaders/smaa_vs.spirv.h"
#include "host_shaders/f3_fsr1_easu_ps.spirv.h"
#include "host_shaders/ui_depth_upscale_ps.spirv.h"
#include "host_shaders/ui_upscale_bicubic_ps.spirv.h"
#include "host_shaders/ui_upscale_ps.spirv.h"
#if defined(PLUME_DEKO3D)
#include "host_shaders/f3_fsr1_easu_ps.deko3d.h"
#include "host_shaders/smaa_vs.deko3d.h"
#include "host_shaders/ui_depth_upscale_ps.deko3d.h"
#include "host_shaders/ui_upscale_bicubic_ps.deko3d.h"
#include "host_shaders/ui_upscale_ps.deko3d.h"
#endif
#if defined(_WIN32)
#include "host_shaders/f3_fsr1_easu_ps.dxil.h"
#include "host_shaders/smaa_vs.dxil.h"
#include "host_shaders/ui_depth_upscale_ps.dxil.h"
#include "host_shaders/ui_upscale_bicubic_ps.dxil.h"
#include "host_shaders/ui_upscale_ps.dxil.h"
#endif

namespace renut::gpu {
// render/draw.cpp (banjo-nx 2026-11-24): a resolve left in the target's image, settled as at a whole clear.
void HandOverBeforeWholeWriteLocked(HostSurface *surface);
namespace {

struct UiScalePass {
  bool failed = false;  // a shader could not be made: the HUD stays at the internal resolution
  bool fsr_failed = false;
  std::unique_ptr<plume::RenderShader> vs, ps[3];  // bilinear, bicubic, FSR 1 EASU
  std::unordered_map<uint32_t, std::unique_ptr<plume::RenderPipeline>> pipelines;  // by the target's format and filter
  // The UI target's framebuffer, for the surface and generation it was made for.
  const HostSurface *target = nullptr;
  uint64_t target_generation = 0;
  std::unique_ptr<plume::RenderFramebuffer> framebuffer;
  // The depth pass (UiDepthAfterCompositeLocked): its shader, pipelines by the depth format, framebuffer.
  std::unique_ptr<plume::RenderShader> depth_ps;
  std::unordered_map<uint32_t, std::unique_ptr<plume::RenderPipeline>> depth_pipelines;
  const HostSurface *depth_target = nullptr;
  uint64_t depth_generation = 0;
  std::unique_ptr<plume::RenderFramebuffer> depth_framebuffer;
  bool depth_failed = false;
};
UiScalePass g_pass;
constexpr uint32_t kFsr1Filter = 2;

plume::RenderPipeline *Pipeline(VideoState &s, plume::RenderFormat format, uint32_t filter) {
  UiScalePass &p = g_pass;
  if (!p.vs)
    p.vs = CreateHostShader(s.device.get(), RENUT_HOST_SHADER(smaa_vs), "smaa_vs");
  if (!p.ps[filter]) {
    if (filter == kFsr1Filter)
      p.ps[filter] = CreateHostShader(s.device.get(), RENUT_HOST_SHADER(f3_fsr1_easu_ps), "f3_fsr1_easu_ps");
    else if (filter == 1)
      p.ps[filter] = CreateHostShader(s.device.get(), RENUT_HOST_SHADER(ui_upscale_bicubic_ps), "ui_upscale_bicubic_ps");
    else
      p.ps[filter] = CreateHostShader(s.device.get(), RENUT_HOST_SHADER(ui_upscale_ps), "ui_upscale_ps");
  }
  const auto mark_failed = [&] {
    if (filter == kFsr1Filter) {
      p.fsr_failed = true;
      RGPU_WARN("[f3] FSR 1 UI upscale unavailable; falling back to configured filter");
    } else {
      p.failed = true;
      RGPU_WARN("[renut] the upscale's shaders could not be made: the HUD stays at the internal resolution");
    }
  };
  if (!p.vs || !p.ps[filter]) {
    mark_failed();
    return nullptr;
  }
  auto &pipeline = p.pipelines[uint32_t(format) << 2 | filter];
  if (!pipeline) {
    plume::RenderGraphicsPipelineDesc desc;
    desc.pipelineLayout = s.utility_layout.get();
    desc.vertexShader = p.vs.get();
    desc.pixelShader = p.ps[filter].get();
    desc.primitiveTopology = plume::RenderPrimitiveTopology::TRIANGLE_LIST;
    desc.cullMode = plume::RenderCullMode::NONE;
    desc.renderTargetCount = 1;
    desc.renderTargetFormat[0] = format;
    desc.renderTargetBlend[0] = plume::RenderBlendDesc::Copy();
    desc.depthTargetFormat = plume::RenderFormat::UNKNOWN;
    pipeline = s.device->createGraphicsPipeline(desc);
    if (!pipeline) {
      mark_failed();
      return nullptr;
    }
    pipeline->setName(filter == kFsr1Filter ? "f3 FSR 1 UI upscale" : "renut UI upscale");
  }
  return pipeline.get();
}

// f3-nx (2026-12-07, from FNV-NX 0f67b787): the depth test of the pass a parameter (F3SceneDepthHandoffLocked's GREATER).
plume::RenderPipeline *DepthPipeline(VideoState &s, plume::RenderFormat format,
                                     plume::RenderComparisonFunction compare = plume::RenderComparisonFunction::ALWAYS) {
  UiScalePass &p = g_pass;
  if (!p.depth_ps) {
    if (!p.vs)
      p.vs = CreateHostShader(s.device.get(), RENUT_HOST_SHADER(smaa_vs), "smaa_vs");
    p.depth_ps = CreateHostShader(s.device.get(), RENUT_HOST_SHADER(ui_depth_upscale_ps), "ui_depth_upscale_ps");
    if (!p.vs || !p.depth_ps) {
      p.depth_failed = true;
      RGPU_WARN("[renut] the UI depth pass's shaders could not be made");
      return nullptr;
    }
  }
  auto &pipeline = p.depth_pipelines[uint32_t(format) << 8 | uint32_t(compare)];
  if (!pipeline) {
    plume::RenderGraphicsPipelineDesc desc;
    desc.pipelineLayout = s.utility_layout.get();
    desc.vertexShader = p.vs.get();
    desc.pixelShader = p.depth_ps.get();
    desc.primitiveTopology = plume::RenderPrimitiveTopology::TRIANGLE_LIST;
    desc.cullMode = plume::RenderCullMode::NONE;
    desc.renderTargetCount = 0;
    desc.depthTargetFormat = format;
    desc.depthEnabled = true;
    desc.depthWriteEnabled = true;
    desc.depthFunction = compare;
    pipeline = s.device->createGraphicsPipeline(desc);
    if (!pipeline) {
      p.depth_failed = true;
      RGPU_WARN("[renut] the UI depth pass's pipeline could not be made");
      return nullptr;
    }
    pipeline->setName("renut UI depth upscale");
  }
  return pipeline.get();
}

// f3-nx (2026-12-07, from FNV-NX 0f67b787): a framebuffer over the face/hair pass's depth target.
struct F3DepthHandoffPass {
  const HostSurface *target = nullptr;
  uint64_t generation = 0;
  std::unique_ptr<plume::RenderFramebuffer> framebuffer;
};
F3DepthHandoffPass g_f3_depth_handoff;

}  // namespace

// f3-nx (2026-12-07, ported from FNV-NX's FnvSceneDepthHandoffLocked, 0f67b787; the same engine and the same face/hair
// pixel shader 55A3AF77DD65ABE1 in both games): the scene pass leaves its depth in a 1280x720 resolve; the pass after the
// composite binds a new depth target which on the host starts at 0 (far, reversed Z), where on the Xenos the EDRAM still
// held the scene's depth: the hair passed where the face should have rejected it (hair over the eyes, foliage over
// windows in FNV). Fill the target from the resolve once, with the UI depth pass's nearest-texel shader: ALWAYS at the
// pass's own initialisation draw, else GREATER (keeps nearer depth the pass wrote). Stencil untouched.
bool F3SceneDepthHandoffLocked(HostTexture *source, HostSurface *target, bool initializing) {
  VideoState &s = State();
  if (g_pass.depth_failed || !source || !source->texture || source->slot == kInvalidDescriptor || !target ||
      !target->depth || !target->texture || !s.command_list)
    return false;
  const auto compare = initializing ? plume::RenderComparisonFunction::ALWAYS : plume::RenderComparisonFunction::GREATER;
  plume::RenderPipeline *pipeline = DepthPipeline(s, target->format, compare);
  if (!pipeline)
    return false;
  const uint32_t width = source->scale.Size(source->width);
  const uint32_t height = source->scale.Size(source->height);
  if (width > source->alloc_width || height > source->alloc_height)
    return false;
  if (g_f3_depth_handoff.target != target || g_f3_depth_handoff.generation != target->generation ||
      !g_f3_depth_handoff.framebuffer) {
    g_f3_depth_handoff.framebuffer =
        s.device->createFramebuffer(plume::RenderFramebufferDesc(nullptr, 0, target->texture.get()));
    g_f3_depth_handoff.target = target;
    g_f3_depth_handoff.generation = target->generation;
    if (!g_f3_depth_handoff.framebuffer)
      return false;
  }
  plume::RenderCommandList *cmd = s.command_list;
  plume::RenderTextureBarrier barriers[2];
  uint32_t count = 0;
  if (source->layout != plume::RenderTextureLayout::SHADER_READ) {
    barriers[count++] = plume::RenderTextureBarrier(source->texture.get(), plume::RenderTextureLayout::SHADER_READ);
    source->layout = plume::RenderTextureLayout::SHADER_READ;
  }
  if (target->layout != plume::RenderTextureLayout::DEPTH_WRITE) {
    barriers[count++] = plume::RenderTextureBarrier(target->texture.get(), plume::RenderTextureLayout::DEPTH_WRITE);
    target->layout = plume::RenderTextureLayout::DEPTH_WRITE;
  }
  if (count)
    cmd->barriers(plume::RenderBarrierStage::GRAPHICS, nullptr, 0, barriers, count);
  UtilityPush push{};
  push.scale[0] = 1.0f / float(width);
  push.scale[1] = 1.0f / float(height);
  push.translate[0] = float(width);
  push.translate[1] = float(height);
  push.texture_index = source->slot;
  push.sampler_index = kPointClampSamplerSlot;
  cmd->setGraphicsPipelineLayout(s.utility_layout.get());
  cmd->setGraphicsDescriptorSet(s.texture_set.get(), 0);
  cmd->setGraphicsDescriptorSet(s.sampler_set.get(), 1);
  cmd->setFramebuffer(g_f3_depth_handoff.framebuffer.get());
  // f3-nx: clear stencil to 0 on the post-composite depth target's per-frame initialisation draw.
  // The game never clears BA93B770's stencil (on Xenos it inherited the cleared scene EDRAM stencil),
  // and the water surface shader tests (stencil & 1) != 1; stale/recycled stencil bits punch vertical holes in water.
  if (initializing && plume::RenderFormatIsStencil(target->format))
    cmd->clearDepthStencil(false, true, 0.0f, 0);
  cmd->setViewports(plume::RenderViewport(0.0f, 0.0f, float(width), float(height)));
  cmd->setScissors(plume::RenderRect(0, 0, int32_t(width), int32_t(height)));
  cmd->setPipeline(pipeline);
  cmd->setGraphicsPushConstants(0, &push, 0, sizeof(push));
  cmd->drawInstanced(3, 1, 0, 0);
  ++target->writes;
  target->write_seq = ++g_surface_write_seq;
  return true;
}

// ssasr-nx (2026-12-01, ssasr_ui_depth_partial; A/B 319): the pass, in parts. 'begin': the frame's first (the UI target's
// stencil cleared, the rest of the frame's lookups redirected to it). 'rects' / 'rect_count': the parts of the UI target
// (host pixels) to fill from the scene's depth; rects null: all of it. Each pixel is the same nearest texel whichever
// part writes it.
HostSurface *UiDepthPassLocked(HostSurface *depth, bool begin, const plume::RenderRect *rects, uint32_t rect_count);

HostSurface *UiDepthAfterCompositeLocked(HostSurface *depth) {
  return UiDepthPassLocked(depth, true, nullptr, 0);
}

// ssasr-nx (2026-12-01, ssasr_cascade_layers): the same pass one to one: 'fb' (a depth target of 'depth_format', w x h)
// takes the float texture in 'source_slot' (the same size) as its depth, texel for texel.
bool UiDepthCopyLocked(plume::RenderFramebuffer *fb, plume::RenderFormat depth_format, uint32_t source_slot, uint32_t w,
                       uint32_t h) {
  VideoState &s = State();
  if (!fb || source_slot == kInvalidDescriptor || !s.command_list)
    return false;
  plume::RenderPipeline *pipeline = DepthPipeline(s, depth_format);
  if (!pipeline)
    return false;
  plume::RenderCommandList *cmd = s.command_list;
  UtilityPush push{};
  push.scale[0] = 1.0f / float(w);
  push.scale[1] = 1.0f / float(h);
  push.translate[0] = float(w);
  push.translate[1] = float(h);
  push.texture_index = source_slot;
  push.sampler_index = kPointClampSamplerSlot;
  cmd->setGraphicsPipelineLayout(s.utility_layout.get());
  cmd->setGraphicsDescriptorSet(s.texture_set.get(), 0);
  cmd->setGraphicsDescriptorSet(s.sampler_set.get(), 1);
  cmd->setFramebuffer(fb);
  cmd->setViewports(plume::RenderViewport(0.0f, 0.0f, float(w), float(h)));
  cmd->setScissors(plume::RenderRect(0, 0, int32_t(w), int32_t(h)));
  cmd->setPipeline(pipeline);
  cmd->setGraphicsPushConstants(0, &push, 0, sizeof(push));
  cmd->drawInstanced(3, 1, 0, 0);
  return true;
}

HostSurface *UiDepthPassLocked(HostSurface *depth, bool begin, const plume::RenderRect *rects, uint32_t rect_count) {
  VideoState &s = State();
  UiScalePass &p = g_pass;
  if (p.depth_failed || !UiRedirectedLocked() || !depth || !depth->depth || !depth->texture ||
      depth->samples != plume::RenderSampleCount::COUNT_1 || depth->scale == UiScale() || !s.command_list)
    return nullptr;
  plume::RenderPipeline *pipeline = DepthPipeline(s, depth->format);
  if (!pipeline)
    return nullptr;
  HostSurface *ui = UiDepthSurfaceLocked(depth);
  const uint32_t source_slot = SurfaceSampleSlotLocked(depth);
  if (!ui || source_slot == kInvalidDescriptor)
    return nullptr;
  if (p.depth_target != ui || p.depth_generation != ui->generation || !p.depth_framebuffer) {
    p.depth_framebuffer = s.device->createFramebuffer(plume::RenderFramebufferDesc(nullptr, 0, ui->texture.get()));
    p.depth_target = ui;
    p.depth_generation = ui->generation;
    if (!p.depth_framebuffer)
      return nullptr;
  }
  static const uint32_t kLabel = gpu_profile::Label("UI depth upscale");
  gpu_profile::Mark(s, kLabel);
  plume::RenderCommandList *cmd = s.command_list;
  plume::RenderTextureBarrier barriers[2];
  uint32_t count = 0;
  if (depth->layout != plume::RenderTextureLayout::SHADER_READ) {
    barriers[count++] = plume::RenderTextureBarrier(depth->texture.get(), plume::RenderTextureLayout::SHADER_READ);
    depth->layout = plume::RenderTextureLayout::SHADER_READ;
  }
  if (ui->layout != plume::RenderTextureLayout::DEPTH_WRITE) {
    barriers[count++] = plume::RenderTextureBarrier(ui->texture.get(), plume::RenderTextureLayout::DEPTH_WRITE);
    ui->layout = plume::RenderTextureLayout::DEPTH_WRITE;
  }
  if (count)
    cmd->barriers(plume::RenderBarrierStage::GRAPHICS, nullptr, 0, barriers, count);
  const uint32_t source_width = depth->scale.Size(depth->width);
  const uint32_t source_height = depth->scale.Size(depth->height);
  const uint32_t width = ui->scale.Size(ui->width);
  const uint32_t height = ui->scale.Size(ui->height);
  UtilityPush push{};
  push.scale[0] = 1.0f / float(source_width);
  push.scale[1] = 1.0f / float(source_height);
  push.translate[0] = float(source_width);
  push.translate[1] = float(source_height);
  push.texture_index = source_slot;
  push.sampler_index = kPointClampSamplerSlot;
  cmd->setGraphicsPipelineLayout(s.utility_layout.get());
  cmd->setGraphicsDescriptorSet(s.texture_set.get(), 0);
  cmd->setGraphicsDescriptorSet(s.sampler_set.get(), 1);
  cmd->setFramebuffer(p.depth_framebuffer.get());
  // The stencil is not the scene's (a shader cannot write it): 0, as cleared.
  if (begin && plume::RenderFormatIsStencil(ui->format))
    cmd->clearDepthStencil(false, true, 0.0f, 0);
  cmd->setViewports(plume::RenderViewport(0.0f, 0.0f, float(width), float(height)));
  cmd->setPipeline(pipeline);
  cmd->setGraphicsPushConstants(0, &push, 0, sizeof(push));
  if (!rects) {
    cmd->setScissors(plume::RenderRect(0, 0, int32_t(width), int32_t(height)));
    cmd->drawInstanced(3, 1, 0, 0);
  }
  for (uint32_t i = 0; rects && i < rect_count; ++i) {  // ssasr-nx (2026-12-01, ssasr_ui_depth_partial)
    cmd->setScissors(rects[i]);
    cmd->drawInstanced(3, 1, 0, 0);
  }
  ++ui->writes;
  ui->write_seq = ++g_surface_write_seq;  // blur-nx (2026-11-18): written whole now (as the colour pass below)
  if (begin) {
    RedirectDepthToUiLocked();
    banjo::renut_gpu::CountUiDepth(true);
  }
  return ui;
}

bool UiScaleAfterCompositeLocked(HostSurface *surface) {
  NoteCompositeLocked();
  VideoState &s = State();
  if (g_pass.failed || !surface || surface->depth || !surface->texture ||
      surface->samples != plume::RenderSampleCount::COUNT_1 || surface->scale == UiScale() || UiRedirectedLocked() ||
      !s.command_list) {
    if (surface && surface->scale == UiScale())
      banjo::renut_gpu::CountUiUpscale(false);
    return false;
  }
  HostSurface *ui = UiSurfaceLocked(surface);
  const uint32_t source_slot = SurfaceSampleSlotLocked(surface);
  if (!ui || source_slot == kInvalidDescriptor)
    return false;
  const uint32_t source_width = surface->scale.Size(surface->width);
  const uint32_t source_height = surface->scale.Size(surface->height);
  const uint32_t width = ui->scale.Size(ui->width);
  const uint32_t height = ui->scale.Size(ui->height);
  const uint32_t fallback = banjo::renut_gpu::UpscaleFilter() ? 1u : 0u;
  uint32_t filter = banjo::renut_gpu::Fsr1On() && !g_pass.fsr_failed &&
                            source_width < width && source_height < height ? kFsr1Filter : fallback;
  plume::RenderPipeline *pipeline = Pipeline(s, surface->format, filter);
  if (!pipeline && filter == kFsr1Filter) {
    filter = fallback;
    pipeline = Pipeline(s, surface->format, filter);
  }
  if (!pipeline)
    return false;
  // banjo-nx (2026-11-24, banjo_renut_ui_scale_handover): the pass writes every pixel of the UI target, so a resolve
  // left in its image (the front buffer) takes that image first, as at a whole clear. Before the framebuffer's check:
  // the target then has another image (and generation).
  HandOverBeforeWholeWriteLocked(ui);
  UiScalePass &p = g_pass;
  if (p.target != ui || p.target_generation != ui->generation || !p.framebuffer) {
    const plume::RenderTexture *colors[1] = {ui->texture.get()};
    p.framebuffer = s.device->createFramebuffer(plume::RenderFramebufferDesc(colors, 1, nullptr));
    p.target = ui;
    p.target_generation = ui->generation;
    if (!p.framebuffer)
      return false;
  }
  static const uint32_t kLabel = gpu_profile::Label("UI upscale");
  static const uint32_t kFsrLabel = gpu_profile::Label("FSR 1 scene upscale");
  gpu_profile::Mark(s, filter == kFsr1Filter ? kFsrLabel : kLabel);
  plume::RenderCommandList *cmd = s.command_list;
  // One barrier for both (plume's deko3d back end merges a call's transitions). The UI target is not cleared: the pass
  // writes every pixel, without blending and with the whole write mask (a partial one would read the target back).
  plume::RenderTextureBarrier barriers[2];
  uint32_t count = 0;
  if (surface->layout != plume::RenderTextureLayout::SHADER_READ) {
    barriers[count++] = plume::RenderTextureBarrier(surface->texture.get(), plume::RenderTextureLayout::SHADER_READ);
    surface->layout = plume::RenderTextureLayout::SHADER_READ;
  }
  if (ui->layout != plume::RenderTextureLayout::COLOR_WRITE) {
    barriers[count++] = plume::RenderTextureBarrier(ui->texture.get(), plume::RenderTextureLayout::COLOR_WRITE);
    ui->layout = plume::RenderTextureLayout::COLOR_WRITE;
  }
  if (count)
    cmd->barriers(plume::RenderBarrierStage::GRAPHICS, nullptr, 0, barriers, count);

  UtilityPush push{};
  push.scale[0] = 1.0f / float(source_width);
  push.scale[1] = 1.0f / float(source_height);
  if (filter == kFsr1Filter) {
    // Precompute FsrEasuCon ratios on CPU to avoid 4 FP divisions per fragment.
    push.translate[0] = float(source_width) / float(width);
    push.translate[1] = float(source_height) / float(height);
    push.param0 = 0.5f * push.translate[0] - 0.5f;
    push.param1 = 0.5f * push.translate[1] - 0.5f;
  } else {
    push.translate[0] = float(source_width);
    push.translate[1] = float(source_height);
    push.param0 = float(width);
    push.param1 = float(height);
  }
  push.texture_index = source_slot;
  push.sampler_index = kLinearClampSamplerSlot;
  cmd->setGraphicsPipelineLayout(s.utility_layout.get());
  cmd->setGraphicsDescriptorSet(s.texture_set.get(), 0);
  cmd->setGraphicsDescriptorSet(s.sampler_set.get(), 1);
  cmd->setFramebuffer(p.framebuffer.get());
  cmd->setViewports(plume::RenderViewport(0.0f, 0.0f, float(width), float(height)));
  cmd->setScissors(plume::RenderRect(0, 0, int32_t(width), int32_t(height)));
  cmd->setPipeline(pipeline);
  cmd->setGraphicsPushConstants(0, &push, 0, sizeof(push));
  cmd->drawInstanced(3, 1, 0, 0);

  ++ui->writes;  // banjo_renut_resolve_skip: the target changed
  // blur-nx (2026-11-18, the band at the top of the race at any internal height but the display's): the pass writes the
  // whole UI target, so it is written now, after every other view of its EDRAM. Without this its write_seq stayed at the
  // last frame's HUD, and the HUD's first blended draw (InheritEdramBeforeDrawLocked, blur_renut_edram_inherit) took the
  // post-processing buffers drawn over the same tiles earlier in the frame (1024x512, 512x256, 320x180 at base 000; at
  // the console's scale, as the UI target is in handheld mode) over its top rows. On the console the composite is the
  // newest write there. At the display's height no UI target is used, so 720 showed nothing.
  ui->write_seq = ++g_surface_write_seq;
  g_blur_color_write_last = ui->write_seq;
  ui->blur_inherit_checked = g_blur_color_write_last;
  RedirectToUiSurfaceLocked();
  banjo::renut_gpu::CountUiUpscale(true);
  return true;
}

}  // namespace renut::gpu
