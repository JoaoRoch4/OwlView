# owl_add_owl(): the user's stl (JoaoRoch4/owl-stl) for the app (CMakeLists.txt)
# and the tests (tests/CMakeLists.txt), compiled from its source into .a files
# and imported, never through vcpkg (the user, 2026-12-22: "passa o owlview
# pra stl 0.22.0 e por arquivo e nao por vcpkg"; until then owl::owl,
# owl::fileinfo and owl::serial came from the overlay port ports/owl):
# owl::owl (log, async, HDelegate, HTalk), owl::fileinfo (what the one info
# window reads), owl::serial (the app's files in MessagePack), owl::qt-core,
# owl::qt-image, owl::qt-log and owl::qt-async (its Qt part, with this app's moc), owl::image,
# owl::texture and owl::gl. Everything else about the library is in owl-stl's
# own CLAUDE.md. The libraries it links are the ones of the app's vcpkg
# manifests.
#
# To move the app to another commit of owl-stl, change these two lines. To try
# a change of it before it is pushed:
#   -DFETCHCONTENT_SOURCE_DIR_OWLSTL=$HOME/projects/owl-stl
set(OWL_STL_COMMIT 1a2be028b904187cef95b7932adc7b282abacfb6)
set(OWL_STL_VERSION 0.25.0)

# In the OwlView FFmpeg, TagLib and Exiv2 are all a must (the user,
# 2026-12-08: "no app owlview todas devem estar ligadas", "uma verificação e
# aviso caso não estejam"): one switched off would make its fields vanish and
# the file look like one without them, so the configure stops, saying which.
# The C++ checks them again (static_assert on the OWL_* macros, and
# owl::fileinfo::enabledLibraries() in a test).
function(owl_add_owl)
    owl_find_packages()
    owl_import_ownlibs()
    # Its macros are always 0 or 1, and travel with the target.
    get_target_property(owl_defs owl::fileinfo
        INTERFACE_COMPILE_DEFINITIONS)
    foreach(lib IN ITEMS FFMPEG TAGLIB EXIV2)
        if(NOT "OWL_${lib}=1" IN_LIST owl_defs)
            message(FATAL_ERROR "owl::fileinfo was built without "
                "OWL_${lib}, but the OwlView reads every file with FFmpeg, "
                "TagLib and Exiv2: see cmake/ownlibs/CMakeLists.txt")
        endif()
    endforeach()
    # HEIC, AVIF and CR3 are BMFF files, which Exiv2 reads only when built
    # with it (vcpkg's exiv2 feature bmff; the user, 2026-12-08: "adiciona o
    # port"): without it a phone's HEIC photo shows no camera, GPS or tags,
    # the same silent gap as a library switched off. exv_conf.h says how the
    # Exiv2 found was built.
    get_target_property(exiv2_includes Exiv2::exiv2lib
        INTERFACE_INCLUDE_DIRECTORIES)
    find_file(owl_exv_conf exiv2/exv_conf.h PATHS ${exiv2_includes}
        NO_DEFAULT_PATH NO_CACHE)
    if(NOT owl_exv_conf)
        message(WARNING "couldn't find Exiv2's exv_conf.h to check that it "
            "reads BMFF files (HEIC, AVIF, CR3); tst_fileinfolibraries checks it")
    else()
        file(STRINGS ${owl_exv_conf} bmff REGEX "^#define EXV_ENABLE_BMFF")
        if(NOT bmff)
            message(FATAL_ERROR "Exiv2 (${owl_exv_conf}) was built without "
                "BMFF: HEIC, AVIF and CR3 would show no metadata. Ask vcpkg for "
                "exiv2's feature bmff (vcpkg.json, tests/vcpkg.json)")
        endif()
    endif()
endfunction()

