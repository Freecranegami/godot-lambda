# AtmosphericSkyMaterial

Lambda-only sky material that sits next to `PhysicalSkyMaterial` and `ProceduralSkyMaterial` (both unchanged).

- `scene/resources/3d/atmospheric_sky_set.{h,cpp}`: `AtmosphericSkySet`, one complete look (sky colors, sun, moon, stars, clouds) as a table of
  floats/colors. Sun/moon/stars each have an enable toggle; positions are azimuth/elevation; star count per set. No night group, no time of day.
- `scene/resources/3d/atmospheric_sky_material.{h,cpp}`: the material holds sets (inspector "Add set" tool button creates Set1, Set2...). Editor shows the
  last edited set, a running game shows the first until script says otherwise. `cloud_mode` (none / sky layer / floating plane / volumetric) is on the material.
  Three cloud renderers share one generated tileable noise texture,
  with one pattern per channel (cumulus, stratus, cirrus, altocumulus), picked per set with `cloud_type`.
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

## Cloud shadows on your own ground shader

Turn `WorldEnvironment.cloud_shadows` off (it dims the whole sun, so keeping both darkens twice) and add this to the terrain material:

```glsl
uniform sampler2D cloud_noise : repeat_enable, filter_linear_mipmap;
uniform vec4 cloud_type_weights;
uniform vec2 cloud_offset;
uniform float cloud_scale;
uniform float cloud_height;
uniform float cloud_coverage;
uniform float cloud_softness;
uniform vec3 sun_dir;
uniform float shadow_strength = 0.5;
varying vec3 world_pos;

void vertex() {
	world_pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
}

void fragment() {
	// Where the ray from this point towards the sun crosses the cloud layer.
	vec2 p = world_pos.xz + sun_dir.xz * max(cloud_height - world_pos.y, 0.0) / max(sun_dir.y, 0.1);
	vec2 uv = (p + cloud_offset) / (cloud_scale * 4000.0);
	float n = dot(texture(cloud_noise, uv), cloud_type_weights);
	n += (dot(texture(cloud_noise, uv * 3.0 + vec2(0.37, 0.71)), cloud_type_weights) - 0.5) * 0.25;
	float s = max(cloud_softness * 0.5, 0.03);
	float cloud = cloud_coverage < 0.01 ? 0.0 : clamp((n - mix(1.0, -s, cloud_coverage)) / s, 0.0, 1.0);
	ALBEDO *= 1.0 - cloud * shadow_strength * smoothstep(0.03, 0.2, sun_dir.y);
}
```

Feed it from a script:

```gdscript
@export var sky: AtmosphericSkyMaterial
@export var ground: ShaderMaterial

func _ready():
	ground.set_shader_parameter("cloud_noise", AtmosphericSkyMaterial.get_cloud_noise_texture())

func _process(_delta):
	for n in ["cloud_coverage", "cloud_softness"]:
		ground.set_shader_parameter(n, sky.get_current_param(n))
	ground.set_shader_parameter("cloud_type_weights", sky.get_current_param("cloud_type"))
	ground.set_shader_parameter("cloud_offset", sky.get_cloud_offset())
	ground.set_shader_parameter("cloud_scale", sky.get_cloud_scale())
	ground.set_shader_parameter("cloud_height", sky.get_cloud_height())
	ground.set_shader_parameter("sun_dir", sky.get_sun_direction())
```

This darkens `ALBEDO`, so it also darkens ambient light slightly. Set `ALBEDO` first, then apply the line.
