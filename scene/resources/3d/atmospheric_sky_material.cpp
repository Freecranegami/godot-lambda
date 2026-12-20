/**************************************************************************/
/*  atmospheric_sky_material.cpp                                          */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "atmospheric_sky_material.h"

#include "core/object/class_db.h"
#include "core/version.h"
#include "servers/rendering/rendering_server.h"

// Shared between the sky shader and the floating cloud plane shader. The CPU functions further down
// (`_cloud_noise_cpu`, `_cloud_shape_cpu`) must be kept in sync with `cloud_noise` and `cloud_shape`.
static const char *CLOUD_COMMON_CODE = R"(
uniform sampler2D noise_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
uniform float cloud_coverage : hint_range(0.0, 1.0) = 0.5;
uniform float cloud_density : hint_range(0.0, 4.0) = 1.0;
uniform float cloud_softness : hint_range(0.0, 1.0) = 0.5;
uniform vec4 cloud_color : source_color = vec4(1.0, 1.0, 1.0, 1.0);
uniform vec4 cloud_shadow_color : source_color = vec4(0.55, 0.6, 0.7, 1.0);
uniform float cloud_height = 2500.0;
uniform float cloud_thickness = 900.0;
uniform float cloud_scale = 1.0;
uniform vec2 cloud_offset = vec2(0.0, 0.0);

float cloud_noise(vec2 p, float hf, float lod) {
	vec2 uv = (p + cloud_offset) / (cloud_scale * 4000.0);
	vec4 a = textureLod(noise_tex, uv, lod);
	vec4 b = textureLod(noise_tex, uv * 2.3 + vec2(0.37, 0.71), lod + 1.0);
	return mix(a.r, a.g, hf) * 0.78 + b.b * 0.22;
}

float cloud_shape(float n) {
	if (cloud_coverage < 0.01) {
		return 0.0;
	}
	float thr = mix(0.8, 0.2, cloud_coverage);
	float s = max(cloud_softness * 0.5, 0.03);
	return clamp((n - thr) / s, 0.0, 1.0);
}

// Henyey-Greenstein phase function scaled so that isotropic scattering equals 1.
float cloud_phase(float c, float g) {
	return (1.0 - g * g) / pow(max(1.0 + g * g - 2.0 * g * c, 0.0001), 1.5);
}

// Flat layer: returns non-premultiplied color and alpha.
vec4 cloud_layer_shade(vec2 p, float lod, float cos_sun, vec3 sun_d, vec3 sun_c, vec3 amb) {
	float d = cloud_shape(cloud_noise(p, 0.5, lod));
	float alpha = clamp(d * cloud_density, 0.0, 1.0);
	if (alpha <= 0.002) {
		return vec4(0.0);
	}
	vec2 sp = p + sun_d.xz / max(sun_d.y, 0.2) * cloud_thickness * 0.5;
	float dl = cloud_shape(cloud_noise(sp, 0.7, lod)) * cloud_density;
	float light = exp(-dl * 1.6);
	float fw = clamp(0.4 + 0.2 * cloud_phase(cos_sun, 0.6), 0.0, 2.2);
	vec3 lit = sun_c * light * fw;
	vec3 shade = amb * mix(cloud_shadow_color.rgb, vec3(1.0), light);
	return vec4(cloud_color.rgb * (lit + shade), alpha);
}
)";

static const char *SKY_SHADER_CODE = R"(
// NOTE: Shader automatically converted from )" GODOT_VERSION_NAME " " GODOT_VERSION_FULL_CONFIG R"('s AtmosphericSkyMaterial.

shader_type sky;

uniform vec4 sky_tint : source_color = vec4(1.0, 1.0, 1.0, 1.0);
uniform float rayleigh_strength = 1.0;
uniform float mie_strength = 1.0;
uniform float mie_anisotropy = 0.76;
uniform float haze = 1.0;
uniform float sun_intensity = 30.0;
uniform vec4 sun_color : source_color = vec4(1.0, 1.0, 1.0, 1.0);
uniform float sun_disk_size = 1.5;
uniform float moon_intensity = 1.0;
uniform vec4 moon_color : source_color = vec4(0.85, 0.9, 1.0, 1.0);
uniform float moon_disk_size = 2.5;
uniform vec4 night_color : source_color = vec4(0.08, 0.11, 0.22, 1.0);
uniform float star_intensity = 1.0;
uniform float twilight_strength = 1.0;
uniform vec4 ground_color : source_color = vec4(0.18, 0.16, 0.14, 1.0);
uniform float exposure = 1.0;
uniform float cloud_mode = 0.0;
uniform vec4 sun_direction_override = vec4(0.0);
uniform vec4 moon_direction_override = vec4(0.0);
@CLOUD_COMMON@
const vec3 BETA_R = vec3(5.8e-6, 13.5e-6, 33.1e-6);
const float H_R = 8000.0;
const float BETA_M = 21.0e-6;
const float H_M = 1200.0;

float airmass(float c) {
	c = clamp(c, 0.0, 1.0);
	float z = degrees(acos(c));
	return 1.0 / (c + 0.50572 * pow(96.07995 - z, -1.6364));
}

float hg(float c, float g) {
	return 0.0795774715 * (1.0 - g * g) / pow(max(1.0 + g * g - 2.0 * g * c, 0.0001), 1.5);
}

float hash13(vec3 p) {
	p = fract(p * 0.1031);
	p += dot(p, p.zyx + 31.32);
	return fract((p.x + p.y) * p.z);
}

vec3 sun_transmittance(vec3 sun_d) {
	float am = airmass(max(sun_d.y, 0.0));
	vec3 tau = BETA_R * (H_R * rayleigh_strength) * am + vec3(BETA_M * H_M * haze * mie_strength) * am;
	return exp(-tau);
}

