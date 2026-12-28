/**************************************************************************/
/*  float_grid.cpp                                                        */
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

#include "float_grid.h"

#include "core/math/math_funcs.h"
#include "core/object/class_db.h"
#include "core/templates/local_vector.h"

#include <cmath>

Ref<FloatGrid> FloatGrid::create(int p_width, int p_height, float p_value) {
	ERR_FAIL_COND_V_MSG(p_width < 1 || p_height < 1, Ref<FloatGrid>(), "FloatGrid size must be at least 1x1.");
	ERR_FAIL_COND_V_MSG((int64_t)p_width * p_height > 64 * 1024 * 1024, Ref<FloatGrid>(), "FloatGrid is too large.");
	Ref<FloatGrid> g;
	g.instantiate();
	g->width = p_width;
	g->height = p_height;
	g->data.resize(p_width * p_height);
	g->data.fill(p_value);
	return g;
}

Ref<FloatGrid> FloatGrid::from_array(const PackedFloat32Array &p_data, int p_width, int p_height) {
	ERR_FAIL_COND_V_MSG(p_width < 1 || p_height < 1, Ref<FloatGrid>(), "FloatGrid size must be at least 1x1.");
	ERR_FAIL_COND_V_MSG(p_data.size() != p_width * p_height, Ref<FloatGrid>(), "Array size does not match width * height.");
	Ref<FloatGrid> g;
	g.instantiate();
	g->width = p_width;
	g->height = p_height;
	g->data = p_data;
	return g;
}

Ref<FloatGrid> FloatGrid::from_image(const Ref<Image> &p_image, int p_channel) {
	ERR_FAIL_COND_V(p_image.is_null() || p_image->is_empty(), Ref<FloatGrid>());
	ERR_FAIL_COND_V_MSG(p_image->is_compressed(), Ref<FloatGrid>(), "Cannot read a compressed image. Decompress it first.");
	ERR_FAIL_INDEX_V(p_channel, 4, Ref<FloatGrid>());
	Ref<FloatGrid> g = create(p_image->get_width(), p_image->get_height(), 0.0f);
	ERR_FAIL_COND_V(g.is_null(), Ref<FloatGrid>());
	float *w = g->data.ptrw();
	for (int y = 0; y < g->height; y++) {
		for (int x = 0; x < g->width; x++) {
			const Color c = p_image->get_pixel(x, y);
			w[y * g->width + x] = c[p_channel];
		}
	}
	return g;
}

Ref<FloatGrid> FloatGrid::from_interleaved(const PackedFloat32Array &p_data, int p_width, int p_height, int p_stride, int p_offset) {
	ERR_FAIL_COND_V_MSG(p_stride < 1 || p_offset < 0, Ref<FloatGrid>(), "Stride must be at least 1 and offset at least 0.");
	Ref<FloatGrid> g = create(p_width, p_height, 0.0f);
	ERR_FAIL_COND_V(g.is_null(), Ref<FloatGrid>());
	const int64_t count = (int64_t)p_width * p_height;
	ERR_FAIL_COND_V_MSG(p_offset + (count - 1) * p_stride >= p_data.size(), Ref<FloatGrid>(), "Array is too short for this size, stride and offset.");
	const float *r = p_data.ptr();
	float *w = g->data.ptrw();
	for (int64_t i = 0; i < count; i++) {
		w[i] = r[p_offset + i * p_stride];
	}
	return g;
}

Vector<float> FloatGrid::bake_curve_lut(const Ref<Curve> &p_curve) {
	Vector<float> lut;
	if (p_curve.is_null()) {
		return lut;
	}
	const int count = 256;
	lut.resize(count);
	float *w = lut.ptrw();
	const float lo = p_curve->get_min_domain();
	const float range = p_curve->get_domain_range();
	for (int i = 0; i < count; i++) {
		w[i] = p_curve->sample_baked(lo + range * ((float)i / (float)(count - 1)));
	}
	return lut;
}

