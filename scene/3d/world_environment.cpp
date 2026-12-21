/**************************************************************************/
/*  world_environment.cpp                                                 */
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

#include "world_environment.h"

#include "core/config/engine.h"
#include "core/object/class_db.h"
#include "scene/3d/camera_3d.h"
#include "scene/3d/light_3d.h"
#include "scene/3d/mesh_instance_3d.h"
#include "scene/3d/node_3d.h"
#include "scene/main/scene_tree.h"
#include "scene/main/viewport.h"
#include "scene/resources/3d/primitive_meshes.h"
#include "scene/resources/material.h"
#include "scene/resources/sky.h"

void WorldEnvironment::_notification(int p_what) {
	switch (p_what) {
		case Node3D::NOTIFICATION_ENTER_WORLD:
		case Node3D::NOTIFICATION_ENTER_TREE: {
			if (environment.is_valid()) {
				add_to_group("_world_environment_" + itos(get_viewport()->find_world_3d()->get_scenario().get_id()));
				_update_current_environment();
			}

			if (camera_attributes.is_valid()) {
				add_to_group("_world_camera_attributes_" + itos(get_viewport()->find_world_3d()->get_scenario().get_id()));
				_update_current_camera_attributes();
			}

			if (compositor.is_valid()) {
				add_to_group("_world_compositor_" + itos(get_viewport()->find_world_3d()->get_scenario().get_id()));
				_update_current_compositor();
			}

			set_process_internal(true);
			_update_sky(0.0);
		} break;

		case NOTIFICATION_INTERNAL_PROCESS: {
			_update_sky(get_process_delta_time());
		} break;

		case Node3D::NOTIFICATION_EXIT_WORLD:
		case Node3D::NOTIFICATION_EXIT_TREE: {
			if (environment.is_valid()) {
				remove_from_group("_world_environment_" + itos(get_viewport()->find_world_3d()->get_scenario().get_id()));
				_update_current_environment();
			}

			if (camera_attributes.is_valid()) {
				remove_from_group("_world_camera_attributes_" + itos(get_viewport()->find_world_3d()->get_scenario().get_id()));
				_update_current_camera_attributes();
			}

			if (compositor.is_valid()) {
				remove_from_group("_world_compositor_" + itos(get_viewport()->find_world_3d()->get_scenario().get_id()));
				_update_current_compositor();
			}
		} break;
	}
}

void WorldEnvironment::_update_current_environment() {
	WorldEnvironment *first = Object::cast_to<WorldEnvironment>(get_tree()->get_first_node_in_group("_world_environment_" + itos(get_viewport()->find_world_3d()->get_scenario().get_id())));

	if (first) {
		get_viewport()->find_world_3d()->set_environment(first->environment);
	} else {
		get_viewport()->find_world_3d()->set_environment(Ref<Environment>());
	}
	get_tree()->call_group_flags(SceneTree::GROUP_CALL_DEFERRED, "_world_environment_" + itos(get_viewport()->find_world_3d()->get_scenario().get_id()), "update_configuration_warnings");
}

void WorldEnvironment::_update_current_camera_attributes() {
	WorldEnvironment *first = Object::cast_to<WorldEnvironment>(get_tree()->get_first_node_in_group("_world_camera_attributes_" + itos(get_viewport()->find_world_3d()->get_scenario().get_id())));
	if (first) {
		get_viewport()->find_world_3d()->set_camera_attributes(first->camera_attributes);
	} else {
		get_viewport()->find_world_3d()->set_camera_attributes(Ref<CameraAttributes>());
	}

	get_tree()->call_group_flags(SceneTree::GROUP_CALL_DEFERRED, "_world_camera_attributes_" + itos(get_viewport()->find_world_3d()->get_scenario().get_id()), "update_configuration_warnings");
}