vec3 sky_scatter(vec3 vd, vec3 sun_d, float cos_sun) {
	float up = max(vd.y, 0.0);
	float am = airmass(up);
	vec3 tau_r = BETA_R * (H_R * rayleigh_strength) * am;
	vec3 tau_m = vec3(BETA_M * H_M * haze * mie_strength) * am;
	vec3 ext = tau_r + tau_m;
	// Sunlight reaching the upper atmosphere (where zenith scattering happens) is attenuated less.
	float k = mix(1.0, 0.25, smoothstep(0.0, 0.9, up));
	vec3 lt = pow(sun_transmittance(sun_d), vec3(k));
	float day = smoothstep(-0.18, 0.04, sun_d.y);
	float ph_r = 0.0596831 * (1.0 + cos_sun * cos_sun);
	float ph_m = hg(cos_sun, mie_anisotropy);
	vec3 scat = (tau_r * ph_r + tau_m * ph_m) * (vec3(1.0) - exp(-ext)) / max(ext, vec3(0.0001));
	return sun_intensity * sun_color.rgb * lt * scat * day * sky_tint.rgb;
}

vec3 star_field(vec3 d, float time) {
	vec3 sp = d * 90.0;
	vec3 id = floor(sp);
	vec3 f = fract(sp) - 0.5;
	float h = hash13(id);
	float present = step(0.93, h);
	vec3 off = (vec3(hash13(id + 17.3), hash13(id + 41.7), hash13(id + 83.1)) - 0.5) * 0.5;
	float mag = hash13(id + 5.9);
	float s = present * smoothstep(0.17, 0.0, length(f - off)) * (0.25 + 1.5 * mag * mag);
	s *= 0.75 + 0.25 * sin(time * (2.0 + mag * 3.0) + h * 60.0);
	return s * mix(vec3(1.0, 0.85, 0.7), vec3(0.7, 0.8, 1.0), fract(h * 91.7));
}

// Cheap raymarched cloud slab. Returns premultiplied radiance in rgb and transmittance in a.
vec4 cloud_volume(vec3 d, float lod, vec3 sun_d, vec3 sun_c, vec3 amb, float jitter) {
	float t0 = cloud_height / d.y;
	float t1 = (cloud_height + cloud_thickness) / d.y;
	const int STEPS = 10;
	float dt = (t1 - t0) / float(STEPS);
	float cos_sun = dot(d, sun_d);
	float fw = clamp(0.4 + 0.2 * cloud_phase(cos_sun, 0.6), 0.0, 2.2);
	vec2 sun_step = sun_d.xz / max(sun_d.y, 0.12) * (cloud_thickness * 0.35);
	float trans = 1.0;
	vec3 rad = vec3(0.0);
	for (int i = 0; i < STEPS; i++) {
		float t = t0 + (float(i) + jitter) * dt;
		vec3 p = d * t;
		float hf = clamp((p.y - cloud_height) / cloud_thickness, 0.0, 1.0);
		float profile = smoothstep(0.0, 0.2, hf) * (1.0 - smoothstep(0.55, 1.0, hf));
		float dens = cloud_shape(cloud_noise(p.xz, hf, lod) + (profile - 0.6) * 0.35) * profile * cloud_density;
		if (dens > 0.002) {
			float od = dens * dt * 0.0016;
			float dl = cloud_shape(cloud_noise(p.xz + sun_step, min(hf + 0.3, 1.0), lod + 1.0)) * cloud_density;
			float lod_sun = dl * cloud_thickness * 0.0016 * 0.8;
			float light = exp(-lod_sun) + 0.25 * exp(-lod_sun * 0.25);
			vec3 lit = sun_c * light * fw;
			vec3 shade = amb * mix(cloud_shadow_color.rgb, vec3(1.0), clamp(light, 0.0, 1.0)) * (0.6 + 0.4 * hf);
			vec3 col = cloud_color.rgb * (lit + shade);
			float step_t = exp(-od);
			rad += trans * (1.0 - step_t) * col;
			trans *= step_t;
			if (trans < 0.02) {
				break;
			}
		}
	}
	return vec4(rad, trans);
}

