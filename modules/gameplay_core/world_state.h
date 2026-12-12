#pragma once

#include "core/io/resource.h"

// Stores the persistent facts of a game world: story flags, counters and
// inventories. It can be saved and loaded as one versioned block so a save
// file keeps working when the game is updated.
class WorldState : public Resource {
	GDCLASS(WorldState, Resource);

	Dictionary flags;
	Dictionary counters;
	Dictionary inventories;

protected:
	static void _bind_methods();

public:
	static const int SAVE_VERSION = 1;

	void set_flags(const Dictionary &p_flags);
	Dictionary get_flags() const;

	void set_counters(const Dictionary &p_counters);
	Dictionary get_counters() const;

	void set_inventories(const Dictionary &p_inventories);
	Dictionary get_inventories() const;

	void set_flag(const StringName &p_flag, const Variant &p_value = true);
	Variant get_flag(const StringName &p_flag, const Variant &p_default = Variant()) const;
	bool has_flag(const StringName &p_flag) const;
	void erase_flag(const StringName &p_flag);

	void set_counter(const StringName &p_counter, int p_value);
	int get_counter(const StringName &p_counter) const;
	void add_counter(const StringName &p_counter, int p_delta);

	void add_item(const StringName &p_inventory, const StringName &p_item, int p_count = 1);
	bool remove_item(const StringName &p_inventory, const StringName &p_item, int p_count = 1);
	int get_item_count(const StringName &p_inventory, const StringName &p_item) const;
	Dictionary get_inventory(const StringName &p_inventory) const;

	Dictionary to_dict() const;
	Error from_dict(const Dictionary &p_data);

	Error save_to_file(const String &p_path) const;
	Error load_from_file(const String &p_path);

	void clear();

	WorldState();
};
