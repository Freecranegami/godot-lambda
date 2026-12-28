/**************************************************************************/
/*  atmospheric_sky_set.cpp                                               */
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

#include "atmospheric_sky_set.h"

#include "core/object/callable_mp.h"
#include "core/object/class_db.h"

#define HARD AtmosphericSkySet::FLAG_HARD_LIMIT

// Parameter table. Everything that makes up one sky look lives here, grouped as in the inspector.
const AtmosphericSkySet::ParamInfo AtmosphericSkySet::param_infos[] = {
	{ "sky_top_color", PARAM_COLOR, { 0.20f, 0.40f, 0.78f }, 0, 0, 0, true, "Sky", 0 },
	{ "sky_horizon_color", PARAM_COLOR, { 0.62f, 0.76f, 0.92f }, 0, 0, 0, true, nullptr, 0 },
	{ "horizon_curve", PARAM_FLOAT, { 0.5f }, 0.05f, 4.0f, 0.01f, true, nullptr, 0 },
	{ "ground_color", PARAM_COLOR, { 0.20f, 0.18f, 0.16f }, 0, 0, 0, true, nullptr, 0 },
	{ "scattering_mix", PARAM_FLOAT, { 0.25f }, 0.0f, 2.0f, 0.01f, true, nullptr, 0 },
	{ "rayleigh_strength", PARAM_FLOAT, { 1.0f }, 0.0f, 4.0f, 0.01f, true, nullptr, 0 },
	{ "mie_strength", PARAM_FLOAT, { 1.0f }, 0.0f, 8.0f, 0.01f, true, nullptr, 0 },
	{ "haze", PARAM_FLOAT, { 1.0f }, 0.0f, 10.0f, 0.01f, true, nullptr, 0 },
	{ "exposure", PARAM_FLOAT, { 1.0f }, 0.0f, 16.0f, 0.01f, true, nullptr, 0 },

	{ "sun_enabled", PARAM_BOOL, { 1.0f }, 0, 1, 1, true, "Sun", 0 },
	{ "sun_azimuth", PARAM_ANGLE, { 135.0f }, 0.0f, 360.0f, 0.1f, false, nullptr, 0 },
	{ "sun_elevation", PARAM_FLOAT, { 45.0f }, -90.0f, 90.0f, 0.1f, false, nullptr, HARD },
	{ "sun_color", PARAM_COLOR, { 1.0f, 0.96f, 0.88f }, 0, 0, 0, true, nullptr, 0 },
	{ "sun_intensity", PARAM_FLOAT, { 30.0f }, 0.0f, 200.0f, 0.1f, true, nullptr, 0 },
	{ "sun_disk_size", PARAM_FLOAT, { 1.5f }, 0.0f, 10.0f, 0.01f, true, nullptr, 0 },
	{ "sun_glow_strength", PARAM_FLOAT, { 0.5f }, 0.0f, 4.0f, 0.01f, true, nullptr, 0 },
	{ "sun_glow_size", PARAM_FLOAT, { 1.0f }, 0.1f, 10.0f, 0.01f, true, nullptr, 0 },
	{ "sun_light_energy", PARAM_FLOAT, { 1.0f }, 0.0f, 16.0f, 0.01f, false, nullptr, 0 },
	{ "sun_light_color", PARAM_COLOR, { 1.0f, 0.96f, 0.9f }, 0, 0, 0, false, nullptr, 0 },

	{ "horizon_glow_strength", PARAM_FLOAT, { 0.0f }, 0.0f, 8.0f, 0.01f, true, "Horizon Glow", 0 },
	{ "horizon_glow_color", PARAM_COLOR, { 1.0f, 0.45f, 0.2f }, 0, 0, 0, true, nullptr, 0 },
	{ "horizon_glow_width", PARAM_FLOAT, { 0.25f }, 0.02f, 1.0f, 0.01f, true, nullptr, 0 },

	{ "moon_enabled", PARAM_BOOL, { 0.0f }, 0, 1, 1, true, "Moon", 0 },
	{ "moon_azimuth", PARAM_ANGLE, { 315.0f }, 0.0f, 360.0f, 0.1f, false, nullptr, 0 },
	{ "moon_elevation", PARAM_FLOAT, { 35.0f }, -90.0f, 90.0f, 0.1f, false, nullptr, HARD },
	{ "moon_phase", PARAM_FLOAT, { 0.45f }, 0.0f, 1.0f, 0.01f, true, nullptr, HARD },
	{ "moon_color", PARAM_COLOR, { 0.85f, 0.9f, 1.0f }, 0, 0, 0, true, nullptr, 0 },
	{ "moon_intensity", PARAM_FLOAT, { 1.0f }, 0.0f, 20.0f, 0.01f, true, nullptr, 0 },
	{ "moon_disk_size", PARAM_FLOAT, { 2.5f }, 0.0f, 10.0f, 0.01f, true, nullptr, 0 },
	{ "moon_light_energy", PARAM_FLOAT, { 0.15f }, 0.0f, 16.0f, 0.01f, false, nullptr, 0 },
	{ "moon_light_color", PARAM_COLOR, { 0.7f, 0.8f, 1.0f }, 0, 0, 0, false, nullptr, 0 },

	{ "star_count", PARAM_FLOAT, { 2000.0f }, 0.0f, 30000.0f, 1.0f, false, "Stars", 0 },
	{ "star_brightness", PARAM_FLOAT, { 1.0f }, 0.0f, 10.0f, 0.01f, true, nullptr, 0 },
	{ "star_size", PARAM_FLOAT, { 1.0f }, 0.25f, 2.0f, 0.01f, true, nullptr, HARD },

	{ "cloud_type", PARAM_CLOUD_TYPE, { 0.0f }, 0, 3, 1, false, "Clouds", 0 },
	{ "cloud_coverage", PARAM_FLOAT, { 0.5f }, 0.0f, 1.0f, 0.01f, true, nullptr, HARD },
	{ "cloud_density", PARAM_FLOAT, { 1.0f }, 0.0f, 4.0f, 0.01f, true, nullptr, 0 },
	{ "cloud_softness", PARAM_FLOAT, { 0.5f }, 0.0f, 1.0f, 0.01f, true, nullptr, HARD },
	{ "cloud_color", PARAM_COLOR, { 1.0f, 1.0f, 1.0f }, 0, 0, 0, true, nullptr, 0 },
	{ "cloud_shadow_color", PARAM_COLOR, { 0.55f, 0.6f, 0.7f }, 0, 0, 0, true, nullptr, 0 },
	{ "cloud_height", PARAM_FLOAT, { 2500.0f }, 100.0f, 20000.0f, 1.0f, true, nullptr, 0 },
	{ "cloud_thickness", PARAM_FLOAT, { 900.0f }, 50.0f, 6000.0f, 1.0f, true, nullptr, 0 },
	{ "cloud_scale", PARAM_FLOAT, { 1.0f }, 0.1f, 10.0f, 0.01f, true, nullptr, 0 },
};
const int AtmosphericSkySet::param_count = sizeof(AtmosphericSkySet::param_infos) / sizeof(AtmosphericSkySet::ParamInfo);
#undef HARD

