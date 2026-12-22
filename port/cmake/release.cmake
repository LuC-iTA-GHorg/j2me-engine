# Release flags of GCC and Clang: -O2 instead of CMake's -O3 and no symbols in the executables (-s). Debug builds and
# MSVC keep the defaults of CMake. Measured with GCC and --hd-scale 4, CPU time of the same 27 s of play, -O2 against -O3:
# Tower Bloxx 8.1 s and 8.4 s, Pyramid Bloxx 9.0 s and 8.3 s (a third of one core); MIDI synthesis 5% slower.
# Included after project() by every project that builds with the engine; the folders added with add_subdirectory
# inherit the values.
if(NOT MSVC)
    set(CMAKE_C_FLAGS_RELEASE "-O2 -DNDEBUG")
    set(CMAKE_EXE_LINKER_FLAGS_RELEASE "-s")
endif()