# owl_find_packages(): the libraries owl-stl's .a files link and leave for the
# app's link to bring, under the names their export carries. A macro: some of
# these packages leave variables their targets need.
macro(owl_find_packages)
    # owl::fileinfo's FFmpeg, by pkg-config and only the three parts it reads
    # with (owl-stl's src/fileinfo/CMakeLists.txt says why).
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(owl_libav REQUIRED IMPORTED_TARGET GLOBAL
        libavformat>=60.16 libavcodec>=60.31 libavutil>=58.29)
    if(NOT TARGET TagLib::tag)
        find_package(taglib CONFIG REQUIRED)
    endif()
    if(NOT TARGET Exiv2::exiv2lib)
        find_package(exiv2 CONFIG REQUIRED)
    endif()
    if(NOT TARGET reflectcpp::reflectcpp)
        find_package(reflectcpp CONFIG REQUIRED)
    endif()
    find_package(JPEG REQUIRED)
    find_package(PNG REQUIRED)
    find_package(GIF REQUIRED)
    find_package(WebP CONFIG REQUIRED)
    find_package(libavif CONFIG REQUIRED)
    find_package(libraw CONFIG REQUIRED)
    find_package(lunasvg CONFIG REQUIRED)
    find_package(Ktx CONFIG REQUIRED)
    # libEGL, for the ASTC encoder's own context (GpuAstc): owl::gl links
    # no GL library, and the encoder makes its context apart from Qt's. Here,
    # where the app and the tests look too, not only cmake/ownlibs.
    find_library(OWL_EGL_LIBRARY EGL REQUIRED)
endmacro()

