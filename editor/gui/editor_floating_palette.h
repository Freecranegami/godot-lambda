/**************************************************************************/
/*  editor_floating_palette.h                                             */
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

#include "scene/gui/panel_container.h"

class GridContainer;

// A flat panel of tool buttons that floats over the left or right edge of a viewport.
// Its buttons wrap into more columns when the viewport is too short for a single one,
// so every button stays on screen.
class EditorFloatingPalette : public PanelContainer {
	GDCLASS(EditorFloatingPalette, PanelContainer);

	GridContainer *grid = nullptr;
	bool right_side = false;
	float top_inset = 0.0;
	bool reflow_queued = false;
	bool updating_style = false;

	void _update_style();
	void _queue_reflow();
	void _reflow();

protected:
	void _notification(int p_what);

public:
	Control *get_button_container() const;

	// `p_top_inset` is the space kept free above the palette, in unscaled pixels.
	EditorFloatingPalette(bool p_right_side, float p_top_inset);
};