void WorldEnvironment::_update_current_compositor() {
	WorldEnvironment *first = Object::cast_to<WorldEnvironment>(get_tree()->get_first_node_in_group("_world_compositor_" + itos(get_viewport()->find_world_3d()->get_scenario().get_id())));
	if (first) {
		get_viewport()->find_world_3d()->set_compositor(first->compositor);
	} else {
		get_viewport()->find_world_3d()->set_compositor(Ref<Compositor>());
	}

	get_tree()->call_group_flags(SceneTree::GROUP_CALL_DEFERRED, "_world_compositor_" + itos(get_viewport()->find_world_3d()->get_scenario().get_id()), "update_configuration_warnings");
}

void WorldEnvironment::set_environment(const Ref<Environment> &p_environment) {
	if (environment == p_environment) {
		return;
	}
	if (is_inside_tree() && environment.is_valid()) {
		remove_from_group("_world_environment_" + itos(get_viewport()->find_world_3d()->get_scenario().get_id()));
	}

	environment = p_environment;

	if (is_inside_tree() && environment.is_valid()) {
		add_to_group("_world_environment_" + itos(get_viewport()->find_world_3d()->get_scenario().get_id()));
	}

	if (is_inside_tree()) {
		_update_current_environment();
	} else {
		update_configuration_warnings();
	}
}

Ref<Environment> WorldEnvironment::get_environment() const {
	return environment;
}

void WorldEnvironment::set_camera_attributes(const Ref<CameraAttributes> &p_camera_attributes) {
	if (camera_attributes == p_camera_attributes) {
		return;
	}

	if (is_inside_tree() && camera_attributes.is_valid() && get_viewport()->find_world_3d()->get_camera_attributes() == camera_attributes) {
		remove_from_group("_world_camera_attributes_" + itos(get_viewport()->find_world_3d()->get_scenario().get_id()));
	}

	camera_attributes = p_camera_attributes;
	if (is_inside_tree() && camera_attributes.is_valid()) {
		add_to_group("_world_camera_attributes_" + itos(get_viewport()->find_world_3d()->get_scenario().get_id()));
	}

	if (is_inside_tree()) {
		_update_current_camera_attributes();
	} else {
		update_configuration_warnings();
	}
}

Ref<CameraAttributes> WorldEnvironment::get_camera_attributes() const {
	return camera_attributes;
}

void WorldEnvironment::set_compositor(const Ref<Compositor> &p_compositor) {
	if (compositor == p_compositor) {
		return;
	}
	if (is_inside_tree() && compositor.is_valid()) {
		remove_from_group("_world_compositor_" + itos(get_viewport()->find_world_3d()->get_scenario().get_id()));
	}

	compositor = p_compositor;

	if (is_inside_tree() && compositor.is_valid()) {
		add_to_group("_world_compositor_" + itos(get_viewport()->find_world_3d()->get_scenario().get_id()));
	}

	if (is_inside_tree()) {
		_update_current_compositor();
	} else {
		update_configuration_warnings();
	}
}

Ref<Compositor> WorldEnvironment::get_compositor() const {
	return compositor;
}

PackedStringArray WorldEnvironment::get_configuration_warnings() const {
	PackedStringArray warnings = Node::get_configuration_warnings();

	if (environment.is_null() && camera_attributes.is_null()) {
		warnings.push_back(RTR("To have any visible effect, WorldEnvironment requires its \"Environment\" property to contain an Environment, its \"Camera Attributes\" property to contain a CameraAttributes resource, or both."));
	}

	if (!is_inside_tree()) {
		return warnings;
	}

	if (environment.is_valid() && get_viewport()->find_world_3d()->get_environment() != environment) {
		warnings.push_back(("Only the first Environment has an effect in a scene (or set of instantiated scenes)."));
	}

	if (camera_attributes.is_valid() && get_viewport()->find_world_3d()->get_camera_attributes() != camera_attributes) {
		warnings.push_back(RTR("Only one WorldEnvironment is allowed per scene (or set of instantiated scenes)."));
	}

	if (compositor.is_valid() && get_viewport()->find_world_3d()->get_compositor() != compositor) {
		warnings.push_back(("Only the first Compositor has an effect in a scene (or set of instantiated scenes)."));
	}

	return warnings;
}

///////////////////////////////////////////////////////////////////////////////
// AtmosphericSkyMaterial integration.

