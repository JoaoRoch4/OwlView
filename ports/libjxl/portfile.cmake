# QtMediaPlayer's overlay of vcpkg's libjxl 0.12.0 (ports/CLAUDE.md): only the
# decoder, jxl_dec, and jxl_threads, which the qjxl plugin uses; no encoder,
# no jpegli, no cms, no tools. Installed as libjxl (headers and libjxl.pc),
# so pkg_check_modules(JXL libjxl libjxl_threads) finds it unchanged.
if(NOT VCPKG_LIBRARY_LINKAGE STREQUAL "static")
    message(FATAL_ERROR "This libjxl overlay installs static libraries only.")
endif()

vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO libjxl/libjxl
    REF "v${VERSION}"
    SHA512 71d45123e47588c8028c0e01a7820c7a18d98df05c29b5318ab6858eaff5f249879763907201ba19a93f817c6ef75c393c1974d2a0cc8e461c4e2709ca6fa45f
    HEAD_REF main
    PATCHES
        fix-dependencies.patch
        fix-jxl-static.diff
        fix-pkgconfig.diff
)

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        "-DJPEGXL_VERSION=${VERSION}"
        -DJPEGXL_FORCE_SYSTEM_HWY=ON
        -DJPEGXL_FORCE_SYSTEM_BROTLI=ON
        -DJPEGXL_FORCE_SYSTEM_LCMS2=ON
        -DJPEGXL_ENABLE_TOOLS=OFF
        -DJPEGXL_ENABLE_JPEGLI=OFF
        -DJPEGXL_ENABLE_BENCHMARK=OFF
        -DJPEGXL_ENABLE_DOXYGEN=OFF
        -DJPEGXL_ENABLE_EXAMPLES=OFF
        -DJPEGXL_ENABLE_FUZZERS=OFF
        -DJPEGXL_ENABLE_JNI=OFF
        -DJPEGXL_ENABLE_MANPAGES=OFF
        -DJPEGXL_ENABLE_OPENEXR=OFF
        -DJPEGXL_ENABLE_PLUGINS=OFF
        -DJPEGXL_ENABLE_SJPEG=OFF
        -DJPEGXL_ENABLE_SKCMS=OFF
        -DJPEGXL_ENABLE_TCMALLOC=OFF
        -DBUILD_TESTING=OFF
        -DCMAKE_FIND_PACKAGE_TARGETS_GLOBAL=ON
        -DJPEGXL_BUNDLE_LIBPNG=OFF
    MAYBE_UNUSED_VARIABLES
        JPEGXL_ENABLE_JPEGLI
)

# The decoder and the thread runner only: jxl_dec's objects are the whole
# decoder, without jxl's encoder half.
vcpkg_cmake_build(TARGET jxl_dec)
vcpkg_cmake_build(TARGET jxl_threads)

set(release "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-rel")
set(debug "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-dbg")

file(INSTALL "${SOURCE_PATH}/lib/include/jxl"
     DESTINATION "${CURRENT_PACKAGES_DIR}/include")
# The generated headers: jxl_export.h, jxl_threads_export.h, version.h.
file(INSTALL "${release}/lib/include/jxl"
     DESTINATION "${CURRENT_PACKAGES_DIR}/include")
vcpkg_replace_string("${CURRENT_PACKAGES_DIR}/include/jxl/jxl_export.h"
                     "ifdef JXL_STATIC_DEFINE" "if 1")
vcpkg_replace_string("${CURRENT_PACKAGES_DIR}/include/jxl/jxl_threads_export.h"
                     "ifdef JXL_THREADS_STATIC_DEFINE" "if 1")

foreach(config IN ITEMS release debug)
    if(config STREQUAL "release")
        set(build "${release}")
        set(prefix "${CURRENT_PACKAGES_DIR}")
        set(include "\${prefix}/include")
    else()
        if(DEFINED VCPKG_BUILD_TYPE)
            continue()
        endif()
        set(build "${debug}")
        set(prefix "${CURRENT_PACKAGES_DIR}/debug")
        set(include "\${prefix}/../include")
    endif()
    file(GLOB_RECURSE libraries
         "${build}/lib/${CMAKE_STATIC_LIBRARY_PREFIX}jxl_dec*${CMAKE_STATIC_LIBRARY_SUFFIX}"
         "${build}/lib/${CMAKE_STATIC_LIBRARY_PREFIX}jxl_threads*${CMAKE_STATIC_LIBRARY_SUFFIX}")
    if(NOT libraries)
        message(FATAL_ERROR "jxl_dec or jxl_threads not built in ${build}")
    endif()
    file(INSTALL ${libraries} DESTINATION "${prefix}/lib")
    file(WRITE "${prefix}/lib/pkgconfig/libjxl.pc"
"prefix=${prefix}
libdir=\${prefix}/lib
includedir=${include}

Name: libjxl
Description: JPEG XL decoder (jxl_dec; QtMediaPlayer's decoder-only overlay)
Version: ${VERSION}
Requires.private: libhwy libbrotlidec libbrotlicommon
Libs: -L\${libdir} -ljxl_dec
Libs.private: -lm
Cflags: -I\${includedir} -DJXL_STATIC_DEFINE
")
    file(WRITE "${prefix}/lib/pkgconfig/libjxl_threads.pc"
"prefix=${prefix}
libdir=\${prefix}/lib
includedir=${include}

Name: libjxl_threads
Description: JPEG XL multi-thread runner
Version: ${VERSION}
Requires.private: libjxl
Libs: -L\${libdir} -ljxl_threads
Cflags: -I\${includedir} -DJXL_THREADS_STATIC_DEFINE
")
endforeach()

vcpkg_fixup_pkgconfig()
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
