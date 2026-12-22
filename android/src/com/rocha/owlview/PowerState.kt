// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.content.Context
import android.os.BatteryManager
import android.os.PowerManager

// Whether work nobody waits for may go on (src/android/app/powerstate.cpp:
// the thumbnails made ahead). Asked from a background thread: each is a call
// to Android's own process.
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
}
