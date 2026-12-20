# Native tests of the media and RMS modules (no Java, no translated game) and the midirender tool.
# Built by run-native-tests.ps1: cmake -S <this folder> -B <build> -DENGINE_PORT=<port folder>
cmake_minimum_required(VERSION 3.16)
project(j2me_native_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
include(${ENGINE_PORT}/cmake/warnings.cmake)

set(media ${ENGINE_PORT}/src/media)
set(rms ${ENGINE_PORT}/src/rms)

# Synthesizer: TinySoundFont when third_party/tsf.h exists, else the silent one (same choice as the engine).
if(EXISTS ${ENGINE_PORT}/third_party/tsf.h)
    set(synth_sources ${media}/synth_tsf.c ${media}/tsf_impl.c)
    if(MSVC)
        set_source_files_properties(${media}/tsf_impl.c PROPERTIES COMPILE_OPTIONS /W0)
    else()
        set_source_files_properties(${media}/tsf_impl.c PROPERTIES COMPILE_OPTIONS -w)
    endif()
else()
    set(synth_sources ${media}/synth_none.c)
endif()

add_library(media_core STATIC ${media}/smf.c ${media}/seq.c ${media}/mixer.c ${media}/audio_null.c ${synth_sources})
target_include_directories(media_core PUBLIC ${media})
j2me_warnings(media_core)

add_library(rms_core STATIC ${rms}/rms_os.c ${rms}/rms_store.c ${rms}/rms_file.c ${rms}/rms_names.c)
target_include_directories(rms_core PUBLIC ${rms})
j2me_warnings(rms_core)

add_executable(smf_test smf_test.c)
target_link_libraries(smf_test PRIVATE media_core)
j2me_warnings(smf_test)

# The sequencer and the mixer with the counting synthesizer of fake_synth.c instead of a real one.
add_executable(seq_test seq_test.c fake_synth.c ${media}/smf.c ${media}/seq.c ${media}/mixer.c ${media}/audio_null.c)
target_include_directories(seq_test PRIVATE ${media})
j2me_warnings(seq_test)

add_executable(rms_test rms_test.c)
target_link_libraries(rms_test PRIVATE rms_core)
j2me_warnings(rms_test)

add_executable(midirender midirender.c)
target_link_libraries(midirender PRIVATE media_core)
j2me_warnings(midirender)