float FloatGrid::sample_lut(const Vector<float> &p_lut, float p_t) {
	const int count = p_lut.size();
	if (count == 0) {
		return p_t;
	}
	const float pos = CLAMP(p_t, 0.0f, 1.0f) * (float)(count - 1);
	const int i = MIN((int)pos, count - 2 < 0 ? 0 : count - 2);
	const int j = MIN(i + 1, count - 1);
	const float f = pos - (float)i;
	return p_lut[i] + (p_lut[j] - p_lut[i]) * f;
}

void FloatGrid::set_data(const PackedFloat32Array &p_data) {
	ERR_FAIL_COND_MSG(p_data.size() != width * height, "Array size does not match the grid size.");
	data = p_data;
}

float FloatGrid::get_value(int p_x, int p_y) const {
	ERR_FAIL_INDEX_V(p_x, width, 0.0f);
	ERR_FAIL_INDEX_V(p_y, height, 0.0f);
	return data[p_y * width + p_x];
}

void FloatGrid::set_value(int p_x, int p_y, float p_value) {
	ERR_FAIL_INDEX(p_x, width);
	ERR_FAIL_INDEX(p_y, height);
	data.write[p_y * width + p_x] = p_value;
}

float FloatGrid::sample(const Vector2 &p_position) const {
	ERR_FAIL_COND_V(data.is_empty(), 0.0f);
	const float fx = CLAMP(p_position.x, 0.0f, (float)(width - 1));
	const float fy = CLAMP(p_position.y, 0.0f, (float)(height - 1));
	const int x0 = (int)fx;
	const int y0 = (int)fy;
	const float tx = fx - (float)x0;
	const float ty = fy - (float)y0;
	const float a = _at(x0, y0);
	const float b = _at(x0 + 1, y0);
	const float c = _at(x0, y0 + 1);
	const float d = _at(x0 + 1, y0 + 1);
	const float top = a + (b - a) * tx;
	const float bottom = c + (d - c) * tx;
	return top + (bottom - top) * ty;
}

float FloatGrid::sample_normalized(const Vector2 &p_uv) const {
	return sample(Vector2(p_uv.x * (float)(width - 1), p_uv.y * (float)(height - 1)));
}

float FloatGrid::get_min() const {
	ERR_FAIL_COND_V(data.is_empty(), 0.0f);
	const float *r = data.ptr();
	float m = r[0];
	for (int i = 1; i < data.size(); i++) {
		m = MIN(m, r[i]);
	}
	return m;
}

float FloatGrid::get_max() const {
	ERR_FAIL_COND_V(data.is_empty(), 0.0f);
	const float *r = data.ptr();
	float m = r[0];
	for (int i = 1; i < data.size(); i++) {
		m = MAX(m, r[i]);
	}
	return m;
}

float FloatGrid::get_mean() const {
	ERR_FAIL_COND_V(data.is_empty(), 0.0f);
	const float *r = data.ptr();
	double sum = 0.0;
	for (int i = 0; i < data.size(); i++) {
		sum += r[i];
	}
	return (float)(sum / (double)data.size());
}

Ref<FloatGrid> FloatGrid::copy() const {
	Ref<FloatGrid> g;
	g.instantiate();
	g->width = width;
	g->height = height;
	g->data = data;
	return g;
}

Ref<FloatGrid> FloatGrid::fill(float p_value) {
	data.fill(p_value);
	return Ref<FloatGrid>(this);
}