Ref<AtmosphericSkyMaterial> WorldEnvironment::get_sky_material() const {
	if (environment.is_null()) {
		return Ref<AtmosphericSkyMaterial>();
	}
	Ref<Sky> sky = environment->get_sky();
	if (sky.is_null()) {
		return Ref<AtmosphericSkyMaterial>();
	}
	Ref<Material> material = sky->get_material();
	return Ref<AtmosphericSkyMaterial>(Object::cast_to<AtmosphericSkyMaterial>(material.ptr()));
}

void WorldEnvironment::set_sun(DirectionalLight3D *p_sun) {
	sun_id = p_sun ? p_sun->get_instance_id() : ObjectID();
	sun_state.applied = false;
	_update_sky(0.0);
}

DirectionalLight3D *WorldEnvironment::get_sun() const {
	return Object::cast_to<DirectionalLight3D>(ObjectDB::get_instance(sun_id));
}

void WorldEnvironment::set_moon(DirectionalLight3D *p_moon) {
	moon_id = p_moon ? p_moon->get_instance_id() : ObjectID();
	moon_state.applied = false;
	_update_sky(0.0);
}

DirectionalLight3D *WorldEnvironment::get_moon() const {
	return Object::cast_to<DirectionalLight3D>(ObjectDB::get_instance(moon_id));
}

void WorldEnvironment::set_drive_lights(bool p_enabled) {
	drive_lights = p_enabled;
}

bool WorldEnvironment::get_drive_lights() const {
	return drive_lights;
}

void WorldEnvironment::set_cloud_mode(AtmosphericSkyMaterial::CloudMode p_mode) {
	cloud_mode = p_mode;
	_update_sky(0.0);
}

AtmosphericSkyMaterial::CloudMode WorldEnvironment::get_cloud_mode() const {
	return cloud_mode;
}

void WorldEnvironment::set_cloud_height(float p_height) {
	cloud_height = MAX(p_height, 1.0f);
	_update_sky(0.0);
}

float WorldEnvironment::get_cloud_height() const {
	return cloud_height;
}

void WorldEnvironment::set_cloud_thickness(float p_thickness) {
	cloud_thickness = MAX(p_thickness, 1.0f);
	_update_sky(0.0);
}

float WorldEnvironment::get_cloud_thickness() const {
	return cloud_thickness;
}

void WorldEnvironment::set_cloud_scale(float p_scale) {
	cloud_scale = MAX(p_scale, 0.01f);
	_update_sky(0.0);
}

float WorldEnvironment::get_cloud_scale() const {
	return cloud_scale;
}

void WorldEnvironment::set_cloud_wind_speed(float p_speed) {
	cloud_wind_speed = p_speed;
}

float WorldEnvironment::get_cloud_wind_speed() const {
	return cloud_wind_speed;
}

void WorldEnvironment::set_cloud_wind_direction(float p_degrees) {
	cloud_wind_direction = p_degrees;
}

float WorldEnvironment::get_cloud_wind_direction() const {
	return cloud_wind_direction;
}

void WorldEnvironment::set_cloud_shadows(bool p_enabled) {
	cloud_shadows = p_enabled;
}

bool WorldEnvironment::get_cloud_shadows() const {
	return cloud_shadows;
}

void WorldEnvironment::set_cloud_shadow_strength(float p_strength) {
	cloud_shadow_strength = CLAMP(p_strength, 0.0f, 1.0f);
}

float WorldEnvironment::get_cloud_shadow_strength() const {
	return cloud_shadow_strength;
}

float WorldEnvironment::get_cloud_shadow_factor() const {
	return sun_shadow_factor;
}

