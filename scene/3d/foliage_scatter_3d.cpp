/**************************************************************************/
/*  foliage_scatter_3d.cpp                                                */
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

#include "foliage_scatter_3d.h"

#include "core/math/random_pcg.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "core/templates/rb_map.h"
#include "scene/3d/multimesh_instance_3d.h"
#include "scene/resources/mesh.h"
#include "scene/resources/multimesh.h"

struct FoliageChunkKey {
	int x = 0;
	int z = 0;
	bool operator<(const FoliageChunkKey &p_other) const {
		return x != p_other.x ? x < p_other.x : z < p_other.z;
	}
};

void FoliageScatter3D::_queue_rebuild() {
	if (rebuild_queued || !is_inside_tree()) {
		return;
	}
	rebuild_queued = true;
	callable_mp(this, &FoliageScatter3D::_rebuild).call_deferred();
}

void FoliageScatter3D::_clear_chunks() {
	for (MultiMeshInstance3D *chunk : chunk_nodes) {
		remove_child(chunk);
		chunk->queue_free();
	}
	chunk_nodes.clear();
}

Vector<Transform3D> FoliageScatter3D::_generate_transforms() const {
	if (custom_transforms.size() > 0) {
		return custom_transforms;
	}

	Vector<Transform3D> result;
	result.resize(MAX(instance_count, 0));
	RandomPCG rng;
	rng.seed((uint64_t)random_seed);
	float lo = MIN(min_scale, max_scale);
	float hi = MAX(min_scale, max_scale);
	for (int i = 0; i < result.size(); i++) {
		Vector3 position((rng.randf() - 0.5f) * area_size.x, 0.0f, (rng.randf() - 0.5f) * area_size.y);
		float yaw = random_yaw ? rng.randf() * (float)Math::TAU : 0.0f;
		float s = lo + (hi - lo) * rng.randf();
		Basis basis = Basis(Vector3(0, 1, 0), yaw).scaled(Vector3(s, s, s));
		result.write[i] = Transform3D(basis, position);
	}
	return result;
}

MultiMeshInstance3D *FoliageScatter3D::_create_chunk(const Ref<Mesh> &p_mesh, const Vector3 &p_center, const Vector<Transform3D> &p_local_transforms, float p_range_begin, float p_range_end, bool p_shadows) {
	Ref<MultiMesh> multimesh;
	multimesh.instantiate();
	multimesh->set_transform_format(MultiMesh::TRANSFORM_3D);
	multimesh->set_mesh(p_mesh);
	multimesh->set_instance_count(p_local_transforms.size());
	for (int i = 0; i < p_local_transforms.size(); i++) {
		multimesh->set_instance_transform(i, p_local_transforms[i]);
	}

	MultiMeshInstance3D *chunk = memnew(MultiMeshInstance3D);
	chunk->set_multimesh(multimesh);
	chunk->set_position(p_center);
	// Visibility ranges are measured from the chunk node, which sits at the chunk center.
	chunk->set_visibility_range_begin(p_range_begin);
	chunk->set_visibility_range_end(p_range_end);
	chunk->set_visibility_range_begin_margin(p_range_begin > 0.0f ? fade_margin : 0.0f);
	chunk->set_visibility_range_end_margin(fade_margin);
	chunk->set_visibility_range_fade_mode(fade_margin > 0.0f ? GeometryInstance3D::VISIBILITY_RANGE_FADE_SELF : GeometryInstance3D::VISIBILITY_RANGE_FADE_DISABLED);
	chunk->set_cast_shadows_setting(p_shadows ? GeometryInstance3D::SHADOW_CASTING_SETTING_ON : GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
	return chunk;
}

void FoliageScatter3D::_rebuild() {
	rebuild_queued = false;
	_clear_chunks();

	if (mesh.is_null() || !is_inside_tree()) {
		return;
	}

	Vector<Transform3D> transforms = _generate_transforms();
	float size = MAX(chunk_size, 1.0f);

	RBMap<FoliageChunkKey, Vector<Transform3D>> cells;
	for (int i = 0; i < transforms.size(); i++) {
		const Transform3D &t = transforms[i];
		FoliageChunkKey key;
		key.x = (int)Math::floor(t.origin.x / size);
		key.z = (int)Math::floor(t.origin.z / size);
		cells[key].push_back(t);
	}

	bool use_lod = lod_mesh.is_valid() && lod_distance > 0.0f && lod_distance < max_distance;
	float near_end = use_lod ? lod_distance : max_distance;

	for (const KeyValue<FoliageChunkKey, Vector<Transform3D>> &cell : cells) {
		Vector3 center((cell.key.x + 0.5f) * size, 0.0f, (cell.key.z + 0.5f) * size);
		Vector<Transform3D> local = cell.value;
		for (int i = 0; i < local.size(); i++) {
			local.write[i].origin -= center;
		}

		MultiMeshInstance3D *near_chunk = _create_chunk(mesh, center, local, 0.0f, near_end, cast_shadows);
		add_child(near_chunk, false, INTERNAL_MODE_FRONT);
		chunk_nodes.push_back(near_chunk);

		if (use_lod) {
			MultiMeshInstance3D *far_chunk = _create_chunk(lod_mesh, center, local, lod_distance, max_distance, false);
			add_child(far_chunk, false, INTERNAL_MODE_FRONT);
			chunk_nodes.push_back(far_chunk);
		}
	}
	update_configuration_warnings();
}

void FoliageScatter3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			_queue_rebuild();
		} break;
		case NOTIFICATION_EXIT_TREE: {
			_clear_chunks();
		} break;
	}
}

