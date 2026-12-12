#include "perception_3d.h"

#include "core/object/class_db.h"
#include "scene/3d/physics/collision_object_3d.h"
#include "scene/main/scene_tree.h"
#include "scene/resources/3d/world_3d.h"
#include "servers/physics_3d/direct_states/physics_direct_space_state_3d.h"
#include "servers/physics_3d/physics_server_3d.h"

void Perception3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_vision_distance", "distance"), &Perception3D::set_vision_distance);
	ClassDB::bind_method(D_METHOD("get_vision_distance"), &Perception3D::get_vision_distance);
	ClassDB::bind_method(D_METHOD("set_vision_angle_degrees", "degrees"), &Perception3D::set_vision_angle_degrees);
	ClassDB::bind_method(D_METHOD("get_vision_angle_degrees"), &Perception3D::get_vision_angle_degrees);
	ClassDB::bind_method(D_METHOD("set_hearing_distance", "distance"), &Perception3D::set_hearing_distance);
	ClassDB::bind_method(D_METHOD("get_hearing_distance"), &Perception3D::get_hearing_distance);
	ClassDB::bind_method(D_METHOD("set_memory_duration", "seconds"), &Perception3D::set_memory_duration);
	ClassDB::bind_method(D_METHOD("get_memory_duration"), &Perception3D::get_memory_duration);
	ClassDB::bind_method(D_METHOD("set_eye_height", "height"), &Perception3D::set_eye_height);
	ClassDB::bind_method(D_METHOD("get_eye_height"), &Perception3D::get_eye_height);
	ClassDB::bind_method(D_METHOD("set_scan_interval", "seconds"), &Perception3D::set_scan_interval);
	ClassDB::bind_method(D_METHOD("get_scan_interval"), &Perception3D::get_scan_interval);
	ClassDB::bind_method(D_METHOD("set_collision_mask", "mask"), &Perception3D::set_collision_mask);
	ClassDB::bind_method(D_METHOD("get_collision_mask"), &Perception3D::get_collision_mask);
	ClassDB::bind_method(D_METHOD("set_target_group", "group"), &Perception3D::set_target_group);
	ClassDB::bind_method(D_METHOD("get_target_group"), &Perception3D::get_target_group);
	ClassDB::bind_method(D_METHOD("set_line_of_sight_required", "enabled"), &Perception3D::set_line_of_sight_required);
	ClassDB::bind_method(D_METHOD("is_line_of_sight_required"), &Perception3D::is_line_of_sight_required);

	ClassDB::bind_method(D_METHOD("can_see", "target"), &Perception3D::can_see);
	ClassDB::bind_method(D_METHOD("get_visible_targets"), &Perception3D::get_visible_targets);
	ClassDB::bind_method(D_METHOD("is_target_remembered", "target"), &Perception3D::is_target_remembered);
	ClassDB::bind_method(D_METHOD("get_target_memory", "target"), &Perception3D::get_target_memory);
	ClassDB::bind_method(D_METHOD("forget_target", "target"), &Perception3D::forget_target);
	ClassDB::bind_method(D_METHOD("report_sound", "position", "loudness"), &Perception3D::report_sound, DEFVAL(1.0));

	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "vision_distance", PROPERTY_HINT_RANGE, "0,500,0.1,or_greater,suffix:m"), "set_vision_distance", "get_vision_distance");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "vision_angle_degrees", PROPERTY_HINT_RANGE, "0,360,0.1,degrees"), "set_vision_angle_degrees", "get_vision_angle_degrees");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "hearing_distance", PROPERTY_HINT_RANGE, "0,500,0.1,or_greater,suffix:m"), "set_hearing_distance", "get_hearing_distance");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "memory_duration", PROPERTY_HINT_RANGE, "0,60,0.1,or_greater,suffix:s"), "set_memory_duration", "get_memory_duration");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "eye_height", PROPERTY_HINT_RANGE, "-2,4,0.01,suffix:m"), "set_eye_height", "get_eye_height");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "scan_interval", PROPERTY_HINT_RANGE, "0.02,2,0.01,suffix:s"), "set_scan_interval", "get_scan_interval");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "collision_mask", PROPERTY_HINT_LAYERS_3D_PHYSICS), "set_collision_mask", "get_collision_mask");
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "target_group"), "set_target_group", "get_target_group");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "line_of_sight_required"), "set_line_of_sight_required", "is_line_of_sight_required");

	ADD_SIGNAL(MethodInfo("target_spotted", PropertyInfo(Variant::OBJECT, "target", PROPERTY_HINT_RESOURCE_TYPE, "Node3D")));
	ADD_SIGNAL(MethodInfo("target_lost", PropertyInfo(Variant::OBJECT, "target", PROPERTY_HINT_RESOURCE_TYPE, "Node3D")));
	ADD_SIGNAL(MethodInfo("sound_heard", PropertyInfo(Variant::VECTOR3, "position"), PropertyInfo(Variant::FLOAT, "loudness")));
}

