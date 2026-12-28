/**************************************************************************/
/*  noise_graph.h                                                         */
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

#pragma once

#include "core/object/ref_counted.h"
#include "scene/resources/3d/float_grid.h"

#include "modules/modules_enabled.gen.h" // For noise.
#ifdef MODULE_NOISE_ENABLED
#include "modules/noise/noise.h"
#endif

// A small node graph of 2D noise operations that is evaluated natively. Nodes are added from script, each add_*()
// returns the id of the new node, and a node can only use nodes created before it. Once built, a graph is read-only
// during evaluation, so one graph can be sampled from several threads at the same time.
class NoiseGraph : public RefCounted {
	GDCLASS(NoiseGraph, RefCounted);

public:
	enum NoiseType {
		NOISE_PERLIN,
		NOISE_VALUE,
		NOISE_CELLULAR,
		NOISE_CELLULAR_EDGE,
		NOISE_CELLULAR_VALUE,
	};

	enum FractalType {
		FRACTAL_FBM,
		FRACTAL_RIDGED,
		FRACTAL_BILLOW,
	};

	enum MathOp {
		MATH_ADD,
		MATH_SUBTRACT,
		MATH_MULTIPLY,
		MATH_MINIMUM,
		MATH_MAXIMUM,
		MATH_POWER,
		MATH_ABS,
		MATH_NEGATE,
	};

private:
	enum NodeType {
		NODE_CONSTANT,
		NODE_NOISE,
		NODE_POSITION,
		NODE_RADIAL,
		NODE_WARP,
		NODE_CURL,
		NODE_MATH,
		NODE_REMAP,
		NODE_CURVE,
		NODE_BLEND,
		NODE_FAST_NOISE,
		NODE_GRID,
		NODE_WARP_SCALED,
	};

	struct Node {
		NodeType type = NODE_CONSTANT;
		int a = -1;
		int b = -1;
		int c = -1;
		int i0 = 0;
		int i1 = 0;
		int i2 = 0;
		float f[6] = {};
		uint32_t seed = 0;
		Vector<float> lut;
		Ref<FloatGrid> grid;
#ifdef MODULE_NOISE_ENABLED
		Ref<Noise> noise;
#endif
	};

	LocalVector<Node> nodes;
	int output_node = -1;

	int _add(const Node &p_node);
	bool _check_input(int p_id, const char *p_what) const;
	float _eval(int p_id, double p_x, double p_y) const;
	float _eval_noise(const Node &p_node, double p_x, double p_y) const;
	void _fill(float *r_dst, int p_width, int p_height, const Vector2 &p_origin, float p_step) const;
	int _get_output() const { return output_node >= 0 ? output_node : (int)nodes.size() - 1; }

protected:
	static void _bind_methods();

public:
	int add_constant(float p_value);
	int add_noise(NoiseType p_type = NOISE_PERLIN, FractalType p_fractal = FRACTAL_FBM, float p_frequency = 0.01f, int p_octaves = 4, float p_lacunarity = 2.0f, float p_gain = 0.5f, int p_seed = 0);
	int add_position(int p_axis);
	int add_radial(const Vector2 &p_center, float p_radius, float p_falloff = 1.0f);
	int add_warp(int p_input, int p_warp_x, int p_warp_y, float p_amplitude);
	int add_curl(int p_input, int p_component, float p_epsilon = 1.0f, float p_strength = 1.0f);
	int add_math(MathOp p_op, int p_a, int p_b = -1, float p_constant = 0.0f);
	int add_remap(int p_input, float p_in_min, float p_in_max, float p_out_min, float p_out_max, bool p_clamp = true);
	int add_curve(int p_input, const Ref<Curve> &p_curve, float p_in_min = 0.0f, float p_in_max = 1.0f);
	int add_blend(int p_a, int p_b, int p_weight_node = -1, float p_weight = 0.5f);

#ifdef MODULE_NOISE_ENABLED
	int add_fast_noise(const Ref<Noise> &p_noise);
#endif
	int add_grid(const Ref<FloatGrid> &p_grid, const Vector2 &p_origin = Vector2(), float p_cell_size = 1.0f);
	int add_warp_scaled(int p_input, int p_warp_x, int p_warp_y, int p_amplitude);

	void set_output(int p_node);
	int get_output() const { return output_node; }
	int get_node_count() const { return (int)nodes.size(); }
	void clear();

	float sample(const Vector2 &p_position) const;
	PackedFloat32Array sample_points(const PackedVector2Array &p_points) const;
	Ref<FloatGrid> generate(int p_width, int p_height, const Vector2 &p_origin = Vector2(), float p_step = 1.0f) const;
	void fill_grid(const Ref<FloatGrid> &p_grid, const Vector2 &p_origin = Vector2(), float p_step = 1.0f) const;
};

VARIANT_ENUM_CAST(NoiseGraph::NoiseType);
VARIANT_ENUM_CAST(NoiseGraph::FractalType);
VARIANT_ENUM_CAST(NoiseGraph::MathOp);
