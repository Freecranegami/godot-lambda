/**************************************************************************/
/*  procedural_mesh.cpp                                                   */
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

#include "procedural_mesh.h"

#include "core/object/class_db.h"
#include "core/templates/hash_map.h"
#include "core/templates/local_vector.h"

namespace {

struct MeshData {
	LocalVector<Vector3> vertices;
	LocalVector<Vector3> normals;
	LocalVector<Vector2> uvs;
	LocalVector<int32_t> indices;
};

// Adds a triangle whose winding is chosen so that its front face (clockwise in Godot) looks along `p_outward`.
void _add_triangle(MeshData &r_data, int32_t p_a, int32_t p_b, int32_t p_c, const Vector3 &p_outward) {
	const Vector3 &a = r_data.vertices[p_a];
	const Vector3 &b = r_data.vertices[p_b];
	const Vector3 &c = r_data.vertices[p_c];
	if ((b - a).cross(c - a).dot(p_outward) > 0.0f) {
		SWAP(p_b, p_c);
	}
	r_data.indices.push_back(p_a);
	r_data.indices.push_back(p_b);
	r_data.indices.push_back(p_c);
}

Array _to_surface(const MeshData &p_data, const Color &p_color) {
	const uint32_t count = p_data.vertices.size();
	PackedVector3Array vertices;
	PackedVector3Array normals;
	PackedVector2Array uvs;
	PackedColorArray colors;
	PackedInt32Array indices;
	vertices.resize(count);
	normals.resize(count);
	uvs.resize(count);
	colors.resize(count);
	indices.resize(p_data.indices.size());
	Vector3 *vw = vertices.ptrw();
	Vector3 *nw = normals.ptrw();
	Vector2 *uw = uvs.ptrw();
	Color *cw = colors.ptrw();
	for (uint32_t i = 0; i < count; i++) {
		vw[i] = p_data.vertices[i];
		nw[i] = p_data.normals[i];
		uw[i] = p_data.uvs[i];
		cw[i] = p_color;
	}
	int32_t *iw = indices.ptrw();
	for (uint32_t i = 0; i < p_data.indices.size(); i++) {
		iw[i] = p_data.indices[i];
	}

	Array arrays;
	arrays.resize(Mesh::ARRAY_MAX);
	arrays[Mesh::ARRAY_VERTEX] = vertices;
	arrays[Mesh::ARRAY_NORMAL] = normals;
	arrays[Mesh::ARRAY_COLOR] = colors;
	arrays[Mesh::ARRAY_TEX_UV] = uvs;
	arrays[Mesh::ARRAY_INDEX] = indices;
	return arrays;
}

// Unit icosphere: vertex directions plus triangles (winding fixed to face outwards).
void _build_icosphere_directions(int p_subdivisions, LocalVector<Vector3> &r_dirs, LocalVector<int32_t> &r_tris) {
	const float t = (1.0f + Math::sqrt(5.0f)) / 2.0f;
	const Vector3 base[12] = {
		Vector3(-1, t, 0), Vector3(1, t, 0), Vector3(-1, -t, 0), Vector3(1, -t, 0),
		Vector3(0, -1, t), Vector3(0, 1, t), Vector3(0, -1, -t), Vector3(0, 1, -t),
		Vector3(t, 0, -1), Vector3(t, 0, 1), Vector3(-t, 0, -1), Vector3(-t, 0, 1)
	};
	const int32_t faces[20][3] = {
		{ 0, 11, 5 }, { 0, 5, 1 }, { 0, 1, 7 }, { 0, 7, 10 }, { 0, 10, 11 },
		{ 1, 5, 9 }, { 5, 11, 4 }, { 11, 10, 2 }, { 10, 7, 6 }, { 7, 1, 8 },
		{ 3, 9, 4 }, { 3, 4, 2 }, { 3, 2, 6 }, { 3, 6, 8 }, { 3, 8, 9 },
		{ 4, 9, 5 }, { 2, 4, 11 }, { 6, 2, 10 }, { 8, 6, 7 }, { 9, 8, 1 }
	};
	for (int i = 0; i < 12; i++) {
		r_dirs.push_back(base[i].normalized());
	}
	LocalVector<int32_t> tris;
	for (int i = 0; i < 20; i++) {
		tris.push_back(faces[i][0]);
		tris.push_back(faces[i][1]);
		tris.push_back(faces[i][2]);
	}

	for (int level = 0; level < p_subdivisions; level++) {
		HashMap<uint64_t, int32_t> midpoints;
		LocalVector<int32_t> next;
		auto midpoint = [&](int32_t p_i, int32_t p_j) -> int32_t {
			uint64_t lo = uint64_t(MIN(p_i, p_j));
			uint64_t hi = uint64_t(MAX(p_i, p_j));
			uint64_t key = (lo << 32) | hi;
			HashMap<uint64_t, int32_t>::Iterator it = midpoints.find(key);
			if (it) {
				return it->value;
			}
			int32_t new_index = int32_t(r_dirs.size());
			r_dirs.push_back((r_dirs[p_i] + r_dirs[p_j]).normalized());
			midpoints.insert(key, new_index);
			return new_index;
		};
		for (uint32_t i = 0; i < tris.size(); i += 3) {
			int32_t a = tris[i];
			int32_t b = tris[i + 1];
			int32_t c = tris[i + 2];
			int32_t ab = midpoint(a, b);
			int32_t bc = midpoint(b, c);
			int32_t ca = midpoint(c, a);
			const int32_t out[12] = { a, ab, ca, b, bc, ab, c, ca, bc, ab, bc, ca };
			for (int k = 0; k < 12; k++) {
				next.push_back(out[k]);
			}
		}
		tris = next;
	}

	// Make every triangle front facing from the outside (clockwise).
	for (uint32_t i = 0; i < tris.size(); i += 3) {
		const Vector3 &a = r_dirs[tris[i]];
		const Vector3 &b = r_dirs[tris[i + 1]];
		const Vector3 &c = r_dirs[tris[i + 2]];
		if ((b - a).cross(c - a).dot(a + b + c) > 0.0f) {
			SWAP(tris[i + 1], tris[i + 2]);
		}
	}
	r_tris = tris;
}

Vector2 _sphere_uv(const Vector3 &p_dir) {
	return Vector2(Math::atan2(p_dir.z, p_dir.x) / Math::TAU + 0.5f, Math::acos(CLAMP(p_dir.y, -1.0f, 1.0f)) / Math::PI);
}

float _hash3(int p_x, int p_y, int p_z, uint32_t p_seed) {
	uint32_t h = uint32_t(p_x) * 374761393u + uint32_t(p_y) * 668265263u + uint32_t(p_z) * 2147483647u + p_seed * 2246822519u;
	h = (h ^ (h >> 13)) * 1274126177u;
	h ^= h >> 16;
	return float(h & 0xFFFFFFu) / 8388607.5f - 1.0f; // [-1, 1]
}

float _value_noise3(const Vector3 &p_pos, uint32_t p_seed) {
	int xi = int(Math::floor(p_pos.x));
	int yi = int(Math::floor(p_pos.y));
	int zi = int(Math::floor(p_pos.z));
	float fx = p_pos.x - float(xi);
	float fy = p_pos.y - float(yi);
	float fz = p_pos.z - float(zi);
	float sx = fx * fx * (3.0f - 2.0f * fx);
	float sy = fy * fy * (3.0f - 2.0f * fy);
	float sz = fz * fz * (3.0f - 2.0f * fz);
	float c[2][2][2];
	for (int dx = 0; dx < 2; dx++) {
		for (int dy = 0; dy < 2; dy++) {
			for (int dz = 0; dz < 2; dz++) {
				c[dx][dy][dz] = _hash3(xi + dx, yi + dy, zi + dz, p_seed);
			}
		}
	}
	float x00 = Math::lerp(c[0][0][0], c[1][0][0], sx);
	float x10 = Math::lerp(c[0][1][0], c[1][1][0], sx);
	float x01 = Math::lerp(c[0][0][1], c[1][0][1], sx);
	float x11 = Math::lerp(c[0][1][1], c[1][1][1], sx);
	return Math::lerp(Math::lerp(x00, x10, sy), Math::lerp(x01, x11, sy), sz);
}

} // namespace

