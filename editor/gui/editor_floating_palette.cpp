/**************************************************************************/
/*  editor_floating_palette.cpp                                           */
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

#include "editor_floating_palette.h"

#include "core/object/callable_mp.h"
#include "editor/editor_string_names.h"
#include "editor/settings/editor_settings.h"
#include "editor/themes/editor_scale.h"
#include "scene/gui/grid_container.h"
#include "scene/resources/style_box_flat.h"

void EditorFloatingPalette::_update_style() {
	// Overriding a style on itself sends NOTIFICATION_THEME_CHANGED again, which would
	// recurse until the stack overflows without this guard.
	if (updating_style) {
		return;
	}
	updating_style = true;

	// Flat fill in the theme's own base color, so it follows the editor theme.
	Color fill = get_theme_color(SNAME("base_color"), EditorStringName(Editor));
	fill.a = 0.94;
	Ref<StyleBoxFlat> style;
	style.instantiate();
	style->set_bg_color(fill);
	style->set_corner_radius_all(int(EDITOR_GET("interface/theme/corner_radius")) * 2.5 * EDSCALE);
	style->set_content_margin_all(4 * EDSCALE);
	add_theme_style_override(SceneStringName(panel), style);

	updating_style = false;
}

void EditorFloatingPalette::_queue_reflow() {
	if (reflow_queued) {
		return;
	}
	reflow_queued = true;
	callable_mp(this, &EditorFloatingPalette::_reflow).call_deferred();
}

void EditorFloatingPalette::_reflow() {
	reflow_queued = false;
	Control *area = get_parent_control();
	if (!area) {
		return;
	}

	int count = 0;
	float cell_height = 0;
	for (int i = 0; i < grid->get_child_count(); i++) {
		Control *child = Object::cast_to<Control>(grid->get_child(i));
		if (child && child->is_visible()) {
			count++;
			cell_height = MAX(cell_height, child->get_combined_minimum_size().height);
		}
	}
	if (count == 0 || cell_height <= 0) {
		return;
	}

	const float edge = 8 * EDSCALE;
	const float separation = grid->get_theme_constant(SNAME("v_separation"));
	const Ref<StyleBox> style = get_theme_stylebox(SceneStringName(panel));
	const float padding = style.is_valid() ? style->get_minimum_size().height : 0;

	// Keep the space for the viewport's own overlays unless that would leave no room.
	float top = top_inset * EDSCALE;
	float available = area->get_size().height - top - edge;
	if (available < cell_height * 3 + padding) {
		top = edge;
		available = area->get_size().height - edge * 2;
	}

	const int rows = MAX(1, int((available - padding + separation) / (cell_height + separation)));
	grid->set_columns(MAX(1, (count + rows - 1) / rows));

	const Size2 wanted = get_combined_minimum_size();
	set_size(wanted);
	const float x = right_side ? area->get_size().width - wanted.width - edge : edge;
	set_position(Point2(x, top + MAX(0.0f, (available - wanted.height) * 0.5f)));
}

void EditorFloatingPalette::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			Control *area = get_parent_control();
			if (area) {
				area->connect(SceneStringName(resized), callable_mp(this, &EditorFloatingPalette::_queue_reflow));
			}
			_queue_reflow();
		} break;

		case NOTIFICATION_EXIT_TREE: {
			Control *area = get_parent_control();
			if (area) {
				area->disconnect(SceneStringName(resized), callable_mp(this, &EditorFloatingPalette::_queue_reflow));
			}
		} break;

		case NOTIFICATION_THEME_CHANGED: {
			_update_style();
			_queue_reflow();
		} break;
	}
}

Control *EditorFloatingPalette::get_button_container() const {
	return grid;
}

EditorFloatingPalette::EditorFloatingPalette(bool p_right_side, float p_top_inset) {
	right_side = p_right_side;
	top_inset = p_top_inset;
	grid = memnew(GridContainer);
	add_child(grid);
	connect(SceneStringName(minimum_size_changed), callable_mp(this, &EditorFloatingPalette::_queue_reflow));
}
