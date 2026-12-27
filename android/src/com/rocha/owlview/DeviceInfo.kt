// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.app.ActivityManager
import android.content.Context
import android.content.pm.PackageManager
import android.hardware.display.DisplayManager
import android.media.MediaCodecInfo
import android.media.MediaCodecList
import android.os.Build
import android.os.Environment
import android.os.StatFs
import android.system.Os
import android.system.OsConstants
import android.view.Display
import java.util.Locale

// What Android says of the phone and of its own APIs, for the log's first
// lines and the command `info` (src/core/deviceinfo.cpp, which adds the CPU
// and the GPU). Of the model, never of this one phone: no serial number, no
// Android id. Called off the main thread.
object DeviceInfo {
    private const val BYTES_PER_GB = 1e9

    // One "name: value" per line. A part that fails says so on its line and
    // leaves the others.
    @JvmStatic
    fun lines(context: Context): String {
        val app = context.applicationContext
        return listOf<Pair<String, () -> String>>(
            "phone" to ::phone,
            "chip" to ::chip,
            "android" to ::android,
            "build" to ::build,
            "app" to { app(app) },
            "memory" to { memory(app) },
            "storage" to ::storage,
            "screen" to { screen(app) },
            "graphics" to { graphics(app) },
            "video decoders" to ::decoders,
        ).joinToString("\n") { (name, value) ->
            val text = runCatching(value).getOrElse { "unknown (${it.javaClass.simpleName})" }
            "$name: $text"
        }
    }

    private fun phone(): String =
        "${Build.MANUFACTURER} ${Build.MODEL} (brand ${Build.BRAND}, " +
            "device ${Build.DEVICE}, product ${Build.PRODUCT}, board ${Build.BOARD})"

    private fun chip(): String =
        "${Build.SOC_MANUFACTURER} ${Build.SOC_MODEL} (hardware ${Build.HARDWARE}), " +
            "ABIs ${Build.SUPPORTED_ABIS.joinToString()}"

    private fun android(): String {
        val minor = Build.getMinorSdkVersion(Build.VERSION.SDK_INT_FULL)
        return "Android ${Build.VERSION.RELEASE}, API ${Build.VERSION.SDK_INT}.$minor, " +
            "security patch ${Build.VERSION.SECURITY_PATCH}, " +
            "media performance class ${Build.VERSION.MEDIA_PERFORMANCE_CLASS}"
    }

    private fun build(): String =
        "${Build.DISPLAY}, ${Build.FINGERPRINT}, " +
            "kernel ${System.getProperty("os.version")}, " +
            "pages of ${Os.sysconf(OsConstants._SC_PAGESIZE)} bytes"

    private fun app(context: Context): String {
        val info = context.applicationInfo
        return "${context.packageName}, API ${info.minSdkVersion} to ${info.targetSdkVersion}"
    }

    private fun memory(context: Context): String {
        val manager = context.getSystemService(ActivityManager::class.java)
        val now = ActivityManager.MemoryInfo().also(manager::getMemoryInfo)
        return "${gigabytes(now.totalMem)}, ${gigabytes(now.availMem)} free " +
            "(low under ${gigabytes(now.threshold)}), " +
            "Java heap ${manager.memoryClass} MB, large ${manager.largeMemoryClass} MB" +
            if (manager.isLowRamDevice) ", a low-RAM device" else ""
    }

    private fun storage(): String {
        val data = StatFs(Environment.getDataDirectory().path)
        return "${gigabytes(data.totalBytes)}, ${gigabytes(data.availableBytes)} free"
    }

    private fun screen(context: Context): String {
        val display = context.getSystemService(DisplayManager::class.java)
            .getDisplay(Display.DEFAULT_DISPLAY)
        val mode = display.mode
        val rates = display.supportedModes.map { it.refreshRate }.distinct().sorted()
            .joinToString("/") { String.format(Locale.ROOT, "%.0f", it) }
        return "${mode.physicalWidth}x${mode.physicalHeight}, " +
            "${context.resources.configuration.densityDpi} dpi, $rates Hz, " +
            "HDR ${yes(display.isHdr)}, wide color ${yes(display.isWideColorGamut)}"
    }

    // What the system declares; the driver's own words come from the GPU
    // (gpuformats.cpp).
    private fun graphics(context: Context): String {
        val gles = context.getSystemService(ActivityManager::class.java)
            .deviceConfigurationInfo.glEsVersion
        val features = context.packageManager.systemAvailableFeatures
            .filter { it.name != null }.associate { it.name to it.version }
        val version = features[PackageManager.FEATURE_VULKAN_HARDWARE_VERSION]
        val level = features[PackageManager.FEATURE_VULKAN_HARDWARE_LEVEL]
        // VK_MAKE_API_VERSION's bits.
        val vulkan = version?.let {
            "${(it shr 22) and 0x7f}.${(it shr 12) and 0x3ff}.${it and 0xfff}, level $level"
        } ?: "none"
        return "OpenGL ES $gles, Vulkan $vulkan"
    }

    // [availMem, threshold] now, in bytes: Prioritize downloads' rule
    // (freememory.cpp; the user, 2026-12-27: "calcula quanto de memória o app
    // pode gastar").
    @JvmStatic
    fun memoryNow(context: Context): LongArray {
        val manager = context.getSystemService(ActivityManager::class.java)
        val now = ActivityManager.MemoryInfo().also(manager::getMemoryInfo)
        return longArrayOf(now.availMem, now.threshold)
    }

    // The app's last exit, [reason, description]; empty without one. On
    // Android 17 the memory limiter's exits show there (freememory.cpp).
    @JvmStatic
    fun lastExit(context: Context): Array<String> {
        val manager = context.getSystemService(ActivityManager::class.java)
        val exit = manager.getHistoricalProcessExitReasons(context.packageName, 0, 1)
            .firstOrNull() ?: return emptyArray()
        return arrayOf(exit.reason.toString(), exit.description ?: "")
    }

    // Whether this phone has a hardware decoder for a format ("video/av01"):
    // framegrabber.cpp.
    @JvmStatic
    fun decodesInHardware(type: String): Boolean =
        hardwareDecoders().any { codec ->
            codec.supportedTypes.any { it.equals(type, ignoreCase = true) }
        }

    private fun hardwareDecoders(): List<MediaCodecInfo> =
        MediaCodecList(MediaCodecList.REGULAR_CODECS).codecInfos
            .filter { !it.isEncoder && !it.isAlias && it.isHardwareAccelerated }

    // Each format the hardware decodes, up to which size.
    private fun decoders(): String =
        hardwareDecoders()
            .flatMap(::sizes).distinct().joinToString().ifEmpty { "none" }

    private fun sizes(codec: MediaCodecInfo): List<String> =
        codec.supportedTypes.mapNotNull { type ->
            codec.getCapabilitiesForType(type).videoCapabilities?.let {
                "${type.removePrefix("video/")} " +
                    "${it.supportedWidths.upper}x${it.supportedHeights.upper}"
            }
        }

    private fun gigabytes(bytes: Long): String =
        String.format(Locale.ROOT, "%.1f GB", bytes / BYTES_PER_GB)

    private fun yes(value: Boolean): String = if (value) "yes" else "no"
}
