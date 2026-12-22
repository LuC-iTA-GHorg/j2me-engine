# Native tests of the media, RMS and M3G loader modules (no Java, no translated game) and the midirender and compare_audio tools.
# Built by run-native-tests.ps1: cmake -S <this folder> -B <build> -DENGINE_PORT=<port folder>
cmake_minimum_required(VERSION 3.16)
project(j2me_native_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
include(${ENGINE_PORT}/cmake/warnings.cmake)
include(${ENGINE_PORT}/cmake/release.cmake)

set(media ${ENGINE_PORT}/src/media)
set(rms ${ENGINE_PORT}/src/rms)
set(rt ${ENGINE_PORT}/src/rt)
set(jar ${ENGINE_PORT}/src/jar)

# Byte helpers and DEFLATE codec, as the j2me_deflate library of the engine.
add_library(jar_core STATIC ${jar}/bytes.c ${jar}/inflate.c ${jar}/deflate.c)
target_include_directories(jar_core PUBLIC ${jar})
j2me_warnings(jar_core)

# Synthesizer: TinySoundFont when third_party/tsf.h exists, else the silent one (same choice as the engine).
if(EXISTS ${ENGINE_PORT}/third_party/tsf.h)
    set(synth_sources ${media}/synth_tsf.c ${media}/tsf_impl.c)
    j2me_no_warnings(${media}/tsf_impl.c)
else()
    set(synth_sources ${media}/synth_none.c)
endif()

add_library(media_core STATIC ${media}/smf.c ${media}/seq.c ${media}/mixer.c ${media}/tone.c ${media}/audio_null.c ${rt}/rt_clock.c ${synth_sources})
target_include_directories(media_core PUBLIC ${media} ${rt})
target_link_libraries(media_core PUBLIC jar_core)
j2me_warnings(media_core)

add_library(rms_core STATIC ${rms}/rms_os.c ${rms}/rms_store.c ${rms}/rms_file.c ${rms}/rms_names.c ${rt}/rt_clock.c)
target_include_directories(rms_core PUBLIC ${rms} ${rt})
target_link_libraries(rms_core PUBLIC jar_core)
j2me_warnings(rms_core)

add_executable(smf_test smf_test.c)
target_link_libraries(smf_test PRIVATE media_core)
j2me_warnings(smf_test)

# The sequencer and the mixer with the counting synthesizer of fake_synth.c instead of a real one.
add_executable(seq_test seq_test.c fake_synth.c ${media}/smf.c ${media}/seq.c ${media}/mixer.c ${media}/tone.c ${media}/audio_null.c
    ${rt}/rt_clock.c)
target_include_directories(seq_test PRIVATE ${media} ${rt})
target_link_libraries(seq_test PRIVATE jar_core)
j2me_warnings(seq_test)

# Nokia ringing tones: the reader and the voice.
add_executable(tone_test tone_test.c ${media}/ott.c)
target_link_libraries(tone_test PRIVATE media_core)
j2me_warnings(tone_test)

add_executable(rms_test rms_test.c)
target_link_libraries(rms_test PRIVATE rms_core)
j2me_warnings(rms_test)

add_executable(midirender midirender.c)
target_link_libraries(midirender PRIVATE media_core)
j2me_warnings(midirender)

# The M3G file loader alone (no renderer, no SDL2).
set(m3g ${ENGINE_PORT}/src/m3g)
add_executable(m3g_test m3g_test.c ${m3g}/m3g_load.c ${m3g}/m3g_parse_app.c ${m3g}/m3g_parse_base.c ${m3g}/m3g_parse_geom.c
    ${m3g}/m3g_parse_group.c ${m3g}/m3g_scene.c ${m3g}/m3g_math.c ${m3g}/m3g_zlib.c)
target_include_directories(m3g_test PRIVATE ${m3g})
target_link_libraries(m3g_test PRIVATE jar_core)
if(NOT MSVC)
    target_link_libraries(m3g_test PRIVATE m)
endif()
j2me_warnings(m3g_test)

# The PNG reader of the M3G module (plain and Adam7 interlaced images built by the test).
add_executable(png_test png_test.c ${m3g}/m3g_png.c ${m3g}/m3g_zlib.c)
target_include_directories(png_test PRIVATE ${m3g})
target_link_libraries(png_test PRIVATE jar_core)
j2me_warnings(png_test)

# The tool that reduces the SoundFont and compare_audio, which checks its result on a game (both need TinySoundFont).
if(EXISTS ${ENGINE_PORT}/third_party/tsf.h)
    set(j2sf2 ${ENGINE_PORT}/tools/j2sf2)
    add_library(sf2_core STATIC ${j2sf2}/jar_songs.c ${j2sf2}/sf2_file.c ${j2sf2}/sf2_reduce.c ${j2sf2}/tsf_voices.c
        ${media}/synth_tsf.c ${media}/smf.c ${jar}/zip.c)
    target_include_directories(sf2_core PUBLIC ${j2sf2} ${media} ${ENGINE_PORT}/third_party)
    target_link_libraries(sf2_core PUBLIC jar_core)
    j2me_no_warnings(${j2sf2}/tsf_voices.c)
    j2me_warnings(sf2_core)
    add_executable(sf2_test sf2_test.c)
    target_link_libraries(sf2_test PRIVATE sf2_core)
    j2me_warnings(sf2_test)
    add_executable(compare_audio compare_audio.c ${media}/seq.c)
    target_link_libraries(compare_audio PRIVATE sf2_core)
    j2me_warnings(compare_audio)
endif()
