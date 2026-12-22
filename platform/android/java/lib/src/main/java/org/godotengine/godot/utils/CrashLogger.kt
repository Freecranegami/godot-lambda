/**************************************************************************/
/*  CrashLogger.kt                                                        */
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

package org.godotengine.godot.utils

import android.app.ActivityManager
import android.app.ApplicationExitInfo
import android.content.ComponentCallbacks2
import android.content.Context
import android.content.res.Configuration
import android.content.pm.PackageManager
import android.os.Build
import android.os.Debug
import android.os.Handler
import android.os.Looper
import android.os.Environment
import android.util.Log
import java.io.File
import java.io.PrintWriter
import java.io.StringWriter
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

/**
 * Creates the "Godot Lambda" folder in the device's shared storage and saves crash logs into its "logs" subfolder.
 *
 * - Java/Kotlin crashes are written immediately by an uncaught exception handler.
 * - Native crashes are written by a signal handler (see crash_handler_android.cpp).
 * - Native crashes, ANRs and other abnormal exits that could not write a log themselves are reported on the next launch
 *   from the system's process exit history.
 *
 * If shared storage is not writable (the "all files access" permission has not been granted yet), logs go to the app's
 * own external folder instead and are moved into "Godot Lambda/logs" as soon as access is granted.
 */
object CrashLogger {
	private const val TAG = "CrashLogger"
	private const val FOLDER_NAME = "Godot Lambda"
	private const val LOGS_NAME = "logs"
	private const val PREFS_NAME = "godot_lambda_crash_logger"
	private const val PREF_LAST_EXIT = "last_exit_timestamp"

	private fun memoryFileName(pid: Int) = "last_memory_$pid.txt"
	private fun trimFileName(pid: Int) = "trim_memory_$pid.txt"
	private const val MEMORY_INTERVAL_MS = 10_000L

	private var installed = false

	/** One line describing the app and system memory right now. */
	private fun memorySnapshot(context: Context, label: String): String {
		return try {
			val info = Debug.MemoryInfo()
			Debug.getMemoryInfo(info)
			val system = ActivityManager.MemoryInfo()
			(context.getSystemService(Context.ACTIVITY_SERVICE) as ActivityManager).getMemoryInfo(system)
			val mb = 1024L * 1024L
			val time = SimpleDateFormat("HH:mm:ss", Locale.US).format(Date())
			"$time $label: app PSS ${info.totalPss / 1024} MB, native heap ${Debug.getNativeHeapAllocatedSize() / mb} MB, " +
				"system available ${system.availMem / mb} MB (low-memory threshold ${system.threshold / mb} MB, low=${system.lowMemory})\n"
		} catch (e: Throwable) {
			""
		}
	}

	/**
	 * Records memory use so a silent kill by the system (SIGKILL, usually out of memory) can be explained at the next launch.
	 * The latest snapshot is overwritten every few seconds, and trim-memory warnings are appended as they happen.
	 */
	private fun startMemoryTracking(context: Context) {
		val file = File(context.filesDir, memoryFileName(android.os.Process.myPid()))
		val handler = Handler(Looper.getMainLooper())
		val tick = object : Runnable {
			override fun run() {
				try {
					file.writeText(memorySnapshot(context, "periodic"))
				} catch (e: Throwable) {
					// Best effort.
				}
				handler.postDelayed(this, MEMORY_INTERVAL_MS)
			}
		}
		handler.post(tick)
		context.registerComponentCallbacks(object : ComponentCallbacks2 {
			override fun onTrimMemory(level: Int) {
				try {
					File(context.filesDir, trimFileName(android.os.Process.myPid())).appendText(memorySnapshot(context, "trim level $level"))
				} catch (e: Throwable) {
					// Best effort.
				}
			}

			override fun onConfigurationChanged(newConfig: Configuration) {}

			@Suppress("OVERRIDE_DEPRECATION")
			override fun onLowMemory() {
				try {
					File(context.filesDir, trimFileName(android.os.Process.myPid())).appendText(memorySnapshot(context, "LOW MEMORY"))
				} catch (e: Throwable) {
					// Best effort.
				}
			}
		})
	}

