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
#include "scene/resources/image_texture.h"
#include "scene/resources/material.h"

// A sky material with a physically motivated day/night cycle look (Rayleigh + Mie scattering, sun, moon with
// phases, stars, twilight) and three cloud renderers. Appearance parameters are plain float/Color values so two
// materials can be blended smoothly (see `blend()`), which is what makes scripted time-of-day systems easy.
class AtmosphericSkyMaterial : public Material {
	GDCLASS(AtmosphericSkyMaterial, Material);

public:
	enum CloudMode {
		CLOUDS_NONE,
		CLOUDS_SKY_LAYER,
		CLOUDS_FLOATING_PLANE,
		CLOUDS_VOLUMETRIC,
	};

	enum ParamType {
		PARAM_FLOAT,
		PARAM_COLOR,
	};

	struct ParamInfo {
		const char *name;
		ParamType type;
		float def[3]; // Float uses def[0]; Color uses RGB.
		float min;
		float max;
		float step;
		bool in_shader; // False for values only consumed by WorldEnvironment (light energies/colors).
		const char *group; // Non-null starts a new inspector group before this parameter.
	};

private:
	static Mutex shader_mutex;
	static RID shader_rid;
	static void _ensure_shader();

	static const ParamInfo param_infos[];
	static const int param_count;
	Vector<Variant> values;

	mutable bool shader_set = false;

	CloudMode cloud_mode = CLOUDS_NONE;
	float cloud_height = 2500.0f;
	float cloud_thickness = 900.0f;
	float cloud_scale = 1.0f;
	Vector2 cloud_offset;
	Vector3 sun_direction;
	Vector3 moon_direction;

	int _find_param(const StringName &p_name) const;
	void _push_param(int p_index);
	float _get_float(const char *p_name) const;
	Color _get_color(const char *p_name) const;
	void _push_celestial();

protected:
	static void _bind_methods();
	bool _set(const StringName &p_name, const Variant &p_value);
	bool _get(const StringName &p_name, Variant &r_ret) const;
	void _get_property_list(List<PropertyInfo> *p_list) const;
	bool _property_can_revert(const StringName &p_name) const;
	bool _property_get_revert(const StringName &p_name, Variant &r_property) const;

public:
	// Parameter access by name (all appearance parameters, see the class reference).
	void set_param(const StringName &p_name, const Variant &p_value);
	Variant get_param(const StringName &p_name) const;

	// Copies all appearance parameters from another AtmosphericSkyMaterial.
	void copy_params_from(const Ref<AtmosphericSkyMaterial> &p_other);
	// Sets every parameter to the interpolation between `p_from` and `p_to`.
	void blend(const Ref<AtmosphericSkyMaterial> &p_from, const Ref<AtmosphericSkyMaterial> &p_to, float p_weight);

	// Runtime state (not saved). Zero direction means "use the sky's LIGHT0/LIGHT1 lights".
	void set_sun_direction(const Vector3 &p_direction);
	Vector3 get_sun_direction() const;
	void set_moon_direction(const Vector3 &p_direction);
	Vector3 get_moon_direction() const;

	void set_cloud_layout(CloudMode p_mode, float p_height, float p_thickness, float p_scale);
	CloudMode get_cloud_mode() const;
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

	virtual Shader::Mode get_shader_mode() const override;
	virtual RID get_shader_rid() const override;
	virtual RID get_rid() const override;

	static void cleanup_shader();

	AtmosphericSkyMaterial();
	~AtmosphericSkyMaterial();
};

VARIANT_ENUM_CAST(AtmosphericSkyMaterial::CloudMode);
