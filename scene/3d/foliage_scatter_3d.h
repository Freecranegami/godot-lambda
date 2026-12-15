/**************************************************************************/
/*  foliage_scatter_3d.h                                                  */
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

#include "core/templates/vector.h"
#include "core/variant/typed_array.h"
#include "scene/3d/node_3d.h"
#include "scene/resources/mesh.h"

class MultiMeshInstance3D;

// Scatters a mesh as many instances, split into spatial chunks that each get
// their own MultiMesh. Chunks are frustum culled by the renderer, switch to a
// cheaper mesh at a distance, and disappear entirely beyond a maximum distance.
class FoliageScatter3D : public Node3D {
	GDCLASS(FoliageScatter3D, Node3D);

	Ref<Mesh> mesh;
	Ref<Mesh> lod_mesh;
	Vector2 area_size = Vector2(50, 50);
	int instance_count = 1000;
	int random_seed = 0;
	float min_scale = 0.8;
	float max_scale = 1.2;
	bool random_yaw = true;
	float chunk_size = 16.0;
	float lod_distance = 30.0;
	float max_distance = 120.0;
	float fade_margin = 4.0;
	bool cast_shadows = false;

	Vector<Transform3D> custom_transforms;
	Vector<MultiMeshInstance3D *> chunk_nodes;
	bool rebuild_queued = false;

	void _queue_rebuild();
	void _clear_chunks();
	void _rebuild();
	Vector<Transform3D> _generate_transforms() const;
	MultiMeshInstance3D *_create_chunk(const Ref<Mesh> &p_mesh, const Vector3 &p_center, const Vector<Transform3D> &p_local_transforms, float p_range_begin, float p_range_end, bool p_shadows);

protected:
	static void _bind_methods();
	void _notification(int p_what);

public:
	void set_mesh(const Ref<Mesh> &p_mesh);
	Ref<Mesh> get_mesh() const;
	void set_lod_mesh(const Ref<Mesh> &p_mesh);
	Ref<Mesh> get_lod_mesh() const;
	void set_area_size(const Vector2 &p_size);
	Vector2 get_area_size() const;
	void set_instance_count(int p_count);
	int get_instance_count() const;
	void set_random_seed(int p_seed);
	int get_random_seed() const;
	void set_min_scale(float p_scale);
	float get_min_scale() const;
	void set_max_scale(float p_scale);
	float get_max_scale() const;
	void set_random_yaw(bool p_enabled);
	bool get_random_yaw() const;
	void set_chunk_size(float p_size);
	float get_chunk_size() const;
	void set_lod_distance(float p_distance);
	float get_lod_distance() const;
	void set_max_distance(float p_distance);
	float get_max_distance() const;
	void set_fade_margin(float p_margin);
	float get_fade_margin() const;
	void set_cast_shadows(bool p_enabled);
	bool get_cast_shadows() const;

	void set_custom_transforms(const TypedArray<Transform3D> &p_transforms);
	TypedArray<Transform3D> get_custom_transforms() const;
	void clear_custom_transforms();

	int get_chunk_count() const;
	void rebuild();

	PackedStringArray get_configuration_warnings() const override;
};
