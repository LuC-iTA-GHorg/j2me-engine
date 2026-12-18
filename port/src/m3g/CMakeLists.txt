# M3G (JSR-184) module: loader and software renderer on SDL2. Needs the SDL2 package (find_package(SDL2)).
add_library(m3g STATIC
    m3g_inflate.c m3g_load.c m3g_math.c m3g_parse_app.c m3g_parse_base.c m3g_parse_geom.c m3g_parse_group.c
    m3g_png.c m3g_scene.c m3g_scale2x.c m3g_texture.c m3g_clip.c m3g_render.c m3g_mesh.c m3g_draw.c)
target_include_directories(m3g PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(m3g PUBLIC SDL2::SDL2)
if(NOT MSVC)
    target_link_libraries(m3g PUBLIC m)
endif()