Array ProceduralMesh::icosphere(float p_radius, int p_subdivisions, const Color &p_color) {
	LocalVector<Vector3> dirs;
	LocalVector<int32_t> tris;
	_build_icosphere_directions(CLAMP(p_subdivisions, 0, 6), dirs, tris);

	MeshData data;
	for (uint32_t i = 0; i < dirs.size(); i++) {
		data.vertices.push_back(dirs[i] * p_radius);
		data.normals.push_back(dirs[i]);
		data.uvs.push_back(_sphere_uv(dirs[i]));
	}
	data.indices = tris;
	return _to_surface(data, p_color);
}

Array ProceduralMesh::blob(float p_radius, int p_subdivisions, float p_roughness, float p_noise_frequency, int p_seed, const Vector3 &p_scale, const Color &p_color) {
	LocalVector<Vector3> dirs;
	LocalVector<int32_t> tris;
	_build_icosphere_directions(CLAMP(p_subdivisions, 0, 6), dirs, tris);

	const uint32_t seed = uint32_t(p_seed);
	MeshData data;
	for (uint32_t i = 0; i < dirs.size(); i++) {
		const Vector3 &d = dirs[i];
		Vector3 sample = d * p_noise_frequency;
		float n = 0.65f * _value_noise3(sample, seed) + 0.35f * _value_noise3(sample * 2.07f + Vector3(13.7f, 5.3f, 9.1f), seed + 7u);
		Vector3 pos = d * (p_radius * MAX(1.0f + p_roughness * n, 0.05f));
		data.vertices.push_back(pos * p_scale);
		data.normals.push_back(Vector3());
		data.uvs.push_back(_sphere_uv(d));
	}
	data.indices = tris;

	// Smooth normals from the displaced surface. Front faces are clockwise, so the outward normal is the negated cross product.
	for (uint32_t i = 0; i < tris.size(); i += 3) {
		const Vector3 &a = data.vertices[tris[i]];
		const Vector3 &b = data.vertices[tris[i + 1]];
		const Vector3 &c = data.vertices[tris[i + 2]];
		Vector3 face = -(b - a).cross(c - a);
		data.normals[tris[i]] += face;
		data.normals[tris[i + 1]] += face;
		data.normals[tris[i + 2]] += face;
	}
	for (uint32_t i = 0; i < data.normals.size(); i++) {
		data.normals[i] = data.normals[i].length_squared() > 0.0f ? data.normals[i].normalized() : dirs[i];
	}
	return _to_surface(data, p_color);
}

