# Plan: SSR, GI and better shadows for Mobile and Compatibility

Status: plan only, nothing built yet.

## What exists today

Compatibility (GLES3), by the previous agent (commits d8ece5155 and 7e751346d):

- **SSR** (`drivers/gles3/effects/ssr.*`, `shaders/effects/ssr.glsl`): fragment-only linear ray march at half resolution, run before the tonemap post pass. Uses the Environment SSR properties (max steps, fade in/out, depth tolerance). A half-resolution normal+roughness prepass is drawn from the opaque list (`PASS_MODE_NORMAL_ROUGHNESS`). Roughness only scales strength and ray range.
- **SSIL** (`effects/ssil.*`): one-bounce hemisphere gather over the lit color buffer, filtered by depth and normal, reusing the SSR prepass. Composited in `post.glsl`.
- **Gaps:**
  - SSR has no roughness blur and no hierarchical depth, so it is noisy or short-range.
  - It reflects only what is on screen, with no fallback to reflection probes or sky, so there are visible holes.
  - Single view only (no XR), perspective only.
  - SSIL has no temporal accumulation and no blur, so it is noisy at low sample counts.
  - Not verified on a device.

Mobile (Vulkan RD): no SSR, SSAO, SSIL, SDFGI or VoxelGI. It has shadow-quality settings, lightmaps and reflection probes. Froxel volumetric fog was added in 5de53b38b.

## Constraints that shape the design

- Compatibility is GLES 3.0: no compute, so everything is fragment passes. Reading depth needs a separate depth texture, and the prepass already exists.
- Mobile targets tile GPUs. Sampling the depth or color buffer in the middle of the main pass is not possible, so screen-space effects need a depth+normal prepass and a post pass. This costs bandwidth, so every effect must be opt-in, half resolution and scalable.
- Features must be driven from the existing `Environment` and `Light3D` properties, so scenes stay portable with Forward+.

## Phase 1 - Shared screen-space infrastructure (both renderers)

1. A half-resolution **depth + normal + roughness prepass** as the single source for SSR, SSIL and contact shadows.
2. **Hi-Z depth pyramid** (max or min mips) built with fragment downsample passes in Compatibility and with compute or fragment passes in Mobile.
3. **Temporal accumulation helper**: history buffer, camera-motion reprojection from depth, neighborhood clamp. Needs a motion vector or reprojection from depth only, which is cheaper than velocity buffers.
4. A joint **bilateral blur** (depth and normal aware), shared by SSIL, SSR roughness and soft contact shadows.

## Phase 2 - SSR

- Compatibility: replace the linear march with a Hi-Z march (fewer steps, longer range). Add roughness-based blur from the color mip chain, using the already generated scene mips. Fall back to the sky or reflection probe where the ray misses, instead of fading to nothing. Temporal accumulation with per-pixel jitter.
- Mobile: port the same shader to the RD post pass and expose it through the existing `ssr_enabled` Environment properties. Remove the "SSR only in Forward+/Compatibility" warning in `environment_storage.cpp` once it works.
- Quality tiers: half or quarter resolution, step count, and probe fallback on or off.

## Phase 3 - "Some type of GI"

Options, cheapest first:

1. **SSIL improvements** (Compatibility, then Mobile): temporal accumulation and bilateral blur, plus an ambient-occlusion term, for dependable indirect shading from on-screen light. Cheap and works with dynamic scenes, but it is screen-space only, so off-screen lights contribute nothing.
2. **Lightmaps and probes polish**: make sure LightmapGI (baked, free at runtime) and reflection probes work well in Compatibility and Mobile, with better handling of dynamic objects (probe-style sampling of the lightmap for them). Best quality per cost on phones.
3. **Voxel/probe GI** (larger): a light-propagation or irradiance-probe grid updated incrementally. Mobile could do it with compute. Compatibility has no compute, so it would need fragment passes over a 3D atlas. This is a research item and should only be started once 1 and 2 are solid.

Recommendation: 1 then 2 now, and decide on 3 after measuring.

## Phase 4 - Better shadows

- **Screen-space contact shadows** for directional and positional lights (Forward+ already has them since upstream 0e9cd26cf): port the march into Mobile and Compatibility scene shaders, using the shared depth prepass. This is the highest-value, lowest-cost change for thin detail.
- **Soft shadows**: add PCSS-style penumbra, or at least a wider, better-distributed PCF kernel with a rotated or blue-noise pattern, in the Compatibility scene shader. Mobile already has quality tiers, so extend them.
- **Cascades**: blend between directional splits, stabilize cascades against camera shimmer, and tighten split fitting. Consider fewer, better-fitted splits on Compatibility.
- **Shadow bias and acne**: slope-scaled and normal-offset bias parity between the renderers.
- Optional later: cached or static shadows for distant cascades to save time on phones.

