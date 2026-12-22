# MMAPI (MIDI on TinySoundFont), Nokia Sound (ringing tones), RMS (record stores in files) and DeviceControl: sources and optional parts.
#   - audio output: SDL2 when find_package(SDL2) succeeds and J2ME_AUDIO_SDL is ON (the default), else a
#     build with no device in which players keep time with the wall clock (src/media/audio_null.c);
#   - synthesis: TinySoundFont when port/third_party/tsf.h is present (not versioned: docs/AUDIO.md says how
#     to fetch it) and J2ME_MIDI is ON, else a silent synthesizer (src/media/synth_none.c).
option(J2ME_AUDIO_SDL "Play the music through SDL2 when SDL2 is found" ON)
option(J2ME_MIDI "MIDI synthesizer; OFF for a game without MIDI music (build.bat, GAME_MUSIC=none)" ON)

function(j2me_add_media target)
    set(media_dir ${CMAKE_CURRENT_SOURCE_DIR}/src/media)
    target_sources(${target} PRIVATE
        ${media_dir}/smf.c ${media_dir}/seq.c ${media_dir}/mixer.c ${media_dir}/tone.c ${media_dir}/ott.c ${media_dir}/nokia_sound.c
        ${media_dir}/media_font.c ${media_dir}/media_events.c ${media_dir}/media_player.c ${media_dir}/media_manager.c
        src/rms/rms_os.c src/rms/rms_store.c src/rms/rms_file.c src/rms/rms_suite.c src/rms/rms_names.c src/rms/rms_java.c src/rms/rms_records.c
        src/device/nokia_device.c)
    target_include_directories(${target} PUBLIC src/media src/rms)

    if(J2ME_AUDIO_SDL)
        find_package(SDL2 CONFIG QUIET)
    endif()
    if(J2ME_AUDIO_SDL AND TARGET SDL2::SDL2)
        target_sources(${target} PRIVATE ${media_dir}/audio_sdl.c)
        target_link_libraries(${target} PUBLIC SDL2::SDL2)
        message(STATUS "j2me media: audio output through SDL2")
    else()
        target_sources(${target} PRIVATE ${media_dir}/audio_null.c)
        message(STATUS "j2me media: no audio output (SDL2 not used): players keep time without sound")
    endif()

    if(J2ME_MIDI AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/third_party/tsf.h)
        target_sources(${target} PRIVATE ${media_dir}/synth_tsf.c ${media_dir}/tsf_impl.c)
        if(MSVC)
            set_source_files_properties(${media_dir}/tsf_impl.c PROPERTIES COMPILE_OPTIONS /W0)
        else()
            set_source_files_properties(${media_dir}/tsf_impl.c PROPERTIES COMPILE_OPTIONS -w)
        endif()
        message(STATUS "j2me media: TinySoundFont synthesizer")
    else()
        target_sources(${target} PRIVATE ${media_dir}/synth_none.c)
        message(STATUS "j2me media: no TinySoundFont (tsf.h not found, or J2ME_MIDI off): silent synthesizer")
    endif()
endfunction()
