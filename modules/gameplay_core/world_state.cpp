#include "world_state.h"

#include "core/io/file_access.h"
#include "core/object/class_db.h"

void WorldState::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_flags", "flags"), &WorldState::set_flags);
	ClassDB::bind_method(D_METHOD("get_flags"), &WorldState::get_flags);
	ClassDB::bind_method(D_METHOD("set_counters", "counters"), &WorldState::set_counters);
	ClassDB::bind_method(D_METHOD("get_counters"), &WorldState::get_counters);
	ClassDB::bind_method(D_METHOD("set_inventories", "inventories"), &WorldState::set_inventories);
	ClassDB::bind_method(D_METHOD("get_inventories"), &WorldState::get_inventories);

	ClassDB::bind_method(D_METHOD("set_flag", "flag", "value"), &WorldState::set_flag, DEFVAL(true));
	ClassDB::bind_method(D_METHOD("get_flag", "flag", "default"), &WorldState::get_flag, DEFVAL(Variant()));
	ClassDB::bind_method(D_METHOD("has_flag", "flag"), &WorldState::has_flag);
	ClassDB::bind_method(D_METHOD("erase_flag", "flag"), &WorldState::erase_flag);

	ClassDB::bind_method(D_METHOD("set_counter", "counter", "value"), &WorldState::set_counter);
	ClassDB::bind_method(D_METHOD("get_counter", "counter"), &WorldState::get_counter);
	ClassDB::bind_method(D_METHOD("add_counter", "counter", "delta"), &WorldState::add_counter);

	ClassDB::bind_method(D_METHOD("add_item", "inventory", "item", "count"), &WorldState::add_item, DEFVAL(1));
	ClassDB::bind_method(D_METHOD("remove_item", "inventory", "item", "count"), &WorldState::remove_item, DEFVAL(1));
	ClassDB::bind_method(D_METHOD("get_item_count", "inventory", "item"), &WorldState::get_item_count);
	ClassDB::bind_method(D_METHOD("get_inventory", "inventory"), &WorldState::get_inventory);

	ClassDB::bind_method(D_METHOD("to_dict"), &WorldState::to_dict);
	ClassDB::bind_method(D_METHOD("from_dict", "data"), &WorldState::from_dict);

	ClassDB::bind_method(D_METHOD("save_to_file", "path"), &WorldState::save_to_file);
	ClassDB::bind_method(D_METHOD("load_from_file", "path"), &WorldState::load_from_file);

	ClassDB::bind_method(D_METHOD("clear"), &WorldState::clear);

	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "flags"), "set_flags", "get_flags");
	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "counters"), "set_counters", "get_counters");
	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "inventories"), "set_inventories", "get_inventories");

	ADD_SIGNAL(MethodInfo("flag_changed", PropertyInfo(Variant::STRING_NAME, "flag"), PropertyInfo(Variant::NIL, "value", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_DEFAULT | PROPERTY_USAGE_NIL_IS_VARIANT)));
	ADD_SIGNAL(MethodInfo("counter_changed", PropertyInfo(Variant::STRING_NAME, "counter"), PropertyInfo(Variant::INT, "value")));
	ADD_SIGNAL(MethodInfo("inventory_changed", PropertyInfo(Variant::STRING_NAME, "inventory"), PropertyInfo(Variant::STRING_NAME, "item"), PropertyInfo(Variant::INT, "count")));
}

void WorldState::set_flags(const Dictionary &p_flags) {
	flags = p_flags.duplicate();
	emit_changed();
}

Dictionary WorldState::get_flags() const {
	return flags.duplicate();
}

void WorldState::set_counters(const Dictionary &p_counters) {
	counters = p_counters.duplicate();
	emit_changed();
}

Dictionary WorldState::get_counters() const {
	return counters.duplicate();
}

void WorldState::set_inventories(const Dictionary &p_inventories) {
	inventories = p_inventories.duplicate(true);
	emit_changed();
}

Dictionary WorldState::get_inventories() const {
	return inventories.duplicate(true);
}

void WorldState::set_flag(const StringName &p_flag, const Variant &p_value) {
	ERR_FAIL_COND_MSG(p_flag == StringName(), "WorldState: the flag name is empty.");
	flags[p_flag] = p_value;
	emit_changed();
	emit_signal(SNAME("flag_changed"), p_flag, p_value);
}

Variant WorldState::get_flag(const StringName &p_flag, const Variant &p_default) const {
	const Variant *value = flags.getptr(p_flag);
	return value ? *value : p_default;
}

bool WorldState::has_flag(const StringName &p_flag) const {
	return flags.has(p_flag);
}

void WorldState::erase_flag(const StringName &p_flag) {
	if (flags.erase(p_flag)) {
		emit_changed();
		emit_signal(SNAME("flag_changed"), p_flag, Variant());
	}
}