PackedStringArray FoliageScatter3D::get_configuration_warnings() const {
	PackedStringArray warnings = Node3D::get_configuration_warnings();
	if (mesh.is_null()) {
		warnings.push_back(RTR("A mesh is needed to scatter. Assign one to the Mesh property."));
	}
	if (lod_mesh.is_valid() && lod_distance >= max_distance) {
		warnings.push_back(RTR("LOD Distance must be smaller than Max Distance for the LOD mesh to be used."));
	}
	return warnings;
}

void FoliageScatter3D::set_mesh(const Ref<Mesh> &p_mesh) {
	mesh = p_mesh;
	_queue_rebuild();
	update_configuration_warnings();
}

Ref<Mesh> FoliageScatter3D::get_mesh() const {
	return mesh;
}

void FoliageScatter3D::set_lod_mesh(const Ref<Mesh> &p_mesh) {
	lod_mesh = p_mesh;
	_queue_rebuild();
	update_configuration_warnings();
}

Ref<Mesh> FoliageScatter3D::get_lod_mesh() const {
	return lod_mesh;
}

void FoliageScatter3D::set_area_size(const Vector2 &p_size) {
	area_size = p_size;
	_queue_rebuild();
}

Vector2 FoliageScatter3D::get_area_size() const {
	return area_size;
}

void FoliageScatter3D::set_instance_count(int p_count) {
	ERR_FAIL_COND(p_count < 0);
	instance_count = p_count;
	_queue_rebuild();
}

int FoliageScatter3D::get_instance_count() const {
	return instance_count;
}

void FoliageScatter3D::set_random_seed(int p_seed) {
	random_seed = p_seed;
	_queue_rebuild();
}

int FoliageScatter3D::get_random_seed() const {
	return random_seed;
}

void FoliageScatter3D::set_min_scale(float p_scale) {
	min_scale = p_scale;
	_queue_rebuild();
}

float FoliageScatter3D::get_min_scale() const {
	return min_scale;
}

void FoliageScatter3D::set_max_scale(float p_scale) {
	max_scale = p_scale;
	_queue_rebuild();
}

float FoliageScatter3D::get_max_scale() const {
	return max_scale;
}

void FoliageScatter3D::set_random_yaw(bool p_enabled) {
	random_yaw = p_enabled;
	_queue_rebuild();
}

