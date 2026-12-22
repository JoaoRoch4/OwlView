# owl_add_owl(): the owl package (JoaoRoch4/owl-stl, its home since
# 2026-12-12: "o pacote também é aqui agora"), from vcpkg through the overlay
# port ports/owl with its feature fileinfo (vcpkg.json, tests/vcpkg.json),
# for the app (CMakeLists.txt) and the tests (tests/CMakeLists.txt): owl::owl
# (the ::owl headers), owl::fileinfo (what the one info window reads) and,
# with the feature serial, owl::serial (the app's files in MessagePack).
# Everything else about the library is in owl-stl's own CLAUDE.md.
#
# In the OwlView FFmpeg, TagLib and Exiv2 are all a must (the user,
# 2026-12-08: "no app owlview todas devem estar ligadas", "uma verificação e
# aviso caso não estejam"): one switched off would make its fields vanish and
# the file look like one without them, so the configure stops, saying which.
# The C++ checks them again (static_assert on the OWL_* macros, and
# owl::fileinfo::enabledLibraries() in a test).
#
# owl::qt-core (the user, 2026-12-14: "A owl-stl que ja existe", "Ja tem a
# pasta external/qt"): owl's Qt part, which never comes through vcpkg (moc
# must be this app's Qt), so cmake/ownlibs builds it from owl-stl's source, its
# folder src/external/qt, at the very commit of ports/owl's REF: one commit
# for both halves. To try an owl-stl change before it is pushed:
#   -DFETCHCONTENT_SOURCE_DIR_OWLQT=$HOME/projects/owl-stl
function(owl_add_owl)
    owl_find_packages()
    owl_import_ownlibs()
    if(NOT TARGET owl::fileinfo)
        message(FATAL_ERROR "vcpkg's owl came without owl::fileinfo: "
            "ask for owl's feature fileinfo (vcpkg.json, tests/vcpkg.json)")
    endif()
    if(NOT TARGET owl::serial)
        message(FATAL_ERROR "vcpkg's owl came without owl::serial: "
            "ask for owl's feature serial (vcpkg.json, tests/vcpkg.json)")
    endif()
    # The package's macros are always 0 or 1, and travel with the target.
    get_target_property(owl_defs owl::fileinfo
        INTERFACE_COMPILE_DEFINITIONS)
    foreach(lib IN ITEMS FFMPEG TAGLIB EXIV2)
        if(NOT "OWL_${lib}=1" IN_LIST owl_defs)
            message(FATAL_ERROR "owl::fileinfo was built without "
                "OWL_${lib}, but the OwlView reads every file with FFmpeg, "
                "TagLib and Exiv2: see ports/owl/portfile.cmake")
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

# owl_find_packages(): owl from vcpkg and the libraries owl::image and
# owl::texture link, which the .a files leave for the app's link to bring. A
# macro: some of these packages leave variables their targets need.
macro(owl_find_packages)
    find_package(owl CONFIG REQUIRED)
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
        ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/ownlibs/CMakeLists.txt
        ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../ports/owl/portfile.cmake)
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

    # The key: those settings, the compiler and Qt behind them, the commit
    # (ports/owl's REF, in files) and the libraries whose headers they read.
    set(key "${settings}\n${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}\nQt ${Qt6_VERSION}\n")
    foreach(port IN ITEMS libjpeg-turbo libpng giflib libwebp libavif libraw
            libjxl lunasvg ktx)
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
    foreach(lib IN ITEMS qt-core qt-image image texture gl)
        add_library(owl::${lib} ALIAS ownlibs::${lib})
    endforeach()
endfunction()

# The three functions below run in cmake/ownlibs only.
#
# owl_add_owl_qt(): owl::qt-core from owl-stl's source (see above), at
# find_package(owl)'s version, which it checks.
function(owl_add_owl_qt)
    # The REF, read from the port itself: nothing to keep in step by hand.
    file(STRINGS ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../ports/owl/portfile.cmake
        owl_ref_line REGEX "^[ \t]*REF [0-9a-f]+")
    string(REGEX MATCH "[0-9a-f]+$" owl_ref "${owl_ref_line}")
    if(NOT owl_ref)
        message(FATAL_ERROR "no REF in ports/owl/portfile.cmake")
    endif()
    include(FetchContent)
    FetchContent_Declare(owlqt
        GIT_REPOSITORY https://github.com/JoaoRoch4/owl-stl.git
        GIT_TAG ${owl_ref}
        SOURCE_SUBDIR src/external/qt)
    FetchContent_MakeAvailable(owlqt)
    # Two copies of owl's headers are on the include path now (vcpkg's and
    # this one): they must be the same release, or the ODR breaks quietly.
    # owl::qt-image (the image viewer, the user, 2026-12-15: "coloca ele na
    # STL e só chama pelo código do app") comes from the same folder.
    foreach(owl_qt_target IN ITEMS owl::qt-core owl::qt-image)
        get_target_property(owl_qt_version ${owl_qt_target} OWL_VERSION)
        if(NOT owl_qt_version VERSION_EQUAL owl_VERSION)
            message(FATAL_ERROR "owl from vcpkg is ${owl_VERSION}, but "
                "owl-stl's src/external/qt (${owl_qt_target}) is "
                "${owl_qt_version}: ports/owl's REF and vcpkg.json must name "
                "the same commit and version")
        endif()
    endforeach()
