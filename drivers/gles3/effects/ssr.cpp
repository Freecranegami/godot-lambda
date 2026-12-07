/**************************************************************************/
/*  ssr.cpp                                                               */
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

#include "ssr.h"

#ifdef GLES3_ENABLED

#include "drivers/gles3/storage/texture_storage.h"

using namespace GLES3;

SSR *SSR::singleton = nullptr;

SSR *SSR::get_singleton() {
	return singleton;
}

SSR::SSR() {
	singleton = this;

	ssr.shader.initialize();
	ssr.shader_version = ssr.shader.version_create();

	{ // Screen Triangle.
		glGenBuffers(1, &screen_triangle);
		glBindBuffer(GL_ARRAY_BUFFER, screen_triangle);

		const float qv[6] = {
			-1.0f,
			-1.0f,
			3.0f,
			-1.0f,
			-1.0f,
			3.0f,
		};

		glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 6, qv, GL_STATIC_DRAW);
		glBindBuffer(GL_ARRAY_BUFFER, 0); //unbind

		glGenVertexArrays(1, &screen_triangle_array);
		glBindVertexArray(screen_triangle_array);
		glBindBuffer(GL_ARRAY_BUFFER, screen_triangle);
		glVertexAttribPointer(RSE::ARRAY_VERTEX, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 2, nullptr);
		glEnableVertexAttribArray(RSE::ARRAY_VERTEX);
		glBindVertexArray(0);
		glBindBuffer(GL_ARRAY_BUFFER, 0); //unbind
	}
}

SSR::~SSR() {
	if (color != 0) {
		glDeleteTextures(1, &color);
	}
	if (fbo != 0) {
		glDeleteFramebuffers(1, &fbo);
	}
	if (prepass_color != 0) {
		glDeleteTextures(1, &prepass_color);
	}
	if (prepass_depth != 0) {
		glDeleteRenderbuffers(1, &prepass_depth);
	}
	if (prepass_fbo != 0) {
		glDeleteFramebuffers(1, &prepass_fbo);
	}
	glDeleteBuffers(1, &screen_triangle);
	glDeleteVertexArrays(1, &screen_triangle_array);
	ssr.shader.version_free(ssr.shader_version);
	singleton = nullptr;
}

void SSR::_draw_screen_triangle() {
	glBindVertexArray(screen_triangle_array);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glBindVertexArray(0);
}

void SSR::_ensure_buffers(Size2i p_size) {
	if (color != 0 && fbo != 0 && prepass_color != 0 && prepass_fbo != 0 && p_size == size) {
		return;
	}

	if (color != 0) {
		glDeleteTextures(1, &color);
		color = 0;
	}
	if (fbo != 0) {
		glDeleteFramebuffers(1, &fbo);
		fbo = 0;
	}
	if (prepass_color != 0) {
		glDeleteTextures(1, &prepass_color);
		prepass_color = 0;
	}
	if (prepass_depth != 0) {
		glDeleteRenderbuffers(1, &prepass_depth);
		prepass_depth = 0;
	}
	if (prepass_fbo != 0) {
		glDeleteFramebuffers(1, &prepass_fbo);
		prepass_fbo = 0;
	}

	size = p_size;

	glGenTextures(1, &color);
	glBindTexture(GL_TEXTURE_2D, color);
	// LDR target: the reflection colour is sRGB-encoded scene colour, so banding
	// is acceptable for the prototype and no float attachment support is required.
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, size.x, size.y, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);

	GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
	if (status != GL_FRAMEBUFFER_COMPLETE) {
		WARN_PRINT(vformat("Compatibility SSR: framebuffer incomplete (status 0x%x); screen-space reflections disabled.", status));
		glBindFramebuffer(GL_FRAMEBUFFER, TextureStorage::system_fbo);
		glBindTexture(GL_TEXTURE_2D, 0);
		glDeleteFramebuffers(1, &fbo);
		glDeleteTextures(1, &color);
		fbo = 0;
		color = 0;
		return;
	}

	// Normal/roughness prepass target: half-res view-space normals + roughness.
	glGenTextures(1, &prepass_color);
	glBindTexture(GL_TEXTURE_2D, prepass_color);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, size.x, size.y, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	glGenRenderbuffers(1, &prepass_depth);
	glBindRenderbuffer(GL_RENDERBUFFER, prepass_depth);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, size.x, size.y);
	glBindRenderbuffer(GL_RENDERBUFFER, 0);

	glGenFramebuffers(1, &prepass_fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, prepass_fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, prepass_color, 0);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, prepass_depth);

	GLenum prepass_status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
	if (prepass_status != GL_FRAMEBUFFER_COMPLETE) {
		WARN_PRINT(vformat("Compatibility SSR: normal/roughness framebuffer incomplete (status 0x%x); screen-space reflections disabled.", prepass_status));
		glBindFramebuffer(GL_FRAMEBUFFER, TextureStorage::system_fbo);
		glDeleteFramebuffers(1, &prepass_fbo);
		glDeleteRenderbuffers(1, &prepass_depth);
		glDeleteTextures(1, &prepass_color);
		prepass_fbo = 0;
		prepass_depth = 0;
		prepass_color = 0;
	}

	glBindFramebuffer(GL_FRAMEBUFFER, TextureStorage::system_fbo);
	glBindTexture(GL_TEXTURE_2D, 0);
}