Array ProceduralMesh::tapered_tube(const PackedVector3Array &p_path, const PackedFloat32Array &p_radii, int p_radial_segments, bool p_cap_start, bool p_cap_end, const Color &p_color) {
	const int count = p_path.size();
	ERR_FAIL_COND_V_MSG(count < 2, Array(), "ProceduralMesh.tapered_tube() needs a path with at least 2 points.");
	ERR_FAIL_COND_V_MSG(p_radii.is_empty(), Array(), "ProceduralMesh.tapered_tube() needs at least one radius.");
	const int segments = CLAMP(p_radial_segments, 3, 128);
	const Vector3 *path = p_path.ptr();

	// Cumulative length along the path, used for UVs and for interpolating two radii.
	LocalVector<float> lengths;
	lengths.resize(count);
	lengths[0] = 0.0f;
	for (int i = 1; i < count; i++) {
		lengths[i] = lengths[i - 1] + path[i].distance_to(path[i - 1]);
	}
	const float total = MAX(lengths[count - 1], 0.00001f);

	LocalVector<float> radii;
	radii.resize(count);
	for (int i = 0; i < count; i++) {
		if (p_radii.size() == count) {
			radii[i] = MAX(p_radii[i], 0.0f);
		} else if (p_radii.size() == 1) {
			radii[i] = MAX(p_radii[0], 0.0f);
		} else {
			// Interpolate between the first and last radius along the path.
			radii[i] = MAX(Math::lerp(p_radii[0], p_radii[p_radii.size() - 1], lengths[i] / total), 0.0f);
		}
	}

	// Tangents and parallel transported frames, so the tube does not twist along curved paths.
	LocalVector<Vector3> tangents;
	tangents.resize(count);
	for (int i = 0; i < count; i++) {
		Vector3 d = path[MIN(i + 1, count - 1)] - path[MAX(i - 1, 0)];
		tangents[i] = d.length_squared() > 0.0000001f ? d.normalized() : (i > 0 ? tangents[i - 1] : Vector3(0, 1, 0));
	}
	LocalVector<Vector3> frame_normals;
	frame_normals.resize(count);
	Vector3 first_up = Math::abs(tangents[0].y) < 0.99f ? Vector3(0, 1, 0) : Vector3(1, 0, 0);
	frame_normals[0] = (first_up - tangents[0] * first_up.dot(tangents[0])).normalized();
	for (int i = 1; i < count; i++) {
		Vector3 n = frame_normals[i - 1] - tangents[i] * frame_normals[i - 1].dot(tangents[i]);
		frame_normals[i] = n.length_squared() > 0.000001f ? n.normalized() : frame_normals[i - 1];
	}

	MeshData data;
	const int ring_size = segments + 1;
	for (int i = 0; i < count; i++) {
		const Vector3 &t = tangents[i];
		const Vector3 &n = frame_normals[i];
		const Vector3 b = t.cross(n);
		// Surface slope so shading follows the taper.
		float dr = (radii[MIN(i + 1, count - 1)] - radii[MAX(i - 1, 0)]);
		float ds = MAX(path[MIN(i + 1, count - 1)].distance_to(path[MAX(i - 1, 0)]), 0.00001f);
		float slope = dr / ds;
		for (int k = 0; k <= segments; k++) {
			float angle = Math::TAU * float(k) / float(segments);
			Vector3 radial = n * Math::cos(angle) + b * Math::sin(angle);
			data.vertices.push_back(path[i] + radial * radii[i]);
			data.normals.push_back((radial - t * slope).normalized());
			data.uvs.push_back(Vector2(float(k) / float(segments), lengths[i] / total));
		}
	}
	for (int i = 0; i < count - 1; i++) {
		for (int k = 0; k < segments; k++) {
			int32_t a = i * ring_size + k;
			int32_t b = a + 1;
			int32_t c = a + ring_size;
			int32_t d = c + 1;
			_add_triangle(data, a, b, d, data.normals[a]);
			_add_triangle(data, a, d, c, data.normals[a]);
		}
	}

	auto add_cap = [&](int p_ring, const Vector3 &p_facing) {
		const Vector3 &t = tangents[p_ring];
		const Vector3 &n = frame_normals[p_ring];
		const Vector3 b = t.cross(n);
		int32_t center = int32_t(data.vertices.size());
		data.vertices.push_back(path[p_ring]);
		data.normals.push_back(p_facing);
		data.uvs.push_back(Vector2(0.5f, 0.5f));
		int32_t first = int32_t(data.vertices.size());
		for (int k = 0; k <= segments; k++) {
			float angle = Math::TAU * float(k) / float(segments);
			Vector3 radial = n * Math::cos(angle) + b * Math::sin(angle);
			data.vertices.push_back(path[p_ring] + radial * radii[p_ring]);
			data.normals.push_back(p_facing);
			data.uvs.push_back(Vector2(0.5f + 0.5f * Math::cos(angle), 0.5f + 0.5f * Math::sin(angle)));
		}
		for (int k = 0; k < segments; k++) {
			_add_triangle(data, center, first + k, first + k + 1, p_facing);
		}
	};
	if (p_cap_start) {
		add_cap(0, -tangents[0]);
	}
	if (p_cap_end) {
		add_cap(count - 1, tangents[count - 1]);
	}
	return _to_surface(data, p_color);
}

