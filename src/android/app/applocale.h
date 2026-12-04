// SPDX-License-Identifier: BSD-3-Clause

#ifndef APPLOCALE_H
#define APPLOCALE_H

#include <QString>
#include <optional>

/**
 * @file
 * The app's language as Android keeps it ("App languages" in the system's
 * App info, Android 13+): AppLocale.kt. Preferences follows it and sets it,
 * so the two choices are one (the user's request of 2026-11-18). Elsewhere
 * there is none.
 */
namespace owl::android::app::applocale {

/**
 * The chosen language's BCP 47 tag ("pt-BR", "en"), empty for the system's
 * (Android's System default), or none where Android keeps no choice
 * (outside Android, or the call failed): then the saved choice stays.
 */
std::optional<QString> chosen();
/** Sets it; empty goes back to the system's. */
void choose(const QString& tag);
/**
 * The phone's own language tag (its Settings, whatever the app's is):
 * Android's system locales, elsewhere QLocale::system().
 */
QString device();
/**
 * Preferences' language ("en", "pt_BR") for a tag, or empty for one the app
 * has no language for.
 */
QString languageOf(const QString& tag);
/**
 * The language the app's texts are in for Preferences' choice: "en" or
 * "pt_BR" as picked; "system" (or anything else) the device tag's, English
 * when the app has no language for it.
 */
QString resolve(const QString& choice, const QString& deviceTag);

}  // namespace owl::android::app::applocale

#endif  // APPLOCALE_H