void WorldEnvironment::transition_sky(const Ref<AtmosphericSkyMaterial> &p_target, float p_duration) {
	Ref<AtmosphericSkyMaterial> current = get_sky_material();
	ERR_FAIL_COND_MSG(current.is_null(), "WorldEnvironment has no AtmosphericSkyMaterial to transition. Assign an Environment whose Sky uses an AtmosphericSkyMaterial.");
	ERR_FAIL_COND(p_target.is_null());
	if (p_target == current) {
		return;
	}
	if (p_duration <= 0.0f) {
		stop_sky_transition();
		current->copy_params_from(p_target);
		return;
	}
	// Snapshot the current (possibly half-blended) look so an interrupted transition continues smoothly.
	Ref<AtmosphericSkyMaterial> from;
	from.instantiate();
	from->copy_params_from(current);
	transition_from = from;
	transition_to = p_target;
	transition_duration = p_duration;
	transition_time = 0.0f;
	transitioning = true;
}

void WorldEnvironment::blend_sky(const Ref<AtmosphericSkyMaterial> &p_from, const Ref<AtmosphericSkyMaterial> &p_to, float p_weight) {
	Ref<AtmosphericSkyMaterial> current = get_sky_material();
	ERR_FAIL_COND_MSG(current.is_null(), "WorldEnvironment has no AtmosphericSkyMaterial to blend. Assign an Environment whose Sky uses an AtmosphericSkyMaterial.");
	ERR_FAIL_COND(p_from.is_null() || p_to.is_null());
	stop_sky_transition();
	current->blend(p_from, p_to, p_weight);
}

bool WorldEnvironment::is_sky_transitioning() const {
	return transitioning;
}

void WorldEnvironment::stop_sky_transition() {
	transitioning = false;
	transition_from.unref();
	transition_to.unref();
}

void WorldEnvironment::_apply_light(DirectionalLight3D *p_light, LightState &r_state, const Ref<AtmosphericSkyMaterial> &p_material, bool p_is_sun, float p_horizon, float p_shadow) {
	if (!p_light) {
		r_state.applied = false;
		return;
	}
	float current = p_light->get_param(Light3D::PARAM_ENERGY);
	// If something else changed the energy since our last write (script, animation, inspector), treat it as the new base.
	if (!r_state.applied || !Math::is_equal_approx(current, r_state.last)) {
		r_state.base = current;
	}
	bool modify = drive_lights || p_shadow < 0.999f || r_state.applied;
	if (!modify) {
		return;
	}
	float energy = r_state.base;
	if (drive_lights) {
		energy = float(p_material->get_param(p_is_sun ? "sun_light_energy" : "moon_light_energy")) * p_horizon;
		Color c = p_material->get_param(p_is_sun ? "sun_light_color" : "moon_light_color");
		if (p_light->get_color() != c) {
			p_light->set_color(c);
		}
	}
	energy *= p_shadow;
	if (!Math::is_equal_approx(energy, current)) {
		p_light->set_param(Light3D::PARAM_ENERGY, energy);
	}
	r_state.last = energy;
	r_state.applied = true;
}

