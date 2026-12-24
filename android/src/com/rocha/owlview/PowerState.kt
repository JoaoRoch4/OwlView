// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.os.BatteryManager
import android.os.PowerManager

// Whether work nobody waits for may go on (src/android/app/powerstate.cpp:
// the thumbnails made ahead), and the battery for the video's statistics.
// Asked from a background thread: each is a call to Android's own process.
object PowerState {
    @JvmStatic
    fun charging(context: Context): Boolean =
        context.getSystemService(BatteryManager::class.java)?.isCharging == true

    // Warm enough for Android to hold the phone back.
    @JvmStatic
    fun hot(context: Context): Boolean {
        val power = context.getSystemService(PowerManager::class.java) ?: return false
        return power.currentThermalStatus >= PowerManager.THERMAL_STATUS_MODERATE
    }

    // The charge in %, the battery's temperature in tenths of a degree, and
    // the thermal status (PowerManager.THERMAL_STATUS_*); -1 for what Android
    // doesn't say. The battery's broadcast is sticky: this only reads the last.
    @JvmStatic
    fun battery(context: Context): IntArray {
        val now = context.registerReceiver(null, IntentFilter(Intent.ACTION_BATTERY_CHANGED))
        val level = now?.getIntExtra(BatteryManager.EXTRA_LEVEL, -1) ?: -1
        val scale = now?.getIntExtra(BatteryManager.EXTRA_SCALE, 0) ?: 0
        val power = context.getSystemService(PowerManager::class.java)
        return intArrayOf(
            if (level >= 0 && scale > 0) level * 100 / scale else -1,
            now?.getIntExtra(BatteryManager.EXTRA_TEMPERATURE, -1) ?: -1,
            power?.currentThermalStatus ?: -1,
        )
    }
}