GLuint SSR::begin_prepass(Size2i p_source_size) {
	Size2i target_size(MAX(1, p_source_size.x / 2), MAX(1, p_source_size.y / 2));
	_ensure_buffers(target_size);
	if (prepass_fbo == 0) {
		return 0;
	}

	glBindFramebuffer(GL_FRAMEBUFFER, prepass_fbo);
	glViewport(0, 0, size.x, size.y);

	glDisable(GL_BLEND);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_STENCIL_TEST);
	glDepthMask(GL_TRUE);
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_GEQUAL);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

	const GLfloat clear_color[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	glClearBufferfv(GL_COLOR, 0, clear_color);
	glClearDepthf(0.0f);
	glClear(GL_DEPTH_BUFFER_BIT);

	return prepass_fbo;
}

void SSR::end_prepass() {
	glBindFramebuffer(GL_FRAMEBUFFER, TextureStorage::system_fbo);
}

void SSR::render(GLuint p_source_color, GLuint p_source_depth, GLuint p_normal_roughness, Size2i p_source_size, const Projection &p_projection, int p_max_steps, float p_fade_in, float p_fade_out, float p_depth_tolerance) {
	ERR_FAIL_COND(p_source_color == 0);
	ERR_FAIL_COND(p_source_depth == 0);
	ERR_FAIL_COND(p_normal_roughness == 0);

	Size2i target_size(MAX(1, p_source_size.x / 2), MAX(1, p_source_size.y / 2));
	_ensure_buffers(target_size);
	if (!is_valid()) {
		return;
	}

	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);

	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glViewport(0, 0, size.x, size.y);

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, p_source_color);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);

	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, p_source_depth);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);

	glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, p_normal_roughness);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);

	if (!ssr.shader.version_bind_shader(ssr.shader_version, SsrShaderGLES3::MODE_DEFAULT)) {
		glActiveTexture(GL_TEXTURE2);
		glBindTexture(GL_TEXTURE_2D, 0);
		glActiveTexture(GL_TEXTURE1);
		glBindTexture(GL_TEXTURE_2D, 0);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, 0);
		glBindFramebuffer(GL_FRAMEBUFFER, TextureStorage::system_fbo);
		glEnable(GL_DEPTH_TEST);
		glDepthMask(GL_TRUE);
		return;
	}

	const Projection inv_projection = p_projection.inverse();
	ssr.shader.version_set_uniform(SsrShaderGLES3::INV_PROJECTION, inv_projection, ssr.shader_version, SsrShaderGLES3::MODE_DEFAULT);
	ssr.shader.version_set_uniform(SsrShaderGLES3::PROJECTION, p_projection, ssr.shader_version, SsrShaderGLES3::MODE_DEFAULT);
	ssr.shader.version_set_uniform(SsrShaderGLES3::MAX_STEPS, p_max_steps, ssr.shader_version, SsrShaderGLES3::MODE_DEFAULT);
	ssr.shader.version_set_uniform(SsrShaderGLES3::FADE_IN, p_fade_in, ssr.shader_version, SsrShaderGLES3::MODE_DEFAULT);
	ssr.shader.version_set_uniform(SsrShaderGLES3::FADE_OUT, p_fade_out, ssr.shader_version, SsrShaderGLES3::MODE_DEFAULT);
	ssr.shader.version_set_uniform(SsrShaderGLES3::DEPTH_TOLERANCE, MAX(0.001f, p_depth_tolerance), ssr.shader_version, SsrShaderGLES3::MODE_DEFAULT);
	ssr.shader.version_set_uniform(SsrShaderGLES3::REFLECTION_STRENGTH, 1.0f, ssr.shader_version, SsrShaderGLES3::MODE_DEFAULT);

	_draw_screen_triangle();

	// Restore state for the following passes.
	glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, 0);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, 0);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, 0);
	glBindFramebuffer(GL_FRAMEBUFFER, TextureStorage::system_fbo);
	glEnable(GL_DEPTH_TEST);
	glDepthMask(GL_TRUE);
	glUseProgram(0);
}

#endif // GLES3_ENABLED
