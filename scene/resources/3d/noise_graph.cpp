/**************************************************************************/
/*  noise_graph.cpp                                                       */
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

#include "noise_graph.h"

#include "core/object/class_db.h"

#include <cmath>

static const int MAX_GRAPH_NODES = 1024;

static _FORCE_INLINE_ uint32_t _hash2(int32_t p_x, int32_t p_y, uint32_t p_seed) {
	uint32_t h = p_seed * 0x9E3779B1u ^ (uint32_t)p_x * 0x85EBCA6Bu ^ (uint32_t)p_y * 0xC2B2AE35u;
	h ^= h >> 15;
	h *= 0x2C1B3C6Du;
	h ^= h >> 12;
	h *= 0x297A2D39u;
	h ^= h >> 15;
	return h;
}

// Uniform value in [-1, 1] from a hash.
static _FORCE_INLINE_ float _hash_signed(uint32_t p_hash) {
	return (float)(p_hash & 0xFFFFFFu) / 8388607.5f - 1.0f;
}

static _FORCE_INLINE_ float _fade(float p_t) {
	return p_t * p_t * p_t * (p_t * (p_t * 6.0f - 15.0f) + 10.0f);
}

static const float GRAD_X[8] = { 1.0f, 0.0f, -1.0f, 0.0f, 0.70710678f, -0.70710678f, 0.70710678f, -0.70710678f };
static const float GRAD_Y[8] = { 0.0f, 1.0f, 0.0f, -1.0f, 0.70710678f, 0.70710678f, -0.70710678f, -0.70710678f };

static _FORCE_INLINE_ float _grad(uint32_t p_hash, float p_dx, float p_dy) {
	const uint32_t g = (p_hash >> 8) & 7u;
	return GRAD_X[g] * p_dx + GRAD_Y[g] * p_dy;
}

// Every base noise returns a value in [-1, 1].
static float _perlin(double p_x, double p_y, uint32_t p_seed) {
	const int32_t xi = (int32_t)std::floor(p_x);
	const int32_t yi = (int32_t)std::floor(p_y);
	const float fx = (float)(p_x - (double)xi);
	const float fy = (float)(p_y - (double)yi);
	const float n00 = _grad(_hash2(xi, yi, p_seed), fx, fy);
	const float n10 = _grad(_hash2(xi + 1, yi, p_seed), fx - 1.0f, fy);
	const float n01 = _grad(_hash2(xi, yi + 1, p_seed), fx, fy - 1.0f);
	const float n11 = _grad(_hash2(xi + 1, yi + 1, p_seed), fx - 1.0f, fy - 1.0f);
	const float u = _fade(fx);
	const float v = _fade(fy);
	const float top = n00 + (n10 - n00) * u;
	const float bottom = n01 + (n11 - n01) * u;
	return CLAMP((top + (bottom - top) * v) * 1.41421356f, -1.0f, 1.0f);
}

static float _value_noise(double p_x, double p_y, uint32_t p_seed) {
	const int32_t xi = (int32_t)std::floor(p_x);
	const int32_t yi = (int32_t)std::floor(p_y);
	const float fx = (float)(p_x - (double)xi);
	const float fy = (float)(p_y - (double)yi);
	const float n00 = _hash_signed(_hash2(xi, yi, p_seed));
	const float n10 = _hash_signed(_hash2(xi + 1, yi, p_seed));
	const float n01 = _hash_signed(_hash2(xi, yi + 1, p_seed));
	const float n11 = _hash_signed(_hash2(xi + 1, yi + 1, p_seed));
	const float u = _fade(fx);
	const float v = _fade(fy);
	const float top = n00 + (n10 - n00) * u;
	const float bottom = n01 + (n11 - n01) * u;
	return top + (bottom - top) * v;
}