void sky() {
	vec3 d = EYEDIR;
	vec3 sun_d = vec3(0.35, 0.65, 0.25);
	if (sun_direction_override.w > 0.5) {
		sun_d = sun_direction_override.xyz;
	} else if (LIGHT0_ENABLED) {
		sun_d = LIGHT0_DIRECTION;
	}
	sun_d = normalize(sun_d);
	vec3 moon_d = -sun_d;
	if (moon_direction_override.w > 0.5) {
		moon_d = moon_direction_override.xyz;
	} else if (LIGHT1_ENABLED) {
		moon_d = LIGHT1_DIRECTION;
	}
	moon_d = normalize(moon_d);

	vec3 vd = normalize(vec3(d.x, max(d.y, 0.0), d.z) + vec3(0.00001, 0.0, 0.0));
	float cos_sun = dot(vd, sun_d);
	vec3 col = sky_scatter(vd, sun_d, cos_sun);

	// Twilight glow along the horizon around the sun's azimuth.
	float twi = smoothstep(-0.28, -0.02, sun_d.y) * (1.0 - smoothstep(0.02, 0.2, sun_d.y));
	vec2 saz = normalize(sun_d.xz + vec2(0.0001));
	vec2 vaz = normalize(vd.xz + vec2(0.0001));
	float az = max(dot(saz, vaz), 0.0);
	float band = exp(-vd.y * mix(9.0, 5.0, az));
	vec3 tcol = mix(vec3(1.0, 0.38, 0.1), vec3(0.5, 0.18, 0.55), 1.0 - smoothstep(-0.16, 0.0, sun_d.y));
	col += tcol * band * (0.15 + 0.85 * az * az) * twi * twilight_strength * 1.2 * sun_intensity / 30.0;

	// Night sky glow and moon halo.
	float night = 1.0 - smoothstep(-0.22, 0.02, sun_d.y);
	float moon_up = smoothstep(-0.1, 0.1, moon_d.y);
	col += night_color.rgb * (1.0 + 2.0 * exp(-vd.y * 5.0)) * night;
	float cm = dot(vd, moon_d);
	col += moon_color.rgb * moon_intensity * 0.05 * pow(max(cm, 0.0), 40.0) * moon_up;

	vec3 sun_c = sun_color.rgb * sun_transmittance(sun_d) * sun_intensity * 0.08 * smoothstep(-0.18, 0.04, sun_d.y);
	vec3 amb = sky_scatter(vec3(0.0, 1.0, 0.0), sun_d, sun_d.y) * 1.2 + night_color.rgb * night + moon_color.rgb * moon_intensity * 0.02 * moon_up;

	if (d.y > 0.0) {
		float above = smoothstep(0.0, 0.02, d.y);

		// Stars fade in once the sun is well below the horizon.
		float star_vis = (1.0 - smoothstep(-0.25, -0.05, sun_d.y)) * smoothstep(0.0, 0.2, d.y);
		if (star_vis > 0.0 && star_intensity > 0.0) {
			col += star_field(d, TIME) * star_intensity * 3.0 * star_vis;
		}

		// Sun disc with limb darkening.
		float sr = 0.00465 * sun_disk_size;
		float rs = sqrt(max(2.0 * (1.0 - dot(d, sun_d)), 0.0)) / max(sr, 0.00001);
		if (rs < 1.0) {
			float mu = sqrt(max(1.0 - rs * rs, 0.0));
			float limb = 1.0 - 0.6 * (1.0 - mu);
			col += sun_color.rgb * sun_transmittance(sun_d) * sun_intensity * 8.0 * limb * (1.0 - smoothstep(0.85, 1.0, rs)) * smoothstep(-0.18, 0.04, sun_d.y) * above;
		}

		// Moon disc with a phase derived from the angle between sun and moon.
		float mr = 0.0045 * moon_disk_size;
		float rm = sqrt(max(2.0 * (1.0 - dot(d, moon_d)), 0.0)) / max(mr, 0.00001);
		if (rm < 1.0) {
			vec3 right = abs(moon_d.y) > 0.99 ? vec3(1.0, 0.0, 0.0) : normalize(cross(vec3(0.0, 1.0, 0.0), moon_d));
			vec3 upv = cross(moon_d, right);
			vec2 pm = vec2(dot(d, right), dot(d, upv)) / max(mr, 0.00001);
			float z = sqrt(max(1.0 - dot(pm, pm), 0.0));
			vec3 n = right * pm.x + upv * pm.y - moon_d * z;
			float lit = smoothstep(-0.04, 0.12, dot(n, sun_d));
			float maria = texture(noise_tex, pm * 0.2 + 0.5).r;
			float tex = mix(0.55, 1.0, smoothstep(0.35, 0.7, maria));
			col += moon_color.rgb * moon_intensity * 3.0 * tex * (0.04 + 0.96 * lit) * (1.0 - smoothstep(0.9, 1.0, rm)) * above;
		}
	} else {
		// Ground: lit by the sun and sky, fading from the horizon colour.
		float day = smoothstep(-0.18, 0.04, sun_d.y);
		vec3 g = ground_color.rgb * (col * 0.35 + sun_transmittance(sun_d) * sun_intensity * 0.035 * max(sun_d.y, 0.0) * day);
		col = mix(col, g, 1.0 - smoothstep(-0.06, 0.0, d.y));
	}

	int mode = int(cloud_mode + 0.5);
	if (AT_CUBEMAP_PASS) {
		// Clouds are not drawn into the radiance cubemap, but they darken the ambient light and reflections.
		if (mode > 0 && d.y > 0.0) {
			col *= 1.0 - 0.3 * cloud_coverage * clamp(cloud_density, 0.0, 1.0);
		}
	} else if (d.y > 0.0) {
		float lod = clamp(-log2(max(d.y, 0.01)) - 1.0, 0.0, 5.0);
		if (mode == 1) {
			float fade = smoothstep(0.02, 0.15, d.y);
			vec2 p = d.xz * (cloud_height / max(d.y, 0.02));
			vec4 c = cloud_layer_shade(p, lod, dot(d, sun_d), sun_d, sun_c, amb);
			col = mix(col, c.rgb, c.a * fade);
		} else if (mode == 3) {
			float fade = smoothstep(0.03, 0.2, d.y);
			if (fade > 0.0 && cloud_coverage >= 0.01) {
				float jitter = fract(52.9829189 * fract(dot(FRAGCOORD.xy, vec2(0.06711056, 0.00583715))));
				vec4 c = cloud_volume(d, lod, sun_d, sun_c, amb, jitter);
				col = mix(col, col * c.a + c.rgb, fade);
			}
		}
	}

	COLOR = col * exposure;
}
)";

static const char *CLOUD_PLANE_SHADER_CODE = R"(
// Floating cloud plane used by WorldEnvironment (cloud mode "Floating Plane").
shader_type spatial;
render_mode unshaded, cull_disabled, depth_draw_never, blend_mix, fog_disabled;
@CLOUD_COMMON@
uniform vec3 plane_sun_dir = vec3(0.0, 1.0, 0.0);
uniform vec3 plane_sun_color = vec3(2.0);
uniform vec3 plane_ambient_color = vec3(0.5);

