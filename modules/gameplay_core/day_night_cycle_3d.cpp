#include "day_night_cycle_3d.h"

#include "core/object/class_db.h"
#include "scene/3d/light_3d.h"
#include "scene/3d/world_environment.h"
#include "scene/resources/environment.h"
#include "scene/resources/gradient.h"
#include "scene/resources/sky.h"
#include "scene/resources/3d/sky_material.h"

namespace {
const real_t DEGREES_PER_RADIAN = 180.0 / Math::PI;
}

void DayNightCycle3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_sun_path", "path"), &DayNightCycle3D::set_sun_path);
	ClassDB::bind_method(D_METHOD("get_sun_path"), &DayNightCycle3D::get_sun_path);
	ClassDB::bind_method(D_METHOD("set_moon_path", "path"), &DayNightCycle3D::set_moon_path);
	ClassDB::bind_method(D_METHOD("get_moon_path"), &DayNightCycle3D::get_moon_path);
	ClassDB::bind_method(D_METHOD("set_environment_path", "path"), &DayNightCycle3D::set_environment_path);
	ClassDB::bind_method(D_METHOD("get_environment_path"), &DayNightCycle3D::get_environment_path);

	ClassDB::bind_method(D_METHOD("set_time_of_day", "hours"), &DayNightCycle3D::set_time_of_day);
	ClassDB::bind_method(D_METHOD("get_time_of_day"), &DayNightCycle3D::get_time_of_day);
	ClassDB::bind_method(D_METHOD("set_day_length_minutes", "minutes"), &DayNightCycle3D::set_day_length_minutes);
	ClassDB::bind_method(D_METHOD("get_day_length_minutes"), &DayNightCycle3D::get_day_length_minutes);
	ClassDB::bind_method(D_METHOD("set_auto_advance", "enabled"), &DayNightCycle3D::set_auto_advance);
	ClassDB::bind_method(D_METHOD("is_auto_advance_enabled"), &DayNightCycle3D::is_auto_advance_enabled);
	ClassDB::bind_method(D_METHOD("set_paused", "paused"), &DayNightCycle3D::set_paused);
	ClassDB::bind_method(D_METHOD("is_paused"), &DayNightCycle3D::is_paused);
	ClassDB::bind_method(D_METHOD("set_sun_azimuth", "degrees"), &DayNightCycle3D::set_sun_azimuth);
	ClassDB::bind_method(D_METHOD("get_sun_azimuth"), &DayNightCycle3D::get_sun_azimuth);
	ClassDB::bind_method(D_METHOD("set_sun_color_gradient", "gradient"), &DayNightCycle3D::set_sun_color_gradient);
	ClassDB::bind_method(D_METHOD("get_sun_color_gradient"), &DayNightCycle3D::get_sun_color_gradient);

	ClassDB::bind_method(D_METHOD("set_day_sky_top", "color"), &DayNightCycle3D::set_day_sky_top);
	ClassDB::bind_method(D_METHOD("get_day_sky_top"), &DayNightCycle3D::get_day_sky_top);
	ClassDB::bind_method(D_METHOD("set_dusk_sky_top", "color"), &DayNightCycle3D::set_dusk_sky_top);
	ClassDB::bind_method(D_METHOD("get_dusk_sky_top"), &DayNightCycle3D::get_dusk_sky_top);
	ClassDB::bind_method(D_METHOD("set_night_sky_top", "color"), &DayNightCycle3D::set_night_sky_top);
	ClassDB::bind_method(D_METHOD("get_night_sky_top"), &DayNightCycle3D::get_night_sky_top);
	ClassDB::bind_method(D_METHOD("set_day_sky_horizon", "color"), &DayNightCycle3D::set_day_sky_horizon);
	ClassDB::bind_method(D_METHOD("get_day_sky_horizon"), &DayNightCycle3D::get_day_sky_horizon);
	ClassDB::bind_method(D_METHOD("set_dusk_sky_horizon", "color"), &DayNightCycle3D::set_dusk_sky_horizon);
	ClassDB::bind_method(D_METHOD("get_dusk_sky_horizon"), &DayNightCycle3D::get_dusk_sky_horizon);
	ClassDB::bind_method(D_METHOD("set_night_sky_horizon", "color"), &DayNightCycle3D::set_night_sky_horizon);
	ClassDB::bind_method(D_METHOD("get_night_sky_horizon"), &DayNightCycle3D::get_night_sky_horizon);
	ClassDB::bind_method(D_METHOD("set_day_ground_color", "color"), &DayNightCycle3D::set_day_ground_color);
	ClassDB::bind_method(D_METHOD("get_day_ground_color"), &DayNightCycle3D::get_day_ground_color);
	ClassDB::bind_method(D_METHOD("set_night_ground_color", "color"), &DayNightCycle3D::set_night_ground_color);
	ClassDB::bind_method(D_METHOD("get_night_ground_color"), &DayNightCycle3D::get_night_ground_color);

	ClassDB::bind_method(D_METHOD("set_sun_energy", "energy"), &DayNightCycle3D::set_sun_energy);
	ClassDB::bind_method(D_METHOD("get_sun_energy"), &DayNightCycle3D::get_sun_energy);
	ClassDB::bind_method(D_METHOD("set_moon_energy", "energy"), &DayNightCycle3D::set_moon_energy);
	ClassDB::bind_method(D_METHOD("get_moon_energy"), &DayNightCycle3D::get_moon_energy);
	ClassDB::bind_method(D_METHOD("set_day_ambient_energy", "energy"), &DayNightCycle3D::set_day_ambient_energy);
	ClassDB::bind_method(D_METHOD("get_day_ambient_energy"), &DayNightCycle3D::get_day_ambient_energy);
	ClassDB::bind_method(D_METHOD("set_night_ambient_energy", "energy"), &DayNightCycle3D::set_night_ambient_energy);
	ClassDB::bind_method(D_METHOD("get_night_ambient_energy"), &DayNightCycle3D::get_night_ambient_energy);
	ClassDB::bind_method(D_METHOD("set_day_ambient_color", "color"), &DayNightCycle3D::set_day_ambient_color);
	ClassDB::bind_method(D_METHOD("get_day_ambient_color"), &DayNightCycle3D::get_day_ambient_color);
	ClassDB::bind_method(D_METHOD("set_night_ambient_color", "color"), &DayNightCycle3D::set_night_ambient_color);
	ClassDB::bind_method(D_METHOD("get_night_ambient_color"), &DayNightCycle3D::get_night_ambient_color);

	ClassDB::bind_method(D_METHOD("set_fog_enabled", "enabled"), &DayNightCycle3D::set_fog_enabled);
	ClassDB::bind_method(D_METHOD("is_fog_enabled"), &DayNightCycle3D::is_fog_enabled);
	ClassDB::bind_method(D_METHOD("set_day_fog_density", "density"), &DayNightCycle3D::set_day_fog_density);
	ClassDB::bind_method(D_METHOD("get_day_fog_density"), &DayNightCycle3D::get_day_fog_density);
	ClassDB::bind_method(D_METHOD("set_night_fog_density", "density"), &DayNightCycle3D::set_night_fog_density);
	ClassDB::bind_method(D_METHOD("get_night_fog_density"), &DayNightCycle3D::get_night_fog_density);
	ClassDB::bind_method(D_METHOD("set_day_fog_color", "color"), &DayNightCycle3D::set_day_fog_color);
	ClassDB::bind_method(D_METHOD("get_day_fog_color"), &DayNightCycle3D::get_day_fog_color);
	ClassDB::bind_method(D_METHOD("set_night_fog_color", "color"), &DayNightCycle3D::set_night_fog_color);
	ClassDB::bind_method(D_METHOD("get_night_fog_color"), &DayNightCycle3D::get_night_fog_color);

	ClassDB::bind_method(D_METHOD("is_night"), &DayNightCycle3D::is_night);
	ClassDB::bind_method(D_METHOD("get_sun_elevation"), &DayNightCycle3D::get_sun_elevation);

	ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "sun_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "DirectionalLight3D"), "set_sun_path", "get_sun_path");
	ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "moon_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "DirectionalLight3D"), "set_moon_path", "get_moon_path");
	ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "environment_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "WorldEnvironment"), "set_environment_path", "get_environment_path");

	ADD_GROUP("Clock", "");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "time_of_day", PROPERTY_HINT_RANGE, "0,24,0.01,or_greater,or_less,suffix:h"), "set_time_of_day", "get_time_of_day");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "day_length_minutes", PROPERTY_HINT_RANGE, "0.1,1440,0.1,or_greater,suffix:min"), "set_day_length_minutes", "get_day_length_minutes");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_advance"), "set_auto_advance", "is_auto_advance_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "paused"), "set_paused", "is_paused");

	ADD_GROUP("Sun And Moon", "");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "sun_azimuth", PROPERTY_HINT_RANGE, "0,360,0.1,degrees"), "set_sun_azimuth", "get_sun_azimuth");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "sun_color_gradient", PROPERTY_HINT_RESOURCE_TYPE, "Gradient"), "set_sun_color_gradient", "get_sun_color_gradient");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "sun_energy", PROPERTY_HINT_RANGE, "0,16,0.01,or_greater"), "set_sun_energy", "get_sun_energy");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "moon_energy", PROPERTY_HINT_RANGE, "0,8,0.01,or_greater"), "set_moon_energy", "get_moon_energy");

	ADD_GROUP("Sky", "");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "day_sky_top", PROPERTY_HINT_COLOR_NO_ALPHA), "set_day_sky_top", "get_day_sky_top");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "dusk_sky_top", PROPERTY_HINT_COLOR_NO_ALPHA), "set_dusk_sky_top", "get_dusk_sky_top");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "night_sky_top", PROPERTY_HINT_COLOR_NO_ALPHA), "set_night_sky_top", "get_night_sky_top");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "day_sky_horizon", PROPERTY_HINT_COLOR_NO_ALPHA), "set_day_sky_horizon", "get_day_sky_horizon");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "dusk_sky_horizon", PROPERTY_HINT_COLOR_NO_ALPHA), "set_dusk_sky_horizon", "get_dusk_sky_horizon");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "night_sky_horizon", PROPERTY_HINT_COLOR_NO_ALPHA), "set_night_sky_horizon", "get_night_sky_horizon");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "day_ground_color", PROPERTY_HINT_COLOR_NO_ALPHA), "set_day_ground_color", "get_day_ground_color");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "night_ground_color", PROPERTY_HINT_COLOR_NO_ALPHA), "set_night_ground_color", "get_night_ground_color");

	ADD_GROUP("Ambient Light", "");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "day_ambient_energy", PROPERTY_HINT_RANGE, "0,8,0.01,or_greater"), "set_day_ambient_energy", "get_day_ambient_energy");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "night_ambient_energy", PROPERTY_HINT_RANGE, "0,8,0.01,or_greater"), "set_night_ambient_energy", "get_night_ambient_energy");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "day_ambient_color", PROPERTY_HINT_COLOR_NO_ALPHA), "set_day_ambient_color", "get_day_ambient_color");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "night_ambient_color", PROPERTY_HINT_COLOR_NO_ALPHA), "set_night_ambient_color", "get_night_ambient_color");

	ADD_GROUP("Fog", "");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "fog_enabled"), "set_fog_enabled", "is_fog_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "day_fog_density", PROPERTY_HINT_RANGE, "0,1,0.0001,or_greater"), "set_day_fog_density", "get_day_fog_density");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "night_fog_density", PROPERTY_HINT_RANGE, "0,1,0.0001,or_greater"), "set_night_fog_density", "get_night_fog_density");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "day_fog_color", PROPERTY_HINT_COLOR_NO_ALPHA), "set_day_fog_color", "get_day_fog_color");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "night_fog_color", PROPERTY_HINT_COLOR_NO_ALPHA), "set_night_fog_color", "get_night_fog_color");

	ADD_SIGNAL(MethodInfo("time_changed", PropertyInfo(Variant::FLOAT, "hours")));
	ADD_SIGNAL(MethodInfo("hour_passed", PropertyInfo(Variant::INT, "hour")));
}