static float _cellular(double p_x, double p_y, uint32_t p_seed, int p_type) {
	const int32_t xi = (int32_t)std::floor(p_x);
	const int32_t yi = (int32_t)std::floor(p_y);
	const float fx = (float)(p_x - (double)xi);
	const float fy = (float)(p_y - (double)yi);
	float f1 = 1000.0f;
	float f2 = 1000.0f;
	uint32_t best = 0;
	for (int j = -1; j <= 1; j++) {
		for (int i = -1; i <= 1; i++) {
			const uint32_t h = _hash2(xi + i, yi + j, p_seed);
			const float px = (float)i + (float)(h & 0xFFFFu) / 65536.0f;
			const float py = (float)j + (float)(h >> 16) / 65536.0f;
			const float dx = px - fx;
			const float dy = py - fy;
			const float d = std::sqrt(dx * dx + dy * dy);
			if (d < f1) {
				f2 = f1;
				f1 = d;
				best = h;
			} else if (d < f2) {
				f2 = d;
			}
		}
	}
	switch (p_type) {
		case NoiseGraph::NOISE_CELLULAR_EDGE:
			return MIN(f2 - f1, 1.0f) * 2.0f - 1.0f;
		case NoiseGraph::NOISE_CELLULAR_VALUE:
			return _hash_signed(_hash2((int32_t)(best & 0xFFFFu), (int32_t)(best >> 16), p_seed + 7u));
		default:
			return MIN(f1, 1.0f) * 2.0f - 1.0f;
	}
}

static float _base_noise(int p_type, double p_x, double p_y, uint32_t p_seed) {
	switch (p_type) {
		case NoiseGraph::NOISE_VALUE:
			return _value_noise(p_x, p_y, p_seed);
		case NoiseGraph::NOISE_CELLULAR:
		case NoiseGraph::NOISE_CELLULAR_EDGE:
		case NoiseGraph::NOISE_CELLULAR_VALUE:
			return _cellular(p_x, p_y, p_seed, p_type);
		default:
			return _perlin(p_x, p_y, p_seed);
	}
}

float NoiseGraph::_eval_noise(const Node &p_node, double p_x, double p_y) const {
	double x = p_x * (double)p_node.f[0];
	double y = p_y * (double)p_node.f[0];
	const float lacunarity = p_node.f[1];
	const float gain = p_node.f[2];
	const float norm = p_node.f[3];
	float amp = 1.0f;
	float sum = 0.0f;
	float weight = 1.0f;
	for (int o = 0; o < p_node.i2; o++) {
		const float v = _base_noise(p_node.i0, x, y, p_node.seed + (uint32_t)o * 1013u);
		switch (p_node.i1) {
			case FRACTAL_RIDGED: {
				float s = 1.0f - std::fabs(v);
				s *= s;
				s *= weight;
				weight = CLAMP(s * 2.0f, 0.0f, 1.0f);
				sum += (s * 2.0f - 1.0f) * amp;
			} break;
			case FRACTAL_BILLOW:
				sum += (2.0f * std::fabs(v) - 1.0f) * amp;
				break;
			default:
				sum += v * amp;
				break;
		}
		x *= (double)lacunarity;
		y *= (double)lacunarity;
		amp *= gain;
	}
	return CLAMP(sum * norm, -1.0f, 1.0f);
}

