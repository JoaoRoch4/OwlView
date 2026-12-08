# Real media from FFmpeg's FATE suite (https://fate-suite.ffmpeg.org, the
# files FFmpeg's own tests read), for what FFmpeg's command line can't make:
# HDR10 with a mastering display and light levels, Dolby Vision profiles 7
# and 8.1, a display matrix and a 360° video. Downloaded at configure time
# into the build folder and checked by SHA-256, never committed (each file's
# licence is its author's). A test whose file the download did not get
# skips (QSKIP), so a configure without network still builds.
#
# owl_fetch_fate_samples(<dir>): each sample at <dir>/<path>, kept between
# configures while its hash still matches.

set(OWL_FATE_SAMPLES
    "mkv/hdr10tags-both.mkv" a136317f7151436a4e25b3c4a9f78d0d378adde3283c81232cfdaf657f9b1a9b
    "mkv/dovi-p7-hvce.mkv" 3287bac8deade11e1c57bd65b9c7c8750a1e38e286666cbb4fa39eac264875df
    "mov/dovi-p81.mp4" 3313278f3dc49b0b3680ec7c3d72622ec0a770faff9721c5842aaf899d5471c5
    "mov/displaymatrix.mov" 02ad3fcdc28a1c8d9d81384829f60c5c28cd23a5a8570cbb56d0f90647ba92b4
    "mkv/spherical.mkv" 91d0895da47b0e74ac4956ef038af3036e5e163edca55e3279c4817fe0999b98
)

function(owl_fetch_fate_samples dir)
    list(LENGTH OWL_FATE_SAMPLES count)
    math(EXPR last "${count} - 1")
    foreach(i RANGE 0 ${last} 2)
        math(EXPR next "${i} + 1")
        list(GET OWL_FATE_SAMPLES ${i} path)
        list(GET OWL_FATE_SAMPLES ${next} want)
        set(file "${dir}/${path}")
        if(EXISTS "${file}")
            file(SHA256 "${file}" have)
            if(have STREQUAL want)
                continue()
            endif()
        endif()
        # No EXPECTED_HASH: a failed download would stop the configure; the
        # hash is checked below and a bad file removed instead.
        file(DOWNLOAD "https://fate-suite.ffmpeg.org/${path}" "${file}"
            TIMEOUT 60 TLS_VERIFY ON STATUS status)
        list(GET status 0 code)
        set(have "")
        if(code EQUAL 0 AND EXISTS "${file}")
            file(SHA256 "${file}" have)
        endif()
        if(NOT have STREQUAL want)
            file(REMOVE "${file}")
            message(WARNING "FATE sample ${path} not downloaded or changed "
                "(${status}): the tests that read it skip")
        endif()
    endforeach()
endfunction()