void DayNightCycle3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			set_process_internal(true);
			_update_cycle();
		} break;
		case NOTIFICATION_INTERNAL_PROCESS: {
			if (!auto_advance || paused || day_length_minutes <= 0.0) {
				break;
			}
			const real_t hours_per_second = 24.0 / (day_length_minutes * 60.0);
			set_time_of_day(time_of_day + hours_per_second * get_process_delta_time());
		} break;
	}
}

void DayNightCycle3D::_update_cycle() {
	const real_t elevation = Math::sin((time_of_day - 6.0) / 12.0 * Math::PI);
	const real_t day_amount = CLAMP(elevation, 0.0, 1.0);
	const real_t twilight = 1.0 - CLAMP(Math::abs(elevation) * 4.0, 0.0, 1.0);

	_apply_sun(elevation, day_amount, twilight);
	_apply_environment(day_amount, twilight);

	const int hour = (int)Math::floor(time_of_day) % 24;
	if (hour != last_emitted_hour) {
		last_emitted_hour = hour;
		emit_signal(SNAME("hour_passed"), hour);
	}
}

void DayNightCycle3D::_apply_sun(real_t p_elevation, real_t p_day_amount, real_t p_twilight) {
	DirectionalLight3D *sun = Object::cast_to<DirectionalLight3D>(get_node_or_null(sun_path));
	if (sun) {
		const real_t pitch = -Math::asin(CLAMP(p_elevation, -1.0, 1.0)) * DEGREES_PER_RADIAN;
		sun->set_rotation_degrees(Vector3(pitch, sun_azimuth, 0.0));
		sun->set_color(sun_color_gradient.is_valid() ? sun_color_gradient->get_color_at_offset(1.0 - p_day_amount) : Color(1, 1, 1));
		sun->set_param(Light3D::PARAM_ENERGY, sun_energy * p_day_amount);
		sun->set_shadow(p_day_amount > 0.01);
	}

	DirectionalLight3D *moon = Object::cast_to<DirectionalLight3D>(get_node_or_null(moon_path));
	if (moon) {
		const real_t pitch = -Math::asin(CLAMP(-p_elevation, -1.0, 1.0)) * DEGREES_PER_RADIAN;
		moon->set_rotation_degrees(Vector3(pitch, sun_azimuth + 180.0, 0.0));
		moon->set_color(Color(0.6, 0.72, 0.95).lerp(Color(1.0, 0.6, 0.45), p_twilight * 0.35));
		moon->set_param(Light3D::PARAM_ENERGY, moon_energy * (1.0 - p_day_amount));
		moon->set_shadow(false);
	}
}