void WorldState::set_counter(const StringName &p_counter, int p_value) {
	ERR_FAIL_COND_MSG(p_counter == StringName(), "WorldState: the counter name is empty.");
	counters[p_counter] = p_value;
	emit_changed();
	emit_signal(SNAME("counter_changed"), p_counter, p_value);
}

int WorldState::get_counter(const StringName &p_counter) const {
	const Variant *value = counters.getptr(p_counter);
	return value ? (int)*value : 0;
}

void WorldState::add_counter(const StringName &p_counter, int p_delta) {
	set_counter(p_counter, get_counter(p_counter) + p_delta);
}

void WorldState::add_item(const StringName &p_inventory, const StringName &p_item, int p_count) {
	ERR_FAIL_COND_MSG(p_inventory == StringName() || p_item == StringName(), "WorldState: inventory and item names must not be empty.");
	ERR_FAIL_COND_MSG(p_count <= 0, "WorldState: item count must be positive.");

	Dictionary inventory = inventories.has(p_inventory) ? Dictionary(inventories[p_inventory]) : Dictionary();
	const int current = inventory.has(p_item) ? (int)inventory[p_item] : 0;
	inventory[p_item] = current + p_count;
	inventories[p_inventory] = inventory;

	emit_changed();
	emit_signal(SNAME("inventory_changed"), p_inventory, p_item, current + p_count);
}

bool WorldState::remove_item(const StringName &p_inventory, const StringName &p_item, int p_count) {
	ERR_FAIL_COND_V_MSG(p_count <= 0, false, "WorldState: item count must be positive.");

	Dictionary inventory = inventories.has(p_inventory) ? Dictionary(inventories[p_inventory]) : Dictionary();
	const int current = inventory.has(p_item) ? (int)inventory[p_item] : 0;
	if (current < p_count) {
		return false;
	}

	const int remaining = current - p_count;
	if (remaining == 0) {
		inventory.erase(p_item);
	} else {
		inventory[p_item] = remaining;
	}
	inventories[p_inventory] = inventory;

	emit_changed();
	emit_signal(SNAME("inventory_changed"), p_inventory, p_item, remaining);
	return true;
}

int WorldState::get_item_count(const StringName &p_inventory, const StringName &p_item) const {
	if (!inventories.has(p_inventory)) {
		return 0;
	}
	const Dictionary inventory = inventories[p_inventory];
	return inventory.has(p_item) ? (int)inventory[p_item] : 0;
}

Dictionary WorldState::get_inventory(const StringName &p_inventory) const {
	return inventories.has(p_inventory) ? Dictionary(inventories[p_inventory]).duplicate() : Dictionary();
}

Dictionary WorldState::to_dict() const {
	Dictionary data;
	data["version"] = SAVE_VERSION;
	data["flags"] = flags.duplicate(true);
	data["counters"] = counters.duplicate(true);
	data["inventories"] = inventories.duplicate(true);
	return data;
}

Error WorldState::from_dict(const Dictionary &p_data) {
	if (!p_data.has("version")) {
		ERR_FAIL_V_MSG(ERR_INVALID_DATA, "WorldState: the save data has no version field.");
	}

	const int version = p_data["version"];
	if (version > SAVE_VERSION) {
		ERR_FAIL_V_MSG(ERR_INVALID_DATA, vformat("WorldState: save version %d is newer than the supported version %d.", version, SAVE_VERSION));
	}

	flags = p_data.has("flags") ? Dictionary(p_data["flags"]).duplicate(true) : Dictionary();
	counters = p_data.has("counters") ? Dictionary(p_data["counters"]).duplicate(true) : Dictionary();
	inventories = p_data.has("inventories") ? Dictionary(p_data["inventories"]).duplicate(true) : Dictionary();

	emit_changed();
	return OK;
}

Error WorldState::save_to_file(const String &p_path) const {
	Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::WRITE);
	ERR_FAIL_COND_V_MSG(file.is_null(), ERR_CANT_OPEN, vformat("WorldState: cannot open '%s' for writing.", p_path));

	file->store_var(to_dict());
	return OK;
}

Error WorldState::load_from_file(const String &p_path) {
	ERR_FAIL_COND_V_MSG(!FileAccess::exists(p_path), ERR_FILE_NOT_FOUND, vformat("WorldState: '%s' does not exist.", p_path));

	Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::READ);
	ERR_FAIL_COND_V_MSG(file.is_null(), ERR_CANT_OPEN, vformat("WorldState: cannot open '%s' for reading.", p_path));

	const Variant data = file->get_var();
	ERR_FAIL_COND_V_MSG(data.get_type() != Variant::DICTIONARY, ERR_INVALID_DATA, "WorldState: the save file does not contain a dictionary.");

	return from_dict(data);
}

void WorldState::clear() {
	flags.clear();
	counters.clear();
	inventories.clear();
	emit_changed();
}

WorldState::WorldState() {
}
