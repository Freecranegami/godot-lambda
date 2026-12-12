#pragma once

#include "core/object/object.h"

// Global event bus. Any system can post a named event with optional data,
// and any system can listen for it without knowing the sender.
class WorldEventBus : public Object {
	GDCLASS(WorldEventBus, Object);

	static WorldEventBus *singleton;

protected:
	static void _bind_methods();

public:
	static WorldEventBus *get_singleton();

	void emit_event(const StringName &p_event, const Variant &p_data = Variant());
	void emit_event_deferred(const StringName &p_event, const Variant &p_data = Variant());

	WorldEventBus();
	~WorldEventBus();
};