## Suggested order and sizing

| Step | Work | Size |
|---|---|---|
| 1 | Hi-Z pyramid and bilateral blur (Compatibility) | M |
| 2 | Contact shadows in Compatibility and Mobile | M |
| 3 | SSR upgrade in Compatibility (Hi-Z, blur, probe fallback, temporal) | L |
| 4 | SSIL temporal and blur | M |
| 5 | SSR and SSIL in Mobile | L |
| 6 | Soft shadow and cascade improvements | M |
| 7 | LightmapGI and probe polish, then decide on dynamic GI | M to L |

## Risks

- No GPU in the build environment, so every step is verified only by CI compile and by the user testing on a device. Keep each step small and behind its Environment/quality toggle.
- Mobile tile-GPU bandwidth, and the extra prepass, could erase the performance win: measure before enabling by default.
- XR/multiview is not handled by the Compatibility effects.

## Mobile renderer: SSAO and SSR (implemented)

Both effects are opt-in through the Environment (`ssao_enabled`, `ssr_enabled`) and cost nothing when off.

- When either is on, Mobile renders an extra opaque prepass (`PASS_MODE_DEPTH_NORMAL_ROUGHNESS_SSFX`, shader version
  `SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS`) into the regular depth texture plus an RGBA8 view-space
  normal + roughness target (same encoding the shared `SSEffects` code reads, minus the best-fit normal packing).
- The existing `RendererRD::SSEffects` compute passes then produce the AO and SSR textures. `SSEffects` is created on first use.
- The scene shader samples them behind spec constants (`use_ssao`, `use_ssr`, bits 4 and 5 of `packed_2`) at set 1 bindings 27 and 28.
  AO strength comes from two floats in the shared `SceneData` UBO.
- SSR is traced against the previous frame, copied after the main pass, always at half resolution. SSR turns off the subpass
  tonemap path because it needs the final color in the internal texture.
- Not supported: multiview/XR, reflection probes, SSIL.
- Cost: one extra depth/normal pass over opaque geometry, which is the price of screen-space effects on a tile GPU.

## Mobile renderer: contact shadows (implemented)

Directional-light screen-space contact shadows (the existing Forward+ `SSEffects` pass) now run in Mobile when
`rendering/lights_and_shadows/contact_shadow/enabled` is on and a shadowed directional light allows them. They reuse the
SSAO/SSR depth prepass, which therefore also runs when only contact shadows are on. The result is a texture array
(one layer per light, set 1 binding 29), applied in the scene shader behind spec constant bit 6 (`use_sscs`) with
`shadow = min(shadow, contact)`. Positional lights, multiview and reflection probes are not covered.

Next shadow work, not done: cached or staggered far cascades, which is where the real shadow-time saving on phones is.

## Mobile renderer: far directional cascade cache (implemented, opt-in)

Setting `rendering/lights_and_shadows/directional_shadow/cache_far_cascades` (default off). Cascades are
snapped to texel steps in the cull code, so their matrices change only in discrete steps. With the
cache on, the far cascades (last two of 4 splits, last of 2) are not redrawn when everything that
affects them is identical: projection, transform, atlas rect, atlas framebuffer, last writer of the
atlas, and a hash of the caster list (pointers, transforms, layer masks) combined with a global
serial bumped by every geometry `_mark_dirty` (mesh, material, dependency changes). Output is
identical to redrawing, no staleness. Cascades with skeletons, mesh instances (blend shapes),
multimesh, particles, instance shader uniforms or `is_animated()` shaders always redraw. The
whole-atlas clear is replaced by per-region clears of redrawn cascades. Cascade 0 always draws.
Not compiled locally; verify in CI.

## Mobile renderer: SSIL as lightweight dynamic GI (implemented)

Wires the shared `SSEffects` SSIL (importance-sampled gather over the previous frame's mipmapped color, blurred and interleaved)
into Mobile, enabled by `Environment.ssil_enabled`. It reuses the SSAO/SSR normal prepass and depth downsample, shares the
last-frame buffer with SSR (now allocated with mipmaps when SSIL is on), and is applied to ambient light in the scene shader
(set 1 binding 30, spec bit 7): `ambient *= 1 - ssil.a; ambient += ssil.rgb * albedo`, with the Mobile luminance multiplier applied.
Limits: screen space only (off-screen light does not bounce), one frame of latency, no multiview, no reflection probes.
Pair it with the existing ambient/sky light for the far field. Not compiled locally; verify in CI.
