# Warning level shared by all engine targets: /W4 (MSVC) or -Wall -Wextra (GCC, Clang).
# With GCC and Clang every unused function, variable, parameter, label, value or macro stops the build (-Werror=unused,
# -Werror=unused-parameter, -Werror=unused-macros): dead code never reaches main. MSVC keeps them as /W4 warnings.
function(j2me_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
        target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wunused-macros -Werror=unused -Werror=unused-parameter -Werror=unused-macros)
        target_link_libraries(${target} PRIVATE m)
    endif()
endfunction()

# Third-party code compiled unmodified: no warnings for this source file of the current folder.
function(j2me_no_warnings file)
    set_source_files_properties(${file} PROPERTIES COMPILE_OPTIONS $<IF:$<C_COMPILER_ID:MSVC>,/W0,-w>)
endfunction()
