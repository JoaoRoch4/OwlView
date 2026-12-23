// SPDX-License-Identifier: BSD-3-Clause

#include "credits.h"

#include <QFile>
#include <QIODevice>
#include <QStringList>
#include <QtVersion>
#include <algorithm>
#include <array>
#include <iterator>
#include <span>

#include "creditlinks.h"
#include "resourceaddresses.h"

namespace owl::presentation::ui {

namespace {

/** A credit written by hand; licence names a file of licences/. */
struct Line {
  const char* text;
  const char* url;
  const char* licence = "";
};

constexpr auto kApp = std::to_array<Line>({
    {.text = "OwlView — JoaoRoch4 (BSD-3-Clause)", .url = OWL_PROJECT_URL},
    {.text = "owl-stl — JoaoRoch4", .url = OWL_STL_URL},
    {.text = "Media player example — The Qt Company (BSD-3-Clause)",
     .url = OWL_QT_DEMO_URL,
     .licence = "qt-example"},
});

constexpr auto kIcons = std::to_array<Line>({
    {.text = "Icons from SVG Repo — " OWL_SVG_REPO_URL,
     .url = OWL_SVG_REPO_URL},
    {.text = "Phosphor Duotone — Phosphor Icons (MIT)",
     .url = OWL_PHOSPHOR_URL,
     .licence = "phosphor"},
});

constexpr auto kSounds = std::to_array<Line>({
    {.text = "Sound Effect by juniorsoundays from Pixabay",
     .url = OWL_PIXABAY_USER_URL "juniorsoundays-19205462/"},
    {.text = "Sound Effect by Arnav Geddada from Pixabay",
     .url = OWL_PIXABAY_USER_URL "arnav_geddada-51302802/"},
    {.text = "Sound Effect by DenielCZ from Pixabay",
     .url = OWL_PIXABAY_USER_URL "denielcz-50993549/"},
});

constexpr auto kPrograms = std::to_array<Line>({
    {.text = "Qt " QT_VERSION_STR " — The Qt Company (LGPL-3.0)",
     .url = OWL_QT_SOURCE_URL,
     .licence = "lgpl-3.0"},
    {.text = "yt-dlp (Unlicense)",
     .url = OWL_YTDLP_SOURCE_URL,
     .licence = "yt-dlp"},
    {.text = "gallery-dl — Mike Fährmann (GPL-2.0)",
     .url = OWL_GALLERYDL_SOURCE_URL,
     .licence = "gpl-2.0"},
    {.text = "youtubedl-android (GPL-3.0)",
     .url = OWL_YTDL_ANDROID_URL,
     .licence = "gpl-3.0"},
    {.text = "Python — Python Software Foundation (PSF-2.0)",
     .url = OWL_PYTHON_SOURCE_URL,
     .licence = "python"},
    {.text = "Requests, for gallery-dl (Apache-2.0)",
     .url = OWL_REQUESTS_URL,
     .licence = "apache-2.0"},
    {.text = "urllib3, for gallery-dl (MIT)",
     .url = OWL_URLLIB3_URL,
     .licence = "urllib3"},
    {.text = "idna, for gallery-dl (BSD-3-Clause)",
     .url = OWL_IDNA_URL,
     .licence = "idna"},
    {.text = "charset-normalizer, for gallery-dl (MIT)",
     .url = OWL_CHARSET_NORMALIZER_URL,
     .licence = "charset-normalizer"},
    {.text = "certifi, for gallery-dl (MPL-2.0)",
     .url = OWL_CERTIFI_URL,
     .licence = "certifi"},
    {.text = "mutagen, for yt-dlp (GPL-2.0-or-later)",
     .url = OWL_MUTAGEN_URL,
     .licence = "gpl-2.0"},
    {.text = "PyCryptodome, for yt-dlp (BSD-2-Clause and public domain)",
     .url = OWL_PYCRYPTODOME_URL,
     .licence = "pycryptodome"},
    {.text = "QuickJS, for yt-dlp — Fabrice Bellard and Charlie Gordon (MIT)",
     .url = OWL_QUICKJS_URL,
     .licence = "quickjs"},
    {.text = "FFmpeg for yt-dlp, a build of Termux's (GPL-3.0-or-later)",
     .url = OWL_TERMUX_PACKAGES_URL,
     .licence = "gpl-3.0"},
    // What libffmpeg.zip.so and libpython.zip.so hold, each with its own
    // licence: Termux's recipes name it and the sources.
    {.text = "With that FFmpeg, from Termux: libaom, dav1d, rav1e, SVT-AV1, "
             "x264, x265, Xvid, libvpx, Theora, Vorbis, Ogg, Opus, LAME, "
             "mpg123, OpenCORE AMR, VisualOn AMR-WB, SoX Resampler, "
             "libsamplerate, Rubber Band, FFTW, Game Music Emu, libopenmpt, "
             "libass, FriBidi, HarfBuzz, FreeType, Fontconfig, Graphite2, "
             "libbluray, libudfread, vid.stab, VMAF, zimg, Little CMS, "
             "libwebp, libpng, GnuTLS, Nettle, GMP, libidn2, libunistring, "
             "libsodium, libssh, SRT, ZeroMQ, libxml2, GLib, PCRE2, Brotli, "
             "OpenCL ICD loader, v4l-utils, libiconv, libffi, bzip2, XZ, zlib",
     .url = OWL_TERMUX_PACKAGES_URL},
    {.text = "With Python, from Termux: OpenSSL, SQLite, ncurses, Readline, "
             "GDBM, Expat, libffi, bzip2, XZ, zlib",
     .url = OWL_TERMUX_PACKAGES_URL},
    {.text = "Apache Commons Compress — The Apache Software Foundation "
             "(Apache-2.0)",
     .url = OWL_COMMONS_COMPRESS_URL,
     .licence = "apache-2.0"},
    {.text = "Apache Commons IO — The Apache Software Foundation (Apache-2.0)",
     .url = OWL_COMMONS_IO_URL,
     .licence = "apache-2.0"},
    {.text = "XZ for Java — The Tukaani Project (0BSD)",
     .url = OWL_XZ_JAVA_URL,
     .licence = "xz-java"},
    {.text = "AndroidX — The Android Open Source Project (Apache-2.0)",
     .url = OWL_ANDROIDX_SOURCE_URL,
     .licence = "apache-2.0"},
    {.text = "Kotlin — JetBrains (Apache-2.0)",
     .url = OWL_KOTLIN_SOURCE_URL,
     .licence = "apache-2.0"},
    {.text = "kotlinx.coroutines — JetBrains (Apache-2.0)",
     .url = OWL_COROUTINES_URL,
     .licence = "apache-2.0"},
    {.text = "kotlinx.serialization — JetBrains (Apache-2.0)",
     .url = OWL_SERIALIZATION_URL,
     .licence = "apache-2.0"},
    {.text = "Jackson — FasterXML (Apache-2.0)",
     .url = OWL_JACKSON_URL,
     .licence = "apache-2.0"},
    {.text = "Shizuku API — RikkaW (MIT)",
     .url = OWL_SHIZUKU_SOURCE_URL,
     .licence = "shizuku-api"},
});

constexpr auto kOwners = std::to_array<Line>({
    {.text = "Google — Android, the Android SDK and NDK, GoogleTest, "
             "AddressSanitizer, Material Design, WebP",
     .url = OWL_GOOGLE_OPEN_URL},
    {.text = "Microsoft — GitHub, vcpkg, Visual Studio Code, TypeScript, "
             "Windows Media Video (WMV)",
     .url = OWL_MICROSOFT_OPEN_URL},
    {.text = "LLVM Project — LLVM, Clang, clangd, clang-tools, compiler-rt, "
             "the SPIR-V compiler",
     .url = OWL_LLVM_URL},
    {.text = "The Qt Company — Qt, QML", .url = OWL_QT_URL},
    {.text = "Oracle — Java, JavaScript", .url = OWL_JAVA_URL},
    {.text = "Kotlin Foundation and JetBrains — Kotlin",
     .url = OWL_KOTLIN_FOUNDATION_URL},
    {.text = "Python Software Foundation — Python, by Guido van Rossum",
     .url = OWL_PYTHON_URL},
    {.text = "ISO/IEC — C, by Dennis Ritchie, and C++, by Bjarne Stroustrup",
     .url = OWL_ISOCPP_URL},
    {.text = "The Khronos Group — OpenGL ES, Vulkan, SPIR-V, KTX",
     .url = OWL_KHRONOS_URL},
    {.text = "LunarG — the Vulkan SDK", .url = OWL_LUNARG_URL},
    {.text = "Linus Torvalds — Linux, Git", .url = OWL_LINUX_URL},
    {.text = "GNU Project and Free Software Foundation — GNU, GCC",
     .url = OWL_GNU_URL},
    {.text = "mingw-w64 — MinGW-w64", .url = OWL_MINGW_URL},
    {.text = "X.Org Foundation — X11", .url = OWL_XORG_URL},
    {.text = "freedesktop.org — Wayland, by Kristian Høgsberg",
     .url = OWL_WAYLAND_URL},
    {.text = "KDE e.V. — KDE", .url = OWL_KDE_URL},
    {.text = "GNOME Foundation — GNOME", .url = OWL_GNOME_URL},
    {.text = "FFmpeg project — FFmpeg, by Fabrice Bellard",
     .url = OWL_FFMPEG_URL},
    {.text = "VideoLAN — VLC, dav1d", .url = OWL_VIDEOLAN_URL},
    {.text = "mpv project — mpv", .url = OWL_MPV_URL},
    {.text = "Niklas Haas — libplacebo", .url = OWL_LIBPLACEBO_URL},
    {.text = "Alliance for Open Media — AV1, AVIF", .url = OWL_AOMEDIA_URL},
    {.text = "Xiph.Org Foundation — Opus, Ogg, Vorbis, FLAC",
     .url = OWL_XIPH_URL},
    {.text = "Arm — the Arm architecture, NEON, ASTC", .url = OWL_ARM_URL},
    {.text = "Kitware — CMake", .url = OWL_KITWARE_URL},
    {.text = "Ninja, by Evan Martin", .url = OWL_NINJA_URL},
    {.text = "ccache, by Andrew Tridgell and Joel Rosdahl",
     .url = OWL_CCACHE_URL},
    {.text = "NASM", .url = OWL_NASM_URL},
    {.text = "Gradle, Inc. — Gradle", .url = OWL_GRADLE_URL},
    {.text = "The Apache Software Foundation — Apache Maven",
     .url = OWL_MAVEN_URL},
    {.text = "Sonatype — Maven Central", .url = OWL_MAVEN_CENTRAL_URL},
    {.text = "Python Software Foundation — PyPI", .url = OWL_PYPI_URL},
    {.text = "Python Packaging Authority — pip", .url = OWL_PIP_URL},
    {.text = "OpenJS Foundation — Node.js", .url = OWL_NODE_URL},
    {.text = "Dimitri van Heesch — Doxygen", .url = OWL_DOXYGEN_URL},
    {.text = "Mesa project — Mesa", .url = OWL_MESA_URL},
    {.text = "Termux", .url = OWL_TERMUX_URL},
    {.text = "Fedora Project and Red Hat — Fedora", .url = OWL_FEDORA_URL},
    {.text = "Canonical — Ubuntu", .url = OWL_UBUNTU_URL},
    {.text = "Anthropic — Claude", .url = OWL_ANTHROPIC_URL},
});

QList<Credit> creditsOf(std::span<const Line> lines) {
  QList<Credit> credits;
  credits.reserve(std::ssize(lines));
  for (const Line& line : lines) {
    credits.append({.text = QString::fromUtf8(line.text),
                    .url = QString::fromUtf8(line.url),
                    .licence = QString::fromUtf8(line.licence)});
  }
  return credits;
}

/** A file of cmake/credits.cmake's; empty when it isn't there. */
QString builtIn(const QString& name) {
  QFile file(QStringLiteral(OWL_CREDITS_FOLDER) + name);
  return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll())
                                        : QString();
}

}  // namespace

