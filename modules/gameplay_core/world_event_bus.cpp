#include "world_event_bus.h"

#include "core/object/callable_mp.h"
#include "core/object/class_db.h"

WorldEventBus *WorldEventBus::singleton = nullptr;

WorldEventBus *WorldEventBus::get_singleton() {
	if (!singleton) {
		singleton = memnew(WorldEventBus);
	}
	return singleton;
}

void WorldEventBus::emit_event(const StringName &p_event, const Variant &p_data) {
	ERR_FAIL_COND_MSG(p_event == StringName(), "WorldEventBus: the event name is empty.");
	emit_signal(SNAME("event_emitted"), p_event, p_data);
}

void WorldEventBus::emit_event_deferred(const StringName &p_event, const Variant &p_data) {
	callable_mp(this, &WorldEventBus::emit_event).bind(p_event, p_data).call_deferred();
}

void WorldEventBus::_bind_methods() {
	ClassDB::bind_method(D_METHOD("emit_event", "event", "data"), &WorldEventBus::emit_event, DEFVAL(Variant()));
	ClassDB::bind_method(D_METHOD("emit_event_deferred", "event", "data"), &WorldEventBus::emit_event_deferred, DEFVAL(Variant()));

	ADD_SIGNAL(MethodInfo("event_emitted", PropertyInfo(Variant::STRING_NAME, "event"), PropertyInfo(Variant::NIL, "data", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_DEFAULT | PROPERTY_USAGE_NIL_IS_VARIANT)));
}

WorldEventBus::WorldEventBus() {
}

WorldEventBus::~WorldEventBus() {
	singleton = nullptr;
}
