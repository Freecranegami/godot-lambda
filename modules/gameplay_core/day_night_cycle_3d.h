#pragma once

#include "core/object/ref_counted.h"
#include "scene/3d/node_3d.h"

class Environment;
class Gradient;

// Drives a sun and a moon light, the sky colors, fog and ambient light from
// a 24 hour clock. Put it in a 3D scene and assign the light and environment
// nodes in the inspector.
class DayNightCycle3D : public Node3D {
	GDCLASS(DayNightCycle3D, Node3D);

	NodePath sun_path;
	NodePath moon_path;
	NodePath environment_path;

	real_t time_of_day = 12.0;
	real_t day_length_minutes = 20.0;
	bool auto_advance = true;
	bool paused = false;
	real_t sun_azimuth = 0.0;

	Ref<Gradient> sun_color_gradient;
	Color day_sky_top = Color(0.24, 0.46, 0.78);
	Color dusk_sky_top = Color(0.25, 0.2, 0.42);
	Color night_sky_top = Color(0.02, 0.03, 0.08);
	Color day_sky_horizon = Color(0.68, 0.79, 0.9);
	Color dusk_sky_horizon = Color(0.98, 0.55, 0.3);
	Color night_sky_horizon = Color(0.05, 0.07, 0.12);
	Color day_ground_color = Color(0.2, 0.24, 0.2);
	Color night_ground_color = Color(0.02, 0.02, 0.03);

	real_t sun_energy = 1.3;
	real_t moon_energy = 0.12;
	real_t day_ambient_energy = 0.7;
	real_t night_ambient_energy = 0.15;
	Color day_ambient_color = Color(0.7, 0.8, 1.0);
	Color night_ambient_color = Color(0.2, 0.25, 0.4);

	bool fog_enabled = true;
	real_t day_fog_density = 0.0;
	real_t night_fog_density = 0.015;
	Color day_fog_color = Color(0.7, 0.8, 0.9);
	Color night_fog_color = Color(0.05, 0.06, 0.1);

	int last_emitted_hour = -1;

	void _update_cycle();
	void _apply_sun(real_t p_elevation, real_t p_day_amount, real_t p_twilight);
	void _apply_environment(real_t p_day_amount, real_t p_twilight);

protected:
	static void _bind_methods();
	void _notification(int p_what);

public:
	void set_sun_path(const NodePath &p_path);
	NodePath get_sun_path() const;

	void set_moon_path(const NodePath &p_path);
	NodePath get_moon_path() const;

	void set_environment_path(const NodePath &p_path);
	NodePath get_environment_path() const;

	void set_time_of_day(real_t p_time);
	real_t get_time_of_day() const;

	void set_day_length_minutes(real_t p_minutes);
	real_t get_day_length_minutes() const;

	void set_auto_advance(bool p_enabled);
	bool is_auto_advance_enabled() const;

	void set_paused(bool p_paused);
	bool is_paused() const;

	void set_sun_azimuth(real_t p_degrees);
	real_t get_sun_azimuth() const;

	void set_sun_color_gradient(const Ref<Gradient> &p_gradient);
	Ref<Gradient> get_sun_color_gradient() const;

	void set_day_sky_top(const Color &p_color);
	Color get_day_sky_top() const;
	void set_dusk_sky_top(const Color &p_color);
	Color get_dusk_sky_top() const;
	void set_night_sky_top(const Color &p_color);
	Color get_night_sky_top() const;
	void set_day_sky_horizon(const Color &p_color);
	Color get_day_sky_horizon() const;
	void set_dusk_sky_horizon(const Color &p_color);
	Color get_dusk_sky_horizon() const;
	void set_night_sky_horizon(const Color &p_color);
	Color get_night_sky_horizon() const;
	void set_day_ground_color(const Color &p_color);
	Color get_day_ground_color() const;
	void set_night_ground_color(const Color &p_color);
	Color get_night_ground_color() const;

	void set_sun_energy(real_t p_energy);
	real_t get_sun_energy() const;
	void set_moon_energy(real_t p_energy);
	real_t get_moon_energy() const;
	void set_day_ambient_energy(real_t p_energy);
	real_t get_day_ambient_energy() const;
	void set_night_ambient_energy(real_t p_energy);
	real_t get_night_ambient_energy() const;
	void set_day_ambient_color(const Color &p_color);
	Color get_day_ambient_color() const;
	void set_night_ambient_color(const Color &p_color);
	Color get_night_ambient_color() const;

	void set_fog_enabled(bool p_enabled);
	bool is_fog_enabled() const;
	void set_day_fog_density(real_t p_density);
	real_t get_day_fog_density() const;
	void set_night_fog_density(real_t p_density);
	real_t get_night_fog_density() const;
	void set_day_fog_color(const Color &p_color);
	Color get_day_fog_color() const;
	void set_night_fog_color(const Color &p_color);
	Color get_night_fog_color() const;

	bool is_night() const;
	real_t get_sun_elevation() const;

	DayNightCycle3D();
};
