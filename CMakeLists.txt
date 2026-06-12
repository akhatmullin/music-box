cmake_minimum_required(VERSION 3.20)
project(MusicBox VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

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
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
FetchContent_MakeAvailable(portaudio)

add_executable(MusicBox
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

target_include_directories(MusicBox PRIVATE src)
target_link_libraries(MusicBox PRIVATE portaudio_static)

if (APPLE)
    target_link_libraries(MusicBox PRIVATE
        "-framework CoreAudio"
        "-framework AudioToolbox"
        "-framework AudioUnit"
        "-framework CoreFoundation"
        "-framework CoreServices"
    )
endif()

if (UNIX AND NOT APPLE)
    target_link_libraries(MusicBox PRIVATE pthread)
    find_package(ALSA QUIET)
    if (ALSA_FOUND)
        target_link_libraries(MusicBox PRIVATE ALSA::ALSA)
    endif()
endif()

# Copy midi/ directory next to the binary so the runtime path search finds it.
add_custom_command(TARGET MusicBox POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/midi"
        "$<TARGET_FILE_DIR:MusicBox>/midi"
    COMMENT "Copying midi/ to build directory"
)