Ref<FloatGrid> FloatGrid::_binary(const Variant &p_other, BinaryOp p_op) {
	Ref<FloatGrid> self(this);
	const int n = data.size();
	float *w = data.ptrw();
	const Variant::Type type = p_other.get_type();
	if (type == Variant::OBJECT) {
		Ref<FloatGrid> o = p_other;
		ERR_FAIL_COND_V_MSG(o.is_null(), self, "Operand must be a FloatGrid or a number.");
		ERR_FAIL_COND_V_MSG(o->width != width || o->height != height, self, "FloatGrid sizes do not match. Use resample() first.");
		const float *r = o->data.ptr();
		for (int i = 0; i < n; i++) {
			switch (p_op) {
				case OP_ADD:
					w[i] += r[i];
					break;
				case OP_SUB:
					w[i] -= r[i];
					break;
				case OP_MUL:
					w[i] *= r[i];
					break;
				case OP_DIV:
					w[i] = r[i] != 0.0f ? w[i] / r[i] : 0.0f;
					break;
				case OP_MIN:
					w[i] = MIN(w[i], r[i]);
					break;
				case OP_MAX:
					w[i] = MAX(w[i], r[i]);
					break;
			}
		}
	} else if (type == Variant::FLOAT || type == Variant::INT) {
		const float v = p_other;
		for (int i = 0; i < n; i++) {
			switch (p_op) {
				case OP_ADD:
					w[i] += v;
					break;
				case OP_SUB:
					w[i] -= v;
					break;
				case OP_MUL:
					w[i] *= v;
					break;
				case OP_DIV:
					w[i] = v != 0.0f ? w[i] / v : 0.0f;
					break;
				case OP_MIN:
					w[i] = MIN(w[i], v);
					break;
				case OP_MAX:
					w[i] = MAX(w[i], v);
					break;
			}
		}
	} else {
		ERR_FAIL_V_MSG(self, "Operand must be a FloatGrid or a number.");
	}
	return self;
}

Ref<FloatGrid> FloatGrid::add(const Variant &p_other) {
	return _binary(p_other, OP_ADD);
}

Ref<FloatGrid> FloatGrid::subtract(const Variant &p_other) {
	return _binary(p_other, OP_SUB);
}

Ref<FloatGrid> FloatGrid::multiply(const Variant &p_other) {
	return _binary(p_other, OP_MUL);
}

Ref<FloatGrid> FloatGrid::divide(const Variant &p_other) {
	return _binary(p_other, OP_DIV);
}

Ref<FloatGrid> FloatGrid::minimum(const Variant &p_other) {
	return _binary(p_other, OP_MIN);
}

Ref<FloatGrid> FloatGrid::maximum(const Variant &p_other) {
	return _binary(p_other, OP_MAX);
}

Ref<FloatGrid> FloatGrid::lerp(const Ref<FloatGrid> &p_other, const Variant &p_weight) {
	Ref<FloatGrid> self(this);
	ERR_FAIL_COND_V_MSG(p_other.is_null(), self, "lerp() needs a FloatGrid target.");
	ERR_FAIL_COND_V_MSG(p_other->width != width || p_other->height != height, self, "FloatGrid sizes do not match. Use resample() first.");
	const int n = data.size();
	float *w = data.ptrw();
	const float *t = p_other->data.ptr();
	const Variant::Type type = p_weight.get_type();
	if (type == Variant::OBJECT) {
		Ref<FloatGrid> m = p_weight;
		ERR_FAIL_COND_V_MSG(m.is_null(), self, "Weight must be a FloatGrid or a number.");
		ERR_FAIL_COND_V_MSG(m->width != width || m->height != height, self, "Weight grid size does not match.");
		const float *mw = m->data.ptr();
		for (int i = 0; i < n; i++) {
			w[i] += (t[i] - w[i]) * mw[i];
		}
	} else if (type == Variant::FLOAT || type == Variant::INT) {
		const float f = p_weight;
		for (int i = 0; i < n; i++) {
			w[i] += (t[i] - w[i]) * f;
		}
	} else {
		ERR_FAIL_V_MSG(self, "Weight must be a FloatGrid or a number.");
	}
	return self;
}

Ref<FloatGrid> FloatGrid::power(float p_exponent) {
	float *w = data.ptrw();
	for (int i = 0; i < data.size(); i++) {
		w[i] = (float)std::pow((double)MAX(w[i], 0.0f), (double)p_exponent);
	}
	return Ref<FloatGrid>(this);
}

Ref<FloatGrid> FloatGrid::abs_values() {
	float *w = data.ptrw();
	for (int i = 0; i < data.size(); i++) {
		w[i] = std::fabs(w[i]);
	}
	return Ref<FloatGrid>(this);
}