bool FoliageScatter3D::get_random_yaw() const {
	return random_yaw;
}

void FoliageScatter3D::set_chunk_size(float p_size) {
	chunk_size = p_size;
	_queue_rebuild();
}

float FoliageScatter3D::get_chunk_size() const {
	return chunk_size;
}

void FoliageScatter3D::set_lod_distance(float p_distance) {
	lod_distance = p_distance;
	_queue_rebuild();
	update_configuration_warnings();
}

float FoliageScatter3D::get_lod_distance() const {
	return lod_distance;
}

void FoliageScatter3D::set_max_distance(float p_distance) {
	max_distance = p_distance;
	_queue_rebuild();
	update_configuration_warnings();
}

float FoliageScatter3D::get_max_distance() const {
	return max_distance;
}

void FoliageScatter3D::set_fade_margin(float p_margin) {
	fade_margin = p_margin;
	_queue_rebuild();
}

float FoliageScatter3D::get_fade_margin() const {
	return fade_margin;
}

void FoliageScatter3D::set_cast_shadows(bool p_enabled) {
	cast_shadows = p_enabled;
	_queue_rebuild();
}

bool FoliageScatter3D::get_cast_shadows() const {
	return cast_shadows;
}

void FoliageScatter3D::set_custom_transforms(const TypedArray<Transform3D> &p_transforms) {
	custom_transforms.clear();
	for (int i = 0; i < p_transforms.size(); i++) {
		custom_transforms.push_back(p_transforms[i]);
	}
	_queue_rebuild();
}

TypedArray<Transform3D> FoliageScatter3D::get_custom_transforms() const {
	TypedArray<Transform3D> result;
	for (int i = 0; i < custom_transforms.size(); i++) {
		result.push_back(custom_transforms[i]);
	}
	return result;
}

void FoliageScatter3D::clear_custom_transforms() {
	custom_transforms.clear();
	_queue_rebuild();
}

int FoliageScatter3D::get_chunk_count() const {
	return chunk_nodes.size();
}

void FoliageScatter3D::rebuild() {
	rebuild_queued = false;
	_rebuild();
}