Array ProceduralMesh::cone(float p_radius, float p_height, int p_radial_segments, bool p_cap_base, const Color &p_color) {
	PackedVector3Array path;
	path.push_back(Vector3(0, 0, 0));
	path.push_back(Vector3(0, p_height, 0));
	PackedFloat32Array radii;
	radii.push_back(p_radius);
	radii.push_back(0.0f);
	return tapered_tube(path, radii, p_radial_segments, p_cap_base, false, p_color);
}

Array ProceduralMesh::merge(const Array &p_surfaces, const Array &p_transforms) {
	PackedVector3Array vertices;
	PackedVector3Array normals;
	PackedVector2Array uvs;
	PackedColorArray colors;
	PackedInt32Array indices;

	for (int s = 0; s < p_surfaces.size(); s++) {
		Array surface = p_surfaces[s];
		if (surface.size() < Mesh::ARRAY_MAX) {
			continue;
		}
		PackedVector3Array sv = surface[Mesh::ARRAY_VERTEX];
		if (sv.is_empty()) {
			continue;
		}
		PackedVector3Array sn = surface[Mesh::ARRAY_NORMAL];
		PackedVector2Array su = surface[Mesh::ARRAY_TEX_UV];
		PackedColorArray sc = surface[Mesh::ARRAY_COLOR];
		PackedInt32Array si = surface[Mesh::ARRAY_INDEX];

		Transform3D xform;
		if (s < p_transforms.size() && p_transforms[s].get_type() == Variant::TRANSFORM3D) {
			xform = p_transforms[s];
		}
		const Basis normal_basis = xform.basis.inverse().transposed();

		const int offset = vertices.size();
		const int vcount = sv.size();
		for (int i = 0; i < vcount; i++) {
			vertices.push_back(xform.xform(sv[i]));
			Vector3 n = i < sn.size() ? normal_basis.xform(sn[i]) : Vector3(0, 1, 0);
			normals.push_back(n.length_squared() > 0.0f ? n.normalized() : Vector3(0, 1, 0));
			uvs.push_back(i < su.size() ? su[i] : Vector2());
			colors.push_back(i < sc.size() ? sc[i] : Color(1, 1, 1));
		}
		if (si.is_empty()) {
			for (int i = 0; i < vcount; i++) {
				indices.push_back(offset + i);
			}
		} else {
			for (int i = 0; i < si.size(); i++) {
				indices.push_back(offset + si[i]);
			}
		}
	}

	Array arrays;
	arrays.resize(Mesh::ARRAY_MAX);
	arrays[Mesh::ARRAY_VERTEX] = vertices;
	arrays[Mesh::ARRAY_NORMAL] = normals;
	arrays[Mesh::ARRAY_COLOR] = colors;
	arrays[Mesh::ARRAY_TEX_UV] = uvs;
	arrays[Mesh::ARRAY_INDEX] = indices;
	return arrays;
}