int AtmosphericSkySet::find_param(const StringName &p_name) {
	for (int i = 0; i < param_count; i++) {
		if (p_name == StringName(param_infos[i].name)) {
			return i;
		}
	}
	return -1;
}

Variant AtmosphericSkySet::get_default_value(int p_index) {
	const ParamInfo &info = param_infos[p_index];
	if (info.type == PARAM_COLOR) {
		return Color(info.def[0], info.def[1], info.def[2]);
	}
	return info.def[0];
}

Vector4 AtmosphericSkySet::cloud_type_weights(const Variant &p_value) {
	if (p_value.get_type() == Variant::VECTOR4) {
		return p_value;
	}
	Vector4 weights;
	weights[CLAMP(int(p_value), 0, CLOUD_TYPE_MAX - 1)] = 1.0f;
	return weights;
}

int AtmosphericSkySet::dominant_cloud_type(const Variant &p_value) {
	const Vector4 weights = cloud_type_weights(p_value);
	int best = 0;
	for (int i = 1; i < CLOUD_TYPE_MAX; i++) {
		if (weights[i] > weights[best]) {
			best = i;
		}
	}
	return best;
}

void AtmosphericSkySet::blend_values(const Vector<Variant> &p_a, const Vector<Variant> &p_b, float p_weight, Vector<Variant> &r_out) {
	const float w = CLAMP(p_weight, 0.0f, 1.0f);
	r_out.resize(param_count);
	for (int i = 0; i < param_count; i++) {
		if (param_infos[i].type == PARAM_COLOR) {
			const Color a = p_a[i];
			const Color b = p_b[i];
			r_out.write[i] = a.lerp(b, w);
		} else if (param_infos[i].type == PARAM_CLOUD_TYPE) {
			const Vector4 a = cloud_type_weights(p_a[i]);
			const Vector4 b = cloud_type_weights(p_b[i]);
			r_out.write[i] = a.lerp(b, w);
		} else if (param_infos[i].type == PARAM_ANGLE) {
			const float a = Math::deg_to_rad(float(p_a[i]));
			const float b = Math::deg_to_rad(float(p_b[i]));
			r_out.write[i] = Math::rad_to_deg(Math::lerp_angle(a, b, w));
		} else {
			const float a = p_a[i];
			const float b = p_b[i];
			r_out.write[i] = a + (b - a) * w;
		}
	}
}

