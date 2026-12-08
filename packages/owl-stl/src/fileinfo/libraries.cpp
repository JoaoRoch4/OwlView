// SPDX-License-Identifier: BSD-3-Clause

#include "stl/fileinfo/libraries.h"

// The macros come from src/fileinfo/CMakeLists.txt, always 0 or 1: a build
// by other means must not read every library as off.
#if !defined(OWL_STL_FFMPEG) || !defined(OWL_STL_TAGLIB) || \
    !defined(OWL_STL_EXIV2)
#error \
    "owl-stl::fileinfo is built by its CMakeLists.txt, which defines OWL_STL_FFMPEG, OWL_STL_TAGLIB and OWL_STL_EXIV2 (0 or 1)"
#endif

namespace stl::fileinfo {

/**
 * Read from the macros this file was compiled with, not from the
 * consumer's: a prebuilt library (vcpkg's) says what it really holds.
 */
Libraries enabledLibraries() {
  return {
      .ffmpeg = OWL_STL_FFMPEG != 0,
      .taglib = OWL_STL_TAGLIB != 0,
      .exiv2 = OWL_STL_EXIV2 != 0,
  };
}

}  // namespace stl::fileinfo
