// SPDX-License-Identifier: BSD-3-Clause

package com.rocha.owlview

import android.app.Activity
import android.app.KeyguardManager
import android.hardware.biometrics.BiometricManager.Authenticators
import android.hardware.biometrics.BiometricPrompt
import android.os.CancellationSignal
import android.util.Log

// The phone's own lock asked over the app (the user, 2026-12-26), before what
// `blur on` hides shows again: a finger, a face, or the PIN, pattern or
// password. Android's window asks and checks; the app only hears yes or no.
// The C++ side is src/android/app/screenlock.cpp.
object ScreenLock {
    private const val TAG = "ScreenLock"

    // Android's window is up. On the main thread, as all of this.
    private var asking = false

    // Registered by screenlock.cpp: the answer, on its way to Qt's thread.
    @JvmStatic
    private external fun answered(opened: Boolean)

    @JvmStatic
    fun ask(activity: Activity) {
        // A second tap while it asks: the first one's answer serves both.
        if (asking) return
        // No PIN on the phone, nothing to ask: whoever holds it is in already.
        val keyguard = activity.getSystemService(KeyguardManager::class.java)
        if (keyguard?.isDeviceSecure == false) {
            answered(true)
            return
        }
        asking = true
        try {
            // The PIN always serves, so there is no way to be shut out by a
            // sensor that fails; with it Android wants no "Cancel" of ours.
            BiometricPrompt.Builder(activity)
                .setTitle(activity.getString(R.string.unlock_title))
                .setAllowedAuthenticators(
                    Authenticators.BIOMETRIC_WEAK or Authenticators.DEVICE_CREDENTIAL,
                )
                .build()
                .authenticate(
                    CancellationSignal(),
                    activity.mainExecutor,
                    object : BiometricPrompt.AuthenticationCallback() {
                        override fun onAuthenticationSucceeded(
                            result: BiometricPrompt.AuthenticationResult?,
                        ) = done(true)

                        // Given up, too many tries, or the app left the
                        // screen. A finger it doesn't know isn't the end: the
                        // window stays, and nothing is called here.
                        override fun onAuthenticationError(code: Int, message: CharSequence?) {
                            Log.i(TAG, "not opened: $message ($code)")
                            done(false)
                        }
                    },
                )
        } catch (e: RuntimeException) {
            Log.w(TAG, "couldn't ask", e)
            done(false)
        }
    }

    private fun done(opened: Boolean) {
        asking = false
        answered(opened)
    }
}
