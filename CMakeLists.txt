cmake_minimum_required(VERSION 3.20)
project(music-box VERSION 1.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Windows: link the C/C++ runtime statically so music-box.exe runs on a
# clean machine without the Visual C++ Redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# PortAudio — fetched and built from source so no manual install is needed.
include(FetchContent)
FetchContent_Declare(portaudio
    GIT_REPOSITORY https://github.com/PortAudio/portaudio.git
    GIT_TAG        v19.7.0
    GIT_SHALLOW    TRUE
)
set(PA_BUILD_SHARED    OFF CACHE BOOL "" FORCE)
set(PA_BUILD_STATIC    ON  CACHE BOOL "" FORCE)
set(PA_ENABLE_DEBUG_OUTPUT OFF CACHE BOOL "" FORCE)
set(PA_DISABLE_INSTALL     ON  CACHE BOOL "" FORCE)   # install only music-box itself
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
FetchContent_MakeAvailable(portaudio)

add_executable(music-box
    src/main.cpp
    src/midi/MidiParser.cpp
    src/synth/FMSynth.cpp
    src/synth/GMPatches.cpp
    src/audio/AudioOutput.cpp
    src/player/MidiPlayer.cpp
    src/TrackLibrary.cpp
    src/cli/Terminal.cpp
    src/cli/Menu.cpp
)

target_include_directories(music-box PRIVATE src)
target_compile_definitions(music-box PRIVATE MB_VERSION="${PROJECT_VERSION}")
target_link_libraries(music-box PRIVATE portaudio_static)

if (APPLE)
    target_link_libraries(music-box PRIVATE
        "-framework CoreAudio"
        "-framework AudioToolbox"
        "-framework AudioUnit"
        "-framework CoreFoundation"
        "-framework CoreServices"
    )
endif()

if (UNIX AND NOT APPLE)
    target_link_libraries(music-box PRIVATE pthread)
    find_package(ALSA QUIET)
    if (ALSA_FOUND)
        target_link_libraries(music-box PRIVATE ALSA::ALSA)
    endif()
endif()

# Copy midi/ directory next to the binary so the runtime path search finds it.
add_custom_command(TARGET music-box POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/midi"
        "$<TARGET_FILE_DIR:music-box>/midi"
    COMMENT "Copying midi/ to build directory"
)

# `cmake --install build --prefix <dir>` →
#   <dir>/bin/music-box  +  <dir>/share/music-box/midi/
# (main.cpp looks for ../share/music-box/midi next to the binary).
include(GNUInstallDirs)
install(TARGETS music-box RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY midi/ DESTINATION ${CMAKE_INSTALL_DATADIR}/music-box/midi
        FILES_MATCHING PATTERN "*.mid")
