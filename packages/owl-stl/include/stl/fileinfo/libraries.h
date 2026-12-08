// SPDX-License-Identifier: BSD-3-Clause

// stl::fileinfo: what a file holds, read by FFmpeg, TagLib and Exiv2, for the
// info windows of the OwlView and of other apps (the user, 2026-12-08: "faz
// na owl-stl para ser útil em outros apps no futuro, tipo o terminal e editor
// de texto e IDE"). Target owl-stl::fileinfo. Each library is switched on by
// its macro, always 0 or 1 (CMake's OWL_STL_FFMPEG, OWL_STL_TAGLIB and
// OWL_STL_EXIV2); one switched off gives std::nullopt for all it reads.

#ifndef STL_FILEINFO_LIBRARIES_H
#define STL_FILEINFO_LIBRARIES_H

namespace stl::fileinfo {

/** Which of the three libraries a build reads files with. */
struct Libraries {
  bool ffmpeg = false; /**< The container, streams, codecs, colour, HDR. */
  bool taglib = false; /**< Audio and MP4 tags, covers, lyrics. */
  bool exiv2 = false;  /**< EXIF, IPTC and XMP: camera, GPS, rating, tags. */
  /**
   * Exiv2 reads BMFF files too: HEIF and HEIC (a phone's photos), AVIF,
   * Canon's CR3 and JPEG XL in a box. Only with Exiv2 built with it
   * (EXV_ENABLE_BMFF, vcpkg's feature bmff); without it they look like
   * pictures without metadata.
   */
  bool heif = false;

  /** All three on, as the OwlView needs them. */
  constexpr bool all() const { return ffmpeg && taglib && exiv2; }

  friend constexpr bool operator==(const Libraries&,
                                   const Libraries&) = default;
};

/**
 * The libraries owl-stl::fileinfo was compiled with, for an app's log or its
 * check at startup. One switched off makes its fields vanish, which looks
 * like a file without them.
 */
Libraries enabledLibraries();

}  // namespace stl::fileinfo

#endif  // STL_FILEINFO_LIBRARIES_H