Ref<FloatGrid> FloatGrid::clamp(float p_min, float p_max) {
	float *w = data.ptrw();
	for (int i = 0; i < data.size(); i++) {
		w[i] = CLAMP(w[i], p_min, p_max);
	}
	return Ref<FloatGrid>(this);
}

Ref<FloatGrid> FloatGrid::smoothstep(const Variant &p_edge0, const Variant &p_edge1) {
	Ref<FloatGrid> self(this);
	const Variant *edges[2] = { &p_edge0, &p_edge1 };
	PackedFloat32Array grids[2];
	float values[2] = { 0.0f, 0.0f };
	for (int e = 0; e < 2; e++) {
		const Variant::Type type = edges[e]->get_type();
		if (type == Variant::FLOAT || type == Variant::INT) {
			values[e] = *edges[e];
			continue;
		}
		Ref<FloatGrid> g = *edges[e];
		ERR_FAIL_COND_V_MSG(g.is_null(), self, "An edge must be a FloatGrid or a number.");
		ERR_FAIL_COND_V_MSG(g->width != width || g->height != height, self, "Edge grid size does not match.");
		grids[e] = g->data; // Shares the buffer, and keeps the old values if the edge is this grid.
	}
	const float *r0 = grids[0].is_empty() ? nullptr : grids[0].ptr();
	const float *r1 = grids[1].is_empty() ? nullptr : grids[1].ptr();
	float *w = data.ptrw();
	for (int i = 0; i < data.size(); i++) {
		const float edge0 = r0 ? r0[i] : values[0];
		const float edge1 = r1 ? r1[i] : values[1];
		const float range = edge1 - edge0;
		const float t = range != 0.0f ? CLAMP((w[i] - edge0) / range, 0.0f, 1.0f) : (w[i] >= edge0 ? 1.0f : 0.0f);
		w[i] = t * t * (3.0f - 2.0f * t);
	}
	return self;
}

Ref<FloatGrid> FloatGrid::remap(float p_in_min, float p_in_max, float p_out_min, float p_out_max, bool p_clamp) {
	float *w = data.ptrw();
	const float in_range = p_in_max - p_in_min;
	const float scale = in_range != 0.0f ? 1.0f / in_range : 0.0f;
	for (int i = 0; i < data.size(); i++) {
		float t = (w[i] - p_in_min) * scale;
		if (p_clamp) {
			t = CLAMP(t, 0.0f, 1.0f);
		}
		w[i] = p_out_min + (p_out_max - p_out_min) * t;
	}
	return Ref<FloatGrid>(this);
}

Ref<FloatGrid> FloatGrid::normalize(float p_out_min, float p_out_max) {
	if (data.is_empty()) {
		return Ref<FloatGrid>(this);
	}
	return remap(get_min(), get_max(), p_out_min, p_out_max, false);
}

Ref<FloatGrid> FloatGrid::apply_curve(const Ref<Curve> &p_curve, float p_in_min, float p_in_max) {
	Ref<FloatGrid> self(this);
	ERR_FAIL_COND_V_MSG(p_curve.is_null(), self, "apply_curve() needs a Curve.");
	const Vector<float> lut = bake_curve_lut(p_curve);
	float *w = data.ptrw();
	const float in_range = p_in_max - p_in_min;
	const float scale = in_range != 0.0f ? 1.0f / in_range : 0.0f;
	for (int i = 0; i < data.size(); i++) {
		w[i] = sample_lut(lut, (w[i] - p_in_min) * scale);
	}
	return self;
}

