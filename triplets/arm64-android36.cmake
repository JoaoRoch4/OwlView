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

# FFmpeg as shared libraries (2026-10-20): they take the place of the ones Qt
# Multimedia ships (QT_ANDROID_EXTRA_LIBS in CMakeLists.txt), with the same
# names and ABI, and their own dependencies (dav1d, libvpx, libxml2, OpenSSL)
# built in statically. Release only: the app never loads a debug FFmpeg.
if(PORT STREQUAL "ffmpeg")
    set(VCPKG_LIBRARY_LINKAGE dynamic)
    set(VCPKG_BUILD_TYPE release)
endif()
