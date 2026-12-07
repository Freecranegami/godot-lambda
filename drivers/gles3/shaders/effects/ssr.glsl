/**************************************************************************/
/*  ssr.glsl                                                              */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                                */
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
/* permit persons to whom the Software is furnished to do so, subject to   */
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

// Screen-space reflections for the Compatibility (OpenGL ES 3) renderer.
//
// This is a fragment-only, screen-space ray march: no compute shaders, no
// storage buffers, no RenderingDevice. It runs on a half-resolution target
// before the tonemapping post pass and reuses the Environment SSR properties
// (max steps, fade in/out, depth tolerance).
//
// Normals and roughness come from a half-resolution prepass (view-space
// normals packed in RGB, material roughness in alpha) that is rendered from
// the opaque list before the color pass. Where the prepass has no data, the
// normal falls back to depth-derived derivatives.

/* clang-format off */
#[modes]
mode_default =

#[vertex]

layout(location = 0) in vec2 vertex_attrib;

out vec2 uv_interp;

void main() {
	uv_interp = vertex_attrib * 0.5 + 0.5;
	gl_Position = vec4(vertex_attrib, 1.0, 1.0);
}

#[fragment]

in vec2 uv_interp;

// Scene color, sRGB encoded (same texture the post pass shades).
uniform sampler2D source_color; // texunit:0
uniform sampler2D depth_buffer; // texunit:1
// Half-resolution prepass: view-space normal in RGB, material roughness in A.
uniform sampler2D normal_roughness; // texunit:2

uniform mat4 inv_projection;
uniform mat4 projection;
uniform int max_steps;
uniform float fade_in;
uniform float fade_out;
uniform float depth_tolerance;
uniform float reflection_strength;

layout(location = 0) out vec4 frag_color;

const int HARD_STEP_LIMIT = 96;

// Reconstruct the view-space position for a depth texture sample.
vec3 view_position(vec2 p_uv, float p_depth) {
	vec4 ndc = vec4(p_uv * 2.0 - 1.0, p_depth * 2.0 - 1.0, 1.0);
	vec4 view = inv_projection * ndc;
	return view.xyz / view.w;
}

void main() {
	float depth = textureLod(depth_buffer, uv_interp, 0.0).r;

	// Clear depth is 0 with reverse-Z; those pixels have nothing to reflect.
	if (depth <= 0.0) {
		frag_color = vec4(0.0);
		return;
	}

	vec3 view_pos = view_position(uv_interp, depth);
	vec3 view_dir = normalize(view_pos);

	// The prepass is rendered at the same half resolution as this target, so the
	// normal/roughness texel lines up with the reflection pixel.
	vec4 nr_sample = textureLod(normal_roughness, uv_interp, 0.0);
	vec3 normal;
	float roughness;
	if (dot(nr_sample.rgb, nr_sample.rgb) < 0.01) {
		// Nothing was written here (sky, alpha-tested hole, culled surface):
		// fall back to the depth-derived normal and a rough estimate.
		normal = normalize(cross(dFdx(view_pos), dFdy(view_pos)));
		if (dot(normal, view_dir) > 0.0) {
			normal = -normal;
		}
		roughness = 0.25;
	} else {
		normal = normalize(nr_sample.rgb * 2.0 - 1.0);
		roughness = clamp(nr_sample.a, 0.02, 1.0);
	}

	vec3 ray_dir = reflect(view_dir, normal);

	// Rays pointing back towards the camera cannot hit anything in front of it.
	if (ray_dir.z >= 0.0) {
		frag_color = vec4(0.0);
		return;
	}

	// Fresnel response plus a roughness attenuation: rough surfaces reflect
	// less and over a shorter range (no roughness blur without a jitter pattern).
	float fresnel = pow(1.0 - clamp(dot(-view_dir, normal), 0.0, 1.0), 3.0);
	float roughness_weight = mix(1.0, 0.25, roughness * roughness);
	float weight = mix(0.05, 1.0, fresnel) * roughness_weight * reflection_strength;
	float max_distance = fade_out * mix(1.0, 0.45, roughness);

	// Start the ray slightly off the surface to avoid self-intersection.
	vec3 ray_pos = view_pos + normal * max(0.01, -view_pos.z * 0.002);
	float prev_z = ray_pos.z;

	// Step size grows with distance so a few steps cover a usable range.
	float step_len = max(0.05, -view_pos.z * 0.02);
	float traveled = 0.0;

	vec2 hit_uv = vec2(-1.0);
	float hit_fade = 0.0;

	int steps = min(max_steps, HARD_STEP_LIMIT);
	for (int i = 0; i < HARD_STEP_LIMIT; i++) {
		if (i >= steps) {
			break;
		}

		traveled += step_len;
		if (traveled > max_distance) {
			break;
		}

		ray_pos += ray_dir * step_len;
		step_len *= 1.12; // Geometric growth: cheap long-range tracing.

		vec4 clip = projection * vec4(ray_pos, 1.0);
		if (clip.w <= 0.0) {
			break;
		}

		vec2 sample_uv = (clip.xy / clip.w) * 0.5 + 0.5;
		if (sample_uv.x < 0.0 || sample_uv.x > 1.0 || sample_uv.y < 0.0 || sample_uv.y > 1.0) {
			break;
		}

		float sample_depth = textureLod(depth_buffer, sample_uv, 0.0).r;
		if (sample_depth <= 0.0) {
			prev_z = ray_pos.z;
			continue;
		}

		float scene_z = view_position(sample_uv, sample_depth).z;

		// Both values are negative; a ray is behind the surface once ray_z < scene_z.
		if (ray_pos.z < scene_z && prev_z > scene_z) {
			float thickness = depth_tolerance * max(1.0, abs(scene_z));
			if (abs(ray_pos.z - scene_z) < thickness) {
				hit_uv = sample_uv;
				hit_fade = smoothstep(fade_in, fade_in + 0.5, traveled) *
						(1.0 - smoothstep(max_distance * 0.75, max_distance, traveled));
			}
			break;
		}

		prev_z = ray_pos.z;
	}

	if (hit_uv.x < 0.0) {
		frag_color = vec4(0.0);
		return;
	}

	// Fade reflections near the screen border, where rays leave the visible scene.
	vec2 edge = smoothstep(vec2(0.0), vec2(0.06), hit_uv) *
			smoothstep(vec2(0.0), vec2(0.06), vec2(1.0) - hit_uv);

	vec3 reflected = textureLod(source_color, hit_uv, 0.0).rgb;
	frag_color = vec4(reflected * weight * hit_fade * edge.x * edge.y, 1.0);
}