// Blurs `p_lines` lines of `p_count` samples with a box of 2 * p_radius + 1 samples. Edges repeat the border value.
static void _box_blur_lines(float *p_data, int p_count, int p_stride, int p_lines, int p_line_stride, int p_radius) {
	const int window = 2 * p_radius + 1;
	LocalVector<double> prefix;
	prefix.resize(p_count + 2 * p_radius + 1);
	for (int line = 0; line < p_lines; line++) {
		float *base = p_data + (int64_t)line * p_line_stride;
		prefix[0] = 0.0;
		for (int j = 0; j < p_count + 2 * p_radius; j++) {
			const int idx = CLAMP(j - p_radius, 0, p_count - 1);
			prefix[j + 1] = prefix[j] + base[(int64_t)idx * p_stride];
		}
		for (int i = 0; i < p_count; i++) {
			base[(int64_t)i * p_stride] = (float)((prefix[i + window] - prefix[i]) / (double)window);
		}
	}
}

Ref<FloatGrid> FloatGrid::blur(int p_radius, int p_passes) {
	Ref<FloatGrid> self(this);
	const int radius = CLAMP(p_radius, 0, 1024);
	const int passes = CLAMP(p_passes, 1, 16);
	if (radius == 0 || data.is_empty()) {
		return self;
	}
	float *w = data.ptrw();
	for (int p = 0; p < passes; p++) {
		_box_blur_lines(w, width, 1, height, width, radius);
		_box_blur_lines(w, height, width, width, 1, radius);
	}
	return self;
}

Ref<FloatGrid> FloatGrid::slope(float p_cell_size, bool p_as_degrees) const {
	ERR_FAIL_COND_V(data.is_empty(), Ref<FloatGrid>());
	Ref<FloatGrid> g = create(width, height, 0.0f);
	const float inv = 1.0f / (2.0f * MAX(p_cell_size, 0.00001f));
	float *w = g->data.ptrw();
	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			const float dx = (_at(x + 1, y) - _at(x - 1, y)) * inv;
			const float dy = (_at(x, y + 1) - _at(x, y - 1)) * inv;
			const float rise = std::sqrt(dx * dx + dy * dy);
			w[y * width + x] = p_as_degrees ? Math::rad_to_deg((float)std::atan((double)rise)) : rise;
		}
	}
	return g;
}

Ref<FloatGrid> FloatGrid::curvature(float p_cell_size) const {
	ERR_FAIL_COND_V(data.is_empty(), Ref<FloatGrid>());
	Ref<FloatGrid> g = create(width, height, 0.0f);
	const float cell = MAX(p_cell_size, 0.00001f);
	const float inv = 1.0f / (cell * cell);
	float *w = g->data.ptrw();
	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			const float lap = _at(x + 1, y) + _at(x - 1, y) + _at(x, y + 1) + _at(x, y - 1) - 4.0f * _at(x, y);
			w[y * width + x] = -lap * inv; // Convex (ridges, peaks) is positive.
		}
	}
	return g;
}

Ref<FloatGrid> FloatGrid::resample(int p_width, int p_height) const {
	ERR_FAIL_COND_V(data.is_empty(), Ref<FloatGrid>());
	Ref<FloatGrid> g = create(p_width, p_height, 0.0f);
	ERR_FAIL_COND_V(g.is_null(), Ref<FloatGrid>());
	const float sx = p_width > 1 ? (float)(width - 1) / (float)(p_width - 1) : 0.0f;
	const float sy = p_height > 1 ? (float)(height - 1) / (float)(p_height - 1) : 0.0f;
	float *w = g->data.ptrw();
	for (int y = 0; y < p_height; y++) {
		for (int x = 0; x < p_width; x++) {
			w[y * p_width + x] = sample(Vector2((float)x * sx, (float)y * sy));
		}
	}
	return g;
}

Ref<FloatGrid> FloatGrid::get_region(int p_x, int p_y, int p_width, int p_height) const {
	ERR_FAIL_COND_V(data.is_empty(), Ref<FloatGrid>());
	ERR_FAIL_COND_V_MSG(p_x < 0 || p_y < 0 || p_width < 1 || p_height < 1 || p_x + p_width > width || p_y + p_height > height, Ref<FloatGrid>(), "Region is outside the grid.");
	Ref<FloatGrid> g = create(p_width, p_height, 0.0f);
	float *w = g->data.ptrw();
	for (int y = 0; y < p_height; y++) {
		for (int x = 0; x < p_width; x++) {
			w[y * p_width + x] = data[(p_y + y) * width + p_x + x];
		}
	}
	return g;
}

