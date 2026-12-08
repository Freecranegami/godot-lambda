/**************************************************************************/
/*  ssil.glsl                                                             */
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

// Screen-space indirect lighting for the Compatibility (OpenGL ES 3) renderer.
//
// This is a cheap one-bounce gather: for every pixel it samples the lit scene
// colour inside a view-space hemisphere and filters it by depth and normal
// similarity. It reuses the half-resolution normal/roughness prepass that the
// Compatibility SSR pass renders, so no extra geometry pass is needed.
//
// It is a post-process approximation, not a physical GI solution: there is no
// ray tracing, no multi-bounce and no temporal accumulation. The Environment
// SSIL properties (radius, intensity, sharpness, normal rejection) drive it.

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

// Lit scene colour, sRGB encoded.
uniform sampler2D source_color; // texunit:0
uniform sampler2D depth_buffer; // texunit:1
// Half-resolution prepass: view-space normal in RGB, material roughness in A.
uniform sampler2D normal_roughness; // texunit:2

uniform mat4 inv_projection;
uniform float radius;
uniform float intensity;
uniform float sharpness;
uniform float normal_rejection;

layout(location = 0) out vec4 frag_color;

const int SAMPLE_COUNT = 16;

vec3 view_position(vec2 p_uv, float p_depth) {
	vec4 ndc = vec4(p_uv * 2.0 - 1.0, p_depth * 2.0 - 1.0, 1.0);
	vec4 view = inv_projection * ndc;
	return view.xyz / view.w;
}

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453);
}

void main() {
	float depth = textureLod(depth_buffer, uv_interp, 0.0).r;

	// Clear depth is 0 with reverse-Z; there is no surface to light here.
	if (depth <= 0.0) {
		frag_color = vec4(0.0);
		return;
	}

	vec4 nr_sample = textureLod(normal_roughness, uv_interp, 0.0);
	if (dot(nr_sample.rgb, nr_sample.rgb) < 0.01) {
		// Nothing was written by the opaque prepass (sky or culled surface).
		frag_color = vec4(0.0);
		return;
	}

	vec3 normal = normalize(nr_sample.rgb * 2.0 - 1.0);
	vec3 view_pos = view_position(uv_interp, depth);

	// Approximate a world-space radius in UV units at this depth.
	float screen_radius = clamp(radius / max(0.1, -view_pos.z) * 0.5, 0.0015, 0.1);

	// Rotate the sample pattern per pixel to trade banding for noise.
	float angle = hash(gl_FragCoord.xy) * 6.28318530718;

	vec3 accum = vec3(0.0);
	float weight_sum = 0.0;

	for (int i = 0; i < SAMPLE_COUNT; i++) {
		float fi = float(i);
		float r = sqrt((fi + 0.5) / float(SAMPLE_COUNT)) * screen_radius;
		float a = angle + fi * 2.39996323;
		vec2 sample_uv = uv_interp + vec2(cos(a), sin(a)) * r;

		if (sample_uv.x < 0.0 || sample_uv.x > 1.0 || sample_uv.y < 0.0 || sample_uv.y > 1.0) {
			continue;
		}

		float sample_depth = textureLod(depth_buffer, sample_uv, 0.0).r;
		if (sample_depth <= 0.0) {
			continue;
		}

		vec3 sample_pos = view_position(sample_uv, sample_depth);
		vec3 delta = sample_pos - view_pos;
		float dist = length(delta);
		if (dist < 0.01 || dist > radius * 2.0) {
			continue;
		}

		// Only gather from the hemisphere above the receiving surface.
		float ndl = dot(normal, delta / dist);
		if (ndl <= 0.0) {
			continue;
		}

		vec4 sample_nr = textureLod(normal_roughness, sample_uv, 0.0);
		float normal_weight = 1.0;
		if (dot(sample_nr.rgb, sample_nr.rgb) > 0.01) {
			vec3 sample_normal = normalize(sample_nr.rgb * 2.0 - 1.0);
			// Favor surfaces facing the receiver. normal_rejection controls how
			// strongly mismatched normals are rejected.
			normal_weight = pow(clamp(dot(sample_normal, normal), 0.0, 1.0), max(normal_rejection, 0.001));
		}

		float spatial_weight = 1.0 / (1.0 + dist * dist * mix(1.0, 4.0, clamp(sharpness, 0.0, 1.0)));
		float w = ndl * normal_weight * spatial_weight;

		accum += textureLod(source_color, sample_uv, 0.0).rgb * w;
		weight_sum += w;
	}

	if (weight_sum <= 0.0001) {
		frag_color = vec4(0.0);
		return;
	}

	// Normalizing the gather gives roughly one bounce worth of neighbourhood
	// radiance; scale it down so the default intensity is a subtle bounce.
	vec3 indirect = accum / weight_sum;
	frag_color = vec4(indirect * intensity * 0.25, 1.0);
}