QList<Library> librariesOf(const QString& table) {
  constexpr qsizetype kFields = 4;
  QList<Library> libraries;
  const QStringList lines = table.split(u'\n', Qt::SkipEmptyParts);
  for (const QString& line : lines) {
    const QStringList fields = line.split(u'\t');
    if (fields.size() != kFields || fields.at(0).isEmpty()) continue;
    libraries.append({.name = fields.at(0),
                      .version = fields.at(1),
                      .licence = fields.at(2),
                      .url = fields.at(3)});
  }
  return libraries;
}

QList<Credit> Credits::app() { return creditsOf(kApp); }

QList<Credit> Credits::icons() { return creditsOf(kIcons); }

QList<Credit> Credits::sounds() { return creditsOf(kSounds); }

QList<Credit> Credits::programs() { return creditsOf(kPrograms); }

QList<Credit> Credits::owners() { return creditsOf(kOwners); }

QList<Library> Credits::built() {
  return librariesOf(builtIn(QStringLiteral("libraries.tsv")));
}

QList<Credit> Credits::libraries() {
  QList<Credit> credits;
  const QList<Library> all = built();
  for (const Library& library : all) {
    QString text = library.name + u' ' + library.version;
    if (!library.licence.isEmpty()) {
      text += QStringLiteral(" (%1)").arg(library.licence);
    }
    credits.append({.text = text, .url = library.url, .licence = library.name});
  }
  return credits;
}

QString Credits::notice(const QString& licence) {
  if (licence.isEmpty()) return {};
  return builtIn(QStringLiteral("licences/%1.txt").arg(licence));
}

}  // namespace owl::presentation::ui

#include "moc_credits.cpp"  // IWYU pragma: keep
