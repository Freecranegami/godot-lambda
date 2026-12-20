# AtmosphericSkyMaterial

Lambda-only sky material that sits next to `PhysicalSkyMaterial` and `ProceduralSkyMaterial` (both unchanged).

- `scene/resources/3d/atmospheric_sky_material.{h,cpp}`: analytic Rayleigh/Mie scattering, sun disc, moon with phases, procedural stars, twilight,
  three cloud renderers (sky layer, floating plane, volumetric slab) sharing one generated tileable noise texture.
- All look parameters are float/Color values in a table, so two materials can be blended (`blend()`); no time of day ships by default.
- `WorldEnvironment` (`scene/3d/world_environment.cpp`): `sun`, `moon` (DirectionalLight3D), `drive_lights`, `cloud_*` properties,
  `transition_sky(target, duration)`, `blend_sky(a, b, w)`, `get_sky_material()`, signal `sky_transition_finished`.
- Cloud shadows are a global dimming of the sun/moon from a CPU sample of the same noise (`get_cloud_cover`). True moving ground shadows would
  need a directional light cookie/projector in the renderer and are not implemented.
- The sky shader uses `TIME` (star twinkle), so the sky radiance updates every frame in automatic mode. That keeps ambient light in sync with transitions.
- Untested on device at the time of writing: nothing was compiled or run locally. Shader errors only show at runtime.

# Crash logs (Android)

`platform/android/java/lib/.../utils/CrashLogger.kt` creates `Godot Lambda/logs` in shared storage (needs "all files access", otherwise the
app's own external folder is used and files are moved over later). Java crashes are written immediately; native crashes by
`platform/android/crash_handler_android.cpp`; native/ANR exits that could not log are reported at next launch from `ApplicationExitInfo`.
