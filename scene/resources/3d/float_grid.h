/**************************************************************************/
/*  float_grid.h                                                          */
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

#include "core/io/image.h"
#include "core/object/ref_counted.h"
#include "scene/resources/curve.h"

// A dense 2D array of floats with whole-array operations, for terrain and mask generation. All operations touch only
// this object's data, so separate instances can be used from separate threads.
class FloatGrid : public RefCounted {
	GDCLASS(FloatGrid, RefCounted);

	int width = 0;
	int height = 0;
	PackedFloat32Array data;

	enum BinaryOp {
		OP_ADD,
		OP_SUB,
		OP_MUL,
		OP_DIV,
		OP_MIN,
		OP_MAX,
	};

	Ref<FloatGrid> _binary(const Variant &p_other, BinaryOp p_op);
	_FORCE_INLINE_ float _at(int p_x, int p_y) const {
		return data[CLAMP(p_y, 0, height - 1) * width + CLAMP(p_x, 0, width - 1)];
	}

protected:
	static void _bind_methods();

public:
	static Ref<FloatGrid> create(int p_width, int p_height, float p_value = 0.0f);
	static Ref<FloatGrid> from_array(const PackedFloat32Array &p_data, int p_width, int p_height);
	static Ref<FloatGrid> from_interleaved(const PackedFloat32Array &p_data, int p_width, int p_height, int p_stride, int p_offset);
	static Ref<FloatGrid> from_image(const Ref<Image> &p_image, int p_channel = 0);

	// Samples a baked lookup table of a curve over its domain. Used by FloatGrid and NoiseGraph.
	static Vector<float> bake_curve_lut(const Ref<Curve> &p_curve);
	static float sample_lut(const Vector<float> &p_lut, float p_t);

	int get_width() const { return width; }
	int get_height() const { return height; }
	Vector2i get_size() const { return Vector2i(width, height); }
	PackedFloat32Array get_data() const { return data; }
	void set_data(const PackedFloat32Array &p_data);

	float get_value(int p_x, int p_y) const;
	void set_value(int p_x, int p_y, float p_value);
	float sample(const Vector2 &p_position) const;
	float sample_normalized(const Vector2 &p_uv) const;

	float get_min() const;
	float get_max() const;
	float get_mean() const;

	Ref<FloatGrid> copy() const;
	Ref<FloatGrid> fill(float p_value);
	Ref<FloatGrid> add(const Variant &p_other);
	Ref<FloatGrid> subtract(const Variant &p_other);
	Ref<FloatGrid> multiply(const Variant &p_other);
	Ref<FloatGrid> divide(const Variant &p_other);
	Ref<FloatGrid> minimum(const Variant &p_other);
	Ref<FloatGrid> maximum(const Variant &p_other);
	Ref<FloatGrid> lerp(const Ref<FloatGrid> &p_other, const Variant &p_weight);
	Ref<FloatGrid> power(float p_exponent);
	Ref<FloatGrid> abs_values();
	Ref<FloatGrid> clamp(float p_min, float p_max);
	Ref<FloatGrid> smoothstep(const Variant &p_edge0, const Variant &p_edge1);
	Ref<FloatGrid> remap(float p_in_min, float p_in_max, float p_out_min, float p_out_max, bool p_clamp = false);
	Ref<FloatGrid> normalize(float p_out_min = 0.0f, float p_out_max = 1.0f);
	Ref<FloatGrid> apply_curve(const Ref<Curve> &p_curve, float p_in_min = 0.0f, float p_in_max = 1.0f);
	Ref<FloatGrid> blur(int p_radius = 1, int p_passes = 1);

	Ref<FloatGrid> slope(float p_cell_size = 1.0f, bool p_as_degrees = false) const;
	Ref<FloatGrid> curvature(float p_cell_size = 1.0f) const;
	Ref<FloatGrid> resample(int p_width, int p_height) const;
	Ref<FloatGrid> get_region(int p_x, int p_y, int p_width, int p_height) const;
	Ref<FloatGrid> resample_region(const Vector2 &p_origin, const Vector2 &p_step, int p_width, int p_height) const;
	Array gradient(float p_cell_size = 1.0f) const;
	Ref<Image> to_image(bool p_normalize = false, Image::Format p_format = Image::FORMAT_RF) const;
};
