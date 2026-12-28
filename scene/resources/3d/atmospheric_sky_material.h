/**************************************************************************/
/*  atmospheric_sky_material.h                                            */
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

#include "core/templates/rid.h"
#include "scene/resources/3d/atmospheric_sky_set.h"
#include "scene/resources/image_texture.h"
#include "scene/resources/material.h"

// A sky material made of several sets (AtmosphericSkySet). Each set is a complete look: sky colors, sun, moon, stars
// and clouds. One set is shown at a time, or two are blended, which is what makes smooth sky changes possible from
// script. In the editor the set that was edited last is shown. In a running game the first set is shown until a
// script says otherwise.
class AtmosphericSkyMaterial : public Material {
	GDCLASS(AtmosphericSkyMaterial, Material);

public:
	enum CloudMode {
		CLOUDS_NONE,
		CLOUDS_SKY_LAYER,
		CLOUDS_FLOATING_PLANE,
		CLOUDS_VOLUMETRIC,
	};

private:
	static Mutex shader_mutex;
	static RID shader_rid;
	static void _ensure_shader();

	Vector<Ref<AtmosphericSkySet>> sets;
	bool has_auto_set = false; // The untouched set created with the material. Dropped when sets are loaded.
	int last_edited = 0;
	Vector<String> set_names; // Names the property list was last built with.

	// What is shown: the sets of the explicit blend if there is one, otherwise the default set (see above).
	bool explicit_blend = false;
	Ref<AtmosphericSkySet> shown_a;
	Ref<AtmosphericSkySet> shown_b;
	float shown_weight = 0.0f;

	Vector<Variant> current; // The values being shown, after blending.
	AtmosphericSkySet::CloudLayer current_layers[AtmosphericSkySet::MAX_CLOUD_LAYERS]; // Custom noise being shown.
	Vector<Variant> pushed;
	CloudMode cloud_mode = CLOUDS_SKY_LAYER;
	Vector2 cloud_offset;
	mutable bool shader_set = false;
	bool pushing_ready = false;

	void _apply();
	void _mix_cloud_noise(const Ref<AtmosphericSkySet> &p_a, const Ref<AtmosphericSkySet> &p_b, float p_weight);
	void _push();
	void _connect_set(const Ref<AtmosphericSkySet> &p_set);
	void _disconnect_set(const Ref<AtmosphericSkySet> &p_set);
	void _on_set_changed(uint64_t p_id);
	int _index_of(const Ref<AtmosphericSkySet> &p_set) const;
	String _unique_name(const String &p_wanted, const Ref<AtmosphericSkySet> &p_ignore) const;
	void _add_set_button();
	Ref<AtmosphericSkySet> _resolve(const Variant &p_set) const;

protected:
	static void _bind_methods();
	bool _set(const StringName &p_name, const Variant &p_value);
	bool _get(const StringName &p_name, Variant &r_ret) const;
	void _get_property_list(List<PropertyInfo> *p_list) const;

public:
	void set_cloud_mode(CloudMode p_mode);
	CloudMode get_cloud_mode() const;

	// Sets.
	Ref<AtmosphericSkySet> add_set(const String &p_name = String());
	void remove_set(const Variant &p_set);
	int get_set_count() const;
	Ref<AtmosphericSkySet> get_set(const Variant &p_set) const;
	int find_set(const String &p_name) const;
	PackedStringArray get_set_names() const;

	// Showing sets. A set can be given as an index, a name or the set itself.
	void apply_set(const Variant &p_set);
	void blend_sets(const Variant &p_from, const Variant &p_to, float p_weight);
	Ref<AtmosphericSkySet> create_snapshot() const;

	// Values being shown right now (after blending).
	Variant get_current_param(const StringName &p_name) const;
	Vector3 get_sun_direction() const;
	Vector3 get_moon_direction() const;
	float get_cloud_height() const;
	float get_cloud_thickness() const;
	float get_cloud_scale() const;
	void set_cloud_offset(const Vector2 &p_offset);
	Vector2 get_cloud_offset() const;

	// How much of the light arriving from `p_direction` (a direction pointing at the sun, moon, ...) is blocked by clouds, 0..1.
	float get_cloud_cover(const Vector3 &p_direction) const;

	// Approximate colors used by the floating cloud plane (kept in sync with the sky shader).
	Color get_sun_light_tint(const Vector3 &p_sun_direction) const;
	Color get_ambient_tint(const Vector3 &p_sun_direction) const;

	static String get_cloud_plane_shader_code();
	static Ref<Texture2D> get_noise_texture();

	// Gives a shader the pattern uniforms: cloud_type_weights, cloud_custom_a/b and cloud_custom_weights.
	void set_cloud_pattern_parameters(const Ref<ShaderMaterial> &p_material) const;
	// Gives a shader everything it needs to draw cloud shadows.
	void set_cloud_shader_parameters(const Ref<ShaderMaterial> &p_material) const;

	virtual Shader::Mode get_shader_mode() const override;
	virtual RID get_shader_rid() const override;
	virtual RID get_rid() const override;

	static void cleanup_shader();

	AtmosphericSkyMaterial();
	~AtmosphericSkyMaterial();
};

VARIANT_ENUM_CAST(AtmosphericSkyMaterial::CloudMode);
