/**************************************************************************/
/*  atmospheric_sky_set.h                                                 */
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

#include "modules/modules_enabled.gen.h" // For noise.
#ifdef MODULE_NOISE_ENABLED
#include "modules/noise/noise.h"
#endif
#include "core/io/resource.h"
#include "scene/resources/texture.h"

// A cloud pattern made from a user's noise: the texture for the shaders and the same values for CPU sampling.
class AtmosphericCloudPattern : public RefCounted {
	GDSOFTCLASS(AtmosphericCloudPattern, RefCounted);

public:
	Ref<Texture2D> texture;
	Vector<float> values;
	Ref<Resource> source; // The noise it was made from.
};

// One complete look of an AtmosphericSkyMaterial: sky colors, sun, moon, stars and clouds. A material holds several
// sets, and any two of them can be blended smoothly. All values are plain floats and colors so blending is cheap.
class AtmosphericSkySet : public Resource {
	GDCLASS(AtmosphericSkySet, Resource);

public:
	enum ParamType {
		PARAM_FLOAT,
		PARAM_COLOR,
		PARAM_BOOL, // Stored as a float from 0 to 1 so it fades when blended.
		PARAM_ANGLE, // Degrees that wrap around, blended along the shortest way.
		PARAM_CLOUD_TYPE, // A CloudType. While blending it is held as a Vector4 of weights, one per type.
	};

	enum CloudType {
		CLOUD_CUMULUS,
		CLOUD_STRATUS,
		CLOUD_CIRRUS,
		CLOUD_ALTOCUMULUS,
		CLOUD_TYPE_MAX,
	};

	enum ParamFlags {
		FLAG_HARD_LIMIT = 1, // The range is a hard limit (no "or_greater").
	};

	struct ParamInfo {
		const char *name;
		ParamType type;
		float def[3]; // Float, bool and angle use def[0]; Color uses RGB.
		float min;
		float max;
		float step;
		bool in_shader; // False for values that are not shader uniforms.
		const char *group; // Non-null starts a new inspector group before this parameter.
		int flags;
	};

	static const ParamInfo param_infos[];
	static const int param_count;

	static int find_param(const StringName &p_name);
	static Variant get_default_value(int p_index);

	// Accepts a CloudType number or weights that were already made.
	static Vector4 cloud_type_weights(const Variant &p_value);
	static int dominant_cloud_type(const Variant &p_value);

	// Blends two value arrays. Booleans fade, angles take the shortest way around.
	static void blend_values(const Vector<Variant> &p_a, const Vector<Variant> &p_b, float p_weight, Vector<Variant> &r_out);
	// Reads a named float or color from a value array. Returns 0 or black for unknown names.
	static float value_float(const Vector<Variant> &p_values, const char *p_name);
	static Color value_color(const Vector<Variant> &p_values, const char *p_name);
	// Direction towards a body placed at an azimuth (0 = -Z, 90 = +X) and elevation, both in degrees.
	static Vector3 direction_from_angles(float p_azimuth, float p_elevation);

	struct CloudLayer {
		Ref<AtmosphericCloudPattern> pattern;
		float weight = 0.0f;
	};
	static constexpr int MAX_CLOUD_LAYERS = 2;

private:
	Vector<Variant> values;
#ifdef MODULE_NOISE_ENABLED
	Ref<Noise> cloud_noise;
	void _on_cloud_noise_changed();
#endif
	Ref<AtmosphericCloudPattern> cloud_pattern; // Made from `cloud_noise` when first needed.
	CloudLayer snapshot_layers[MAX_CLOUD_LAYERS]; // Only used by snapshots of a half blended sky.

protected:
	static void _bind_methods();
	bool _set(const StringName &p_name, const Variant &p_value);
	bool _get(const StringName &p_name, Variant &r_ret) const;
	void _get_property_list(List<PropertyInfo> *p_list) const;
	bool _property_can_revert(const StringName &p_name) const;
	bool _property_get_revert(const StringName &p_name, Variant &r_property) const;

public:
	const Vector<Variant> &get_values() const { return values; }
	void set_values(const Vector<Variant> &p_values);

	void set_param(const StringName &p_name, const Variant &p_value);
	Variant get_param(const StringName &p_name) const;
	void copy_values(const Ref<AtmosphericSkySet> &p_other);

#ifdef MODULE_NOISE_ENABLED
	void set_cloud_noise(const Ref<Noise> &p_noise);
	Ref<Noise> get_cloud_noise() const { return cloud_noise; }
#endif
	bool has_cloud_noise() const;
	Ref<AtmosphericCloudPattern> get_cloud_pattern() const { return cloud_pattern; }
	void set_cloud_pattern(const Ref<AtmosphericCloudPattern> &p_pattern) { cloud_pattern = p_pattern; }
	const CloudLayer &get_snapshot_layer(int p_index) const { return snapshot_layers[p_index]; }
	void set_snapshot_layer(int p_index, const CloudLayer &p_layer) { snapshot_layers[p_index] = p_layer; }

	Vector3 get_sun_direction() const;
	Vector3 get_moon_direction() const;

	AtmosphericSkySet();
};

VARIANT_ENUM_CAST(AtmosphericSkySet::CloudType);
