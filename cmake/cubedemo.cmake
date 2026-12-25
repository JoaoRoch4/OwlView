# SPDX-License-Identifier: BSD-3-Clause

# owl_add_cube_demo(<target>): the OpenGL ES demo's files (CubeView,
# src/presentation/demo/) as target's resources, for the app and for the
# tests: the shaders in :/shaders, the stone's pictures and the
# places' HDRIs in :/demo.
function(owl_add_cube_demo target)
    set(demo ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../src/presentation/demo)
    set(shaders ${demo}/shaders/cube_world.glsl ${demo}/shaders/cube_glass.frag.gles)
    foreach(name IN ITEMS ground piece cube shadow)
        list(APPEND shaders ${demo}/shaders/cube_${name}.vert.gles
            ${demo}/shaders/cube_${name}.frag.gles)
    endforeach()
    qt_add_resources(${target} "cube_shaders"
        PREFIX "/shaders"
        BASE "${demo}/shaders"
        FILES ${shaders})
    qt_add_resources(${target} "cube_stone"
        PREFIX "/demo"
        BASE "${demo}/textures"
        FILES ${demo}/textures/rock_color.jpg ${demo}/textures/rock_normal.jpg
            ${demo}/textures/rock_arm.jpg
            ${demo}/textures/simons_town_rocks.hdr
            ${demo}/textures/golden_bay.hdr)
endfunction()
