# owl_add_owl_stl(<binary dir>): the owl-stl package (packages/owl-stl), from
# the tree, with its owl-stl::fileinfo (stl::fileinfo, what the one info
# window reads), for the app (CMakeLists.txt) and the tests
# (tests/CMakeLists.txt). The ::stl headers come with it, as
# owl-stl::owl-stl.
#
# In the OwlView FFmpeg, TagLib and Exiv2 are all a must (the user,
# 2026-12-08: "no app owlview todas devem estar ligadas", "uma verificação e
# aviso caso não estejam"): one switched off would make its fields vanish and
# the file look like one without them, so the configure stops, saying which
# and how to switch it on. The C++ checks them again (static_assert on the
# OWL_STL_* macros, and stl::fileinfo::enabledLibraries() in a test).
function(owl_add_owl_stl binary_dir)
    foreach(lib IN ITEMS FFMPEG TAGLIB EXIV2)
        # Not defined yet on a first configure: the package's option, ON.
        if(DEFINED OWL_STL_${lib} AND NOT OWL_STL_${lib})
            message(FATAL_ERROR "OWL_STL_${lib} is OFF, but the OwlView reads "
                "every file with FFmpeg, TagLib and Exiv2: configure again with "
                "-DOWL_STL_${lib}=ON (or take it out of CMakeCache.txt)")
        endif()
    endforeach()
    # A normal variable, which the package's option() keeps (CMP0077).
    set(OWL_STL_FILEINFO ON)
    add_subdirectory(${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../packages/owl-stl
        ${binary_dir})
    if(NOT TARGET owl-stl::fileinfo)
        message(FATAL_ERROR "packages/owl-stl made no owl-stl::fileinfo")
    endif()
endfunction()