void DayNightCycle3D::_apply_environment(real_t p_day_amount, real_t p_twilight) {
	WorldEnvironment *world_env = Object::cast_to<WorldEnvironment>(get_node_or_null(environment_path));
	if (!world_env) {
		return;
	}
	Ref<Environment> env = world_env->get_environment();
	if (env.is_null()) {
		return;
	}

	const Color ambient_color = night_ambient_color.lerp(day_ambient_color, p_day_amount);
	env->set_ambient_light_color(ambient_color.lerp(dusk_sky_horizon, p_twilight * 0.2));
	env->set_ambient_light_energy(Math::lerp(night_ambient_energy, day_ambient_energy, p_day_amount));

	if (fog_enabled) {
		env->set_fog_enabled(true);
		env->set_fog_light_color(night_fog_color.lerp(day_fog_color, p_day_amount));
		env->set_fog_light_energy(Math::lerp(real_t(0.4), real_t(1.0), p_day_amount));
		env->set_fog_density(Math::lerp(night_fog_density, day_fog_density, p_day_amount));
		env->set_fog_sky_affect(Math::lerp(real_t(0.5), real_t(0.0), p_day_amount));
	} else {
		env->set_fog_enabled(false);
	}

	Ref<Sky> sky = env->get_sky();
	ProceduralSkyMaterial *sky_material = sky.is_valid() ? Object::cast_to<ProceduralSkyMaterial>(sky->get_material().ptr()) : nullptr;
	if (sky_material) {
		const Color night = night_sky_top;
		const Color day = day_sky_top;
		const Color top = night.lerp(day, p_day_amount).lerp(dusk_sky_top, p_twilight * 0.5);
		const Color horizon = night_sky_horizon.lerp(day_sky_horizon, p_day_amount).lerp(dusk_sky_horizon, p_twilight * 0.7);
		sky_material->set_sky_top_color(top);
		sky_material->set_sky_horizon_color(horizon);
		sky_material->set_ground_bottom_color(night_ground_color.lerp(day_ground_color, p_day_amount));
		sky_material->set_ground_horizon_color(horizon);
	}
}