void Perception3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			set_physics_process_internal(true);
		} break;
		case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
			const real_t delta = get_physics_process_delta_time();

			Vector<ObjectID> expired;
			for (KeyValue<ObjectID, real_t> &E : memory) {
				E.value -= delta;
				if (E.value <= 0.0) {
					expired.push_back(E.key);
				}
			}
			for (const ObjectID &id : expired) {
				memory.erase(id);
			}

			scan_timer += delta;
			if (scan_timer >= scan_interval) {
				scan_timer = 0.0;
				_scan();
			}
		} break;
	}
}

void Perception3D::_scan() {
	if (!is_inside_tree()) {
		return;
	}

	HashSet<ObjectID> now_visible;

	for (const Node *node : get_tree()->get_nodes_in_group(target_group)) {
		const Node3D *target = Object::cast_to<Node3D>(node);
		if (!target || target == this) {
			continue;
		}
		if (can_see(target)) {
			const ObjectID id = target->get_instance_id();
			now_visible.insert(id);
			memory[id] = memory_duration;
		}
	}

	Vector<ObjectID> lost;
	for (const ObjectID &id : visible) {
		if (!now_visible.has(id)) {
			lost.push_back(id);
		}
	}
	for (const ObjectID &id : lost) {
		visible.erase(id);
		Object *object = ObjectDB::get_instance(id);
		if (object) {
			emit_signal(SNAME("target_lost"), object);
		}
	}

	for (const ObjectID &id : now_visible) {
		if (visible.has(id)) {
			continue;
		}
		visible.insert(id);
		Object *object = ObjectDB::get_instance(id);
		if (object) {
			emit_signal(SNAME("target_spotted"), object);
		}
	}
}

bool Perception3D::_is_inside_vision_cone(const Node3D *p_target) const {
	const Vector3 eye = get_global_position() + Vector3(0.0, eye_height, 0.0);
	const Vector3 to_target = p_target->get_global_position() - eye;
	const real_t distance = to_target.length();
	if (distance > vision_distance || distance < 0.001) {
		return distance <= vision_distance;
	}

	const Vector3 forward = -get_global_transform().basis.get_column(2);
	const real_t half_angle = Math::deg_to_rad(vision_angle_degrees) * 0.5;
	return forward.dot(to_target / distance) >= Math::cos(half_angle);
}

bool Perception3D::_has_line_of_sight(const Node3D *p_target) const {
	if (!line_of_sight_required || !is_inside_tree()) {
		return true;
	}

	World3D *world = get_world_3d().ptr();
	if (!world) {
		return true;
	}
	PhysicsDirectSpaceState3D *space = world->get_direct_space_state();
	if (!space) {
		return true;
	}

	PS3DT::RayParameters params;
	params.from = get_global_position() + Vector3(0.0, eye_height, 0.0);
	params.to = p_target->get_global_position() + Vector3(0.0, 0.5, 0.0);
	params.collision_mask = collision_mask;
	params.collide_with_areas = false;

	PS3DT::RayResult result;
	if (!space->intersect_ray(params, result)) {
		return true;
	}

	Object *collider = ObjectDB::get_instance(result.collider_id);
	if (!collider) {
		return true;
	}
	if (collider == p_target) {
		return true;
	}
	const Node *collider_node = Object::cast_to<Node>(collider);
	return collider_node && collider_node->is_ancestor_of(p_target);
}

