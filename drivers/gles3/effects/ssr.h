/**************************************************************************/
/*  ssr.h                                                                 */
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

#ifdef GLES3_ENABLED

#include "drivers/gles3/shaders/effects/ssr.glsl.gen.h"

namespace GLES3 {

// Fragment-only screen-space reflections for the Compatibility renderer.
// Renders into a half-resolution buffer that the post pass composites.
class SSR {
private:
	static SSR *singleton;

	struct SSRShader {
		SsrShaderGLES3 shader;
		RID shader_version;
	} ssr;

	GLuint screen_triangle = 0;
	GLuint screen_triangle_array = 0;

	// Half-resolution reflection target.
	GLuint color = 0;
	GLuint fbo = 0;

	// Half-resolution normal/roughness prepass target.
	GLuint prepass_color = 0;
	GLuint prepass_depth = 0;
	GLuint prepass_fbo = 0;

	Size2i size;

	void _draw_screen_triangle();
	void _ensure_buffers(Size2i p_size);

public:
	static SSR *get_singleton();

	SSR();
	~SSR();

	// Binds and clears the half-resolution normal/roughness prepass target.
	// Returns 0 if the target could not be created.
	GLuint begin_prepass(Size2i p_source_size);
	void end_prepass();
	GLuint get_normal_roughness_texture() const { return prepass_color; }

	void render(GLuint p_source_color, GLuint p_source_depth, GLuint p_normal_roughness, Size2i p_source_size, const Projection &p_projection, int p_max_steps, float p_fade_in, float p_fade_out, float p_depth_tolerance);

	GLuint get_texture() const { return color; }
	bool is_valid() const { return color != 0 && prepass_color != 0; }
};

} // namespace GLES3

#endif // GLES3_ENABLED