endfunction()

# owl_add_owl_image(): owl::image, the pictures decoded by each format's own
# library compiled with SIMD, no Qt (the user, 2026-12-15: "o código que
# depende de lib png, lib jpeg, libxml, você deixa na STL", "não usa os
# decodificadores do Qt, usa os externos com SIMD de compilação"). Like
# owl::qt-core it comes from owl-stl's source (its folder src/image) at the
# port's REF, and the libraries come from this app's vcpkg manifests, so the
# triplet's flags and SIMD reach them. To try an owl-stl change first:
#   -DFETCHCONTENT_SOURCE_DIR_OWLIMAGE=$HOME/projects/owl-stl
function(owl_add_owl_image)
    file(STRINGS ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../ports/owl/portfile.cmake
        owl_ref_line REGEX "^[ \t]*REF [0-9a-f]+")
    string(REGEX MATCH "[0-9a-f]+$" owl_ref "${owl_ref_line}")
    include(FetchContent)
    FetchContent_Declare(owlimage
        GIT_REPOSITORY https://github.com/JoaoRoch4/owl-stl.git
        GIT_TAG ${owl_ref}
        SOURCE_SUBDIR src/image)
    FetchContent_MakeAvailable(owlimage)
    get_target_property(owl_image_version owl::image OWL_VERSION)
    if(NOT owl_image_version VERSION_EQUAL owl_VERSION)
        message(FATAL_ERROR "owl from vcpkg is ${owl_VERSION}, but "
            "owl-stl's src/image is ${owl_image_version}: ports/owl's REF "
            "and vcpkg.json must name the same commit and version")
    endif()
endfunction()

# owl::gl (the vkl's vkg, OpenGL ES 3.2) and owl::texture (KTX2 thumbnails over
# the libktx), from the same commit as the port's REF, like owl::image: the
# libktx is the one in this app's manifest. owl::vk (Vulkan) and the shader
# compilers stay off: the player draws with GLES on Android (the user,
# 2026-12-18: "esse vai ser o primeiro uso prático do VKG").
function(owl_add_owl_texture)
    file(STRINGS ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../ports/owl/portfile.cmake
        owl_ref_line REGEX "^[ \t]*REF [0-9a-f]+")
    string(REGEX MATCH "[0-9a-f]+$" owl_ref "${owl_ref_line}")
    include(FetchContent)
    set(OWL_VK OFF CACHE BOOL "owl::vk (Vulkan): the app draws with GLES" FORCE)
    set(OWL_GL ON CACHE BOOL "owl::gl: the vkl's vkg, for the thumbnails" FORCE)
    set(OWL_VKC OFF CACHE BOOL "the vkl's shader compilers: not in the app" FORCE)
    # EXCLUDE_FROM_ALL: only what the app links is built (the vkg), not the
    # vkl's Vulkan library beside it
    FetchContent_Declare(owlvkl
        GIT_REPOSITORY https://github.com/JoaoRoch4/owl-stl.git
        GIT_TAG ${owl_ref}
        SOURCE_SUBDIR src/external/vkl
        EXCLUDE_FROM_ALL)
    FetchContent_Declare(owltexture
        GIT_REPOSITORY https://github.com/JoaoRoch4/owl-stl.git
        GIT_TAG ${owl_ref}
        SOURCE_SUBDIR src/texture)
    # owl::texture checks that owl::image and owl::gl are already there
    FetchContent_MakeAvailable(owlvkl)
    FetchContent_MakeAvailable(owltexture)
    foreach(owl_target IN ITEMS owl::gl owl::texture)
        get_target_property(owl_target_version ${owl_target} OWL_VERSION)
        if(NOT owl_target_version VERSION_EQUAL owl_VERSION)
            message(FATAL_ERROR "owl from vcpkg is ${owl_VERSION}, but "
                "owl-stl's ${owl_target} is ${owl_target_version}: ports/owl's "
                "REF and vcpkg.json must name the same commit and version")
        endif()
    endforeach()
endfunction()
