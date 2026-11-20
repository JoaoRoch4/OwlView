// SPDX-License-Identifier: BSD-3-Clause

// The FFmpeg headers the app's own sources include (SoftFrames), for the
// app's precompiled header (CMakeLists.txt, Android only): C headers with no
// extern "C" of their own, so not in target_precompile_headers' list
// directly. Third-party only, as the rest of the PCH: a project header here
// would rebuild every source at each edit.
#pragma once

// Each header is there for the PCH, not for this file.
// IWYU pragma: begin_exports

extern "C" {
#include <libavutil/display.h>
#include <libswscale/swscale.h>
}
// IWYU pragma: end_exports