Ref<FloatGrid> FloatGrid::resample_region(const Vector2 &p_origin, const Vector2 &p_step, int p_width, int p_height) const {
	ERR_FAIL_COND_V(data.is_empty(), Ref<FloatGrid>());
	Ref<FloatGrid> g = create(p_width, p_height, 0.0f);
	ERR_FAIL_COND_V(g.is_null(), Ref<FloatGrid>());
	float *w = g->data.ptrw();
	for (int y = 0; y < p_height; y++) {
		const real_t sy = (real_t)((double)p_origin.y + (double)y * (double)p_step.y);
		for (int x = 0; x < p_width; x++) {
			w[y * p_width + x] = sample(Vector2((real_t)((double)p_origin.x + (double)x * (double)p_step.x), sy));
		}
	}
	return g;
}

Array FloatGrid::gradient(float p_cell_size) const {
	ERR_FAIL_COND_V(data.is_empty(), Array());
	Ref<FloatGrid> gx = create(width, height, 0.0f);
	Ref<FloatGrid> gz = create(width, height, 0.0f);
	const float inv = 1.0f / (2.0f * MAX(p_cell_size, 0.00001f));
	float *wx = gx->data.ptrw();
	float *wz = gz->data.ptrw();
	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			wx[y * width + x] = (_at(x + 1, y) - _at(x - 1, y)) * inv;
			wz[y * width + x] = (_at(x, y + 1) - _at(x, y - 1)) * inv;
		}
	}
	Array result;
	result.push_back(gx);
	result.push_back(gz);
	return result;
}

Ref<Image> FloatGrid::to_image(bool p_normalize, Image::Format p_format) const {
	ERR_FAIL_COND_V(data.is_empty(), Ref<Image>());
	ERR_FAIL_COND_V_MSG(p_format != Image::FORMAT_RF && p_format != Image::FORMAT_L8, Ref<Image>(), "to_image() supports FORMAT_RF and FORMAT_L8.");
	float lo = 0.0f;
	float scale = 1.0f;
	if (p_normalize) {
		lo = get_min();
		const float range = get_max() - lo;
		scale = range > 0.000000001f ? 1.0f / range : 0.0f;
	}
	const int n = data.size();
	const float *r = data.ptr();
	PackedByteArray bytes;
	if (p_format == Image::FORMAT_RF) {
		bytes.resize(n * 4);
		float *dst = reinterpret_cast<float *>(bytes.ptrw());
		for (int i = 0; i < n; i++) {
			dst[i] = (r[i] - lo) * scale;
		}
	} else {
		bytes.resize(n);
		uint8_t *dst = bytes.ptrw();
		for (int i = 0; i < n; i++) {
			const float v = CLAMP((r[i] - lo) * scale, 0.0f, 1.0f);
			dst[i] = (uint8_t)(v * 255.0f + 0.5f);
		}
	}
	return Image::create_from_data(width, height, false, p_format, bytes);
}

