# owl_add_owl_stl(): the owl-stl package (JoaoRoch4/owl-stl, its home since
# 2026-12-12: "o pacote também é aqui agora"), from vcpkg through the overlay
# port ports/owl-stl with its feature fileinfo (vcpkg.json, tests/vcpkg.json),
# for the app (CMakeLists.txt) and the tests (tests/CMakeLists.txt):
# owl-stl::owl-stl (the ::stl headers) and owl-stl::fileinfo (stl::fileinfo,
# what the one info window reads). Everything else about the stl is in the
# stl's own CLAUDE.md.
#
# In the OwlView FFmpeg, TagLib and Exiv2 are all a must (the user,
# 2026-12-08: "no app owlview todas devem estar ligadas", "uma verificação e
# aviso caso não estejam"): one switched off would make its fields vanish and
# the file look like one without them, so the configure stops, saying which.
# The C++ checks them again (static_assert on the OWL_STL_* macros, and
# stl::fileinfo::enabledLibraries() in a test).
function(owl_add_owl_stl)
    find_package(owl-stl CONFIG REQUIRED)
    if(NOT TARGET owl-stl::fileinfo)
        message(FATAL_ERROR "vcpkg's owl-stl came without owl-stl::fileinfo: "
            "ask for owl-stl's feature fileinfo (vcpkg.json, tests/vcpkg.json)")
    endif()
    # The package's macros are always 0 or 1, and travel with the target.
    get_target_property(owl_stl_defs owl-stl::fileinfo
        INTERFACE_COMPILE_DEFINITIONS)
    foreach(lib IN ITEMS FFMPEG TAGLIB EXIV2)
        if(NOT "OWL_STL_${lib}=1" IN_LIST owl_stl_defs)
            message(FATAL_ERROR "owl-stl::fileinfo was built without "
                "OWL_STL_${lib}, but the OwlView reads every file with FFmpeg, "
                "TagLib and Exiv2: see ports/owl-stl/portfile.cmake")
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
