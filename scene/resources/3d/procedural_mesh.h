/**************************************************************************/
/*  procedural_mesh.h                                                     */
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
#include "scene/resources/mesh.h"

// Native builders for common procedural shapes. Every builder is a pure function that only touches local data, so
// they can be called from worker threads. They return surface arrays in the format expected by
// `ArrayMesh.add_surface_from_arrays()`.
class ProceduralMesh : public RefCounted {
	GDCLASS(ProceduralMesh, RefCounted);

protected:
	static void _bind_methods();

public:
	static Array icosphere(float p_radius, int p_subdivisions, const Color &p_color);
	static Array blob(float p_radius, int p_subdivisions, float p_roughness, float p_noise_frequency, int p_seed, const Vector3 &p_scale, const Color &p_color, const Vector3 &p_normal_bias_dir = Vector3(), float p_normal_bias = 0.0f);
	static Array tapered_tube(const PackedVector3Array &p_path, const PackedFloat32Array &p_radii, int p_radial_segments, bool p_cap_start, bool p_cap_end, const Color &p_color, const Variant &p_color_end = Variant());
	static Array cone(float p_radius, float p_height, int p_radial_segments, bool p_cap_base, const Color &p_color, float p_scallop = 0.0f, int p_scallop_waves = 6, float p_skirt_droop = 0.0f);
	static Array card_cluster(int p_count, float p_radius, float p_size, int p_seed, const Color &p_color, float p_size_variation = 0.0f);
	static Array heightfield(const Ref<FloatGrid> &p_heights, float p_step, int p_border = 1, const PackedColorArray &p_colors = PackedColorArray(), const Vector2 &p_uv_origin = Vector2(), float p_uv_scale = 1.0f);
	static Array merge(const Array &p_surfaces, const Array &p_transforms);
	static Ref<ArrayMesh> to_mesh(const Array &p_surface, const Ref<Material> &p_material);
};
