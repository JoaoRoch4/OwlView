// SPDX-License-Identifier: BSD-3-Clause

package com.example.qtmediaplayer;

import android.app.LocaleManager;
import android.content.Context;
import android.os.Build;
import android.os.LocaleList;

// The app's language as Android keeps it ("App languages" in the system's
// App info, Android 13+; res/xml/locales_config.xml lists the choices).
// src/applocale.cpp reads and sets it, so the choice there and the one in
// the app's settings (Preferences.language) are the same.
public class AppLocale {
    // The chosen language's tag ("pt-BR", "en"), or "" for the system's (or
    // before Android 13).
    public static String chosen(Context context) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU) return "";
        LocaleManager manager = context.getSystemService(LocaleManager.class);
        if (manager == null) return "";
        LocaleList locales = manager.getApplicationLocales();
        return locales.isEmpty() ? "" : locales.get(0).toLanguageTag();
    }

    // Sets it; "" goes back to the system's. The activity handles the
    // locale change itself (configChanges), so it isn't recreated.
    public static void choose(Context context, String tag) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU) return;
        LocaleManager manager = context.getSystemService(LocaleManager.class);
        if (manager == null) return;
        manager.setApplicationLocales(tag == null || tag.isEmpty()
                ? LocaleList.getEmptyLocaleList()
                : LocaleList.forLanguageTags(tag));
    }
}
