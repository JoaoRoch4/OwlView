# owl_add_credits(<target>): who made what the app carries, for Settings →
# Credits (src/presentation/ui/credits.cpp) and the versions in the technical
# info (the user, 2026-12-23: "creditos pra todo mundo", "Ai poe o link do gh
# das bibliotecas usadas"). Nothing is listed by hand for the libraries:
# vcpkg leaves each port's name, version, licence and origin in
# share/<port>/vcpkg.spdx.json and its authors' notice in
# share/<port>/copyright, so one added to vcpkg.json is credited by the next
# configure. Built in under :/credits/:
#   libraries.tsv     a line per library: name, version, licence, page
#   licences/<x>.txt  its notice, and those of src/presentation/ui/licences/
set(_owl_credits_root "${CMAKE_CURRENT_LIST_DIR}/..")

# One string of a port's SPDX file, or "" when it isn't there or says nothing.
function(_owl_spdx out json)
    string(JSON value ERROR_VARIABLE error GET "${json}" ${ARGN})
    if(error OR value STREQUAL "NOASSERTION")
        set(value "")
    endif()
    set(${out} "${value}" PARENT_SCOPE)
endfunction()

# The port's page: the GitHub repository its source comes from, else its own.
function(_owl_port_page out json)
    string(REGEX MATCHALL "git\\+https://github\\.com/[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+@"
        origins "${json}")
    foreach(origin IN LISTS origins)
        if(origin MATCHES "/[Mm]icrosoft/vcpkg@")
            continue()
        endif()
        string(REGEX REPLACE "^git\\+(.*)@$" "\\1" page "${origin}")
        set(${out} "${page}" PARENT_SCOPE)
        return()
    endforeach()
    _owl_spdx(page "${json}" packages 0 homepage)
    set(${out} "${page}" PARENT_SCOPE)
endfunction()

function(owl_add_credits target)
    set(dir "${CMAKE_CURRENT_BINARY_DIR}/credits")
    set(files)
    set(index "")
    file(GLOB notices CONFIGURE_DEPENDS "${_owl_credits_root}/src/presentation/ui/licences/*.txt")
    foreach(notice IN LISTS notices)
        get_filename_component(name "${notice}" NAME)
        configure_file("${notice}" "${dir}/licences/${name}" COPYONLY)
        list(APPEND files "${dir}/licences/${name}")
    endforeach()
    file(GLOB ports "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/*/vcpkg.spdx.json")
    foreach(spdx IN LISTS ports)
        get_filename_component(folder "${spdx}" DIRECTORY)
        get_filename_component(port "${folder}" NAME)
        # vcpkg's own helpers, and ports that only pull in others.
        if(port MATCHES "^vcpkg-" OR NOT EXISTS "${folder}/copyright")
            continue()
        endif()
        file(READ "${spdx}" json)
        _owl_spdx(version "${json}" packages 0 versionInfo)
        string(REGEX REPLACE "#.*$" "" version "${version}") # The port's own number.
        _owl_spdx(licence "${json}" packages 0 licenseConcluded)
        # vcpkg's own word for "none declared", and the whole in brackets.
        if(licence MATCHES "^LicenseRef-vcpkg-null$")
            set(licence "")
        endif()
        string(REGEX REPLACE "^\\(([^()]*)\\)$" "\\1" licence "${licence}")
        _owl_port_page(page "${json}")
        string(APPEND index "${port}\t${version}\t${licence}\t${page}\n")
        configure_file("${folder}/copyright" "${dir}/licences/${port}.txt" COPYONLY)
        list(APPEND files "${dir}/licences/${port}.txt")
    endforeach()
    # Rewritten only when it changed.
    file(WRITE "${dir}/libraries.tsv.new" "${index}")
    configure_file("${dir}/libraries.tsv.new" "${dir}/libraries.tsv" COPYONLY)
    list(APPEND files "${dir}/libraries.tsv")
    qt_add_resources(${target} "credits" PREFIX "/credits" BASE "${dir}" FILES ${files})
    list(LENGTH files count)
    message(STATUS "Credits: ${count} files")
endfunction()