void vertex() {
	// Full screen quad placed (almost) at infinity; the plane is reconstructed per pixel in fragment().
	POSITION = vec4(VERTEX.xy, 0.000001, 1.0);
}

void fragment() {
	vec4 ndc = vec4(SCREEN_UV * 2.0 - 1.0, 1.0, 1.0);
	vec4 v = INV_PROJECTION_MATRIX * ndc;
	vec3 dir = normalize((INV_VIEW_MATRIX * vec4(normalize(v.xyz / v.w), 0.0)).xyz);
	vec3 cam = INV_VIEW_MATRIX[3].xyz;
	float dh = cloud_height - cam.y;
	if (abs(dir.y) < 0.004) {
		discard;
	}
	float t = dh / dir.y;
	if (t <= 0.0) {
		discard;
	}
	vec2 p = cam.xz + dir.xz * t;
	float lod = clamp(log2(max(t, 1.0) / 3000.0), 0.0, 5.0);
	vec4 c = cloud_layer_shade(p, lod, dot(dir, plane_sun_dir), plane_sun_dir, plane_sun_color, plane_ambient_color);
	float fade = smoothstep(0.0, 0.08, abs(dir.y)) * exp(-t * 0.00004);
	ALBEDO = c.rgb;
	ALPHA = c.a * fade;
}
)";

// Parameter table: appearance values that can be blended between two materials.
const AtmosphericSkyMaterial::ParamInfo AtmosphericSkyMaterial::param_infos[] = {
	{ "sky_tint", PARAM_COLOR, { 1.0f, 1.0f, 1.0f }, 0, 0, 0, true, "Atmosphere" },
	{ "rayleigh_strength", PARAM_FLOAT, { 1.0f }, 0.0f, 4.0f, 0.01f, true, nullptr },
	{ "mie_strength", PARAM_FLOAT, { 1.0f }, 0.0f, 8.0f, 0.01f, true, nullptr },
	{ "mie_anisotropy", PARAM_FLOAT, { 0.76f }, 0.0f, 0.99f, 0.01f, true, nullptr },
	{ "haze", PARAM_FLOAT, { 1.0f }, 0.0f, 10.0f, 0.01f, true, nullptr },
	{ "twilight_strength", PARAM_FLOAT, { 1.0f }, 0.0f, 4.0f, 0.01f, true, nullptr },
	{ "ground_color", PARAM_COLOR, { 0.18f, 0.16f, 0.14f }, 0, 0, 0, true, nullptr },
	{ "exposure", PARAM_FLOAT, { 1.0f }, 0.0f, 16.0f, 0.01f, true, nullptr },
	{ "sun_intensity", PARAM_FLOAT, { 30.0f }, 0.0f, 200.0f, 0.1f, true, "Sun" },
	{ "sun_color", PARAM_COLOR, { 1.0f, 1.0f, 1.0f }, 0, 0, 0, true, nullptr },
	{ "sun_disk_size", PARAM_FLOAT, { 1.5f }, 0.0f, 10.0f, 0.01f, true, nullptr },
	{ "sun_light_energy", PARAM_FLOAT, { 1.0f }, 0.0f, 16.0f, 0.01f, false, nullptr },
	{ "sun_light_color", PARAM_COLOR, { 1.0f, 1.0f, 1.0f }, 0, 0, 0, false, nullptr },
	{ "moon_intensity", PARAM_FLOAT, { 1.0f }, 0.0f, 20.0f, 0.01f, true, "Moon" },
	{ "moon_color", PARAM_COLOR, { 0.85f, 0.9f, 1.0f }, 0, 0, 0, true, nullptr },
	{ "moon_disk_size", PARAM_FLOAT, { 2.5f }, 0.0f, 10.0f, 0.01f, true, nullptr },
	{ "moon_light_energy", PARAM_FLOAT, { 0.15f }, 0.0f, 16.0f, 0.01f, false, nullptr },
	{ "moon_light_color", PARAM_COLOR, { 0.7f, 0.8f, 1.0f }, 0, 0, 0, false, nullptr },
	{ "night_color", PARAM_COLOR, { 0.08f, 0.11f, 0.22f }, 0, 0, 0, true, "Night" },
	{ "star_intensity", PARAM_FLOAT, { 1.0f }, 0.0f, 10.0f, 0.01f, true, nullptr },
	{ "cloud_coverage", PARAM_FLOAT, { 0.5f }, 0.0f, 1.0f, 0.01f, true, "Clouds" },
	{ "cloud_density", PARAM_FLOAT, { 1.0f }, 0.0f, 4.0f, 0.01f, true, nullptr },
	{ "cloud_softness", PARAM_FLOAT, { 0.5f }, 0.0f, 1.0f, 0.01f, true, nullptr },
	{ "cloud_color", PARAM_COLOR, { 1.0f, 1.0f, 1.0f }, 0, 0, 0, true, nullptr },
	{ "cloud_shadow_color", PARAM_COLOR, { 0.55f, 0.6f, 0.7f }, 0, 0, 0, true, nullptr },
};
const int AtmosphericSkyMaterial::param_count = sizeof(AtmosphericSkyMaterial::param_infos) / sizeof(AtmosphericSkyMaterial::ParamInfo);

Mutex AtmosphericSkyMaterial::shader_mutex;
RID AtmosphericSkyMaterial::shader_rid;

///////////////////////////////////////////////////////////////////////////////
// Shared cloud noise: a tileable fractal noise texture generated once.

