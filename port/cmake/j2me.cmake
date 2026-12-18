# j2me_add_game(<target> <dir>): an executable from the C that j2c wrote in <dir> (j2c_game.h, j2c_entry.c and
# one file per class), linked with the runtime: with MIDP on SDL2 (j2me_midp) when SDL2 was found, otherwise with
# the core runtime only (translator tests). The generated C is translated from the user's own JAR and is never
# committed. When the runtime uses SDL2 the DLL is copied next to the executable.
function(j2me_add_game target dir)
    file(GLOB game_sources CONFIGURE_DEPENDS "${dir}/*.c")
    add_executable(${target} ${game_sources})
    target_include_directories(${target} PRIVATE "${dir}")
    if(TARGET j2me_midp)
        target_link_libraries(${target} PRIVATE j2me_midp)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:SDL2::SDL2>" "$<TARGET_FILE_DIR:${target}>")
    else()
        target_link_libraries(${target} PRIVATE j2me_rt)
    endif()
    j2me_warnings(${target})
    if(TARGET SDL2::SDL2)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:SDL2::SDL2>" "$<TARGET_FILE_DIR:${target}>")
    endif()
endfunction()