void WorldEnvironment::_update_cloud_plane(const Ref<AtmosphericSkyMaterial> &p_material, const Vector3 &p_sun_direction) {
	bool want = cloud_mode == AtmosphericSkyMaterial::CLOUDS_FLOATING_PLANE;
	if (!want) {
		if (cloud_plane) {
			cloud_plane->set_visible(false);
		}
		return;
	}
	if (!cloud_plane) {
		cloud_plane = memnew(MeshInstance3D);
		Ref<QuadMesh> quad;
		quad.instantiate();
		quad->set_size(Vector2(2.0f, 2.0f));
		cloud_plane->set_mesh(quad);

		Ref<Shader> shader;
		shader.instantiate();
		shader->set_code(AtmosphericSkyMaterial::get_cloud_plane_shader_code());
		cloud_plane_material.instantiate();
		cloud_plane_material->set_shader(shader);
		cloud_plane->set_material_override(cloud_plane_material);
		cloud_plane->set_custom_aabb(AABB(Vector3(-1e5f, -1e5f, -1e5f), Vector3(2e5f, 2e5f, 2e5f)));
		cloud_plane->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
		add_child(cloud_plane, false, INTERNAL_MODE_FRONT);
	}
	cloud_plane->set_visible(true);

	Camera3D *camera = get_viewport() ? get_viewport()->get_camera_3d() : nullptr;
	if (camera && !Engine::get_singleton()->is_editor_hint()) {
		cloud_plane->set_global_position(camera->get_global_position());
	} else {
		cloud_plane->set_global_position(Vector3());
	}

	Vector3 sun = p_sun_direction.length_squared() > 0.0001f ? p_sun_direction : Vector3(0.35f, 0.65f, 0.25f).normalized();
	Color sun_c = p_material->get_sun_light_tint(sun);
	Color amb = p_material->get_ambient_tint(sun);
	Ref<ShaderMaterial> m = cloud_plane_material;
	m->set_shader_parameter("noise_tex", AtmosphericSkyMaterial::get_noise_texture());
	m->set_shader_parameter("cloud_coverage", p_material->get_param("cloud_coverage"));
	m->set_shader_parameter("cloud_density", p_material->get_param("cloud_density"));
	m->set_shader_parameter("cloud_softness", p_material->get_param("cloud_softness"));
	m->set_shader_parameter("cloud_color", p_material->get_param("cloud_color"));
	m->set_shader_parameter("cloud_shadow_color", p_material->get_param("cloud_shadow_color"));
	m->set_shader_parameter("cloud_height", cloud_height);
	m->set_shader_parameter("cloud_thickness", cloud_thickness);
	m->set_shader_parameter("cloud_scale", cloud_scale);
	m->set_shader_parameter("cloud_offset", p_material->get_cloud_offset());
	m->set_shader_parameter("plane_sun_dir", sun.normalized());
	m->set_shader_parameter("plane_sun_color", Vector3(sun_c.r, sun_c.g, sun_c.b));
	m->set_shader_parameter("plane_ambient_color", Vector3(amb.r, amb.g, amb.b));
}

void WorldEnvironment::_update_sky(double p_delta) {
	if (!is_inside_tree()) {
		return;
	}
	Ref<AtmosphericSkyMaterial> material = get_sky_material();
	if (material.is_null()) {
		if (cloud_plane) {
			cloud_plane->set_visible(false);
		}
		return;
	}
	const bool editor = Engine::get_singleton()->is_editor_hint();

	DirectionalLight3D *sun = get_sun();
	DirectionalLight3D *moon = get_moon();
	// Lights shine along their local -Z axis, so the direction towards the light is +Z.
	Vector3 sun_dir = (sun && sun->is_inside_tree()) ? sun->get_global_transform().basis.get_column(2).normalized() : Vector3();
	Vector3 moon_dir = (moon && moon->is_inside_tree()) ? moon->get_global_transform().basis.get_column(2).normalized() : Vector3();
	material->set_sun_direction(sun_dir);
	material->set_moon_direction(moon_dir);

	if (transitioning && !editor && transition_from.is_valid() && transition_to.is_valid()) {
		transition_time += float(p_delta);
		float t = CLAMP(transition_time / transition_duration, 0.0f, 1.0f);
		float w = t * t * (3.0f - 2.0f * t);
		material->blend(transition_from, transition_to, w);
		if (t >= 1.0f) {
			stop_sky_transition();
			emit_signal(SNAME("sky_transition_finished"));
		}
	}

	material->set_cloud_layout(cloud_mode, cloud_height, cloud_thickness, cloud_scale);
	if (!editor && cloud_mode != AtmosphericSkyMaterial::CLOUDS_NONE && p_delta > 0.0) {
		float a = Math::deg_to_rad(cloud_wind_direction);
		cloud_offset += Vector2(Math::cos(a), Math::sin(a)) * cloud_wind_speed * float(p_delta);
		// The noise tiles every 4000 * scale; wrapping on 10 tiles keeps both noise octaves seamless.
		float wrap = 40000.0f * cloud_scale;
		const float off_x = float(cloud_offset.x);
		const float off_y = float(cloud_offset.y);
		cloud_offset = Vector2(off_x - wrap * Math::floor(off_x / wrap), off_y - wrap * Math::floor(off_y / wrap));
	}
	material->set_cloud_offset(cloud_offset);

	_update_cloud_plane(material, sun_dir);

	if (editor) {
		return;
	}

	// Cloud shadows: dim the sun/moon while clouds cover them. This is a global dimming (like a cloud passing
	// over the sun), not projected moving ground shadows.
	float k = p_delta > 0.0 ? 1.0f - Math::exp(-3.0f * float(p_delta)) : 1.0f;
	float sun_target = 1.0f;
	float moon_target = 1.0f;
	if (cloud_shadows && cloud_mode != AtmosphericSkyMaterial::CLOUDS_NONE) {
		if (sun) {
			sun_target = 1.0f - material->get_cloud_cover(sun_dir) * cloud_shadow_strength;
		}
		if (moon) {
			moon_target = 1.0f - material->get_cloud_cover(moon_dir) * cloud_shadow_strength;
		}
	}
	sun_shadow_factor = Math::lerp(sun_shadow_factor, sun_target, k);
	moon_shadow_factor = Math::lerp(moon_shadow_factor, moon_target, k);

	auto horizon_fade = [](float p_y) {
		float t = CLAMP((p_y + 0.05f) / 0.13f, 0.0f, 1.0f);
		return t * t * (3.0f - 2.0f * t);
	};
	_apply_light(sun, sun_state, material, true, horizon_fade(float(sun_dir.y)), sun_shadow_factor);
	_apply_light(moon, moon_state, material, false, horizon_fade(float(moon_dir.y)), moon_shadow_factor);
}

