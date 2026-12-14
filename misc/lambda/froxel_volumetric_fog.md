# Froxel volumetric fog for the Compatibility renderer

Status: plan, nothing implemented yet.

## Goal

Make `Environment.volumetric_fog_*` and `FogVolume` work in the Compatibility
(GLES3) renderer, using a froxel grid (a view-frustum-aligned 3D grid), with
light shafts from directional, omni and spot lights. It should run on mobile
GPUs, since the Android editor and phone games are the main targets.

## What already exists

- The RenderingServer API is renderer-agnostic and already carries everything
  needed: `environment_set_volumetric_fog` (density, albedo, emission,
  anisotropy, length, detail spread, GI/ambient inject, sky affect, temporal
  reprojection) and the project settings for volume size/depth/filter. The
  GLES3 methods are empty stubs (`environment_set_volumetric_fog_volume_size`,
  `environment_set_volumetric_fog_filter_active`, `fog_volume_instance_*`).
  So no new API is needed, only the renderer side. We still need to check that
  the Environment inspector does not hide these properties for Compatibility.
- `drivers/gles3/effects/ssr.*` and `ssil.*` are the pattern to copy: a small
  singleton owning its shader, FBOs and a screen triangle, driven from
  `RasterizerSceneGLES3::_render_scene`.
- Forward+ implementation (`servers/rendering/renderer_rd/environment/fog.*`
  and `shaders/environment/volumetric_fog*.glsl`) is the reference for the math
  (depth distribution, Henyey-Greenstein phase, integration).
- The GLES3 scene shader already has `fog_process()`, light buffers
  (`omni_light_buffer`, `spot_light_buffer`, `directional_light_buffer`) and
  hardware shadow samplers (`directional_shadow_atlas`, `spot_shadow_texture`).

## Constraints

- Baseline is GLES 3.0 / WebGL2: no compute shaders, no `imageStore`. Every
  pass is a fragment shader.
- Needs a float render target (`GL_EXT_color_buffer_float`, already tracked as
  `Config::float_texture_supported`). Without it, the feature is disabled.
- No light clustering in GLES3, so the light loop must be capped.
- Tile-based mobile GPUs dislike many small render passes (one FBO switch per
  slice is a render pass each).

## Design

1. **Grid.** Default 160x90x64, scaled by the existing volume size/depth
   settings. Mobile preset 96x54x32. Depth slices are exponentially
   distributed up to `volumetric_fog_length` (`detail_spread` as in Forward+).
2. **Storage.** Render slices as tiles of a single 2D RGBA16F atlas, so a pass
   is one draw call and one render pass. Sampling uses a helper that does a
   manual two-tap lerp between neighboring slices. A true 3D texture with
   `glFramebufferTextureLayer` per slice is the alternative; simpler to sample
   but 64 render passes per pass on a tiler.
3. **Inject pass.** Per froxel: density, albedo, emission from the global
   settings, then FogVolumes (box, ellipsoid, cone, cylinder, world) from a
   UBO. Phase 1 is global density only.
4. **Light pass.** Per froxel: sum the directional lights (with cascade shadow
   sampling), then up to N omni/spot lights (N = 16 to start, sorted by
   influence), with the Henyey-Greenstein phase from `anisotropy`. Ambient and
   sky radiance injected via `ambient_inject`.
5. **Temporal reprojection.** History atlas (ping-pong), per-frame jitter on
   froxel position and depth (Halton), reproject with the previous camera
   (`render_scene` already receives `p_prev_camera_data`), neighbourhood clamp
   against the current sample to limit ghosting, blend by
   `temporal_reprojection_amount`.
6. **Integrate pass.** One fragment per (x, y) column, walking the slices
   front to back and writing accumulated in-scattering and transmittance per
   slice (energy conserving integration).
7. **Apply.** In the scene shader (opaque and transparent) by sampling the
   integrated volume at screen uv and view depth, replacing the result of
   `fog_process()` when volumetric fog is on. Done in the material pass rather
   than a post pass, so transparent surfaces get fog as well. The sky samples
   the far slice scaled by `sky_affect`.
8. **Filter.** `volumetric_fog_filter_active` is a small 3D blur on the
   integrated volume.

## Milestones

- **M0, plumbing:** `VolumetricFog` effect class and shader, environment
  getters, allocation/resizing of the atlas, feature gating. Inspector check.
- **M1, god rays:** global density + directional light with shadows +
  integrate + apply to opaque surfaces. First visible result.
- **M2, local lights:** omni and spot lights with shadows, emission,
  ambient inject, sky affect.
- **M3, FogVolume:** shape volumes and `FogMaterial` parameters. Custom fog
  shaders later if wanted.
- **M4, quality:** temporal reprojection, jitter, filter.
- **M5, polish:** transparents, mobile presets, performance pass, docs.

## Risks and open questions

- No GPU in the cloud workspace, so the shaders cannot be tested here. Each
  iteration goes through a CI build (about 35 minutes) and a device. Mitigation:
  keep passes small and well isolated; optionally add a software-GL
  (llvmpipe) screenshot check to CI later.
- Light cap and sorting may need a cheap per-frame light culling step.
- Shadow sampling cost per froxel on mobile; may need fewer slices on the
  shadowed lights.
- Decision wanted: froxel atlas (recommended) vs 3D texture slices.

## Mobile renderer (implemented)

Volumetric fog (froxels) now runs in the Mobile (RenderingDevice) renderer and is enabled through the Environment node as in Forward+.

- Reuses `RendererRD::Fog::volumetric_fog_update` and `volumetric_fog_process.glsl`.
- Mobile has no cluster builder, so the compute pass walks the distance-sorted omni/spot/area light buffers directly ("light list" mode). Caps: 16 omni, 16 spot, 8 area; nearest lights win.
- No voxel GI or SDFGI in Mobile, so dummy buffers and textures are bound.
- The scene shader samples the froxel volume at set 1 binding 26 and uses the premultiplied fog blend (`color * transmittance + in-scatter`), gated by specialization constant `use_volumetric_fog`.
- Fog length and detail spread are carried in the shared `SceneData` UBO.
- Limitations: no multiview/XR, no GI injection, untested on hardware at time of writing.