float NoiseGraph::_eval(int p_id, double p_x, double p_y) const {
	const Node &n = nodes[p_id];
	switch (n.type) {
		case NODE_CONSTANT:
			return n.f[0];
		case NODE_NOISE:
			return _eval_noise(n, p_x, p_y);
		case NODE_POSITION:
			return (float)(n.i0 == 0 ? p_x : p_y);
		case NODE_RADIAL: {
			const double dx = p_x - (double)n.f[0];
			const double dy = p_y - (double)n.f[1];
			const float d = (float)std::sqrt(dx * dx + dy * dy);
			const float t = CLAMP(1.0f - d / n.f[2], 0.0f, 1.0f);
			return (float)std::pow((double)t, (double)n.f[3]);
		}
		case NODE_WARP: {
			const double wx = p_x + (double)(_eval(n.b, p_x, p_y) * n.f[0]);
			const double wy = p_y + (double)(_eval(n.c, p_x, p_y) * n.f[0]);
			return _eval(n.a, wx, wy);
		}
		case NODE_CURL: {
			const double e = (double)n.f[0];
			if (n.i0 == 0) {
				return (_eval(n.a, p_x, p_y + e) - _eval(n.a, p_x, p_y - e)) / (2.0f * n.f[0]) * n.f[1];
			}
			return -(_eval(n.a, p_x + e, p_y) - _eval(n.a, p_x - e, p_y)) / (2.0f * n.f[0]) * n.f[1];
		}
		case NODE_MATH: {
			const float a = _eval(n.a, p_x, p_y);
			const float b = n.b >= 0 ? _eval(n.b, p_x, p_y) : n.f[0];
			switch (n.i0) {
				case MATH_ADD:
					return a + b;
				case MATH_SUBTRACT:
					return a - b;
				case MATH_MULTIPLY:
					return a * b;
				case MATH_MINIMUM:
					return MIN(a, b);
				case MATH_MAXIMUM:
					return MAX(a, b);
				case MATH_POWER:
					return (float)std::pow((double)MAX(a, 0.0f), (double)b);
				case MATH_ABS:
					return std::fabs(a);
				default:
					return -a;
			}
		}
		case NODE_REMAP: {
			const float v = _eval(n.a, p_x, p_y);
			const float in_range = n.f[1] - n.f[0];
			float t = in_range != 0.0f ? (v - n.f[0]) / in_range : 0.0f;
			if (n.i0 != 0) {
				t = CLAMP(t, 0.0f, 1.0f);
			}
			return n.f[2] + (n.f[3] - n.f[2]) * t;
		}
		case NODE_CURVE: {
			const float v = _eval(n.a, p_x, p_y);
			const float in_range = n.f[1] - n.f[0];
			return FloatGrid::sample_lut(n.lut, in_range != 0.0f ? (v - n.f[0]) / in_range : 0.0f);
		}
		case NODE_BLEND: {
			const float a = _eval(n.a, p_x, p_y);
			const float b = _eval(n.b, p_x, p_y);
			const float t = n.c >= 0 ? CLAMP(_eval(n.c, p_x, p_y), 0.0f, 1.0f) : n.f[0];
			return a + (b - a) * t;
		}
		case NODE_FAST_NOISE:
#ifdef MODULE_NOISE_ENABLED
			return n.noise->get_noise_2d((real_t)p_x, (real_t)p_y);
#else
			return 0.0f;
#endif
		case NODE_GRID:
			return n.grid->sample(Vector2((real_t)((p_x - (double)n.f[0]) / (double)n.f[2]), (real_t)((p_y - (double)n.f[1]) / (double)n.f[2])));
		case NODE_WARP_SCALED: {
			const float amplitude = _eval(n.i0, p_x, p_y);
			const double wx = p_x + (double)(_eval(n.b, p_x, p_y) * amplitude);
			const double wy = p_y + (double)(_eval(n.c, p_x, p_y) * amplitude);
			return _eval(n.a, wx, wy);
		}
	}
	return 0.0f;
}

bool NoiseGraph::_check_input(int p_id, const char *p_what) const {
	ERR_FAIL_COND_V_MSG(p_id < 0 || p_id >= (int)nodes.size(), false, vformat("Invalid node id %d for %s. A node can only use nodes created before it.", p_id, p_what));
	return true;
}

int NoiseGraph::_add(const Node &p_node) {
	ERR_FAIL_COND_V_MSG((int)nodes.size() >= MAX_GRAPH_NODES, -1, "NoiseGraph has too many nodes.");
	nodes.push_back(p_node);
	return (int)nodes.size() - 1;
}

int NoiseGraph::add_constant(float p_value) {
	Node n;
	n.type = NODE_CONSTANT;
	n.f[0] = p_value;
	return _add(n);
}

int NoiseGraph::add_noise(NoiseType p_type, FractalType p_fractal, float p_frequency, int p_octaves, float p_lacunarity, float p_gain, int p_seed) {
	Node n;
	n.type = NODE_NOISE;
	n.i0 = p_type;
	n.i1 = p_fractal;
	n.i2 = CLAMP(p_octaves, 1, 16);
	n.f[0] = p_frequency;
	n.f[1] = p_lacunarity;
	n.f[2] = p_gain;
	float amp = 1.0f;
	float sum = 0.0f;
	for (int i = 0; i < n.i2; i++) {
		sum += amp;
		amp *= p_gain;
	}
	n.f[3] = sum > 0.00001f ? 1.0f / sum : 1.0f;
	n.seed = (uint32_t)p_seed;
	return _add(n);
}

int NoiseGraph::add_position(int p_axis) {
	ERR_FAIL_INDEX_V_MSG(p_axis, 2, -1, "Axis must be 0 (x) or 1 (y).");
	Node n;
	n.type = NODE_POSITION;
	n.i0 = p_axis;
	return _add(n);
}