namespace {
constexpr int NOISE_SIZE = 256;

struct CloudNoise {
	Ref<ImageTexture> texture;
	Vector<float> channels[3];
	bool ready = false;
};

Mutex noise_mutex;
CloudNoise cloud_noise_data;

uint32_t _noise_hash(uint32_t x, uint32_t y, uint32_t s) {
	uint32_t h = x * 374761393u + y * 668265263u + s * 2246822519u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return h ^ (h >> 16);
}

float _lattice(int x, int y, int period, uint32_t seed) {
	uint32_t ux = uint32_t(((x % period) + period) % period);
	uint32_t uy = uint32_t(((y % period) + period) % period);
	return float(_noise_hash(ux, uy, seed) & 0xFFFFFFu) / 16777215.0f;
}

float _value_noise(float x, float y, int period, uint32_t seed) {
	int xi = int(Math::floor(x));
	int yi = int(Math::floor(y));
	float fx = x - float(xi);
	float fy = y - float(yi);
	float sx = fx * fx * fx * (fx * (fx * 6.0f - 15.0f) + 10.0f);
	float sy = fy * fy * fy * (fy * (fy * 6.0f - 15.0f) + 10.0f);
	float a = _lattice(xi, yi, period, seed);
	float b = _lattice(xi + 1, yi, period, seed);
	float c = _lattice(xi, yi + 1, period, seed);
	float d = _lattice(xi + 1, yi + 1, period, seed);
	return Math::lerp(Math::lerp(a, b, sx), Math::lerp(c, d, sx), sy);
}

void _generate_channel(Vector<float> &r_out, int p_base_period, int p_octaves, uint32_t p_seed) {
	r_out.resize(NOISE_SIZE * NOISE_SIZE);
	float *w = r_out.ptrw();
	float mn = 1e9f;
	float mx = -1e9f;
	for (int y = 0; y < NOISE_SIZE; y++) {
		for (int x = 0; x < NOISE_SIZE; x++) {
			float u = float(x) / float(NOISE_SIZE);
			float v = float(y) / float(NOISE_SIZE);
			float sum = 0.0f;
			float amp = 0.5f;
			for (int o = 0; o < p_octaves; o++) {
				int period = p_base_period << o;
				sum += amp * _value_noise(u * float(period), v * float(period), period, p_seed + uint32_t(o) * 101u);
				amp *= 0.5f;
			}
			w[y * NOISE_SIZE + x] = sum;
			mn = MIN(mn, sum);
			mx = MAX(mx, sum);
		}
	}
	float inv = 1.0f / MAX(mx - mn, 0.0001f);
	for (int i = 0; i < NOISE_SIZE * NOISE_SIZE; i++) {
		w[i] = (w[i] - mn) * inv;
	}
}

void _ensure_noise() {
	MutexLock lock(noise_mutex);
	if (cloud_noise_data.ready) {
		return;
	}
	_generate_channel(cloud_noise_data.channels[0], 4, 5, 11u);
	_generate_channel(cloud_noise_data.channels[1], 4, 5, 977u);
	_generate_channel(cloud_noise_data.channels[2], 16, 4, 4242u);

	Vector<uint8_t> bytes;
	bytes.resize(NOISE_SIZE * NOISE_SIZE * 4);
	uint8_t *w = bytes.ptrw();
	for (int i = 0; i < NOISE_SIZE * NOISE_SIZE; i++) {
		for (int c = 0; c < 3; c++) {
			w[i * 4 + c] = uint8_t(CLAMP(cloud_noise_data.channels[c][i], 0.0f, 1.0f) * 255.0f + 0.5f);
		}
		w[i * 4 + 3] = 255;
	}
	Ref<Image> img = Image::create_from_data(NOISE_SIZE, NOISE_SIZE, false, Image::FORMAT_RGBA8, bytes);
	img->generate_mipmaps();
	cloud_noise_data.texture = ImageTexture::create_from_image(img);
	cloud_noise_data.ready = true;
}

// Bilinear wrapped sample matching the GPU's repeat + linear filtering.
float _sample_channel(const Vector<float> &p_ch, const Vector2 &p_uv) {
	float x = p_uv.x * float(NOISE_SIZE) - 0.5f;
	float y = p_uv.y * float(NOISE_SIZE) - 0.5f;
	float fx0 = Math::floor(x);
	float fy0 = Math::floor(y);
	float tx = x - fx0;
	float ty = y - fy0;
	int x0 = int(fx0) & (NOISE_SIZE - 1);
	int y0 = int(fy0) & (NOISE_SIZE - 1);
	int x1 = (x0 + 1) & (NOISE_SIZE - 1);
	int y1 = (y0 + 1) & (NOISE_SIZE - 1);
	const float *r = p_ch.ptr();
	float a = r[y0 * NOISE_SIZE + x0];
	float b = r[y0 * NOISE_SIZE + x1];
	float c = r[y1 * NOISE_SIZE + x0];
	float d = r[y1 * NOISE_SIZE + x1];
	return Math::lerp(Math::lerp(a, b, tx), Math::lerp(c, d, tx), ty);
}

float _smoothstep(float p_a, float p_b, float p_x) {
	float t = CLAMP((p_x - p_a) / (p_b - p_a), 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}

float _airmass(float p_c) {
	float c = CLAMP(p_c, 0.0f, 1.0f);
	float z = Math::rad_to_deg(Math::acos(c));
	return 1.0f / (c + 0.50572f * Math::pow(96.07995f - z, -1.6364f));
}
} // namespace

///////////////////////////////////////////////////////////////////////////////

Ref<Texture2D> AtmosphericSkyMaterial::get_noise_texture() {
	_ensure_noise();
	return cloud_noise_data.texture;
}

String AtmosphericSkyMaterial::get_cloud_plane_shader_code() {
	return String(CLOUD_PLANE_SHADER_CODE).replace("@CLOUD_COMMON@", String(CLOUD_COMMON_CODE));
}

void AtmosphericSkyMaterial::_ensure_shader() {
	MutexLock lock(shader_mutex);
	if (shader_rid.is_valid()) {
		return;
	}
	shader_rid = RS::get_singleton()->shader_create();
	String code = SKY_SHADER_CODE;
	code = code.replace("@CLOUD_COMMON@", String(CLOUD_COMMON_CODE));
	RS::get_singleton()->shader_set_code(shader_rid, code);
}

void AtmosphericSkyMaterial::cleanup_shader() {
	if (shader_rid.is_valid()) {
		RS::get_singleton()->free_rid(shader_rid);
		shader_rid = RID();
	}
	MutexLock lock(noise_mutex);
	cloud_noise_data.texture.unref();
	cloud_noise_data.ready = false;
}

int AtmosphericSkyMaterial::_find_param(const StringName &p_name) const {
	for (int i = 0; i < param_count; i++) {
		if (p_name == StringName(param_infos[i].name)) {
			return i;
		}
	}
	return -1;
}

void AtmosphericSkyMaterial::_push_param(int p_index) {
	if (!param_infos[p_index].in_shader) {
		return;
	}
	RS::get_singleton()->material_set_param(_get_material(), StringName(param_infos[p_index].name), values[p_index]);
}

float AtmosphericSkyMaterial::_get_float(const char *p_name) const {
	int i = _find_param(StringName(p_name));
	return i >= 0 ? float(values[i]) : 0.0f;
}

Color AtmosphericSkyMaterial::_get_color(const char *p_name) const {
	int i = _find_param(StringName(p_name));
	return i >= 0 ? Color(values[i]) : Color();
}

bool AtmosphericSkyMaterial::_set(const StringName &p_name, const Variant &p_value) {
	int i = _find_param(p_name);
	if (i < 0) {
		return false;
	}
	set_param(p_name, p_value);
	return true;
}

bool AtmosphericSkyMaterial::_get(const StringName &p_name, Variant &r_ret) const {
	int i = _find_param(p_name);
	if (i < 0) {
		return false;
	}
	r_ret = values[i];
	return true;
}

void AtmosphericSkyMaterial::_get_property_list(List<PropertyInfo> *p_list) const {
	for (int i = 0; i < param_count; i++) {
		const ParamInfo &info = param_infos[i];
		if (info.group) {
			p_list->push_back(PropertyInfo(Variant::NIL, info.group, PROPERTY_HINT_NONE, "", PROPERTY_USAGE_GROUP));
		}
		if (info.type == PARAM_FLOAT) {
			p_list->push_back(PropertyInfo(Variant::FLOAT, info.name, PROPERTY_HINT_RANGE, vformat("%s,%s,%s,or_greater", info.min, info.max, info.step)));
		} else {
			p_list->push_back(PropertyInfo(Variant::COLOR, info.name, PROPERTY_HINT_COLOR_NO_ALPHA));
		}
	}
}

bool AtmosphericSkyMaterial::_property_can_revert(const StringName &p_name) const {
	return _find_param(p_name) >= 0;
}

bool AtmosphericSkyMaterial::_property_get_revert(const StringName &p_name, Variant &r_property) const {
	int i = _find_param(p_name);
	if (i < 0) {
		return false;
	}
	const ParamInfo &info = param_infos[i];
	if (info.type == PARAM_FLOAT) {
		r_property = info.def[0];
	} else {
		r_property = Color(info.def[0], info.def[1], info.def[2]);
	}
	return true;
}

void AtmosphericSkyMaterial::set_param(const StringName &p_name, const Variant &p_value) {
	int i = _find_param(p_name);
	ERR_FAIL_COND_MSG(i < 0, vformat("AtmosphericSkyMaterial has no parameter named '%s'.", String(p_name)));
	Variant v;
	if (param_infos[i].type == PARAM_FLOAT) {
		v = float(p_value);
	} else {
		Color c = p_value;
		c.a = 1.0f;
		v = c;
	}
	if (values[i] == v) {
		return;
	}
	values.write[i] = v;
	_push_param(i);
	emit_changed();
}

Variant AtmosphericSkyMaterial::get_param(const StringName &p_name) const {
	int i = _find_param(p_name);
	ERR_FAIL_COND_V_MSG(i < 0, Variant(), vformat("AtmosphericSkyMaterial has no parameter named '%s'.", String(p_name)));
	return values[i];
}

void AtmosphericSkyMaterial::copy_params_from(const Ref<AtmosphericSkyMaterial> &p_other) {
	ERR_FAIL_COND(p_other.is_null());
	for (int i = 0; i < param_count; i++) {
		if (values[i] != p_other->values[i]) {
			values.write[i] = p_other->values[i];
			_push_param(i);
		}
	}
	emit_changed();
}

void AtmosphericSkyMaterial::blend(const Ref<AtmosphericSkyMaterial> &p_from, const Ref<AtmosphericSkyMaterial> &p_to, float p_weight) {
	ERR_FAIL_COND(p_from.is_null() || p_to.is_null());
	float w = CLAMP(p_weight, 0.0f, 1.0f);
	for (int i = 0; i < param_count; i++) {
		Variant v;
		if (param_infos[i].type == PARAM_FLOAT) {
			v = Math::lerp(float(p_from->values[i]), float(p_to->values[i]), w);
		} else {
			Color a = p_from->values[i];
			Color b = p_to->values[i];
			v = a.lerp(b, w);
		}
		if (values[i] != v) {
			values.write[i] = v;
			_push_param(i);
		}
	}
	emit_changed();
}

void AtmosphericSkyMaterial::_push_celestial() {
	RS *rs = RS::get_singleton();
	bool sun_set = sun_direction.length_squared() > 0.0001f;
	bool moon_set = moon_direction.length_squared() > 0.0001f;
	Vector3 s = sun_set ? sun_direction.normalized() : Vector3();
	Vector3 m = moon_set ? moon_direction.normalized() : Vector3();
	rs->material_set_param(_get_material(), "sun_direction_override", Vector4(s.x, s.y, s.z, sun_set ? 1.0f : 0.0f));
	rs->material_set_param(_get_material(), "moon_direction_override", Vector4(m.x, m.y, m.z, moon_set ? 1.0f : 0.0f));
}

void AtmosphericSkyMaterial::set_sun_direction(const Vector3 &p_direction) {
	if (sun_direction.is_equal_approx(p_direction)) {
		return;
	}
	sun_direction = p_direction;
	_push_celestial();
}

Vector3 AtmosphericSkyMaterial::get_sun_direction() const {
	return sun_direction;
}

void AtmosphericSkyMaterial::set_moon_direction(const Vector3 &p_direction) {
	if (moon_direction.is_equal_approx(p_direction)) {
		return;
	}
	moon_direction = p_direction;
	_push_celestial();
}

Vector3 AtmosphericSkyMaterial::get_moon_direction() const {
	return moon_direction;
}

void AtmosphericSkyMaterial::set_cloud_layout(CloudMode p_mode, float p_height, float p_thickness, float p_scale) {
	RS *rs = RS::get_singleton();
	if (cloud_mode != p_mode) {
		cloud_mode = p_mode;
		rs->material_set_param(_get_material(), "cloud_mode", float(int(cloud_mode)));
	}
	if (cloud_height != p_height) {
		cloud_height = p_height;
		rs->material_set_param(_get_material(), "cloud_height", cloud_height);
	}
	if (cloud_thickness != p_thickness) {
		cloud_thickness = p_thickness;
		rs->material_set_param(_get_material(), "cloud_thickness", cloud_thickness);
	}
	if (cloud_scale != p_scale) {
		cloud_scale = p_scale;
		rs->material_set_param(_get_material(), "cloud_scale", cloud_scale);
	}
}

AtmosphericSkyMaterial::CloudMode AtmosphericSkyMaterial::get_cloud_mode() const {
	return cloud_mode;
}

float AtmosphericSkyMaterial::get_cloud_height() const {
	return cloud_height;
}

float AtmosphericSkyMaterial::get_cloud_thickness() const {
	return cloud_thickness;
}

float AtmosphericSkyMaterial::get_cloud_scale() const {
	return cloud_scale;
}

void AtmosphericSkyMaterial::set_cloud_offset(const Vector2 &p_offset) {
	if (cloud_offset == p_offset) {
		return;
	}
	cloud_offset = p_offset;
	RS::get_singleton()->material_set_param(_get_material(), "cloud_offset", cloud_offset);
}

Vector2 AtmosphericSkyMaterial::get_cloud_offset() const {
	return cloud_offset;
}

float AtmosphericSkyMaterial::get_cloud_cover(const Vector3 &p_direction) const {
	if (cloud_mode == CLOUDS_NONE || p_direction.length_squared() < 0.0001f) {
		return 0.0f;
	}
	Vector3 d = p_direction.normalized();
	if (d.y < 0.03f) {
		return 0.0f;
	}
	float coverage = _get_float("cloud_coverage");
	if (coverage < 0.01f) {
		return 0.0f;
	}
	float density = _get_float("cloud_density");
	float softness = _get_float("cloud_softness");
	_ensure_noise();

	// Mirrors `cloud_noise` / `cloud_shape` in the shader code above (mip level 0).
	auto noise = [&](Vector2 p, float hf) {
		Vector2 uv = (p + cloud_offset) / (cloud_scale * 4000.0f);
		float r = _sample_channel(cloud_noise_data.channels[0], uv);
		float g = _sample_channel(cloud_noise_data.channels[1], uv);
		float b = _sample_channel(cloud_noise_data.channels[2], uv * 2.3f + Vector2(0.37f, 0.71f));
		return Math::lerp(r, g, hf) * 0.78f + b * 0.22f;
	};
	auto shape = [&](float n) {
		float thr = Math::lerp(0.8f, 0.2f, coverage);
		float s = MAX(softness * 0.5f, 0.03f);
		return CLAMP((n - thr) / s, 0.0f, 1.0f);
	};

	float fade = _smoothstep(0.03f, 0.2f, d.y);
	float t0 = cloud_height / d.y;
	float cover;
	if (cloud_mode == CLOUDS_VOLUMETRIC) {
		float sum = 0.0f;
		const float hfs[3] = { 0.25f, 0.5f, 0.75f };
		for (int i = 0; i < 3; i++) {
			float t = t0 * (1.0f + hfs[i] * cloud_thickness / cloud_height);
			Vector3 p = d * t;
			float profile = _smoothstep(0.0f, 0.2f, hfs[i]) * (1.0f - _smoothstep(0.55f, 1.0f, hfs[i]));
			sum += shape(noise(Vector2(p.x, p.z), hfs[i]) + (profile - 0.6f) * 0.35f) * profile;
		}
		float od = (sum / 3.0f) * density * cloud_thickness * 0.0016f / MAX(d.y, 0.1f);
		cover = 1.0f - Math::exp(-od);
	} else {
		Vector2 p = Vector2(d.x, d.z) * t0;
		cover = CLAMP(shape(noise(p, 0.5f)) * density, 0.0f, 1.0f);
	}
	return CLAMP(cover * fade, 0.0f, 1.0f);
}

Color AtmosphericSkyMaterial::get_sun_light_tint(const Vector3 &p_sun_direction) const {
	Vector3 s = p_sun_direction.length_squared() > 0.0001f ? p_sun_direction.normalized() : Vector3(0, 1, 0);
	float am = _airmass(MAX(s.y, 0.0f));
	float rs = _get_float("rayleigh_strength");
	float tau_m = 21.0e-6f * 1200.0f * _get_float("haze") * _get_float("mie_strength") * am;
	Color t(Math::exp(-(5.8e-6f * 8000.0f * rs * am + tau_m)), Math::exp(-(13.5e-6f * 8000.0f * rs * am + tau_m)), Math::exp(-(33.1e-6f * 8000.0f * rs * am + tau_m)));
	float day = _smoothstep(-0.18f, 0.04f, s.y);
	float k = _get_float("sun_intensity") * 0.08f * day;
	Color sun = _get_color("sun_color").srgb_to_linear();
	return Color(t.r * sun.r * k, t.g * sun.g * k, t.b * sun.b * k, 1.0f);
}

Color AtmosphericSkyMaterial::get_ambient_tint(const Vector3 &p_sun_direction) const {
	Vector3 s = p_sun_direction.length_squared() > 0.0001f ? p_sun_direction.normalized() : Vector3(0, 1, 0);
	float day = _smoothstep(-0.18f, 0.04f, s.y);
	float k = _get_float("sun_intensity") / 30.0f * day * _smoothstep(-0.05f, 0.5f, s.y);
	Color night = _get_color("night_color").srgb_to_linear();
	float n = 1.0f - _smoothstep(-0.22f, 0.02f, s.y);
	Color tint = _get_color("sky_tint").srgb_to_linear();
	return Color(0.12f * k * tint.r + night.r * n, 0.2f * k * tint.g + night.g * n, 0.42f * k * tint.b + night.b * n, 1.0f);
}

Shader::Mode AtmosphericSkyMaterial::get_shader_mode() const {
	return Shader::MODE_SKY;
}

RID AtmosphericSkyMaterial::get_rid() const {
	_ensure_shader();
	if (!shader_set) {
		RS::get_singleton()->material_set_shader(_get_material(), shader_rid);
		shader_set = true;
	}
	return _get_material();
}

RID AtmosphericSkyMaterial::get_shader_rid() const {
	_ensure_shader();
	return shader_rid;
}

void AtmosphericSkyMaterial::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_param", "name", "value"), &AtmosphericSkyMaterial::set_param);
	ClassDB::bind_method(D_METHOD("get_param", "name"), &AtmosphericSkyMaterial::get_param);
	ClassDB::bind_method(D_METHOD("copy_params_from", "other"), &AtmosphericSkyMaterial::copy_params_from);
	ClassDB::bind_method(D_METHOD("blend", "from", "to", "weight"), &AtmosphericSkyMaterial::blend);