# owl_import_ownlibs(): owl-stl's and the vkl's libraries, compiled by a
# project of their own (cmake/ownlibs) into build/ownlibs/<this build dir's
# name>/ and imported as .a files (the user, 2026-12-22: "a STL e o VKL
# compilarem por conta própria e deixarem uma biblioteca .a"). Beside the
# build dir, not in it: a clean build (the maestro's -c) keeps them. They are
# made at the configure, and only when what goes into them changed (the key
# below); another key starts that folder over. One folder per build dir: each
# has flags of its own, and libjxl's folder in its vcpkg_installed is named
# in the libraries' link.
function(owl_import_ownlibs)
    set(files ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/owl.cmake
        ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/ownlibs/CMakeLists.txt)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${files})
    cmake_path(GET CMAKE_BINARY_DIR FILENAME name)
    cmake_path(GET CMAKE_BINARY_DIR PARENT_PATH beside)
    set(dir ${beside}/ownlibs/${name})

    # The cache variables that shape the compile, handed on as they are.
    set(settings "")
    set(local_source OFF)
    get_cmake_property(cached CACHE_VARIABLES)
    list(SORT cached)
    foreach(var IN LISTS cached)
        if(var MATCHES "^(CMAKE_(TOOLCHAIN_FILE|BUILD_TYPE|SYSTEM_NAME|PREFIX_PATH|FIND_ROOT_PATH|MAKE_PROGRAM|INTERPROCEDURAL_OPTIMIZATION|POSITION_INDEPENDENT_CODE|CXX_SCAN_FOR_MODULES|(C|CXX)_(COMPILER|COMPILER_LAUNCHER|FLAGS.*))|ANDROID_.*|QT_(HOST_PATH.*|DIR)|Qt6_DIR|VCPKG_(CHAINLOAD_TOOLCHAIN_FILE|TARGET_TRIPLET|HOST_TRIPLET|INSTALLED_DIR)|FETCHCONTENT_SOURCE_DIR_.+)$")
            set(value "$CACHE{${var}}")
            if(value STREQUAL "")
                continue()
            endif()
            string(APPEND settings "set(${var} [==[${value}]==] CACHE STRING \"\")\n")
            if(var MATCHES "^FETCHCONTENT_SOURCE_DIR_")
                set(local_source ON)
            endif()
        endif()
    endforeach()
    # vcpkg already installed the app's manifest: only its folder is read.
    string(APPEND settings "set(VCPKG_MANIFEST_MODE OFF CACHE BOOL \"\")\n")

    # The key: those settings, the compiler and Qt behind them, the commit (in
    # this file) and the libraries whose headers they read.
    set(key "${settings}\n${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}\nQt ${Qt6_VERSION}\n")
    foreach(port IN ITEMS libjpeg-turbo libpng giflib libwebp libavif libraw
            libjxl lunasvg ktx ffmpeg taglib exiv2 reflectcpp msgpack-c)
        list(APPEND files
            ${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/${port}/vcpkg_abi_info.txt)
    endforeach()
    foreach(file IN LISTS files)
        if(EXISTS "${file}")
            file(SHA256 "${file}" hash)
            string(APPEND key "${hash}\n")
        endif()
    endforeach()
    set(made "")
    if(EXISTS ${dir}/key.txt AND EXISTS ${dir}/ownlibs.cmake)
        file(READ ${dir}/key.txt made)
    endif()

    if(NOT made STREQUAL key)
        message(STATUS "owl-stl and vkl: compiling their .a files in ${dir}")
        file(REMOVE_RECURSE ${dir})
    endif()
    # A local owl-stl (FETCHCONTENT_SOURCE_DIR_*) may change at any time:
    # its ninja looks at each configure.
    if(NOT made STREQUAL key OR local_source)
        file(WRITE ${dir}/settings.cmake "${settings}")
        # As few jobs as the phone's memory takes, unless told otherwise.
        set(jobs 3)
        if(DEFINED ENV{CMAKE_BUILD_PARALLEL_LEVEL})
            set(jobs $ENV{CMAKE_BUILD_PARALLEL_LEVEL})
        endif()
        execute_process(
            COMMAND ${CMAKE_COMMAND} -G Ninja -C ${dir}/settings.cmake
                -S ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/ownlibs -B ${dir}
            COMMAND_ERROR_IS_FATAL ANY)
        execute_process(
            COMMAND ${CMAKE_COMMAND} --build ${dir} --target ownlibs -j ${jobs}
            COMMAND_ERROR_IS_FATAL ANY)
        # Last: a build that stopped halfway has no key.
        file(WRITE ${dir}/key.txt "${key}")
    else()
        message(STATUS "owl-stl and vkl: ${dir} (their .a files, unchanged)")
    endif()
    include(${dir}/ownlibs.cmake)
    foreach(lib IN ITEMS owl fileinfo serial qt-core qt-image qt-log qt-async image
            texture gl)
        add_library(owl::${lib} ALIAS ownlibs::${lib})
    endforeach()
endfunction()

# owl_stl_source(<var>): where FetchContent gets OWL_STL_COMMIT. The checkout
# beside this project, when it has the commit (no network), as a tar by `git
# archive`; else GitHub. Never a clone of that checkout: git refuses to clone
# a local repository with a symlink among its objects, which is how proot
# (link2symlink) leaves each one a git in the container writes ("symlink
# exists, refusing to clone with --local"; the phone's build stopped there on
# 2026-12-22). The archive also finds a commit no local branch has.
function(owl_stl_source var)
    cmake_path(SET beside NORMALIZE
        "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../../owl-stl")
    if(EXISTS ${beside}/.git)
        find_package(Git REQUIRED)
        set(tar ${CMAKE_BINARY_DIR}/owl-stl-${OWL_STL_COMMIT}.tar)
        execute_process(
            COMMAND ${GIT_EXECUTABLE} -C ${beside} archive --format=tar
                -o ${tar} ${OWL_STL_COMMIT}
            RESULT_VARIABLE failed OUTPUT_QUIET ERROR_VARIABLE why)
        if(failed EQUAL 0)
            message(STATUS "owl-stl ${OWL_STL_VERSION} from ${beside}")
            set(${var} URL ${tar} DOWNLOAD_EXTRACT_TIMESTAMP ON PARENT_SCOPE)
            return()
        endif()
        string(STRIP "${why}" why)
        message(STATUS "owl-stl: not from ${beside} (${why})")
    endif()
    message(STATUS "owl-stl ${OWL_STL_VERSION} from GitHub")
    set(${var} GIT_REPOSITORY https://github.com/JoaoRoch4/owl-stl.git
        GIT_TAG ${OWL_STL_COMMIT} PARENT_SCOPE)
endfunction()

# owl_add_source(): owl-stl's targets from its source, at OWL_STL_COMMIT; runs
# in cmake/ownlibs only. owl::vk (Vulkan) and the shader compilers stay off:
# the player draws with GLES on Android (the user, 2026-12-18: "esse vai ser o
# primeiro uso prático do VKG").
function(owl_add_source)
    foreach(part IN ITEMS FILEINFO FFMPEG TAGLIB EXIV2 SERIAL QT IMAGE TEXTURE
            VKL GL)
        set(OWL_${part} ON CACHE BOOL "owl-stl, for the app" FORCE)
    endforeach()
    foreach(part IN ITEMS FILEINFO_TOOLS TERM VK VKC)
        set(OWL_${part} OFF CACHE BOOL "owl-stl: not in the app" FORCE)
    endforeach()
    owl_stl_source(source)
    include(FetchContent)
    # EXCLUDE_FROM_ALL: only what the app links is built.
    FetchContent_Declare(owlstl ${source} EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(owlstl)
    get_target_property(version owl::qt-core OWL_VERSION)
    if(NOT version VERSION_EQUAL OWL_STL_VERSION)
        message(FATAL_ERROR "owl-stl is ${version}, but cmake/owl.cmake says "
            "${OWL_STL_VERSION}: OWL_STL_COMMIT and OWL_STL_VERSION must name "
            "the same release")
    endif()
endfunction()
