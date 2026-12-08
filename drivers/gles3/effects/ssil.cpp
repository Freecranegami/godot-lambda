/**************************************************************************/
/*  ssil.cpp                                                              */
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

#include "ssil.h"

#ifdef GLES3_ENABLED

#include "drivers/gles3/storage/texture_storage.h"

using namespace GLES3;

SSIL *SSIL::singleton = nullptr;

SSIL *SSIL::get_singleton() {
	return singleton;
}

SSIL::SSIL() {
	singleton = this;

	ssil.shader.initialize();
	ssil.shader_version = ssil.shader.version_create();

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

SSIL::~SSIL() {
	if (color != 0) {
		glDeleteTextures(1, &color);
	}
	if (fbo != 0) {
		glDeleteFramebuffers(1, &fbo);
	}
	glDeleteBuffers(1, &screen_triangle);
	glDeleteVertexArrays(1, &screen_triangle_array);
	ssil.shader.version_free(ssil.shader_version);
	singleton = nullptr;
}

void SSIL::_draw_screen_triangle() {
	glBindVertexArray(screen_triangle_array);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glBindVertexArray(0);
}

void SSIL::_ensure_buffers(Size2i p_size) {
	if (color != 0 && fbo != 0 && p_size == size) {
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

	size = p_size;

	glGenTextures(1, &color);
	glBindTexture(GL_TEXTURE_2D, color);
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
		WARN_PRINT(vformat("Compatibility SSIL: framebuffer incomplete (status 0x%x); screen-space indirect lighting disabled.", status));
		glBindFramebuffer(GL_FRAMEBUFFER, TextureStorage::system_fbo);
		glBindTexture(GL_TEXTURE_2D, 0);
		glDeleteFramebuffers(1, &fbo);
		glDeleteTextures(1, &color);
		fbo = 0;
		color = 0;
		return;
	}

	glBindFramebuffer(GL_FRAMEBUFFER, TextureStorage::system_fbo);
	glBindTexture(GL_TEXTURE_2D, 0);
}

void SSIL::render(GLuint p_source_color, GLuint p_source_depth, GLuint p_normal_roughness, Size2i p_source_size, const Projection &p_projection, float p_radius, float p_intensity, float p_sharpness, float p_normal_rejection) {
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

	if (!ssil.shader.version_bind_shader(ssil.shader_version, SsilShaderGLES3::MODE_DEFAULT)) {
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
	ssil.shader.version_set_uniform(SsilShaderGLES3::INV_PROJECTION, inv_projection, ssil.shader_version, SsilShaderGLES3::MODE_DEFAULT);
	ssil.shader.version_set_uniform(SsilShaderGLES3::RADIUS, MAX(0.01f, p_radius), ssil.shader_version, SsilShaderGLES3::MODE_DEFAULT);
	ssil.shader.version_set_uniform(SsilShaderGLES3::INTENSITY, MAX(0.0f, p_intensity), ssil.shader_version, SsilShaderGLES3::MODE_DEFAULT);
	ssil.shader.version_set_uniform(SsilShaderGLES3::SHARPNESS, p_sharpness, ssil.shader_version, SsilShaderGLES3::MODE_DEFAULT);
	ssil.shader.version_set_uniform(SsilShaderGLES3::NORMAL_REJECTION, p_normal_rejection, ssil.shader_version, SsilShaderGLES3::MODE_DEFAULT);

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
