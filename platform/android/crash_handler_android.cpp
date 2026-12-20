/**************************************************************************/
/*  crash_handler_android.cpp                                             */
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

#include <android/log.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <jni.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <unwind.h>

// Minimal native crash reporter. Writes a text backtrace to the "Godot Lambda/logs" folder when the engine
// receives a fatal signal, then hands the signal to the previously installed handler so Android still
// produces its tombstone. Only async-signal-tolerant calls are used (no allocation, no stdio streams).

namespace {

constexpr int MAX_FRAMES = 64;
constexpr int HANDLED_SIGNALS[] = { SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL };
constexpr int HANDLED_SIGNAL_COUNT = sizeof(HANDLED_SIGNALS) / sizeof(HANDLED_SIGNALS[0]);

char crash_dir[512];
char crash_header[1024];
struct sigaction previous_actions[HANDLED_SIGNAL_COUNT];
uint8_t alt_stack_memory[64 * 1024];
volatile sig_atomic_t in_handler = 0;

struct BacktraceState {
	void *frames[MAX_FRAMES];
	int count = 0;
};

_Unwind_Reason_Code unwind_callback(struct _Unwind_Context *p_context, void *p_arg) {
	BacktraceState *state = static_cast<BacktraceState *>(p_arg);
	uintptr_t pc = _Unwind_GetIP(p_context);
	if (pc) {
		if (state->count >= MAX_FRAMES) {
			return _URC_END_OF_STACK;
		}
		state->frames[state->count++] = reinterpret_cast<void *>(pc);
	}
	return _URC_NO_REASON;
}

void write_all(int p_fd, const char *p_text) {
	size_t len = strlen(p_text);
	while (len > 0) {
		ssize_t written = write(p_fd, p_text, len);
		if (written <= 0) {
			return;
		}
		p_text += written;
		len -= size_t(written);
	}
}

const char *signal_name(int p_signal) {
	switch (p_signal) {
		case SIGSEGV:
			return "SIGSEGV";
		case SIGABRT:
			return "SIGABRT";
		case SIGBUS:
			return "SIGBUS";
		case SIGFPE:
			return "SIGFPE";
		case SIGILL:
			return "SIGILL";
		default:
			return "UNKNOWN";
	}
}

int signal_index(int p_signal) {
	for (int i = 0; i < HANDLED_SIGNAL_COUNT; i++) {
		if (HANDLED_SIGNALS[i] == p_signal) {
			return i;
		}
	}
	return -1;
}

void crash_signal_handler(int p_signal, siginfo_t *p_info, void *p_context) {
	(void)p_context;
	int index = signal_index(p_signal);
	if (!in_handler) {
		in_handler = 1;
		char path[640];
		snprintf(path, sizeof(path), "%s/native_crash_%ld.log", crash_dir, long(time(nullptr)));
		int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
		if (fd >= 0) {
			char line[640];
			write_all(fd, "Godot Lambda native crash report\n");
			write_all(fd, crash_header);
			snprintf(line, sizeof(line), "Signal: %d (%s), code %d, fault address %p\n\nBacktrace (offsets are relative to each module, symbolize with addr2line):\n", p_signal, signal_name(p_signal), p_info ? p_info->si_code : 0, p_info ? p_info->si_addr : nullptr);
			write_all(fd, line);

			BacktraceState state;
			_Unwind_Backtrace(unwind_callback, &state);
			for (int i = 0; i < state.count; i++) {
				Dl_info info;
				uintptr_t pc = reinterpret_cast<uintptr_t>(state.frames[i]);
				if (dladdr(state.frames[i], &info) && info.dli_fbase) {
					snprintf(line, sizeof(line), "#%02d pc %016lx  %s (%s)\n", i, (unsigned long)(pc - reinterpret_cast<uintptr_t>(info.dli_fbase)), info.dli_fname ? info.dli_fname : "?", info.dli_sname ? info.dli_sname : "");
				} else {
					snprintf(line, sizeof(line), "#%02d pc %016lx  ?\n", i, (unsigned long)pc);
				}
				write_all(fd, line);
			}
			close(fd);
		}
	}

	// Hand over to the previous handler (Android's tombstone writer).
	if (index >= 0) {
		sigaction(p_signal, &previous_actions[index], nullptr);
	} else {
		signal(p_signal, SIG_DFL);
	}
	if (p_info && p_info->si_code <= 0) {
		raise(p_signal);
	}
}

} // namespace

extern "C" {

JNIEXPORT void JNICALL Java_org_godotengine_godot_utils_CrashLogger_installNativeHandler(JNIEnv *p_env, jclass p_class, jstring p_dir, jstring p_header) {
	(void)p_class;
	const char *dir = p_env->GetStringUTFChars(p_dir, nullptr);
	const char *header = p_env->GetStringUTFChars(p_header, nullptr);
	if (dir) {
		snprintf(crash_dir, sizeof(crash_dir), "%s", dir);
		p_env->ReleaseStringUTFChars(p_dir, dir);
	}
	if (header) {
		snprintf(crash_header, sizeof(crash_header), "%s", header);
		p_env->ReleaseStringUTFChars(p_header, header);
	}

	static bool installed = false;
	if (installed) {
		return;
	}
	installed = true;

	stack_t stack;
	stack.ss_sp = alt_stack_memory;
	stack.ss_size = sizeof(alt_stack_memory);
	stack.ss_flags = 0;
	sigaltstack(&stack, nullptr);

	struct sigaction action;
	memset(&action, 0, sizeof(action));
	sigemptyset(&action.sa_mask);
	action.sa_sigaction = crash_signal_handler;
	action.sa_flags = SA_SIGINFO | SA_ONSTACK;
	for (int i = 0; i < HANDLED_SIGNAL_COUNT; i++) {
		sigaction(HANDLED_SIGNALS[i], &action, &previous_actions[i]);
	}
}

} // extern "C"