void DayNightCycle3D::set_sun_path(const NodePath &p_path) {
	sun_path = p_path;
	_update_cycle();
}

NodePath DayNightCycle3D::get_sun_path() const {
	return sun_path;
}

void DayNightCycle3D::set_moon_path(const NodePath &p_path) {
	moon_path = p_path;
	_update_cycle();
}

NodePath DayNightCycle3D::get_moon_path() const {
	return moon_path;
}

void DayNightCycle3D::set_environment_path(const NodePath &p_path) {
	environment_path = p_path;
	_update_cycle();
}

NodePath DayNightCycle3D::get_environment_path() const {
	return environment_path;
}

void DayNightCycle3D::set_time_of_day(real_t p_time) {
	const real_t wrapped = (real_t)Math::fposmod((double)p_time, 24.0);
	if (Math::is_equal_approx(wrapped, time_of_day)) {
		return;
	}
	time_of_day = wrapped;
	_update_cycle();
	emit_signal(SNAME("time_changed"), time_of_day);
}

real_t DayNightCycle3D::get_time_of_day() const {
	return time_of_day;
}

void DayNightCycle3D::set_day_length_minutes(real_t p_minutes) {
	day_length_minutes = MAX(p_minutes, 0.0);
}

real_t DayNightCycle3D::get_day_length_minutes() const {
	return day_length_minutes;
}

