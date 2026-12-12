# vcpkg's arm64-android triplet at the app's minSdk, 36 (Android 16,
# "Baklava"; the user's choice on 2026-10-20: the app is for their phone and
# won't be published for a long time). vcpkg's own triplet builds for API 28.
# Needs NDK r30 or later: r29 stops at API 35.
set(VCPKG_TARGET_ARCHITECTURE arm64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_CMAKE_SYSTEM_NAME Android)
set(VCPKG_CMAKE_SYSTEM_VERSION 36)
set(VCPKG_MAKE_BUILD_TRIPLET "--host=aarch64-linux-android")
set(VCPKG_CMAKE_CONFIGURE_OPTIONS -DANDROID_ABI=arm64-v8a)

# Symbols by hand (the user, 2026-12-11: "debug preserva, release estripa";
# vcpkg does nothing with them by itself). The Debug libraries at -O1 with
# full debug info: these flags come after the NDK's -O0, and the last -O
# wins. Their DWARF sits inside each .a's objects (there is no PDB on
# Android), so the debug apps' link takes it in and Gradle keeps it in their
# APK (android/build.gradle.kts). The Release libraries keep the NDK's -g: a
# Release link of the app strips everything (CMakeLists.txt), and the
# .reldebug app, which links these same Release libraries, keeps their
# symbols.
set(VCPKG_C_FLAGS_DEBUG "-O1 -g")
set(VCPKG_CXX_FLAGS_DEBUG "-O1 -g")

# FFmpeg as shared libraries (2026-10-20): they take the place of the ones Qt
# Multimedia ships (QT_ANDROID_EXTRA_LIBS in CMakeLists.txt), with the same
# names and ABI, and their own dependencies (dav1d, libvpx, libxml2, OpenSSL)
# built in statically. Release only: the app never loads a debug FFmpeg.
if(PORT STREQUAL "ffmpeg")
    set(VCPKG_LIBRARY_LINKAGE dynamic)
    set(VCPKG_BUILD_TYPE release)
endif()
