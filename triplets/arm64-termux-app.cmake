# The termux presets' target triplet (2026-12-11): arm64-termux, plus the
# symbols by hand, as a PC build would have them but in a configuration of
# its own (the user: "na versão do termux você trata como se fosse uma build
# de PC mesmo normal mas ainda com as configurações separadas").
# arm64-termux.cmake itself stays a byte-for-byte copy of Termux's
# ~/vcpkg-triplets and maestro's triplets/ (the same ABI hashes, one binary
# cache) and the APK build's host triplet: changing it would rebuild the host
# tools and split that cache. Keep the lines above the symbols' in step with
# arm64-termux.cmake.
set(VCPKG_TARGET_ARCHITECTURE arm64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_CMAKE_SYSTEM_NAME Linux)
set(VCPKG_CHAINLOAD_TOOLCHAIN_FILE "${CMAKE_CURRENT_LIST_DIR}/termux-toolchain.cmake")
set(X_VCPKG_RPATH_KEEP_SYSTEM_PATHS ON)
if(PORT STREQUAL "libgit2")
  list(APPEND VCPKG_CMAKE_CONFIGURE_OPTIONS -DGIT_QSORT_GNU=OFF
       -DGIT_QSORT_BSD=OFF)
endif()

# Symbols by hand ("debug preserva, release estripa"): the Debug libraries at
# -O1 with full debug info, which termux-debug's link takes in and keeps. The
# Release ones as arm64-termux builds them; a Release link of the app strips
# everything (CMakeLists.txt). As configure options, not VCPKG_C_FLAGS_DEBUG:
# only vcpkg's own toolchains read those, and termux-toolchain.cmake, the
# chainload, doesn't. The meson and make ports (libvpx, openh264, FFmpeg)
# take their flags from vcpkg_cmake_get_vars, a CMake configure that gets
# these options too.
list(APPEND VCPKG_CMAKE_CONFIGURE_OPTIONS_DEBUG
     "-DCMAKE_C_FLAGS_DEBUG=-O1 -g" "-DCMAKE_CXX_FLAGS_DEBUG=-O1 -g")