	/** Returns the shared storage logs folder if it can be written, otherwise null. */
	private fun getSharedLogsDir(context: Context): File? {
		val canWrite = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
			Environment.isExternalStorageManager()
		} else {
			context.checkSelfPermission(android.Manifest.permission.WRITE_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED
		}
		if (!canWrite) {
			return null
		}
		val dir = File(File(Environment.getExternalStorageDirectory(), FOLDER_NAME), LOGS_NAME)
		return if (dir.isDirectory || dir.mkdirs()) dir else null
	}

	private fun getFallbackLogsDir(context: Context): File {
		val base = context.getExternalFilesDir(null) ?: context.filesDir
		val dir = File(File(base, FOLDER_NAME), LOGS_NAME)
		dir.mkdirs()
		return dir
	}

	/** Directory where a log should be written right now. */
	@JvmStatic
	fun getLogsDir(context: Context): File {
		return getSharedLogsDir(context) ?: getFallbackLogsDir(context)
	}

	/** Creates the shared folder (when permitted) and moves logs saved earlier in the fallback folder into it. */
	@JvmStatic
	fun ensureFolders(context: Context) {
		try {
			val shared = getSharedLogsDir(context) ?: return
			val fallback = getFallbackLogsDir(context)
			fallback.listFiles()?.forEach { file ->
				if (file.isFile && !file.renameTo(File(shared, file.name))) {
					file.copyTo(File(shared, file.name), overwrite = true)
					file.delete()
				}
			}
		} catch (e: Throwable) {
			Log.w(TAG, "Unable to prepare the Godot Lambda folder", e)
		}
	}

	private fun buildHeader(context: Context): String {
		val version = try {
			val info = context.packageManager.getPackageInfo(context.packageName, 0)
			@Suppress("DEPRECATION") "${info.versionName} (${info.versionCode})"
		} catch (e: Throwable) {
			"unknown"
		}
		val time = SimpleDateFormat("yyyy-MM-dd HH:mm:ss Z", Locale.US).format(Date())
		return "Time: $time\n" +
			"Package: ${context.packageName} $version\n" +
			"Device: ${Build.MANUFACTURER} ${Build.MODEL} (${Build.DEVICE})\n" +
			"Android: ${Build.VERSION.RELEASE} (SDK ${Build.VERSION.SDK_INT})\n" +
			"ABI: ${Build.SUPPORTED_ABIS.joinToString()}\n"
	}

	private fun timestamp(): String = SimpleDateFormat("yyyy-MM-dd_HH-mm-ss", Locale.US).format(Date())

	private external fun installNativeHandler(logsDir: String, header: String)

	/** Installs the crash handlers. Safe to call more than once. */
	@JvmStatic
	fun install(context: Context) {
		val app = context.applicationContext
		ensureFolders(app)
		if (installed) {
			return
		}
		installed = true

		val previous = Thread.getDefaultUncaughtExceptionHandler()
		Thread.setDefaultUncaughtExceptionHandler { thread, throwable ->
			try {
				val sw = StringWriter()
				throwable.printStackTrace(PrintWriter(sw))
				val text = buildHeader(app) + "Thread: ${thread.name}\n\n" + sw.toString() + "\n" + recentLogcat()
				File(getLogsDir(app), "java_crash_${timestamp()}.log").writeText(text)
			} catch (e: Throwable) {
				// Nothing more can be done while crashing.
			}
			previous?.uncaughtException(thread, throwable)
		}

		try {
			// Loading GodotLib makes sure the native library is available.
			Class.forName("org.godotengine.godot.GodotLib")
			installNativeHandler(getLogsDir(app).absolutePath, buildHeader(app))
		} catch (e: Throwable) {
			Log.w(TAG, "Native crash handler not installed", e)
		}

		try {
			// Per-process memory notes of runs that ended normally are not needed any more.
			app.filesDir.listFiles()?.forEach {
				if ((it.name.startsWith("last_memory_") || it.name.startsWith("trim_memory_")) && System.currentTimeMillis() - it.lastModified() > 86_400_000L) {
					it.delete()
				}
			}
			reportPreviousExits(app)
			startMemoryTracking(app)
		} catch (e: Throwable) {
			Log.w(TAG, "Unable to read previous process exits", e)
		}
	}