int NoiseGraph::add_radial(const Vector2 &p_center, float p_radius, float p_falloff) {
	ERR_FAIL_COND_V_MSG(p_radius <= 0.0f, -1, "Radius must be greater than 0.");
	Node n;
	n.type = NODE_RADIAL;
	n.f[0] = p_center.x;
	n.f[1] = p_center.y;
	n.f[2] = p_radius;
	n.f[3] = MAX(p_falloff, 0.0f);
	return _add(n);
}

int NoiseGraph::add_warp(int p_input, int p_warp_x, int p_warp_y, float p_amplitude) {
	if (!_check_input(p_input, "warp input") || !_check_input(p_warp_x, "warp x") || !_check_input(p_warp_y, "warp y")) {
		return -1;
	}
	Node n;
	n.type = NODE_WARP;
	n.a = p_input;
	n.b = p_warp_x;
	n.c = p_warp_y;
	n.f[0] = p_amplitude;
	return _add(n);
}

int NoiseGraph::add_curl(int p_input, int p_component, float p_epsilon, float p_strength) {
	if (!_check_input(p_input, "curl input")) {
		return -1;
	}
	ERR_FAIL_INDEX_V_MSG(p_component, 2, -1, "Component must be 0 (x) or 1 (y).");
	Node n;
	n.type = NODE_CURL;
	n.a = p_input;
	n.i0 = p_component;
	n.f[0] = MAX(p_epsilon, 0.00001f);
	n.f[1] = p_strength;
	return _add(n);
}

int NoiseGraph::add_math(MathOp p_op, int p_a, int p_b, float p_constant) {
	if (!_check_input(p_a, "math a")) {
		return -1;
	}
	if (p_b >= 0 && !_check_input(p_b, "math b")) {
		return -1;
	}
	Node n;
	n.type = NODE_MATH;
	n.i0 = p_op;
	n.a = p_a;
	n.b = p_b;
	n.f[0] = p_constant;
	return _add(n);
}

int NoiseGraph::add_remap(int p_input, float p_in_min, float p_in_max, float p_out_min, float p_out_max, bool p_clamp) {
	if (!_check_input(p_input, "remap input")) {
		return -1;
	}
	Node n;
	n.type = NODE_REMAP;
	n.a = p_input;
	n.i0 = p_clamp ? 1 : 0;
	n.f[0] = p_in_min;
	n.f[1] = p_in_max;
	n.f[2] = p_out_min;
	n.f[3] = p_out_max;
	return _add(n);
}

int NoiseGraph::add_curve(int p_input, const Ref<Curve> &p_curve, float p_in_min, float p_in_max) {
	if (!_check_input(p_input, "curve input")) {
		return -1;
	}
	ERR_FAIL_COND_V_MSG(p_curve.is_null(), -1, "add_curve() needs a Curve.");
	Node n;
	n.type = NODE_CURVE;
	n.a = p_input;
	n.f[0] = p_in_min;
	n.f[1] = p_in_max;
	n.lut = FloatGrid::bake_curve_lut(p_curve);
	return _add(n);
}

int NoiseGraph::add_blend(int p_a, int p_b, int p_weight_node, float p_weight) {
	if (!_check_input(p_a, "blend a") || !_check_input(p_b, "blend b")) {
		return -1;
	}
	if (p_weight_node >= 0 && !_check_input(p_weight_node, "blend weight")) {
		return -1;
	}
	Node n;
	n.type = NODE_BLEND;
	n.a = p_a;
	n.b = p_b;
	n.c = p_weight_node;
	n.f[0] = CLAMP(p_weight, 0.0f, 1.0f);
	return _add(n);
}

#ifdef MODULE_NOISE_ENABLED
int NoiseGraph::add_fast_noise(const Ref<Noise> &p_noise) {
	ERR_FAIL_COND_V_MSG(p_noise.is_null(), -1, "add_fast_noise() needs a FastNoiseLite.");
	Node n;
	n.type = NODE_FAST_NOISE;
	// A private copy, so changing the resource later cannot alter the graph while another thread samples it.
	n.noise = p_noise->duplicate();
	ERR_FAIL_COND_V(n.noise.is_null(), -1);
	return _add(n);
}
#endif

