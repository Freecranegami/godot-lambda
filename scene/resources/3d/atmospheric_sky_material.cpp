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

#include "core/config/engine.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "core/templates/local_vector.h"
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
// One weight per cloud type: cumulus, stratus, cirrus, altocumulus (one noise pattern per texture channel).
uniform vec4 cloud_type_weights = vec4(1.0, 0.0, 0.0, 0.0);

// Patterns made from the noise of a set. Their weight is 0 when a built-in type is shown.
uniform sampler2D cloud_custom_a : repeat_enable, filter_linear_mipmap;
uniform sampler2D cloud_custom_b : repeat_enable, filter_linear_mipmap;
uniform vec2 cloud_custom_weights = vec2(0.0, 0.0);

float cloud_pattern(vec2 uv, float lod) {
	float n = dot(textureLod(noise_tex, uv, lod), cloud_type_weights);
	if (cloud_custom_weights.x > 0.0) {
		n += textureLod(cloud_custom_a, uv, lod).r * cloud_custom_weights.x;
	}
	if (cloud_custom_weights.y > 0.0) {
		n += textureLod(cloud_custom_b, uv, lod).r * cloud_custom_weights.y;
	}
	return n;
}

float cloud_noise(vec2 p, float hf, float lod) {
	// The small height skew makes the volumetric clouds change shape from bottom to top.
	vec2 uv = (p + cloud_offset) / (cloud_scale * 4000.0) + vec2(0.02, 0.012) * hf;
	float n = cloud_pattern(uv, lod);
	float detail = cloud_pattern(uv * 3.0 + vec2(0.37, 0.71), lod + 1.6);
	return n + (detail - 0.5) * 0.25;
}

float cloud_shape(float n) {
	if (cloud_coverage < 0.01) {
		return 0.0;
	}
	float s = max(cloud_softness * 0.5, 0.03);
	float thr = mix(1.0, -s, cloud_coverage);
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

uniform vec4 sky_top_color : source_color = vec4(0.2, 0.4, 0.78, 1.0);
uniform vec4 sky_horizon_color : source_color = vec4(0.62, 0.76, 0.92, 1.0);
uniform float horizon_curve = 0.5;
uniform vec4 ground_color : source_color = vec4(0.2, 0.18, 0.16, 1.0);
uniform float scattering_mix = 0.25;
uniform float rayleigh_strength = 1.0;
uniform float mie_strength = 1.0;
uniform float haze = 1.0;
uniform float exposure = 1.0;

uniform float sun_enabled = 1.0;
uniform vec3 sun_direction = vec3(0.35, 0.65, 0.25);
uniform vec4 sun_color : source_color = vec4(1.0, 0.96, 0.88, 1.0);
uniform float sun_intensity = 30.0;
uniform float sun_disk_size = 1.5;
uniform float sun_glow_strength = 0.5;
uniform float sun_glow_size = 1.0;

uniform float horizon_glow_strength = 0.0;
uniform vec4 horizon_glow_color : source_color = vec4(1.0, 0.45, 0.2, 1.0);
uniform float horizon_glow_width = 0.25;

uniform float moon_enabled = 0.0;
uniform vec3 moon_direction = vec3(-0.5, 0.5, -0.5);
uniform float moon_phase = 0.45;
uniform vec4 moon_color : source_color = vec4(0.85, 0.9, 1.0, 1.0);
uniform float moon_intensity = 1.0;
uniform float moon_disk_size = 2.5;

uniform float star_probability = 0.0;
uniform float star_brightness = 1.0;
uniform float star_size = 1.0;

uniform float cloud_mode = 0.0;
@CLOUD_COMMON@
const vec3 BETA_R = vec3(5.8e-6, 13.5e-6, 33.1e-6);
const float H_R = 8000.0;
const float BETA_M = 21.0e-6;
const float H_M = 1200.0;
const float MIE_G = 0.76;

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

// Physically motivated scattering, added on top of the colors chosen for the set.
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
	float ph_m = hg(cos_sun, MIE_G);
	vec3 scat = (tau_r * ph_r + tau_m * ph_m) * (vec3(1.0) - exp(-ext)) / max(ext, vec3(0.0001));
	return sun_intensity * sun_color.rgb * lt * scat * day;
}