	/** The last engine and system messages of one earlier process, so a silent kill can be traced to what ran before it. */
	private fun logcatForPid(pid: Int): String {
		return try {
			val process = Runtime.getRuntime().exec(arrayOf("logcat", "-d", "--pid=$pid", "-t", "400"))
			val text = process.inputStream.bufferedReader().readText()
			"\n--- Last log lines of pid $pid ---\n" + (if (text.isBlank()) "(none kept)\n" else text)
		} catch (e: Throwable) {
			""
		}
	}

	private fun recentLogcat(): String {
		return try {
			val process = Runtime.getRuntime().exec(arrayOf("logcat", "-d", "-t", "300"))
			"--- Recent log output ---\n" + process.inputStream.bufferedReader().readText()
		} catch (e: Throwable) {
			""
		}
	}

	/** Memory data recorded before the previous run was killed. A SIGKILL while in the foreground is usually the low-memory killer. */
	private fun memoryReportForKill(context: Context, pid: Int): String {
		val last = File(context.filesDir, memoryFileName(pid))
		val trim = File(context.filesDir, trimFileName(pid))
		val text = StringBuilder("\nLast memory snapshot before the process was killed (up to 10 s old):\n")
		text.append(if (last.exists()) last.readText() else "(none)\n")
		text.append("\nMemory warnings from the system (newest last):\n")
		text.append(if (trim.exists()) trim.readLines().takeLast(20).joinToString("\n") + "\n" else "(none)\n")
		trim.delete()
		last.delete()
		return text.toString()
	}

	/** Saves a log for crashes and hangs of earlier runs that could not log themselves (API 30+). */
	private fun reportPreviousExits(context: Context) {
		if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R) {
			return
		}
		val prefs = context.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)
		val last = prefs.getLong(PREF_LAST_EXIT, 0L)
		val manager = context.getSystemService(Context.ACTIVITY_SERVICE) as ActivityManager
		val exits = manager.getHistoricalProcessExitReasons(context.packageName, 0, 8)
		var newest = last
		for (exit in exits) {
			if (exit.timestamp <= last) {
				continue
			}
			newest = maxOf(newest, exit.timestamp)
			val reason = exit.reason
			val label = when (reason) {
				ApplicationExitInfo.REASON_CRASH_NATIVE -> "native_exit"
				ApplicationExitInfo.REASON_ANR -> "anr"
				ApplicationExitInfo.REASON_CRASH -> "java_exit"
				ApplicationExitInfo.REASON_SIGNALED -> "signaled"
				ApplicationExitInfo.REASON_INITIALIZATION_FAILURE -> "init_failure"
				else -> continue
			}
			val name = SimpleDateFormat("yyyy-MM-dd_HH-mm-ss", Locale.US).format(Date(exit.timestamp))
			val dir = getLogsDir(context)
			val text = "Process exit reported by Android\n" +
				"Time: $name\n" +
				"Reason: $label\n" +
				"Description: ${exit.description}\n" +
				"Status: ${exit.status}\n" +
				"Process: ${exit.processName} (pid ${exit.pid})\n" +
				"Importance: ${exit.importance}\n" +
				"PSS: ${exit.pss} kB, RSS: ${exit.rss} kB\n" +
				(if (reason == ApplicationExitInfo.REASON_SIGNALED) memoryReportForKill(context, exit.pid) else "") +
				logcatForPid(exit.pid)
			File(dir, "${label}_$name.log").writeText(text)
			// ANR traces are text; native tombstones are protobuf, so keep them as binary.
			try {
				exit.traceInputStream?.use { stream ->
					val bytes = stream.readBytes()
					if (bytes.isNotEmpty()) {
						val ext = if (reason == ApplicationExitInfo.REASON_ANR) "trace.txt" else "tombstone.pb"
						File(dir, "${label}_$name.$ext").writeBytes(bytes)
					}
				}
			} catch (e: Throwable) {
				// The trace is optional.
			}
		}
		if (newest != last) {
			prefs.edit().putLong(PREF_LAST_EXIT, newest).apply()
		}
	}
}