float AtmosphericSkySet::value_float(const Vector<Variant> &p_values, const char *p_name) {
	const int i = find_param(StringName(p_name));
	return (i >= 0 && i < p_values.size()) ? float(p_values[i]) : 0.0f;
}

Color AtmosphericSkySet::value_color(const Vector<Variant> &p_values, const char *p_name) {
	const int i = find_param(StringName(p_name));
	return (i >= 0 && i < p_values.size()) ? Color(p_values[i]) : Color();
}

Vector3 AtmosphericSkySet::direction_from_angles(float p_azimuth, float p_elevation) {
	const float az = Math::deg_to_rad(p_azimuth);
	const float el = Math::deg_to_rad(CLAMP(p_elevation, -90.0f, 90.0f));
	const float c = Math::cos(el);
	return Vector3(Math::sin(az) * c, Math::sin(el), -Math::cos(az) * c);
}

bool AtmosphericSkySet::_set(const StringName &p_name, const Variant &p_value) {
#ifdef MODULE_NOISE_ENABLED
	if (p_name == SNAME("cloud_noise")) {
		set_cloud_noise(p_value);
		return true;
	}
#endif
	if (find_param(p_name) < 0) {
		return false;
	}
	set_param(p_name, p_value);
	return true;
}

bool AtmosphericSkySet::_get(const StringName &p_name, Variant &r_ret) const {
#ifdef MODULE_NOISE_ENABLED
	if (p_name == SNAME("cloud_noise")) {
		r_ret = cloud_noise;
		return true;
	}
#endif
	const int i = find_param(p_name);
	if (i < 0) {
		return false;
	}
	if (param_infos[i].type == PARAM_BOOL) {
		r_ret = float(values[i]) > 0.5f;
	} else if (param_infos[i].type == PARAM_CLOUD_TYPE) {
		r_ret = dominant_cloud_type(values[i]);
	} else {
		r_ret = values[i];
	}
	return true;
}

void AtmosphericSkySet::_get_property_list(List<PropertyInfo> *p_list) const {
	for (int i = 0; i < param_count; i++) {
		const ParamInfo &info = param_infos[i];
		if (info.group) {
			p_list->push_back(PropertyInfo(Variant::NIL, info.group, PROPERTY_HINT_NONE, "", PROPERTY_USAGE_GROUP));
		}
		const String limit = (info.flags & FLAG_HARD_LIMIT) ? "" : ",or_greater";
		switch (info.type) {
			case PARAM_FLOAT:
				p_list->push_back(PropertyInfo(Variant::FLOAT, info.name, PROPERTY_HINT_RANGE, vformat("%s,%s,%s%s", info.min, info.max, info.step, limit)));
				break;
			case PARAM_ANGLE:
				p_list->push_back(PropertyInfo(Variant::FLOAT, info.name, PROPERTY_HINT_RANGE, vformat("%s,%s,%s,or_less,or_greater,degrees", info.min, info.max, info.step)));
				break;
			case PARAM_BOOL:
				p_list->push_back(PropertyInfo(Variant::BOOL, info.name));
				break;
			case PARAM_CLOUD_TYPE:
				p_list->push_back(PropertyInfo(Variant::INT, info.name, PROPERTY_HINT_ENUM, "Cumulus,Stratus,Cirrus,Altocumulus"));
#ifdef MODULE_NOISE_ENABLED
				p_list->push_back(PropertyInfo(Variant::OBJECT, "cloud_noise", PROPERTY_HINT_RESOURCE_TYPE, "Noise"));
#endif
				break;
			case PARAM_COLOR:
				p_list->push_back(PropertyInfo(Variant::COLOR, info.name, PROPERTY_HINT_COLOR_NO_ALPHA));
				break;
		}
	}
}

bool AtmosphericSkySet::_property_can_revert(const StringName &p_name) const {
	return find_param(p_name) >= 0;
}

bool AtmosphericSkySet::_property_get_revert(const StringName &p_name, Variant &r_property) const {
	const int i = find_param(p_name);
	if (i < 0) {
		return false;
	}
	r_property = get_default_value(i);
	if (param_infos[i].type == PARAM_BOOL) {
		r_property = float(r_property) > 0.5f;
	} else if (param_infos[i].type == PARAM_CLOUD_TYPE) {
		r_property = int(float(r_property));
	}
	return true;
}

void AtmosphericSkySet::set_values(const Vector<Variant> &p_values) {
	ERR_FAIL_COND(p_values.size() != param_count);
	values = p_values;
	emit_changed();
}

