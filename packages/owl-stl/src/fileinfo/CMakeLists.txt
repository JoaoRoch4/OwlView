# owl-stl::fileinfo: what a file holds (stl::fileinfo), read by FFmpeg,
# TagLib and Exiv2, for the info windows of the OwlView and of other apps. A
# static library apart from the headers-only owl-stl::owl-stl, made only with
# OWL_STL_FILEINFO (the package's CMakeLists.txt).
#
# Each library has its option and its macro, always 0 or 1 ($<BOOL:…>) and
# PUBLIC, so the consumer's code can static_assert on them. One switched off
# gives std::nullopt for all it reads, and a warning here: off by mistake, a
# video would look like a file without metadata (the user, 2026-12-08: "uma
# verificação e aviso caso não estejam"). One switched on and not found stops
# the configure (REQUIRED): never off quietly. The libraries' headers stay
# inside this target (PRIVATE, SYSTEM): the public headers keep their types
# out.
#
# find_package(... GLOBAL): the libraries are PRIVATE, but a static library
# hands them to its consumer's link, in another directory, where an imported
# target made here must be seen.
cmake_minimum_required(VERSION 3.24)

add_library(owl-stl-fileinfo STATIC
    libraries.cpp
    present.cpp
    classify.cpp
    file.cpp
    fileinfowindowmodel.cpp
    video/videoinfowindowmodel.cpp
    # The one tag reader (stl/fileinfo/tags.h), and a GIF's XMP extension,
    # which no library reads; its TagLib and Exiv2 parts come below.
    tags.cpp
    image/gifxmp.h
    image/gifxmp.cpp
)

# A command-line dump of what the readers find, to check them on real files
# (owl-fileinfo-dump <file>); only with OWL_STL_FILEINFO_TOOLS.
if(OWL_STL_FILEINFO_TOOLS)
    add_executable(owl-fileinfo-dump ../../tools/fileinfo-dump.cpp)
    target_link_libraries(owl-fileinfo-dump PRIVATE owl-stl-fileinfo)
endif()
add_library(owl-stl::fileinfo ALIAS owl-stl-fileinfo)

# The public headers are the package's (include/stl/fileinfo/).
target_link_libraries(owl-stl-fileinfo PUBLIC owl-stl::owl-stl)
target_compile_features(owl-stl-fileinfo PUBLIC cxx_std_23)
target_compile_definitions(owl-stl-fileinfo PUBLIC
    OWL_STL_FFMPEG=$<BOOL:${OWL_STL_FFMPEG}>
    OWL_STL_TAGLIB=$<BOOL:${OWL_STL_TAGLIB}>
    OWL_STL_EXIV2=$<BOOL:${OWL_STL_EXIV2}>)

# The user's flags for this code (PROMPT_CLAUDE_CODE.md), and -Werror=undef:
# a misspelt #if OWL_STL_FFMEPG stops the build instead of dropping its block.
set(owl_stl_fileinfo_warnings
    -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wold-style-cast
    -Wnon-virtual-dtor -Werror=undef)
target_compile_options(owl-stl-fileinfo PRIVATE
    "$<$<CXX_COMPILER_ID:Clang,AppleClang,GNU>:${owl_stl_fileinfo_warnings}>")

if(OWL_STL_FFMPEG)
    # By pkg-config, and only the three parts this reads with: vcpkg's
    # FindFFMPEG links the dependencies of every part built, and avdevice's
    # Android camera wants camera2ndk, which only Android's /system has (the
    # configure failed on Termux, 2026-12-08). vcpkg's .pc files list a
    # static build's own dependencies (vpx, opus...) in Libs:, and the same
    # call finds a system's FFmpeg (a terminal on Fedora). At least FFmpeg
    # 6.1 (codecpar->coded_side_data): avformat 60.16, avcodec 60.31, avutil
    # 58.29.
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(owl_stl_libav REQUIRED IMPORTED_TARGET GLOBAL
        libavformat>=60.16 libavcodec>=60.31 libavutil>=58.29)
    target_link_libraries(owl-stl-fileinfo PRIVATE PkgConfig::owl_stl_libav)
    # The wrapper (ffmpeg/, private) and the readers that need FFmpeg.
    target_sources(owl-stl-fileinfo PRIVATE
        ffmpeg/avinput.h
        ffmpeg/avinput.cpp
        video/videoprobe.cpp
    )
else()
    # Without FFmpeg the readers still link, and find nothing.
    target_sources(owl-stl-fileinfo PRIVATE video/videonone.cpp)
    message(WARNING "owl-stl::fileinfo: OWL_STL_FFMPEG is OFF: the container, "
        "the streams, codecs, colour and HDR never show, as if no file had them")
endif()

if(OWL_STL_TAGLIB)
    if(NOT TARGET TagLib::tag)
        find_package(taglib CONFIG REQUIRED GLOBAL)
    endif()
    target_link_libraries(owl-stl-fileinfo PRIVATE TagLib::tag)
    # The wrapper (taglib/, private): a file's properties, for the tags.
    target_sources(owl-stl-fileinfo PRIVATE
        taglib/properties.h
        taglib/properties.cpp
    )
else()
    message(WARNING "owl-stl::fileinfo: OWL_STL_TAGLIB is OFF: audio and MP4 "
        "tags, covers and lyrics never show, nor the tags an MP4 or a Matroska "
        "keeps, as if no file had them")
endif()

if(OWL_STL_EXIV2)
    if(NOT TARGET Exiv2::exiv2lib)
        find_package(exiv2 CONFIG REQUIRED GLOBAL)
    endif()
    target_link_libraries(owl-stl-fileinfo PRIVATE Exiv2::exiv2lib)
    # The wrapper (exiv2/, private): XMP inside a picture, or a packet.
    target_sources(owl-stl-fileinfo PRIVATE
        exiv2/xmp.h
        exiv2/xmp.cpp
    )
else()
    message(WARNING "owl-stl::fileinfo: OWL_STL_EXIV2 is OFF: EXIF, IPTC and "
        "XMP (camera, GPS, rating, tags) never show, as if no file had them")
endif()