Ref<ArrayMesh> ProceduralMesh::to_mesh(const Array &p_surface, const Ref<Material> &p_material) {
	Ref<ArrayMesh> mesh;
	mesh.instantiate();
	if (p_surface.size() < Mesh::ARRAY_MAX) {
		return mesh;
	}
	PackedVector3Array vertices = p_surface[Mesh::ARRAY_VERTEX];
	if (vertices.is_empty()) {
		return mesh;
	}
	mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, p_surface);
	if (p_material.is_valid()) {
		mesh->surface_set_material(0, p_material);
	}
	return mesh;
}

void ProceduralMesh::_bind_methods() {
	ClassDB::bind_static_method("ProceduralMesh", D_METHOD("icosphere", "radius", "subdivisions", "color"), &ProceduralMesh::icosphere, DEFVAL(1.0f), DEFVAL(2), DEFVAL(Color(1, 1, 1)));
	ClassDB::bind_static_method("ProceduralMesh", D_METHOD("blob", "radius", "subdivisions", "roughness", "noise_frequency", "seed", "scale", "color"), &ProceduralMesh::blob, DEFVAL(1.0f), DEFVAL(2), DEFVAL(0.3f), DEFVAL(1.5f), DEFVAL(0), DEFVAL(Vector3(1, 1, 1)), DEFVAL(Color(1, 1, 1)));
	ClassDB::bind_static_method("ProceduralMesh", D_METHOD("tapered_tube", "path", "radii", "radial_segments", "cap_start", "cap_end", "color"), &ProceduralMesh::tapered_tube, DEFVAL(8), DEFVAL(true), DEFVAL(true), DEFVAL(Color(1, 1, 1)));
	ClassDB::bind_static_method("ProceduralMesh", D_METHOD("cone", "radius", "height", "radial_segments", "cap_base", "color"), &ProceduralMesh::cone, DEFVAL(1.0f), DEFVAL(1.0f), DEFVAL(8), DEFVAL(true), DEFVAL(Color(1, 1, 1)));
	ClassDB::bind_static_method("ProceduralMesh", D_METHOD("merge", "surfaces", "transforms"), &ProceduralMesh::merge, DEFVAL(Array()));
	ClassDB::bind_static_method("ProceduralMesh", D_METHOD("to_mesh", "surface", "material"), &ProceduralMesh::to_mesh, DEFVAL(Ref<Material>()));
}