void AtmosphericSkySet::set_param(const StringName &p_name, const Variant &p_value) {
	const int i = find_param(p_name);
	ERR_FAIL_COND_MSG(i < 0, vformat("AtmosphericSkySet has no parameter named '%s'.", String(p_name)));
	Variant v;
	switch (param_infos[i].type) {
		case PARAM_COLOR: {
			Color c = p_value;
			c.a = 1.0f;
			v = c;
		} break;
		case PARAM_BOOL:
			v = (p_value.get_type() == Variant::BOOL ? bool(p_value) : float(p_value) > 0.5f) ? 1.0f : 0.0f;
			break;
		case PARAM_CLOUD_TYPE:
			v = float(dominant_cloud_type(p_value));
			break;
		default:
			v = float(p_value);
			break;
	}
	if (values[i] == v) {
		return;
	}
	values.write[i] = v;
	emit_changed();
}

Variant AtmosphericSkySet::get_param(const StringName &p_name) const {
	const int i = find_param(p_name);
	ERR_FAIL_COND_V_MSG(i < 0, Variant(), vformat("AtmosphericSkySet has no parameter named '%s'.", String(p_name)));
	if (param_infos[i].type == PARAM_BOOL) {
		return float(values[i]) > 0.5f;
	}
	if (param_infos[i].type == PARAM_CLOUD_TYPE) {
		return dominant_cloud_type(values[i]);
	}
	return values[i];
}

#ifdef MODULE_NOISE_ENABLED
void AtmosphericSkySet::set_cloud_noise(const Ref<Noise> &p_noise) {
	if (cloud_noise == p_noise) {
		return;
	}
	const Callable on_changed = callable_mp(this, &AtmosphericSkySet::_on_cloud_noise_changed);
	if (cloud_noise.is_valid()) {
		cloud_noise->disconnect_changed(on_changed);
	}
	cloud_noise = p_noise;
	if (cloud_noise.is_valid()) {
		cloud_noise->connect_changed(on_changed);
	}
	cloud_pattern.unref();
	emit_changed();
}

void AtmosphericSkySet::_on_cloud_noise_changed() {
	cloud_pattern.unref();
	emit_changed();
}
#endif

bool AtmosphericSkySet::has_cloud_noise() const {
#ifdef MODULE_NOISE_ENABLED
	return cloud_noise.is_valid();
#else
	return false;
#endif
}

void AtmosphericSkySet::copy_values(const Ref<AtmosphericSkySet> &p_other) {
	ERR_FAIL_COND(p_other.is_null());
	if (p_other.ptr() == this) {
		return;
	}
	values = p_other->values;
	for (int i = 0; i < MAX_CLOUD_LAYERS; i++) {
		snapshot_layers[i] = p_other->snapshot_layers[i];
	}
#ifdef MODULE_NOISE_ENABLED
	set_cloud_noise(p_other->cloud_noise);
#endif
	emit_changed();
}

Vector3 AtmosphericSkySet::get_sun_direction() const {
	return direction_from_angles(value_float(values, "sun_azimuth"), value_float(values, "sun_elevation"));
}

Vector3 AtmosphericSkySet::get_moon_direction() const {
	return direction_from_angles(value_float(values, "moon_azimuth"), value_float(values, "moon_elevation"));
}

void AtmosphericSkySet::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_param", "name", "value"), &AtmosphericSkySet::set_param);
	ClassDB::bind_method(D_METHOD("get_param", "name"), &AtmosphericSkySet::get_param);
	ClassDB::bind_method(D_METHOD("copy_values", "other"), &AtmosphericSkySet::copy_values);
#ifdef MODULE_NOISE_ENABLED
	ClassDB::bind_method(D_METHOD("set_cloud_noise", "noise"), &AtmosphericSkySet::set_cloud_noise);
	ClassDB::bind_method(D_METHOD("get_cloud_noise"), &AtmosphericSkySet::get_cloud_noise);
#endif
	ClassDB::bind_method(D_METHOD("get_sun_direction"), &AtmosphericSkySet::get_sun_direction);
	ClassDB::bind_method(D_METHOD("get_moon_direction"), &AtmosphericSkySet::get_moon_direction);

	BIND_ENUM_CONSTANT(CLOUD_CUMULUS);
	BIND_ENUM_CONSTANT(CLOUD_STRATUS);
	BIND_ENUM_CONSTANT(CLOUD_CIRRUS);
	BIND_ENUM_CONSTANT(CLOUD_ALTOCUMULUS);
}

AtmosphericSkySet::AtmosphericSkySet() {
	values.resize(param_count);
	for (int i = 0; i < param_count; i++) {
		values.write[i] = get_default_value(i);
	}
}
