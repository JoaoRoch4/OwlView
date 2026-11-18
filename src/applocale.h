// SPDX-License-Identifier: BSD-3-Clause

#ifndef APPLOCALE_H
#define APPLOCALE_H

#include <QString>

// The app's language as Android keeps it ("App languages" in the system's
// App info, Android 13+): AppLocale.java. Preferences follows it and sets it,
// so the two choices are one (the user's request of 2026-11-18). Elsewhere,
// and before Android 13, there is none.
namespace applocale {

// The chosen language's BCP 47 tag ("pt-BR", "en"), or empty for the
// system's.
QString chosen();
// Sets it; empty goes back to the system's.
void choose(const QString& tag);
// Preferences' language ("en", "pt_BR") for a tag, or empty for one the app
// has no language for.
QString languageOf(const QString& tag);

}  // namespace applocale

#endif  // APPLOCALE_H