void FloatGrid::_bind_methods() {
	ClassDB::bind_static_method("FloatGrid", D_METHOD("create", "width", "height", "value"), &FloatGrid::create, DEFVAL(0.0f));
	ClassDB::bind_static_method("FloatGrid", D_METHOD("from_array", "data", "width", "height"), &FloatGrid::from_array);
	ClassDB::bind_static_method("FloatGrid", D_METHOD("from_image", "image", "channel"), &FloatGrid::from_image, DEFVAL(0));

	ClassDB::bind_static_method("FloatGrid", D_METHOD("from_interleaved", "data", "width", "height", "stride", "offset"), &FloatGrid::from_interleaved);

	ClassDB::bind_method(D_METHOD("get_width"), &FloatGrid::get_width);
	ClassDB::bind_method(D_METHOD("get_height"), &FloatGrid::get_height);
	ClassDB::bind_method(D_METHOD("get_size"), &FloatGrid::get_size);
	ClassDB::bind_method(D_METHOD("get_data"), &FloatGrid::get_data);
	ClassDB::bind_method(D_METHOD("set_data", "data"), &FloatGrid::set_data);
	ClassDB::bind_method(D_METHOD("get_value", "x", "y"), &FloatGrid::get_value);
	ClassDB::bind_method(D_METHOD("set_value", "x", "y", "value"), &FloatGrid::set_value);
	ClassDB::bind_method(D_METHOD("sample", "position"), &FloatGrid::sample);
	ClassDB::bind_method(D_METHOD("sample_normalized", "uv"), &FloatGrid::sample_normalized);
	ClassDB::bind_method(D_METHOD("get_min"), &FloatGrid::get_min);
	ClassDB::bind_method(D_METHOD("get_max"), &FloatGrid::get_max);
	ClassDB::bind_method(D_METHOD("get_mean"), &FloatGrid::get_mean);

	ClassDB::bind_method(D_METHOD("copy"), &FloatGrid::copy);
	ClassDB::bind_method(D_METHOD("fill", "value"), &FloatGrid::fill);
	ClassDB::bind_method(D_METHOD("add", "other"), &FloatGrid::add);
	ClassDB::bind_method(D_METHOD("subtract", "other"), &FloatGrid::subtract);
	ClassDB::bind_method(D_METHOD("multiply", "other"), &FloatGrid::multiply);
	ClassDB::bind_method(D_METHOD("divide", "other"), &FloatGrid::divide);
	ClassDB::bind_method(D_METHOD("minimum", "other"), &FloatGrid::minimum);
	ClassDB::bind_method(D_METHOD("maximum", "other"), &FloatGrid::maximum);
	ClassDB::bind_method(D_METHOD("lerp", "other", "weight"), &FloatGrid::lerp);
	ClassDB::bind_method(D_METHOD("power", "exponent"), &FloatGrid::power);
	ClassDB::bind_method(D_METHOD("abs"), &FloatGrid::abs_values);
	ClassDB::bind_method(D_METHOD("clamp", "min", "max"), &FloatGrid::clamp);
	ClassDB::bind_method(D_METHOD("smoothstep", "edge0", "edge1"), &FloatGrid::smoothstep);
	ClassDB::bind_method(D_METHOD("remap", "in_min", "in_max", "out_min", "out_max", "clamp"), &FloatGrid::remap, DEFVAL(false));
	ClassDB::bind_method(D_METHOD("normalize", "out_min", "out_max"), &FloatGrid::normalize, DEFVAL(0.0f), DEFVAL(1.0f));
	ClassDB::bind_method(D_METHOD("apply_curve", "curve", "in_min", "in_max"), &FloatGrid::apply_curve, DEFVAL(0.0f), DEFVAL(1.0f));
	ClassDB::bind_method(D_METHOD("blur", "radius", "passes"), &FloatGrid::blur, DEFVAL(1), DEFVAL(1));

	ClassDB::bind_method(D_METHOD("slope", "cell_size", "as_degrees"), &FloatGrid::slope, DEFVAL(1.0f), DEFVAL(false));
	ClassDB::bind_method(D_METHOD("curvature", "cell_size"), &FloatGrid::curvature, DEFVAL(1.0f));
	ClassDB::bind_method(D_METHOD("resample", "width", "height"), &FloatGrid::resample);
	ClassDB::bind_method(D_METHOD("get_region", "x", "y", "width", "height"), &FloatGrid::get_region);
	ClassDB::bind_method(D_METHOD("resample_region", "origin", "step", "width", "height"), &FloatGrid::resample_region);
	ClassDB::bind_method(D_METHOD("gradient", "cell_size"), &FloatGrid::gradient, DEFVAL(1.0f));
	ClassDB::bind_method(D_METHOD("to_image", "normalize", "format"), &FloatGrid::to_image, DEFVAL(false), DEFVAL(Image::FORMAT_RF));
}
