# AtmosphericSkyMaterial

Lambda-only sky material that sits next to `PhysicalSkyMaterial` and `ProceduralSkyMaterial` (both unchanged).

- `scene/resources/3d/atmospheric_sky_set.{h,cpp}`: `AtmosphericSkySet`, one complete look (sky colors, sun, moon, stars, clouds) as a table of
  floats/colors. Sun/moon/stars each have an enable toggle; positions are azimuth/elevation; star count per set. No night group, no time of day.
- `scene/resources/3d/atmospheric_sky_material.{h,cpp}`: the material holds sets (inspector "Add set" tool button creates Set1, Set2...). Editor shows the
  last edited set, a running game shows the first until script says otherwise. `cloud_mode` (none / sky layer / floating plane / volumetric) is on the material.
  Three cloud renderers share one generated tileable noise texture.
- `WorldEnvironment` (`scene/3d/world_environment.cpp`): `sun`, `moon`, `drive_lights` (lights follow the set), wind/shadow `cloud_*` properties,
  `transition_to_set(set, duration)`, `blend_sets(a, b, w)`, `get_sky_material()`, signal `sky_transition_finished`. A set is an index, name or object.
- Cloud shadows are a global dimming of the sun/moon from a CPU sample of the same noise (`get_cloud_cover`). True moving ground shadows would
  need a directional light cookie/projector in the renderer and are not implemented.
- The sky shader uses `TIME` (star twinkle), so the sky radiance updates every frame in automatic mode. That keeps ambient light in sync with transitions.
- Untested on device at the time of writing: nothing was compiled or run locally. Shader errors only show at runtime.

# Crash logs (Android)

`platform/android/java/lib/.../utils/CrashLogger.kt` creates `Godot Lambda/logs` in shared storage (needs "all files access", otherwise the
app's own external folder is used and files are moved over later). Java crashes are written immediately; native crashes by
`platform/android/crash_handler_android.cpp`; native/ANR exits that could not log are reported at next launch from `ApplicationExitInfo`.
