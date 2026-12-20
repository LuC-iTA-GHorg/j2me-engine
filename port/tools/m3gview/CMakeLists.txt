# Test tool of the M3G module: prints the object tree of a game's M3G file and renders its meshes to PNG.
# Configure with: cmake -S port/tools/m3gview -B build/m3gview -DSDL2_DIR=<folder with SDL2Config.cmake>
cmake_minimum_required(VERSION 3.16)
project(m3gview C)
set(CMAKE_C_STANDARD 11)
find_package(SDL2 REQUIRED)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../src/m3g m3g)
add_executable(m3gview m3gview.c m3gview_dump.c m3gview_render.c m3gview_scene.c m3gview_sceneio.c m3gview_diff.c m3gview_selftest.c settings.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/jar/zip.c)
target_link_libraries(m3gview PRIVATE m3g SDL2::SDL2)
if(MSVC)
    target_compile_options(m3g PRIVATE /W4 /wd4100 /wd4244 /wd4267)
    target_compile_options(m3gview PRIVATE /W4 /wd4100 /wd4244 /wd4267)
    target_compile_definitions(m3g PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_definitions(m3gview PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
add_custom_command(TARGET m3gview POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:SDL2::SDL2>" "$<TARGET_FILE_DIR:m3gview>")