void WorldEnvironment::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_environment", "env"), &WorldEnvironment::set_environment);
	ClassDB::bind_method(D_METHOD("get_environment"), &WorldEnvironment::get_environment);
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "environment", PROPERTY_HINT_RESOURCE_TYPE, Environment::get_class_static(), PROPERTY_USAGE_DEFAULT | PROPERTY_USAGE_EDITOR_INSTANTIATE_OBJECT), "set_environment", "get_environment");

	ClassDB::bind_method(D_METHOD("set_camera_attributes", "camera_attributes"), &WorldEnvironment::set_camera_attributes);
	ClassDB::bind_method(D_METHOD("get_camera_attributes"), &WorldEnvironment::get_camera_attributes);
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "camera_attributes", PROPERTY_HINT_RESOURCE_TYPE, "CameraAttributesPractical,CameraAttributesPhysical"), "set_camera_attributes", "get_camera_attributes");

	ClassDB::bind_method(D_METHOD("set_compositor", "compositor"), &WorldEnvironment::set_compositor);
	ClassDB::bind_method(D_METHOD("get_compositor"), &WorldEnvironment::get_compositor);
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "compositor", PROPERTY_HINT_RESOURCE_TYPE, Compositor::get_class_static()), "set_compositor", "get_compositor");
	ClassDB::bind_method(D_METHOD("set_sun", "sun"), &WorldEnvironment::set_sun);
	ClassDB::bind_method(D_METHOD("get_sun"), &WorldEnvironment::get_sun);
	ClassDB::bind_method(D_METHOD("set_moon", "moon"), &WorldEnvironment::set_moon);
	ClassDB::bind_method(D_METHOD("get_moon"), &WorldEnvironment::get_moon);
	ClassDB::bind_method(D_METHOD("set_drive_lights", "enabled"), &WorldEnvironment::set_drive_lights);
	ClassDB::bind_method(D_METHOD("get_drive_lights"), &WorldEnvironment::get_drive_lights);

	ClassDB::bind_method(D_METHOD("set_cloud_mode", "mode"), &WorldEnvironment::set_cloud_mode);
	ClassDB::bind_method(D_METHOD("get_cloud_mode"), &WorldEnvironment::get_cloud_mode);
	ClassDB::bind_method(D_METHOD("set_cloud_height", "height"), &WorldEnvironment::set_cloud_height);
	ClassDB::bind_method(D_METHOD("get_cloud_height"), &WorldEnvironment::get_cloud_height);
	ClassDB::bind_method(D_METHOD("set_cloud_thickness", "thickness"), &WorldEnvironment::set_cloud_thickness);
	ClassDB::bind_method(D_METHOD("get_cloud_thickness"), &WorldEnvironment::get_cloud_thickness);
	ClassDB::bind_method(D_METHOD("set_cloud_scale", "scale"), &WorldEnvironment::set_cloud_scale);
	ClassDB::bind_method(D_METHOD("get_cloud_scale"), &WorldEnvironment::get_cloud_scale);
	ClassDB::bind_method(D_METHOD("set_cloud_wind_speed", "speed"), &WorldEnvironment::set_cloud_wind_speed);
	ClassDB::bind_method(D_METHOD("get_cloud_wind_speed"), &WorldEnvironment::get_cloud_wind_speed);
	ClassDB::bind_method(D_METHOD("set_cloud_wind_direction", "degrees"), &WorldEnvironment::set_cloud_wind_direction);
	ClassDB::bind_method(D_METHOD("get_cloud_wind_direction"), &WorldEnvironment::get_cloud_wind_direction);
	ClassDB::bind_method(D_METHOD("set_cloud_shadows", "enabled"), &WorldEnvironment::set_cloud_shadows);
	ClassDB::bind_method(D_METHOD("get_cloud_shadows"), &WorldEnvironment::get_cloud_shadows);
	ClassDB::bind_method(D_METHOD("set_cloud_shadow_strength", "strength"), &WorldEnvironment::set_cloud_shadow_strength);
	ClassDB::bind_method(D_METHOD("get_cloud_shadow_strength"), &WorldEnvironment::get_cloud_shadow_strength);
	ClassDB::bind_method(D_METHOD("get_cloud_shadow_factor"), &WorldEnvironment::get_cloud_shadow_factor);

	ClassDB::bind_method(D_METHOD("get_sky_material"), &WorldEnvironment::get_sky_material);
	ClassDB::bind_method(D_METHOD("transition_sky", "target", "duration"), &WorldEnvironment::transition_sky);
	ClassDB::bind_method(D_METHOD("blend_sky", "from", "to", "weight"), &WorldEnvironment::blend_sky);
	ClassDB::bind_method(D_METHOD("is_sky_transitioning"), &WorldEnvironment::is_sky_transitioning);
	ClassDB::bind_method(D_METHOD("stop_sky_transition"), &WorldEnvironment::stop_sky_transition);

	ADD_GROUP("Sky Lights", "");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "sun", PROPERTY_HINT_NODE_TYPE, "DirectionalLight3D"), "set_sun", "get_sun");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "moon", PROPERTY_HINT_NODE_TYPE, "DirectionalLight3D"), "set_moon", "get_moon");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "drive_lights"), "set_drive_lights", "get_drive_lights");

	ADD_GROUP("Clouds", "cloud_");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "cloud_mode", PROPERTY_HINT_ENUM, "None,Sky Layer,Floating Plane,Volumetric"), "set_cloud_mode", "get_cloud_mode");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "cloud_height", PROPERTY_HINT_RANGE, "100,20000,1,or_greater,suffix:m"), "set_cloud_height", "get_cloud_height");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "cloud_thickness", PROPERTY_HINT_RANGE, "50,6000,1,or_greater,suffix:m"), "set_cloud_thickness", "get_cloud_thickness");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "cloud_scale", PROPERTY_HINT_RANGE, "0.1,10,0.01,or_greater"), "set_cloud_scale", "get_cloud_scale");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "cloud_wind_speed", PROPERTY_HINT_RANGE, "0,500,0.1,or_greater,suffix:m/s"), "set_cloud_wind_speed", "get_cloud_wind_speed");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "cloud_wind_direction", PROPERTY_HINT_RANGE, "0,360,0.1,degrees"), "set_cloud_wind_direction", "get_cloud_wind_direction");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "cloud_shadows"), "set_cloud_shadows", "get_cloud_shadows");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "cloud_shadow_strength", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_cloud_shadow_strength", "get_cloud_shadow_strength");

	ADD_SIGNAL(MethodInfo("sky_transition_finished"));
}

WorldEnvironment::WorldEnvironment() {
}