vec3 star_field(vec3 d, float time) {
	vec3 sp = d * 90.0;
	vec3 id = floor(sp);
	vec3 f = fract(sp) - 0.5;
	float h = hash13(id);
	float present = step(1.0 - star_probability, h);
	vec3 off = (vec3(hash13(id + 17.3), hash13(id + 41.7), hash13(id + 83.1)) - 0.5) * 0.5;
	float mag = hash13(id + 5.9);
	float s = present * smoothstep(0.17 * star_size, 0.0, length(f - off)) * (0.25 + 1.5 * mag * mag);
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
	vec3 sun_d = normalize(sun_direction);
	vec3 moon_d = normalize(moon_direction);

	vec3 vd = normalize(vec3(d.x, max(d.y, 0.0), d.z) + vec3(0.00001, 0.0, 0.0));
	float up = clamp(d.y, 0.0, 1.0);
	float cos_sun = dot(vd, sun_d);

	// Base colors of the set, plus scattering light while the sun is on.
	vec3 col = mix(sky_horizon_color.rgb, sky_top_color.rgb, pow(up, horizon_curve));
	col += sky_scatter(vd, sun_d, cos_sun) * scattering_mix * sun_enabled;

	// Glow around the sun and along the horizon below it.
	float cs = max(dot(d, sun_d), 0.0);
	col += sun_color.rgb * sun_glow_strength * (pow(cs, 48.0 / sun_glow_size) + 0.25 * pow(cs, 6.0 / sun_glow_size)) * sun_enabled;
	vec2 saz = normalize(sun_d.xz + vec2(0.0001));
	vec2 vaz = normalize(vd.xz + vec2(0.0001));
	float az = max(dot(saz, vaz), 0.0);
	float band = exp(-vd.y / max(horizon_glow_width, 0.01));
	col += horizon_glow_color.rgb * band * (0.2 + 0.8 * az * az) * horizon_glow_strength;

	// Moon halo.
	float cm = dot(vd, moon_d);
	col += moon_color.rgb * moon_intensity * 0.05 * pow(max(cm, 0.0), 40.0) * moon_enabled;

	float sun_up = smoothstep(-0.18, 0.04, sun_d.y);
	vec3 sun_c = sun_color.rgb * sun_transmittance(sun_d) * sun_intensity * 0.08 * sun_up * sun_enabled;
	vec3 amb = mix(sky_top_color.rgb, sky_horizon_color.rgb, 0.35) + sky_scatter(vec3(0.0, 1.0, 0.0), sun_d, sun_d.y) * scattering_mix * sun_enabled * 1.2 + moon_color.rgb * moon_intensity * 0.02 * moon_enabled;

	if (d.y > 0.0) {
		float above = smoothstep(0.0, 0.02, d.y);

		// Stars. They are hidden by a bright sky, so a daytime set can keep them without showing them.
		if (star_probability > 0.0 && star_brightness > 0.0) {
			float lum = dot(col, vec3(0.3, 0.6, 0.1));
			float dark = 1.0 - clamp(lum * 3.0, 0.0, 1.0);
			col += star_field(d, TIME) * star_brightness * 3.0 * smoothstep(0.0, 0.2, d.y) * dark;
		}

		// Sun disc with limb darkening.
		float sr = 0.00465 * sun_disk_size;
		float rs = sqrt(max(2.0 * (1.0 - dot(d, sun_d)), 0.0)) / max(sr, 0.00001);
		if (rs < 1.0) {
			float mu = sqrt(max(1.0 - rs * rs, 0.0));
			float limb = 1.0 - 0.6 * (1.0 - mu);
			col += sun_color.rgb * sun_transmittance(sun_d) * sun_intensity * 8.0 * limb * (1.0 - smoothstep(0.85, 1.0, rs)) * above * sun_enabled;
		}

		// Moon disc with the chosen phase (0 new, 0.5 full).
		float mr = 0.0045 * moon_disk_size;
		float rm = sqrt(max(2.0 * (1.0 - dot(d, moon_d)), 0.0)) / max(mr, 0.00001);
		if (rm < 1.0) {
			vec3 right = abs(moon_d.y) > 0.99 ? vec3(1.0, 0.0, 0.0) : normalize(cross(vec3(0.0, 1.0, 0.0), moon_d));
			vec3 upv = cross(moon_d, right);
			vec2 pm = vec2(dot(d, right), dot(d, upv)) / max(mr, 0.00001);
			float z = sqrt(max(1.0 - dot(pm, pm), 0.0));
			vec3 n = right * pm.x + upv * pm.y - moon_d * z;
			float pa = moon_phase * 6.2831853;
			vec3 moon_light = -moon_d * (-cos(pa)) + right * sin(pa);
			float lit = smoothstep(-0.04, 0.12, dot(n, normalize(moon_light)));
			float maria = texture(noise_tex, pm * 0.2 + 0.5).r;
			float tex = mix(0.55, 1.0, smoothstep(0.35, 0.7, maria));
			col += moon_color.rgb * moon_intensity * 3.0 * tex * (0.04 + 0.96 * lit) * (1.0 - smoothstep(0.9, 1.0, rm)) * above * moon_enabled;
		}
	} else {
		// Ground: lit by the sun and the sky, fading from the horizon colour.
		vec3 g = ground_color.rgb * (sky_horizon_color.rgb * 0.5 + sun_c * max(sun_d.y, 0.0) * 0.45);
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

Mutex AtmosphericSkyMaterial::shader_mutex;
RID AtmosphericSkyMaterial::shader_rid;

///////////////////////////////////////////////////////////////////////////////
// Shared cloud noise: a tileable fractal noise texture generated once.

namespace {
constexpr int NOISE_SIZE = 256;

struct CloudNoise {
	Ref<ImageTexture> texture;
	Vector<float> channels[4];
	bool ready = false;
};

Mutex noise_mutex;
CloudNoise cloud_noise_data;

uint32_t _noise_hash(uint32_t x, uint32_t y, uint32_t s) {
	uint32_t h = x * 374761393u + y * 668265263u + s * 2246822519u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return h ^ (h >> 16);
}

float _lattice(int x, int y, int period_x, int period_y, uint32_t seed) {
	uint32_t ux = uint32_t(((x % period_x) + period_x) % period_x);
	uint32_t uy = uint32_t(((y % period_y) + period_y) % period_y);
	return float(_noise_hash(ux, uy, seed) & 0xFFFFFFu) / 16777215.0f;
}

// Value noise that tiles over the unit square, with `period_x` by `period_y` cells.
float _value_noise(float u, float v, int period_x, int period_y, uint32_t seed) {
	const float x = u * float(period_x);
	const float y = v * float(period_y);
	int xi = int(Math::floor(x));
	int yi = int(Math::floor(y));
	float fx = x - float(xi);
	float fy = y - float(yi);
	float sx = fx * fx * fx * (fx * (fx * 6.0f - 15.0f) + 10.0f);
	float sy = fy * fy * fy * (fy * (fy * 6.0f - 15.0f) + 10.0f);
	float a = _lattice(xi, yi, period_x, period_y, seed);
	float b = _lattice(xi + 1, yi, period_x, period_y, seed);
	float c = _lattice(xi, yi + 1, period_x, period_y, seed);
	float d = _lattice(xi + 1, yi + 1, period_x, period_y, seed);
	return Math::lerp(Math::lerp(a, b, sx), Math::lerp(c, d, sx), sy);
}

// Fractal value noise, roughly 0..1.
float _fbm(float u, float v, int period_x, int period_y, int octaves, uint32_t seed) {
	float sum = 0.0f;
	float amp = 0.5f;
	float total = 0.0f;
	for (int o = 0; o < octaves; o++) {
		sum += amp * _value_noise(u, v, period_x << o, period_y << o, seed + uint32_t(o) * 101u);
		total += amp;
		amp *= 0.5f;
	}
	return sum / total;
}

// Tiling cellular noise: 1 at the centre of a cell, falling to 0 away from it.
float _cells(float u, float v, int period, uint32_t seed) {
	const float x = u * float(period);
	const float y = v * float(period);
	const int xi = int(Math::floor(x));
	const int yi = int(Math::floor(y));
	float best = 4.0f;
	for (int oy = -1; oy <= 1; oy++) {
		for (int ox = -1; ox <= 1; ox++) {
			const float px = float(xi + ox) + _lattice(xi + ox, yi + oy, period, period, seed);
			const float py = float(yi + oy) + _lattice(xi + ox, yi + oy, period, period, seed + 7u);
			best = MIN(best, (px - x) * (px - x) + (py - y) * (py - y));
		}
	}
	return 1.0f - CLAMP(Math::sqrt(best), 0.0f, 1.0f);
}

float _cloud_pattern(int p_type, float u, float v) {
	switch (p_type) {
		case AtmosphericSkySet::CLOUD_STRATUS: {
			// Broad, smooth sheets, slightly banded.
			return _fbm(u, v, 2, 5, 4, 977u) * 0.75f + _fbm(u, v, 3, 3, 2, 1511u) * 0.25f;
		}
		case AtmosphericSkySet::CLOUD_CIRRUS: {
			// Thin streaks: noise stretched along one axis and bent by a slower warp.
			const float wu = u + (_fbm(u, v, 3, 3, 3, 311u) - 0.5f) * 0.18f;
			const float wv = v + (_fbm(u, v, 4, 4, 3, 613u) - 0.5f) * 0.12f;
			return _fbm(wu, wv, 3, 24, 4, 2203u) * 0.7f + _fbm(wu, wv, 6, 48, 2, 3301u) * 0.3f;
		}
		case AtmosphericSkySet::CLOUD_ALTOCUMULUS: {
			// Many small separate puffs gathered into patches.
			const float wu = u + (_fbm(u, v, 8, 8, 3, 71u) - 0.5f) * 0.04f;
			const float wv = v + (_fbm(u, v, 8, 8, 3, 73u) - 0.5f) * 0.04f;
			return _cells(wu, wv, 22, 4242u) * 0.65f + _fbm(u, v, 4, 4, 3, 89u) * 0.35f;
		}
		default: {
			// Cumulus: separate heaps with bumpy edges.
			return _fbm(u, v, 4, 4, 5, 11u) * 0.55f + _cells(u, v, 7, 23u) * 0.35f + _cells(u, v, 16, 29u) * 0.1f;
		}
	}
}

// Spreads the values evenly over 0..1 so that "coverage" means the same for every pattern.
void _equalize(Vector<float> &r_values) {
	constexpr int BINS = 4096;
	const int count = r_values.size();
	float *w = r_values.ptrw();
	LocalVector<int> histogram;
	histogram.resize(BINS);
	for (int i = 0; i < BINS; i++) {
		histogram[i] = 0;
	}
	for (int i = 0; i < count; i++) {
		histogram[MIN(int(w[i] * BINS), BINS - 1)]++;
	}
	for (int i = 1; i < BINS; i++) {
		histogram[i] += histogram[i - 1];
	}
	for (int i = 0; i < count; i++) {
		w[i] = float(histogram[MIN(int(w[i] * BINS), BINS - 1)]) / float(count);
	}
}

// Fills a channel, then spreads its values evenly over 0..1 so that "coverage" means the same for every cloud type.
void _generate_channel(Vector<float> &r_out, int p_type) {
	const int count = NOISE_SIZE * NOISE_SIZE;
	r_out.resize(count);
	float *w = r_out.ptrw();
	for (int y = 0; y < NOISE_SIZE; y++) {
		for (int x = 0; x < NOISE_SIZE; x++) {
			w[y * NOISE_SIZE + x] = CLAMP(_cloud_pattern(p_type, float(x) / float(NOISE_SIZE), float(y) / float(NOISE_SIZE)), 0.0f, 1.0f);
		}
	}
	_equalize(r_out);
}

#ifdef MODULE_NOISE_ENABLED
// Makes a tiling pattern from any Noise. One noise unit is one texel.
Ref<AtmosphericCloudPattern> _make_pattern(const Ref<Noise> &p_noise) {
	Ref<AtmosphericCloudPattern> pattern;
	pattern.instantiate();
	pattern->source = p_noise;
	pattern->values.resize(NOISE_SIZE * NOISE_SIZE);
	float *w = pattern->values.ptrw();
	const float size = float(NOISE_SIZE);
	for (int y = 0; y < NOISE_SIZE; y++) {
		for (int x = 0; x < NOISE_SIZE; x++) {
			// Noise does not repeat by itself, so the last quarter fades into what comes before the first texel.
			const float bx = Math::smoothstep(0.75f, 1.0f, float(x) / size);
			const float by = Math::smoothstep(0.75f, 1.0f, float(y) / size);
			const float top = Math::lerp(float(p_noise->get_noise_2d(x, y)), float(p_noise->get_noise_2d(x - size, y)), bx);
			const float bottom = Math::lerp(float(p_noise->get_noise_2d(x, y - size)), float(p_noise->get_noise_2d(x - size, y - size)), bx);
			w[y * NOISE_SIZE + x] = Math::lerp(top, bottom, by);
		}
	}
	// Some noise settings leave -1..1, so stretch whatever came out to 0..1 first.
	float lowest = w[0];
	float highest = w[0];
	for (int i = 1; i < NOISE_SIZE * NOISE_SIZE; i++) {
		lowest = MIN(lowest, w[i]);
		highest = MAX(highest, w[i]);
	}
	const float range = highest - lowest;
	for (int i = 0; i < NOISE_SIZE * NOISE_SIZE; i++) {
		w[i] = range > 0.0f ? (w[i] - lowest) / range : 0.5f;
	}
	_equalize(pattern->values);

	Vector<uint8_t> bytes;
	bytes.resize(NOISE_SIZE * NOISE_SIZE);
	uint8_t *b = bytes.ptrw();
	for (int i = 0; i < NOISE_SIZE * NOISE_SIZE; i++) {
		b[i] = uint8_t(pattern->values[i] * 255.0f + 0.5f);
	}
	Ref<Image> img = Image::create_from_data(NOISE_SIZE, NOISE_SIZE, false, Image::FORMAT_R8, bytes);
	img->generate_mipmaps();
	pattern->texture = ImageTexture::create_from_image(img);
	return pattern;
}
#endif

// The pattern of a set that has its own noise, made again only after the noise changed.
Ref<AtmosphericCloudPattern> _pattern_of(const Ref<AtmosphericSkySet> &p_set) {
#ifdef MODULE_NOISE_ENABLED
	if (p_set->get_cloud_pattern().is_null() && p_set->get_cloud_noise().is_valid()) {
		p_set->set_cloud_pattern(_make_pattern(p_set->get_cloud_noise()));
	}
#endif
	return p_set->get_cloud_pattern();
}

void _ensure_noise() {
	MutexLock lock(noise_mutex);
	if (cloud_noise_data.ready) {
		return;
	}
	for (int c = 0; c < AtmosphericSkySet::CLOUD_TYPE_MAX; c++) {
		_generate_channel(cloud_noise_data.channels[c], c);
	}

	Vector<uint8_t> bytes;
	bytes.resize(NOISE_SIZE * NOISE_SIZE * 4);
	uint8_t *w = bytes.ptrw();
	for (int i = 0; i < NOISE_SIZE * NOISE_SIZE; i++) {
		for (int c = 0; c < AtmosphericSkySet::CLOUD_TYPE_MAX; c++) {
			w[i * 4 + c] = uint8_t(CLAMP(cloud_noise_data.channels[c][i], 0.0f, 1.0f) * 255.0f + 0.5f);
		}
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

///////////////////////////////////////////////////////////////////////////////
// Sets

int AtmosphericSkyMaterial::_index_of(const Ref<AtmosphericSkySet> &p_set) const {
	for (int i = 0; i < sets.size(); i++) {
		if (sets[i] == p_set) {
			return i;
		}
	}
	return -1;
}

String AtmosphericSkyMaterial::_unique_name(const String &p_wanted, const Ref<AtmosphericSkySet> &p_ignore) const {
	String base = p_wanted.strip_edges();
	if (base.is_empty()) {
		base = "Set";
	}
	// Names are used in property paths, so keep them simple.
	base = base.replace("/", "_");
	String key = base;
	int n = 2;
	while (true) {
		bool used = false;
		for (const Ref<AtmosphericSkySet> &s : sets) {
			if (s != p_ignore && s->get_name() == key) {
				used = true;
				break;
			}
		}
		if (!used) {
			return key;
		}
		key = base + "_" + itos(n++);
	}
}

void AtmosphericSkyMaterial::_connect_set(const Ref<AtmosphericSkySet> &p_set) {
	p_set->connect_changed(callable_mp(this, &AtmosphericSkyMaterial::_on_set_changed).bind((uint64_t)p_set->get_instance_id()));
}

void AtmosphericSkyMaterial::_disconnect_set(const Ref<AtmosphericSkySet> &p_set) {
	const Callable c = callable_mp(this, &AtmosphericSkyMaterial::_on_set_changed).bind((uint64_t)p_set->get_instance_id());
	if (p_set->is_connected(CoreStringName(changed), c)) {
		p_set->disconnect_changed(c);
	}
}

void AtmosphericSkyMaterial::_on_set_changed(uint64_t p_id) {
	Ref<AtmosphericSkySet> s = Object::cast_to<AtmosphericSkySet>(ObjectDB::get_instance(ObjectID(p_id)));
	if (s.is_null()) {
		return;
	}
	const int idx = _index_of(s);
	if (idx < 0) {
		return;
	}
	has_auto_set = false;
	last_edited = idx;

	// A renamed set changes its property path, so the inspector has to rebuild its list.
	const String wanted = _unique_name(s->get_name(), s);
	if (wanted != s->get_name()) {
		s->set_name(wanted); // Emits "changed" again, which lands back here with a unique name.
		return;
	}
	if (set_names.size() != sets.size() || set_names[idx] != s->get_name()) {
		set_names.clear();
		for (const Ref<AtmosphericSkySet> &o : sets) {
			set_names.push_back(o->get_name());
		}
		notify_property_list_changed();
	}
	_apply();
	emit_changed();
}

Ref<AtmosphericSkySet> AtmosphericSkyMaterial::_resolve(const Variant &p_set) const {
	switch (p_set.get_type()) {
		case Variant::OBJECT: {
			Ref<AtmosphericSkySet> r = p_set;
			ERR_FAIL_COND_V_MSG(r.is_null(), Ref<AtmosphericSkySet>(), "Expected an AtmosphericSkySet, a set index or a set name.");
			return r;
		}
		case Variant::INT:
		case Variant::FLOAT: {
			const int i = p_set;
			ERR_FAIL_INDEX_V_MSG(i, sets.size(), Ref<AtmosphericSkySet>(), vformat("Set index %d is out of range.", i));
			return sets[i];
		}
		case Variant::STRING:
		case Variant::STRING_NAME: {
			const int i = find_set(p_set);
			ERR_FAIL_COND_V_MSG(i < 0, Ref<AtmosphericSkySet>(), vformat("There is no set named '%s'.", String(p_set)));
			return sets[i];
		}
		default:
			ERR_FAIL_V_MSG(Ref<AtmosphericSkySet>(), "Expected an AtmosphericSkySet, a set index or a set name.");
	}
}

Ref<AtmosphericSkySet> AtmosphericSkyMaterial::add_set(const String &p_name) {
	Ref<AtmosphericSkySet> s;
	s.instantiate();
	// A new set starts as a copy of what is shown now, which makes it easy to author a variation.
	s->set_values(current);
	// A saved set has one pattern, not a mix: take whichever shows the most.
	const Vector4 types = AtmosphericSkySet::cloud_type_weights(current[AtmosphericSkySet::find_param("cloud_type")]);
	s->set_param("cloud_type", types);
#ifdef MODULE_NOISE_ENABLED
	if (current_layers[0].pattern.is_valid() && current_layers[0].weight >= types[AtmosphericSkySet::dominant_cloud_type(types)]) {
		Ref<Noise> noise = current_layers[0].pattern->source;
		if (noise.is_valid()) {
			s->set_cloud_noise(noise->duplicate()); // Its own copy, so editing it leaves the original set alone.
		}
	}
#endif
	String wanted = p_name;
	if (wanted.is_empty()) {
		int n = sets.size() + 1;
		wanted = "Set" + itos(n);
		while (find_set(wanted) >= 0) {
			n++;
			wanted = "Set" + itos(n);
		}
	}
	s->set_name(_unique_name(wanted, Ref<AtmosphericSkySet>()));
	sets.push_back(s);
	set_names.push_back(s->get_name());
	_connect_set(s);
	has_auto_set = false;
	last_edited = sets.size() - 1;
	notify_property_list_changed();
	_apply();
	emit_changed();
	return s;
}

void AtmosphericSkyMaterial::remove_set(const Variant &p_set) {
	Ref<AtmosphericSkySet> s = _resolve(p_set);
	ERR_FAIL_COND(s.is_null());
	const int idx = _index_of(s);
	ERR_FAIL_COND_MSG(idx < 0, "That set does not belong to this material.");
	_disconnect_set(s);
	sets.remove_at(idx);
	set_names.remove_at(idx);
	has_auto_set = false;
	last_edited = CLAMP(last_edited, 0, MAX(sets.size() - 1, 0));
	if (shown_a == s || shown_b == s) {
		explicit_blend = false;
		shown_a.unref();
		shown_b.unref();
	}
	notify_property_list_changed();
	_apply();
	emit_changed();
}

int AtmosphericSkyMaterial::get_set_count() const {
	return sets.size();
}

Ref<AtmosphericSkySet> AtmosphericSkyMaterial::get_set(const Variant &p_set) const {
	return _resolve(p_set);
}

int AtmosphericSkyMaterial::find_set(const String &p_name) const {
	for (int i = 0; i < sets.size(); i++) {
		if (sets[i]->get_name() == p_name) {
			return i;
		}
	}
	return -1;
}

PackedStringArray AtmosphericSkyMaterial::get_set_names() const {
	PackedStringArray names;
	for (const Ref<AtmosphericSkySet> &s : sets) {
		names.push_back(s->get_name());
	}
	return names;
}

void AtmosphericSkyMaterial::apply_set(const Variant &p_set) {
	blend_sets(p_set, p_set, 0.0f);
}

void AtmosphericSkyMaterial::blend_sets(const Variant &p_from, const Variant &p_to, float p_weight) {
	Ref<AtmosphericSkySet> a = _resolve(p_from);
	Ref<AtmosphericSkySet> b = _resolve(p_to);
	ERR_FAIL_COND(a.is_null() || b.is_null());
	explicit_blend = true;
	shown_a = a;
	shown_b = b;
	shown_weight = CLAMP(p_weight, 0.0f, 1.0f);
	_apply();
}

Ref<AtmosphericSkySet> AtmosphericSkyMaterial::create_snapshot() const {
	Ref<AtmosphericSkySet> s;
	s.instantiate();
	s->set_values(current);
	for (int i = 0; i < AtmosphericSkySet::MAX_CLOUD_LAYERS; i++) {
		s->set_snapshot_layer(i, current_layers[i]);
	}
	return s;
}

void AtmosphericSkyMaterial::_add_set_button() {
	add_set();
}

bool AtmosphericSkyMaterial::_set(const StringName &p_name, const Variant &p_value) {
	const String key = p_name;
	if (!key.begins_with("sets/") || key == "sets/add_set") {
		return false;
	}
	const String set_name = key.substr(5);
	Ref<AtmosphericSkySet> value = p_value;
	if (has_auto_set) {
		// Sets are being loaded: the untouched set made by the constructor is not part of the saved data.
		for (const Ref<AtmosphericSkySet> &s : sets) {
			_disconnect_set(s);
		}
		sets.clear();
		set_names.clear();
		has_auto_set = false;
	}
	const int existing = find_set(set_name);
	if (value.is_null()) {
		if (existing >= 0) {
			remove_set(existing);
		}
		return true;
	}
	value->set_name(set_name);
	if (existing >= 0) {
		if (sets[existing] == value) {
			return true;
		}
		_disconnect_set(sets[existing]);
		sets.write[existing] = value;
	} else {
		sets.push_back(value);
		set_names.push_back(set_name);
	}
	_connect_set(value);
	_apply();
	return true;
}

bool AtmosphericSkyMaterial::_get(const StringName &p_name, Variant &r_ret) const {
	const String key = p_name;
	if (!key.begins_with("sets/")) {
		return false;
	}
	if (key == "sets/add_set") {
		r_ret = callable_mp(const_cast<AtmosphericSkyMaterial *>(this), &AtmosphericSkyMaterial::_add_set_button);
		return true;
	}
	const int i = find_set(key.substr(5));
	if (i < 0) {
		return false;
	}
	r_ret = sets[i];
	return true;
}

void AtmosphericSkyMaterial::_get_property_list(List<PropertyInfo> *p_list) const {
	p_list->push_back(PropertyInfo(Variant::NIL, "Sets", PROPERTY_HINT_NONE, "sets/", PROPERTY_USAGE_GROUP));
	p_list->push_back(PropertyInfo(Variant::CALLABLE, "sets/add_set", PROPERTY_HINT_TOOL_BUTTON, "Add set,Add", PROPERTY_USAGE_EDITOR));
	for (const Ref<AtmosphericSkySet> &s : sets) {
		p_list->push_back(PropertyInfo(Variant::OBJECT, "sets/" + s->get_name(), PROPERTY_HINT_RESOURCE_TYPE, "AtmosphericSkySet", PROPERTY_USAGE_DEFAULT));
	}
}

///////////////////////////////////////////////////////////////////////////////
// Showing a set

void AtmosphericSkyMaterial::_mix_cloud_noise(const Ref<AtmosphericSkySet> &p_a, const Ref<AtmosphericSkySet> &p_b, float p_weight) {
	const int type_index = AtmosphericSkySet::find_param("cloud_type");
	const Ref<AtmosphericSkySet> sides[2] = { p_a, p_b };
	const float amounts[2] = { 1.0f - p_weight, p_weight };
	Vector4 types;
	LocalVector<AtmosphericSkySet::CloudLayer> layers;
	auto add = [&](const Ref<AtmosphericCloudPattern> &p_pattern, float p_amount) {
		if (p_pattern.is_null() || p_amount <= 0.0f) {
			return;
		}
		for (AtmosphericSkySet::CloudLayer &l : layers) {
			if (l.pattern == p_pattern) {
				l.weight += p_amount;
				return;
			}
		}
		layers.push_back({ p_pattern, p_amount });
	};
	for (int s = 0; s < 2; s++) {
		if (sides[s]->has_cloud_noise()) {
			add(_pattern_of(sides[s]), amounts[s]); // Replaces the built-in type of this set.
			continue;
		}
		types += AtmosphericSkySet::cloud_type_weights(sides[s]->get_values()[type_index]) * amounts[s];
		for (int i = 0; i < AtmosphericSkySet::MAX_CLOUD_LAYERS; i++) {
			const AtmosphericSkySet::CloudLayer &l = sides[s]->get_snapshot_layer(i);
			add(l.pattern, l.weight * amounts[s]);
		}
	}

	// The shaders take two custom patterns. An interrupted transition could make a third: keep the strongest.
	float kept = 0.0f;
	for (int i = 0; i < AtmosphericSkySet::MAX_CLOUD_LAYERS; i++) {
		int best = -1;
		for (uint32_t j = 0; j < layers.size(); j++) {
			if (layers[j].weight > 0.0f && (best < 0 || layers[j].weight > layers[best].weight)) {
				best = j;
			}
		}
		current_layers[i] = best < 0 ? AtmosphericSkySet::CloudLayer() : layers[best];
		if (best >= 0) {
			kept += layers[best].weight;
			layers[best].weight = 0.0f;
		}
	}
	float dropped = 0.0f;
	for (const AtmosphericSkySet::CloudLayer &l : layers) {
		dropped += l.weight;
	}
	if (dropped > 0.0f && kept > 0.0f) {
		for (AtmosphericSkySet::CloudLayer &l : current_layers) {
			l.weight *= (kept + dropped) / kept;
		}
	}
	current.write[type_index] = types;
}

void AtmosphericSkyMaterial::_apply() {
	Ref<AtmosphericSkySet> a;
	Ref<AtmosphericSkySet> b;
	float w = 0.0f;
	if (explicit_blend && shown_a.is_valid() && shown_b.is_valid()) {
		a = shown_a;
		b = shown_b;
		w = shown_weight;
	} else if (sets.is_empty()) {
		a.instantiate();
		b = a;
	} else {
		const int idx = Engine::get_singleton()->is_editor_hint() ? CLAMP(last_edited, 0, sets.size() - 1) : 0;
		a = sets[idx];
		b = a;
	}
	if (a == b || w <= 0.0f) {
		current = a->get_values();
	} else if (w >= 1.0f) {
		current = b->get_values();
	} else {
		AtmosphericSkySet::blend_values(a->get_values(), b->get_values(), w, current);
	}
	_mix_cloud_noise(a, b, CLAMP(w, 0.0f, 1.0f));
	_push();
}

void AtmosphericSkyMaterial::_push() {
	RS *rs = RS::get_singleton();
	const RID m = _get_material();
	for (int i = 0; i < AtmosphericSkySet::param_count; i++) {
		if (!AtmosphericSkySet::param_infos[i].in_shader) {
			continue;
		}
		if (pushed[i] != current[i]) {
			pushed.write[i] = current[i];
			rs->material_set_param(m, StringName(AtmosphericSkySet::param_infos[i].name), current[i]);
		}
	}
	rs->material_set_param(m, "sun_direction", get_sun_direction());
	rs->material_set_param(m, "moon_direction", get_moon_direction());
	// Roughly one star per cell that the sky crosses in the star shader.
	rs->material_set_param(m, "star_probability", CLAMP(AtmosphericSkySet::value_float(current, "star_count") / 150000.0f, 0.0f, 1.0f));
	rs->material_set_param(m, "cloud_mode", float(int(cloud_mode)));
	rs->material_set_param(m, "cloud_type_weights", current[AtmosphericSkySet::find_param("cloud_type")]);
	const Ref<AtmosphericCloudPattern> &a = current_layers[0].pattern;
	const Ref<AtmosphericCloudPattern> &b = current_layers[1].pattern;
	rs->material_set_param(m, "cloud_custom_a", a.is_valid() ? Variant(a->texture->get_rid()) : Variant());
	rs->material_set_param(m, "cloud_custom_b", b.is_valid() ? Variant(b->texture->get_rid()) : Variant());
	rs->material_set_param(m, "cloud_custom_weights", Vector2(current_layers[0].weight, current_layers[1].weight));
}

void AtmosphericSkyMaterial::set_cloud_pattern_parameters(const Ref<ShaderMaterial> &p_material) const {
	ERR_FAIL_COND(p_material.is_null());
	p_material->set_shader_parameter("cloud_type_weights", current[AtmosphericSkySet::find_param("cloud_type")]);
	p_material->set_shader_parameter("cloud_custom_a", current_layers[0].pattern.is_valid() ? Variant(current_layers[0].pattern->texture) : Variant());
	p_material->set_shader_parameter("cloud_custom_b", current_layers[1].pattern.is_valid() ? Variant(current_layers[1].pattern->texture) : Variant());
	p_material->set_shader_parameter("cloud_custom_weights", Vector2(current_layers[0].weight, current_layers[1].weight));
}

void AtmosphericSkyMaterial::set_cloud_shader_parameters(const Ref<ShaderMaterial> &p_material) const {
	ERR_FAIL_COND(p_material.is_null());
	set_cloud_pattern_parameters(p_material);
	p_material->set_shader_parameter("cloud_noise", get_noise_texture());
	p_material->set_shader_parameter("cloud_coverage", cloud_mode == CLOUDS_NONE ? Variant(0.0f) : get_current_param("cloud_coverage"));
	p_material->set_shader_parameter("cloud_softness", get_current_param("cloud_softness"));
	p_material->set_shader_parameter("cloud_offset", cloud_offset);
	p_material->set_shader_parameter("cloud_scale", get_cloud_scale());
	p_material->set_shader_parameter("cloud_height", get_cloud_height());
	p_material->set_shader_parameter("sun_dir", get_sun_direction());
}

void AtmosphericSkyMaterial::set_cloud_mode(CloudMode p_mode) {
	if (cloud_mode == p_mode) {
		return;
	}
	cloud_mode = p_mode;
	RS::get_singleton()->material_set_param(_get_material(), "cloud_mode", float(int(cloud_mode)));
	emit_changed();
}

AtmosphericSkyMaterial::CloudMode AtmosphericSkyMaterial::get_cloud_mode() const {
	return cloud_mode;
}

Variant AtmosphericSkyMaterial::get_current_param(const StringName &p_name) const {
	const int i = AtmosphericSkySet::find_param(p_name);
	ERR_FAIL_COND_V_MSG(i < 0, Variant(), vformat("There is no sky parameter named '%s'.", String(p_name)));
	if (AtmosphericSkySet::param_infos[i].type == AtmosphericSkySet::PARAM_BOOL) {
		return float(current[i]) > 0.5f;
	}
	return current[i];
}

Vector3 AtmosphericSkyMaterial::get_sun_direction() const {
	return AtmosphericSkySet::direction_from_angles(AtmosphericSkySet::value_float(current, "sun_azimuth"), AtmosphericSkySet::value_float(current, "sun_elevation"));
}

Vector3 AtmosphericSkyMaterial::get_moon_direction() const {
	return AtmosphericSkySet::direction_from_angles(AtmosphericSkySet::value_float(current, "moon_azimuth"), AtmosphericSkySet::value_float(current, "moon_elevation"));
}

float AtmosphericSkyMaterial::get_cloud_height() const {
	return AtmosphericSkySet::value_float(current, "cloud_height");
}

float AtmosphericSkyMaterial::get_cloud_thickness() const {
	return AtmosphericSkySet::value_float(current, "cloud_thickness");
}

float AtmosphericSkyMaterial::get_cloud_scale() const {
	return AtmosphericSkySet::value_float(current, "cloud_scale");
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
	const float coverage = AtmosphericSkySet::value_float(current, "cloud_coverage");
	if (coverage < 0.01f) {
		return 0.0f;
	}
	const float density = AtmosphericSkySet::value_float(current, "cloud_density");
	const float softness = AtmosphericSkySet::value_float(current, "cloud_softness");
	const float cloud_height = get_cloud_height();
	const float cloud_thickness = get_cloud_thickness();
	const float cloud_scale = get_cloud_scale();
	_ensure_noise();

	// Mirrors `cloud_noise` / `cloud_shape` in the shader code above (mip level 0).
	const Vector4 weights = AtmosphericSkySet::cloud_type_weights(current[AtmosphericSkySet::find_param("cloud_type")]);
	auto sample = [&](const Vector2 &uv) {
		float sum = 0.0f;
		for (const AtmosphericSkySet::CloudLayer &l : current_layers) {
			if (l.pattern.is_valid() && l.weight > 0.0f) {
				sum += _sample_channel(l.pattern->values, uv) * l.weight;
			}
		}
		for (int c = 0; c < AtmosphericSkySet::CLOUD_TYPE_MAX; c++) {
			if (weights[c] > 0.0f) {
				sum += _sample_channel(cloud_noise_data.channels[c], uv) * float(weights[c]);
			}
		}
		return sum;
	};
	auto noise = [&](Vector2 p, float hf) {
		Vector2 uv = (p + cloud_offset) / (cloud_scale * 4000.0f) + Vector2(0.02f, 0.012f) * hf;
		return sample(uv) + (sample(uv * 3.0f + Vector2(0.37f, 0.71f)) - 0.5f) * 0.25f;
	};
	auto shape = [&](float n) {
		float s = MAX(softness * 0.5f, 0.03f);
		float thr = Math::lerp(1.0f, -s, coverage);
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
	float rs = AtmosphericSkySet::value_float(current, "rayleigh_strength");
	float tau_m = 21.0e-6f * 1200.0f * AtmosphericSkySet::value_float(current, "haze") * AtmosphericSkySet::value_float(current, "mie_strength") * am;
	Color t(Math::exp(-(5.8e-6f * 8000.0f * rs * am + tau_m)), Math::exp(-(13.5e-6f * 8000.0f * rs * am + tau_m)), Math::exp(-(33.1e-6f * 8000.0f * rs * am + tau_m)));
	float day = _smoothstep(-0.18f, 0.04f, s.y);
	float k = AtmosphericSkySet::value_float(current, "sun_intensity") * 0.08f * day * AtmosphericSkySet::value_float(current, "sun_enabled");
	Color sun = AtmosphericSkySet::value_color(current, "sun_color").srgb_to_linear();
	return Color(t.r * sun.r * k, t.g * sun.g * k, t.b * sun.b * k, 1.0f);
}

Color AtmosphericSkyMaterial::get_ambient_tint(const Vector3 &p_sun_direction) const {
	const Color top = AtmosphericSkySet::value_color(current, "sky_top_color").srgb_to_linear();
	const Color horizon = AtmosphericSkySet::value_color(current, "sky_horizon_color").srgb_to_linear();
	Color amb = top.lerp(horizon, 0.35f);
	const Color moon = AtmosphericSkySet::value_color(current, "moon_color").srgb_to_linear();
	const float m = AtmosphericSkySet::value_float(current, "moon_intensity") * 0.02f * AtmosphericSkySet::value_float(current, "moon_enabled");
	return Color(amb.r + moon.r * m, amb.g + moon.g * m, amb.b + moon.b * m, 1.0f);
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
	ClassDB::bind_method(D_METHOD("set_cloud_mode", "mode"), &AtmosphericSkyMaterial::set_cloud_mode);
	ClassDB::bind_method(D_METHOD("get_cloud_mode"), &AtmosphericSkyMaterial::get_cloud_mode);

	ClassDB::bind_method(D_METHOD("add_set", "name"), &AtmosphericSkyMaterial::add_set, DEFVAL(String()));
	ClassDB::bind_method(D_METHOD("remove_set", "set"), &AtmosphericSkyMaterial::remove_set);
	ClassDB::bind_method(D_METHOD("get_set_count"), &AtmosphericSkyMaterial::get_set_count);
	ClassDB::bind_method(D_METHOD("get_set", "set"), &AtmosphericSkyMaterial::get_set);
	ClassDB::bind_method(D_METHOD("find_set", "name"), &AtmosphericSkyMaterial::find_set);
	ClassDB::bind_method(D_METHOD("get_set_names"), &AtmosphericSkyMaterial::get_set_names);

	ClassDB::bind_method(D_METHOD("apply_set", "set"), &AtmosphericSkyMaterial::apply_set);
	ClassDB::bind_method(D_METHOD("blend_sets", "from", "to", "weight"), &AtmosphericSkyMaterial::blend_sets);
	ClassDB::bind_method(D_METHOD("create_snapshot"), &AtmosphericSkyMaterial::create_snapshot);

	ClassDB::bind_method(D_METHOD("get_current_param", "name"), &AtmosphericSkyMaterial::get_current_param);
	ClassDB::bind_method(D_METHOD("get_sun_direction"), &AtmosphericSkyMaterial::get_sun_direction);
	ClassDB::bind_method(D_METHOD("get_moon_direction"), &AtmosphericSkyMaterial::get_moon_direction);
	ClassDB::bind_method(D_METHOD("get_cloud_height"), &AtmosphericSkyMaterial::get_cloud_height);
	ClassDB::bind_method(D_METHOD("get_cloud_thickness"), &AtmosphericSkyMaterial::get_cloud_thickness);
	ClassDB::bind_method(D_METHOD("get_cloud_scale"), &AtmosphericSkyMaterial::get_cloud_scale);
	ClassDB::bind_method(D_METHOD("set_cloud_offset", "offset"), &AtmosphericSkyMaterial::set_cloud_offset);
	ClassDB::bind_method(D_METHOD("get_cloud_offset"), &AtmosphericSkyMaterial::get_cloud_offset);
	ClassDB::bind_method(D_METHOD("get_cloud_cover", "direction"), &AtmosphericSkyMaterial::get_cloud_cover);
	ClassDB::bind_method(D_METHOD("set_cloud_shader_parameters", "material"), &AtmosphericSkyMaterial::set_cloud_shader_parameters);
	ClassDB::bind_static_method("AtmosphericSkyMaterial", D_METHOD("get_cloud_noise_texture"), &AtmosphericSkyMaterial::get_noise_texture);

	ADD_PROPERTY(PropertyInfo(Variant::INT, "cloud_mode", PROPERTY_HINT_ENUM, "None,Sky Layer,Floating Plane,Volumetric"), "set_cloud_mode", "get_cloud_mode");

	BIND_ENUM_CONSTANT(CLOUDS_NONE);
	BIND_ENUM_CONSTANT(CLOUDS_SKY_LAYER);
	BIND_ENUM_CONSTANT(CLOUDS_FLOATING_PLANE);
	BIND_ENUM_CONSTANT(CLOUDS_VOLUMETRIC);
}

AtmosphericSkyMaterial::AtmosphericSkyMaterial() {
	_set_material(RS::get_singleton()->material_create());
	_ensure_noise();
	_ensure_shader();

	pushed.resize(AtmosphericSkySet::param_count);
	current.resize(AtmosphericSkySet::param_count);
	for (int i = 0; i < AtmosphericSkySet::param_count; i++) {
		current.write[i] = AtmosphericSkySet::get_default_value(i);
	}

	RS *rs = RS::get_singleton();
	rs->material_set_param(_get_material(), "noise_tex", cloud_noise_data.texture->get_rid());
	rs->material_set_param(_get_material(), "cloud_offset", cloud_offset);

	// A material always has at least one set to edit.
	Ref<AtmosphericSkySet> first;
	first.instantiate();
	first->set_name("Set1");
	sets.push_back(first);
	set_names.push_back("Set1");
	_connect_set(first);
	has_auto_set = true;
	_apply();
}

AtmosphericSkyMaterial::~AtmosphericSkyMaterial() {
}
