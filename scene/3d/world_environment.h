/**************************************************************************/
/*  world_environment.h                                                   */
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

#include "scene/main/node.h"
#include "scene/resources/3d/atmospheric_sky_material.h"
#include "scene/resources/camera_attributes.h"
#include "scene/resources/compositor.h"
#include "scene/resources/environment.h"

class DirectionalLight3D;
class MeshInstance3D;
class ShaderMaterial;

class WorldEnvironment : public Node {
	GDCLASS(WorldEnvironment, Node);

	Ref<Environment> environment;
	Ref<CameraAttributes> camera_attributes;
	Ref<Compositor> compositor;

	void _update_current_environment();
	void _update_current_camera_attributes();
	void _update_current_compositor();

	// AtmosphericSkyMaterial integration: sun/moon lights, clouds and smooth sky transitions.
	struct LightState {
		float base = 0.0f;
		float last = 0.0f;
		bool applied = false;
	};

	ObjectID sun_id;
	ObjectID moon_id;
	bool drive_lights = false;

	AtmosphericSkyMaterial::CloudMode cloud_mode = AtmosphericSkyMaterial::CLOUDS_NONE;
	float cloud_height = 2500.0f;
	float cloud_thickness = 900.0f;
	float cloud_scale = 1.0f;
	float cloud_wind_speed = 8.0f;
	float cloud_wind_direction = 0.0f;
	bool cloud_shadows = false;
	float cloud_shadow_strength = 0.7f;
	Vector2 cloud_offset;
	float sun_shadow_factor = 1.0f;
	float moon_shadow_factor = 1.0f;
	LightState sun_state;
	LightState moon_state;

	bool transitioning = false;
	float transition_time = 0.0f;
	float transition_duration = 0.0f;
	Ref<AtmosphericSkyMaterial> transition_from;
	Ref<AtmosphericSkyMaterial> transition_to;

	MeshInstance3D *cloud_plane = nullptr;
	Ref<ShaderMaterial> cloud_plane_material;

	void _update_sky(double p_delta);
	void _update_cloud_plane(const Ref<AtmosphericSkyMaterial> &p_material, const Vector3 &p_sun_direction);
	void _apply_light(DirectionalLight3D *p_light, LightState &r_state, const Ref<AtmosphericSkyMaterial> &p_material, bool p_is_sun, float p_horizon, float p_shadow);

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_sun(DirectionalLight3D *p_sun);
	DirectionalLight3D *get_sun() const;
	void set_moon(DirectionalLight3D *p_moon);
	DirectionalLight3D *get_moon() const;
	void set_drive_lights(bool p_enabled);
	bool get_drive_lights() const;

	void set_cloud_mode(AtmosphericSkyMaterial::CloudMode p_mode);
	AtmosphericSkyMaterial::CloudMode get_cloud_mode() const;
	void set_cloud_height(float p_height);
	float get_cloud_height() const;
	void set_cloud_thickness(float p_thickness);
	float get_cloud_thickness() const;
	void set_cloud_scale(float p_scale);
	float get_cloud_scale() const;
	void set_cloud_wind_speed(float p_speed);
	float get_cloud_wind_speed() const;
	void set_cloud_wind_direction(float p_degrees);
	float get_cloud_wind_direction() const;
	void set_cloud_shadows(bool p_enabled);
	bool get_cloud_shadows() const;
	void set_cloud_shadow_strength(float p_strength);
	float get_cloud_shadow_strength() const;
	float get_cloud_shadow_factor() const;

	Ref<AtmosphericSkyMaterial> get_sky_material() const;
	void transition_sky(const Ref<AtmosphericSkyMaterial> &p_target, float p_duration);
	void blend_sky(const Ref<AtmosphericSkyMaterial> &p_from, const Ref<AtmosphericSkyMaterial> &p_to, float p_weight);
	bool is_sky_transitioning() const;
	void stop_sky_transition();

	void set_environment(const Ref<Environment> &p_environment);
	Ref<Environment> get_environment() const;

	void set_camera_attributes(const Ref<CameraAttributes> &p_camera_attributes);
	Ref<CameraAttributes> get_camera_attributes() const;

	void set_compositor(const Ref<Compositor> &p_compositor);
	Ref<Compositor> get_compositor() const;

	PackedStringArray get_configuration_warnings() const override;

	WorldEnvironment();
};