void FoliageScatter3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_mesh", "mesh"), &FoliageScatter3D::set_mesh);
	ClassDB::bind_method(D_METHOD("get_mesh"), &FoliageScatter3D::get_mesh);
	ClassDB::bind_method(D_METHOD("set_lod_mesh", "mesh"), &FoliageScatter3D::set_lod_mesh);
	ClassDB::bind_method(D_METHOD("get_lod_mesh"), &FoliageScatter3D::get_lod_mesh);
	ClassDB::bind_method(D_METHOD("set_area_size", "size"), &FoliageScatter3D::set_area_size);
	ClassDB::bind_method(D_METHOD("get_area_size"), &FoliageScatter3D::get_area_size);
	ClassDB::bind_method(D_METHOD("set_instance_count", "count"), &FoliageScatter3D::set_instance_count);
	ClassDB::bind_method(D_METHOD("get_instance_count"), &FoliageScatter3D::get_instance_count);
	ClassDB::bind_method(D_METHOD("set_random_seed", "seed"), &FoliageScatter3D::set_random_seed);
	ClassDB::bind_method(D_METHOD("get_random_seed"), &FoliageScatter3D::get_random_seed);
	ClassDB::bind_method(D_METHOD("set_min_scale", "scale"), &FoliageScatter3D::set_min_scale);
	ClassDB::bind_method(D_METHOD("get_min_scale"), &FoliageScatter3D::get_min_scale);
	ClassDB::bind_method(D_METHOD("set_max_scale", "scale"), &FoliageScatter3D::set_max_scale);
	ClassDB::bind_method(D_METHOD("get_max_scale"), &FoliageScatter3D::get_max_scale);
	ClassDB::bind_method(D_METHOD("set_random_yaw", "enabled"), &FoliageScatter3D::set_random_yaw);
	ClassDB::bind_method(D_METHOD("get_random_yaw"), &FoliageScatter3D::get_random_yaw);
	ClassDB::bind_method(D_METHOD("set_chunk_size", "size"), &FoliageScatter3D::set_chunk_size);
	ClassDB::bind_method(D_METHOD("get_chunk_size"), &FoliageScatter3D::get_chunk_size);
	ClassDB::bind_method(D_METHOD("set_lod_distance", "distance"), &FoliageScatter3D::set_lod_distance);
	ClassDB::bind_method(D_METHOD("get_lod_distance"), &FoliageScatter3D::get_lod_distance);
	ClassDB::bind_method(D_METHOD("set_max_distance", "distance"), &FoliageScatter3D::set_max_distance);
	ClassDB::bind_method(D_METHOD("get_max_distance"), &FoliageScatter3D::get_max_distance);
	ClassDB::bind_method(D_METHOD("set_fade_margin", "margin"), &FoliageScatter3D::set_fade_margin);
	ClassDB::bind_method(D_METHOD("get_fade_margin"), &FoliageScatter3D::get_fade_margin);
	ClassDB::bind_method(D_METHOD("set_cast_shadows", "enabled"), &FoliageScatter3D::set_cast_shadows);
	ClassDB::bind_method(D_METHOD("get_cast_shadows"), &FoliageScatter3D::get_cast_shadows);

	ClassDB::bind_method(D_METHOD("set_custom_transforms", "transforms"), &FoliageScatter3D::set_custom_transforms);
	ClassDB::bind_method(D_METHOD("get_custom_transforms"), &FoliageScatter3D::get_custom_transforms);
	ClassDB::bind_method(D_METHOD("clear_custom_transforms"), &FoliageScatter3D::clear_custom_transforms);
	ClassDB::bind_method(D_METHOD("get_chunk_count"), &FoliageScatter3D::get_chunk_count);
	ClassDB::bind_method(D_METHOD("rebuild"), &FoliageScatter3D::rebuild);

	ADD_GROUP("Meshes", "");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "mesh", PROPERTY_HINT_RESOURCE_TYPE, "Mesh"), "set_mesh", "get_mesh");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "lod_mesh", PROPERTY_HINT_RESOURCE_TYPE, "Mesh"), "set_lod_mesh", "get_lod_mesh");

	ADD_GROUP("Distribution", "");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "area_size", PROPERTY_HINT_NONE, "suffix:m"), "set_area_size", "get_area_size");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "instance_count", PROPERTY_HINT_RANGE, "0,1000000,1,or_greater"), "set_instance_count", "get_instance_count");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "random_seed"), "set_random_seed", "get_random_seed");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "min_scale", PROPERTY_HINT_RANGE, "0.01,10,0.01,or_greater"), "set_min_scale", "get_min_scale");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "max_scale", PROPERTY_HINT_RANGE, "0.01,10,0.01,or_greater"), "set_max_scale", "get_max_scale");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "random_yaw"), "set_random_yaw", "get_random_yaw");

	ADD_GROUP("Culling", "");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "chunk_size", PROPERTY_HINT_RANGE, "1,256,0.5,or_greater,suffix:m"), "set_chunk_size", "get_chunk_size");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "lod_distance", PROPERTY_HINT_RANGE, "0,2000,0.5,or_greater,suffix:m"), "set_lod_distance", "get_lod_distance");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "max_distance", PROPERTY_HINT_RANGE, "1,5000,0.5,or_greater,suffix:m"), "set_max_distance", "get_max_distance");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "fade_margin", PROPERTY_HINT_RANGE, "0,64,0.1,or_greater,suffix:m"), "set_fade_margin", "get_fade_margin");

	ADD_GROUP("Rendering", "");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "cast_shadows"), "set_cast_shadows", "get_cast_shadows");

	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "custom_transforms", PROPERTY_HINT_ARRAY_TYPE, "Transform3D", PROPERTY_USAGE_NO_EDITOR | PROPERTY_USAGE_STORAGE), "set_custom_transforms", "get_custom_transforms");
}
