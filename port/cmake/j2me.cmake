# j2me_add_game(<target> <dir>): an executable from the C that j2c wrote in <dir> (j2c_game.h, j2c_entry.c and
# one file per class), linked with the runtime. The generated C is translated from the user's own JAR and is
# never committed.
function(j2me_add_game target dir)
    file(GLOB game_sources CONFIGURE_DEPENDS "${dir}/*.c")
    add_executable(${target} ${game_sources})
    target_include_directories(${target} PRIVATE "${dir}")
    target_link_libraries(${target} PRIVATE j2me_rt)
    j2me_warnings(${target})
endfunction()