	ClassDB::bind_method(D_METHOD("set_sun_direction", "direction"), &AtmosphericSkyMaterial::set_sun_direction);
	ClassDB::bind_method(D_METHOD("get_sun_direction"), &AtmosphericSkyMaterial::get_sun_direction);
	ClassDB::bind_method(D_METHOD("set_moon_direction", "direction"), &AtmosphericSkyMaterial::set_moon_direction);
	ClassDB::bind_method(D_METHOD("get_moon_direction"), &AtmosphericSkyMaterial::get_moon_direction);

	ClassDB::bind_method(D_METHOD("set_cloud_layout", "mode", "height", "thickness", "scale"), &AtmosphericSkyMaterial::set_cloud_layout);
	ClassDB::bind_method(D_METHOD("set_cloud_offset", "offset"), &AtmosphericSkyMaterial::set_cloud_offset);
	ClassDB::bind_method(D_METHOD("get_cloud_offset"), &AtmosphericSkyMaterial::get_cloud_offset);
	ClassDB::bind_method(D_METHOD("get_cloud_cover", "direction"), &AtmosphericSkyMaterial::get_cloud_cover);

	BIND_ENUM_CONSTANT(CLOUDS_NONE);
	BIND_ENUM_CONSTANT(CLOUDS_SKY_LAYER);
	BIND_ENUM_CONSTANT(CLOUDS_FLOATING_PLANE);
	BIND_ENUM_CONSTANT(CLOUDS_VOLUMETRIC);
}

AtmosphericSkyMaterial::AtmosphericSkyMaterial() {
	_set_material(RS::get_singleton()->material_create());
	_ensure_noise();
	_ensure_shader();

	values.resize(param_count);
	for (int i = 0; i < param_count; i++) {
		const ParamInfo &info = param_infos[i];
		if (info.type == PARAM_FLOAT) {
			values.write[i] = info.def[0];
		} else {
			values.write[i] = Color(info.def[0], info.def[1], info.def[2]);
		}
	}

	RS *rs = RS::get_singleton();
	rs->material_set_param(_get_material(), "noise_tex", cloud_noise_data.texture->get_rid());
	for (int i = 0; i < param_count; i++) {
		_push_param(i);
	}
	rs->material_set_param(_get_material(), "cloud_mode", float(int(cloud_mode)));
	rs->material_set_param(_get_material(), "cloud_height", cloud_height);
	rs->material_set_param(_get_material(), "cloud_thickness", cloud_thickness);
	rs->material_set_param(_get_material(), "cloud_scale", cloud_scale);
	rs->material_set_param(_get_material(), "cloud_offset", cloud_offset);
	_push_celestial();
}

AtmosphericSkyMaterial::~AtmosphericSkyMaterial() {
}
