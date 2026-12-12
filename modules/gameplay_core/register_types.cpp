#include "register_types.h"

#include "day_night_cycle_3d.h"
#include "perception_3d.h"
#include "world_event_bus.h"
#include "world_state.h"

#include "core/config/engine.h"
#include "core/object/class_db.h"

void initialize_gameplay_core_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	GDREGISTER_CLASS(DayNightCycle3D);
	GDREGISTER_CLASS(Perception3D);
	GDREGISTER_CLASS(WorldEventBus);
	GDREGISTER_CLASS(WorldState);

	Engine::get_singleton()->add_singleton(Engine::Singleton("WorldEventBus", WorldEventBus::get_singleton(), "WorldEventBus"));
}

void uninitialize_gameplay_core_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	Engine::get_singleton()->remove_singleton("WorldEventBus");
	memdelete(WorldEventBus::get_singleton());
}