void DayNightCycle3D::set_auto_advance(bool p_enabled) {
	auto_advance = p_enabled;
}

bool DayNightCycle3D::is_auto_advance_enabled() const {
	return auto_advance;
}

void DayNightCycle3D::set_paused(bool p_paused) {
	paused = p_paused;
}

bool DayNightCycle3D::is_paused() const {
	return paused;
}

void DayNightCycle3D::set_sun_azimuth(real_t p_degrees) {
	sun_azimuth = p_degrees;
	_update_cycle();
}

real_t DayNightCycle3D::get_sun_azimuth() const {
	return sun_azimuth;
}

void DayNightCycle3D::set_sun_color_gradient(const Ref<Gradient> &p_gradient) {
	sun_color_gradient = p_gradient;
	_update_cycle();
}

Ref<Gradient> DayNightCycle3D::get_sun_color_gradient() const {
	return sun_color_gradient;
}

void DayNightCycle3D::set_day_sky_top(const Color &p_color) {
	day_sky_top = p_color;
	_update_cycle();
}

Color DayNightCycle3D::get_day_sky_top() const {
	return day_sky_top;
}

void DayNightCycle3D::set_dusk_sky_top(const Color &p_color) {
	dusk_sky_top = p_color;
	_update_cycle();
}

Color DayNightCycle3D::get_dusk_sky_top() const {
	return dusk_sky_top;
}

void DayNightCycle3D::set_night_sky_top(const Color &p_color) {
	night_sky_top = p_color;
	_update_cycle();
}

Color DayNightCycle3D::get_night_sky_top() const {
	return night_sky_top;
}

void DayNightCycle3D::set_day_sky_horizon(const Color &p_color) {
	day_sky_horizon = p_color;
	_update_cycle();
}

Color DayNightCycle3D::get_day_sky_horizon() const {
	return day_sky_horizon;
}

void DayNightCycle3D::set_dusk_sky_horizon(const Color &p_color) {
	dusk_sky_horizon = p_color;
	_update_cycle();
}