int NoiseGraph::add_grid(const Ref<FloatGrid> &p_grid, const Vector2 &p_origin, float p_cell_size) {
	ERR_FAIL_COND_V_MSG(p_grid.is_null(), -1, "add_grid() needs a FloatGrid.");
	ERR_FAIL_COND_V_MSG(p_cell_size <= 0.0f, -1, "Cell size must be greater than 0.");
	Node n;
	n.type = NODE_GRID;
	n.grid = p_grid->copy();
	n.f[0] = p_origin.x;
	n.f[1] = p_origin.y;
	n.f[2] = p_cell_size;
	return _add(n);
}

int NoiseGraph::add_warp_scaled(int p_input, int p_warp_x, int p_warp_y, int p_amplitude) {
	if (!_check_input(p_input, "warp input") || !_check_input(p_warp_x, "warp x") || !_check_input(p_warp_y, "warp y") || !_check_input(p_amplitude, "warp amplitude")) {
		return -1;
	}
	Node n;
	n.type = NODE_WARP_SCALED;
	n.a = p_input;
	n.b = p_warp_x;
	n.c = p_warp_y;
	n.i0 = p_amplitude;
	return _add(n);
}

void NoiseGraph::set_output(int p_node) {
	ERR_FAIL_COND_MSG(p_node >= (int)nodes.size(), "Invalid output node id.");
	output_node = p_node < 0 ? -1 : p_node;
}

void NoiseGraph::clear() {
	nodes.clear();
	output_node = -1;
}

float NoiseGraph::sample(const Vector2 &p_position) const {
	ERR_FAIL_COND_V_MSG(nodes.is_empty(), 0.0f, "NoiseGraph has no nodes.");
	return _eval(_get_output(), p_position.x, p_position.y);
}

PackedFloat32Array NoiseGraph::sample_points(const PackedVector2Array &p_points) const {
	PackedFloat32Array out;
	ERR_FAIL_COND_V_MSG(nodes.is_empty(), out, "NoiseGraph has no nodes.");
	out.resize(p_points.size());
	float *w = out.ptrw();
	const Vector2 *r = p_points.ptr();
	const int o = _get_output();
	for (int i = 0; i < p_points.size(); i++) {
		w[i] = _eval(o, r[i].x, r[i].y);
	}
	return out;
}

void NoiseGraph::_fill(float *r_dst, int p_width, int p_height, const Vector2 &p_origin, float p_step) const {
	const int o = _get_output();
	for (int y = 0; y < p_height; y++) {
		// Rounded to the precision of Vector2, so a grid cell and sample() at the same position give the same value.
		const real_t wy = (real_t)((double)p_origin.y + (double)y * (double)p_step);
		for (int x = 0; x < p_width; x++) {
			r_dst[y * p_width + x] = _eval(o, (real_t)((double)p_origin.x + (double)x * (double)p_step), wy);
		}
	}
}

Ref<FloatGrid> NoiseGraph::generate(int p_width, int p_height, const Vector2 &p_origin, float p_step) const {
	ERR_FAIL_COND_V_MSG(nodes.is_empty(), Ref<FloatGrid>(), "NoiseGraph has no nodes.");
	Ref<FloatGrid> g = FloatGrid::create(p_width, p_height, 0.0f);
	ERR_FAIL_COND_V(g.is_null(), Ref<FloatGrid>());
	PackedFloat32Array data;
	data.resize(p_width * p_height);
	_fill(data.ptrw(), p_width, p_height, p_origin, p_step);
	g->set_data(data);
	return g;
}

void NoiseGraph::fill_grid(const Ref<FloatGrid> &p_grid, const Vector2 &p_origin, float p_step) const {
	ERR_FAIL_COND_MSG(nodes.is_empty(), "NoiseGraph has no nodes.");
	ERR_FAIL_COND(p_grid.is_null());
	PackedFloat32Array data;
	data.resize(p_grid->get_width() * p_grid->get_height());
	_fill(data.ptrw(), p_grid->get_width(), p_grid->get_height(), p_origin, p_step);
	p_grid->set_data(data);
}