bool Perception3D::can_see(const Node3D *p_target) const {
	if (!p_target || p_target == this) {
		return false;
	}
	return _is_inside_vision_cone(p_target) && _has_line_of_sight(p_target);
}

Array Perception3D::get_visible_targets() const {
	Array targets;
	for (const ObjectID &id : visible) {
		Object *object = ObjectDB::get_instance(id);
		if (object) {
			targets.push_back(object);
		}
	}
	return targets;
}

bool Perception3D::is_target_remembered(const Node3D *p_target) const {
	return p_target && memory.has(p_target->get_instance_id());
}

real_t Perception3D::get_target_memory(const Node3D *p_target) const {
	if (!p_target) {
		return 0.0;
	}
	const real_t *remaining = memory.getptr(p_target->get_instance_id());
	return remaining ? *remaining : 0.0;
}

void Perception3D::forget_target(const Node3D *p_target) {
	if (!p_target) {
		return;
	}
	const ObjectID id = p_target->get_instance_id();
	memory.erase(id);
	if (visible.erase(id)) {
		Node3D *target = const_cast<Node3D *>(p_target);
		emit_signal(SNAME("target_lost"), target);
	}
}

void Perception3D::report_sound(const Vector3 &p_position, real_t p_loudness) {
	const real_t audible_distance = hearing_distance * MAX(p_loudness, 0.0);
	if (get_global_position().distance_to(p_position) > audible_distance) {
		return;
	}
	emit_signal(SNAME("sound_heard"), p_position, p_loudness);
}

void Perception3D::set_vision_distance(real_t p_distance) {
	vision_distance = MAX(p_distance, 0.0);
}

real_t Perception3D::get_vision_distance() const {
	return vision_distance;
}

void Perception3D::set_vision_angle_degrees(real_t p_degrees) {
	vision_angle_degrees = CLAMP(p_degrees, 0.0, 360.0);
}

real_t Perception3D::get_vision_angle_degrees() const {
	return vision_angle_degrees;
}

void Perception3D::set_hearing_distance(real_t p_distance) {
	hearing_distance = MAX(p_distance, 0.0);
}

real_t Perception3D::get_hearing_distance() const {
	return hearing_distance;
}

void Perception3D::set_memory_duration(real_t p_seconds) {
	memory_duration = MAX(p_seconds, 0.0);
}

real_t Perception3D::get_memory_duration() const {
	return memory_duration;
}

void Perception3D::set_eye_height(real_t p_height) {
	eye_height = p_height;
}

real_t Perception3D::get_eye_height() const {
	return eye_height;
}

void Perception3D::set_scan_interval(real_t p_seconds) {
	scan_interval = MAX(p_seconds, 0.02);
}

real_t Perception3D::get_scan_interval() const {
	return scan_interval;
}

void Perception3D::set_collision_mask(uint32_t p_mask) {
	collision_mask = p_mask;
}

uint32_t Perception3D::get_collision_mask() const {
	return collision_mask;
}

void Perception3D::set_target_group(const StringName &p_group) {
	target_group = p_group;
}

StringName Perception3D::get_target_group() const {
	return target_group;
}

void Perception3D::set_line_of_sight_required(bool p_enabled) {
	line_of_sight_required = p_enabled;
}

bool Perception3D::is_line_of_sight_required() const {
	return line_of_sight_required;
}

Perception3D::Perception3D() {
	set_physics_process_internal(true);
}