Color DayNightCycle3D::get_dusk_sky_horizon() const {
	return dusk_sky_horizon;
}

void DayNightCycle3D::set_night_sky_horizon(const Color &p_color) {
	night_sky_horizon = p_color;
	_update_cycle();
}

Color DayNightCycle3D::get_night_sky_horizon() const {
	return night_sky_horizon;
}

void DayNightCycle3D::set_day_ground_color(const Color &p_color) {
	day_ground_color = p_color;
	_update_cycle();
}

Color DayNightCycle3D::get_day_ground_color() const {
	return day_ground_color;
}

void DayNightCycle3D::set_night_ground_color(const Color &p_color) {
	night_ground_color = p_color;
	_update_cycle();
}

Color DayNightCycle3D::get_night_ground_color() const {
	return night_ground_color;
}

void DayNightCycle3D::set_sun_energy(real_t p_energy) {
	sun_energy = MAX(p_energy, 0.0);
	_update_cycle();
}

real_t DayNightCycle3D::get_sun_energy() const {
	return sun_energy;
}

void DayNightCycle3D::set_moon_energy(real_t p_energy) {
	moon_energy = MAX(p_energy, 0.0);
	_update_cycle();
}

real_t DayNightCycle3D::get_moon_energy() const {
	return moon_energy;
}

void DayNightCycle3D::set_day_ambient_energy(real_t p_energy) {
	day_ambient_energy = MAX(p_energy, 0.0);
	_update_cycle();
}

real_t DayNightCycle3D::get_day_ambient_energy() const {
	return day_ambient_energy;
}

void DayNightCycle3D::set_night_ambient_energy(real_t p_energy) {
	night_ambient_energy = MAX(p_energy, 0.0);
	_update_cycle();
}

real_t DayNightCycle3D::get_night_ambient_energy() const {
	return night_ambient_energy;
}

void DayNightCycle3D::set_day_ambient_color(const Color &p_color) {
	day_ambient_color = p_color;
	_update_cycle();
}

Color DayNightCycle3D::get_day_ambient_color() const {
	return day_ambient_color;
}

void DayNightCycle3D::set_night_ambient_color(const Color &p_color) {
	night_ambient_color = p_color;
	_update_cycle();
}

Color DayNightCycle3D::get_night_ambient_color() const {
	return night_ambient_color;
}

void DayNightCycle3D::set_fog_enabled(bool p_enabled) {
	fog_enabled = p_enabled;
	_update_cycle();
}

bool DayNightCycle3D::is_fog_enabled() const {
	return fog_enabled;
}

void DayNightCycle3D::set_day_fog_density(real_t p_density) {
	day_fog_density = MAX(p_density, 0.0);
	_update_cycle();
}

real_t DayNightCycle3D::get_day_fog_density() const {
	return day_fog_density;
}

void DayNightCycle3D::set_night_fog_density(real_t p_density) {
	night_fog_density = MAX(p_density, 0.0);
	_update_cycle();
}

real_t DayNightCycle3D::get_night_fog_density() const {
	return night_fog_density;
}

void DayNightCycle3D::set_day_fog_color(const Color &p_color) {
	day_fog_color = p_color;
	_update_cycle();
}

Color DayNightCycle3D::get_day_fog_color() const {
	return day_fog_color;
}

void DayNightCycle3D::set_night_fog_color(const Color &p_color) {
	night_fog_color = p_color;
	_update_cycle();
}

Color DayNightCycle3D::get_night_fog_color() const {
	return night_fog_color;
}

bool DayNightCycle3D::is_night() const {
	return get_sun_elevation() <= 0.0;
}

real_t DayNightCycle3D::get_sun_elevation() const {
	return Math::sin((time_of_day - 6.0) / 12.0 * Math::PI);
}

DayNightCycle3D::DayNightCycle3D() {
	sun_color_gradient.instantiate();
	sun_color_gradient->add_point(0.0, Color(1.0, 0.45, 0.18));
	sun_color_gradient->add_point(0.35, Color(1.0, 0.72, 0.45));
	sun_color_gradient->add_point(1.0, Color(1.0, 0.96, 0.9));
}
