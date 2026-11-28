// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer

import android.app.LocaleManager
import android.content.Context
import android.os.Build
import android.os.LocaleList

// The app's language as Android keeps it ("App languages" in the system's
// App info, Android 13+; res/xml/locales_config.xml lists the choices).
// src/applocale.cpp reads and sets it, so the choice there and the one in
// the app's settings (Preferences.language) are the same. An object whose
// functions are @JvmStatic: the C++ calls them as AppLocale's static methods.
object AppLocale {
    // The chosen language's tag ("pt-BR", "en"), or "" for the system's (or
    // before Android 13).
    @JvmStatic
    fun chosen(context: Context): String {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU) return ""
        val manager = context.getSystemService(LocaleManager::class.java) ?: return ""
        val locales = manager.applicationLocales
        return if (locales.isEmpty) "" else locales.get(0).toLanguageTag()
    }

    // The phone's own language tag (Settings → System → Languages), whatever
    // the app's is: with an app language chosen, the app's configuration
    // (and Locale.getDefault()) follows that one instead. "" when there is
    // none.
    @JvmStatic
    fun device(context: Context): String {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU) return ""
        val manager = context.getSystemService(LocaleManager::class.java) ?: return ""
        val locales = manager.systemLocales
        return if (locales.isEmpty) "" else locales.get(0).toLanguageTag()
    }

    // Sets it; "" goes back to the system's. The activity handles the
    // locale change itself (configChanges), so it isn't recreated.
    @JvmStatic
    fun choose(context: Context, tag: String?) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU) return
        val manager = context.getSystemService(LocaleManager::class.java) ?: return
        manager.applicationLocales =
            if (tag.isNullOrEmpty()) LocaleList.getEmptyLocaleList()
            else LocaleList.forLanguageTags(tag)
    }
}
