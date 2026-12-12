#pragma once

#include "core/templates/hash_map.h"
#include "core/templates/hash_set.h"
#include "scene/3d/node_3d.h"

// Senses other nodes around its owner: a vision cone with an optional line of
// sight check, hearing of loud events, and short term memory of lost targets.
class Perception3D : public Node3D {
	GDCLASS(Perception3D, Node3D);

	real_t vision_distance = 25.0;
	real_t vision_angle_degrees = 110.0;
	real_t hearing_distance = 30.0;
	real_t memory_duration = 6.0;
	real_t eye_height = 1.6;
	real_t scan_interval = 0.15;
	uint32_t collision_mask = 1;
	StringName target_group = "perceivable";
	bool line_of_sight_required = true;

	HashMap<ObjectID, real_t> memory;
	HashSet<ObjectID> visible;
	real_t scan_timer = 0.0;

	bool _is_inside_vision_cone(const Node3D *p_target) const;
	bool _has_line_of_sight(const Node3D *p_target) const;
	void _scan();

protected:
	static void _bind_methods();
	void _notification(int p_what);

public:
	void set_vision_distance(real_t p_distance);
	real_t get_vision_distance() const;

	void set_vision_angle_degrees(real_t p_degrees);
	real_t get_vision_angle_degrees() const;

	void set_hearing_distance(real_t p_distance);
	real_t get_hearing_distance() const;

	void set_memory_duration(real_t p_seconds);
	real_t get_memory_duration() const;

	void set_eye_height(real_t p_height);
	real_t get_eye_height() const;

	void set_scan_interval(real_t p_seconds);
	real_t get_scan_interval() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	void set_target_group(const StringName &p_group);
	StringName get_target_group() const;

	void set_line_of_sight_required(bool p_enabled);
	bool is_line_of_sight_required() const;

	bool can_see(const Node3D *p_target) const;
	Array get_visible_targets() const;
	bool is_target_remembered(const Node3D *p_target) const;
	real_t get_target_memory(const Node3D *p_target) const;
	void forget_target(const Node3D *p_target);

	void report_sound(const Vector3 &p_position, real_t p_loudness = 1.0);

	Perception3D();
};