void NoiseGraph::_bind_methods() {
	ClassDB::bind_method(D_METHOD("add_constant", "value"), &NoiseGraph::add_constant);
	ClassDB::bind_method(D_METHOD("add_noise", "type", "fractal", "frequency", "octaves", "lacunarity", "gain", "seed"), &NoiseGraph::add_noise, DEFVAL(NOISE_PERLIN), DEFVAL(FRACTAL_FBM), DEFVAL(0.01f), DEFVAL(4), DEFVAL(2.0f), DEFVAL(0.5f), DEFVAL(0));
	ClassDB::bind_method(D_METHOD("add_position", "axis"), &NoiseGraph::add_position);
	ClassDB::bind_method(D_METHOD("add_radial", "center", "radius", "falloff"), &NoiseGraph::add_radial, DEFVAL(1.0f));
	ClassDB::bind_method(D_METHOD("add_warp", "input", "warp_x", "warp_y", "amplitude"), &NoiseGraph::add_warp);
	ClassDB::bind_method(D_METHOD("add_curl", "input", "component", "epsilon", "strength"), &NoiseGraph::add_curl, DEFVAL(1.0f), DEFVAL(1.0f));
	ClassDB::bind_method(D_METHOD("add_math", "op", "a", "b", "constant"), &NoiseGraph::add_math, DEFVAL(-1), DEFVAL(0.0f));
	ClassDB::bind_method(D_METHOD("add_remap", "input", "in_min", "in_max", "out_min", "out_max", "clamp"), &NoiseGraph::add_remap, DEFVAL(true));
	ClassDB::bind_method(D_METHOD("add_curve", "input", "curve", "in_min", "in_max"), &NoiseGraph::add_curve, DEFVAL(0.0f), DEFVAL(1.0f));
	ClassDB::bind_method(D_METHOD("add_blend", "a", "b", "weight_node", "weight"), &NoiseGraph::add_blend, DEFVAL(-1), DEFVAL(0.5f));

#ifdef MODULE_NOISE_ENABLED
	ClassDB::bind_method(D_METHOD("add_fast_noise", "noise"), &NoiseGraph::add_fast_noise);
#endif
	ClassDB::bind_method(D_METHOD("add_grid", "grid", "origin", "cell_size"), &NoiseGraph::add_grid, DEFVAL(Vector2()), DEFVAL(1.0f));
	ClassDB::bind_method(D_METHOD("add_warp_scaled", "input", "warp_x", "warp_y", "amplitude_node"), &NoiseGraph::add_warp_scaled);

	ClassDB::bind_method(D_METHOD("set_output", "node"), &NoiseGraph::set_output);
	ClassDB::bind_method(D_METHOD("get_output"), &NoiseGraph::get_output);
	ClassDB::bind_method(D_METHOD("get_node_count"), &NoiseGraph::get_node_count);
	ClassDB::bind_method(D_METHOD("clear"), &NoiseGraph::clear);

	ClassDB::bind_method(D_METHOD("sample", "position"), &NoiseGraph::sample);
	ClassDB::bind_method(D_METHOD("sample_points", "points"), &NoiseGraph::sample_points);
	ClassDB::bind_method(D_METHOD("generate", "width", "height", "origin", "step"), &NoiseGraph::generate, DEFVAL(Vector2()), DEFVAL(1.0f));
	ClassDB::bind_method(D_METHOD("fill_grid", "grid", "origin", "step"), &NoiseGraph::fill_grid, DEFVAL(Vector2()), DEFVAL(1.0f));

	BIND_ENUM_CONSTANT(NOISE_PERLIN);
	BIND_ENUM_CONSTANT(NOISE_VALUE);
	BIND_ENUM_CONSTANT(NOISE_CELLULAR);
	BIND_ENUM_CONSTANT(NOISE_CELLULAR_EDGE);
	BIND_ENUM_CONSTANT(NOISE_CELLULAR_VALUE);

	BIND_ENUM_CONSTANT(FRACTAL_FBM);
	BIND_ENUM_CONSTANT(FRACTAL_RIDGED);
	BIND_ENUM_CONSTANT(FRACTAL_BILLOW);

	BIND_ENUM_CONSTANT(MATH_ADD);
	BIND_ENUM_CONSTANT(MATH_SUBTRACT);
	BIND_ENUM_CONSTANT(MATH_MULTIPLY);
	BIND_ENUM_CONSTANT(MATH_MINIMUM);
	BIND_ENUM_CONSTANT(MATH_MAXIMUM);
	BIND_ENUM_CONSTANT(MATH_POWER);
	BIND_ENUM_CONSTANT(MATH_ABS);
	BIND_ENUM_CONSTANT(MATH_NEGATE);
}
