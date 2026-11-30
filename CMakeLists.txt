cmake_minimum_required(VERSION 3.22)

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/MichVersion.cmake)

project(Michanisma VERSION ${MICH_VERSION_NUMERIC} LANGUAGES C CXX)

include(CTest)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_subdirectory(core)

option(MICH_BUILD_TOOLS "Build headless render/test tools" ON)
option(MICH_BUILD_VST3 "Build the JUCE VST3 and standalone plugin" OFF)

if(MICH_BUILD_TOOLS)
    add_executable(mich_render tools/render/main.cpp)
    target_link_libraries(mich_render PRIVATE mich_core)

    add_executable(mich_plock_check tools/plock_check.cpp)
    target_link_libraries(mich_plock_check PRIVATE mich_core)

    add_executable(mich_audio_file_check tools/audio_file_check.cpp)
    target_link_libraries(mich_audio_file_check PRIVATE mich_core)

    add_executable(mich_drum_check tools/drum_check.cpp)
    target_link_libraries(mich_drum_check PRIVATE mich_core)

    add_executable(mich_project_check tools/project_check.cpp)
    target_link_libraries(mich_project_check PRIVATE mich_core)

    add_executable(mich_project_library_check tools/project_library_check.cpp)
    target_link_libraries(mich_project_library_check PRIVATE mich_core)

    add_executable(mich_export_check tools/export_check.cpp)
    target_link_libraries(mich_export_check PRIVATE mich_core)

    add_executable(mich_mod_check tools/mod_check.cpp)
    target_link_libraries(mich_mod_check PRIVATE mich_core)

    add_executable(mich_polyphony_check tools/polyphony_check.cpp)
    target_link_libraries(mich_polyphony_check PRIVATE mich_core)

    add_executable(mich_chord_check tools/chord_check.cpp)
    target_link_libraries(mich_chord_check PRIVATE mich_core)

    add_executable(mich_midi_fx_check tools/midi_fx_check.cpp)
    target_link_libraries(mich_midi_fx_check PRIVATE mich_core)

    add_executable(mich_swing_check tools/swing_check.cpp)
    target_link_libraries(mich_swing_check PRIVATE mich_core)

    add_executable(mich_trig_check tools/trig_check.cpp)
    target_link_libraries(mich_trig_check PRIVATE mich_core)

    add_executable(mich_midi_check tools/midi_check.cpp)
    target_link_libraries(mich_midi_check PRIVATE mich_core)

    add_executable(mich_midi_route_check tools/midi_route_check.cpp)
    target_link_libraries(mich_midi_route_check PRIVATE mich_core)

    add_executable(mich_fx_check tools/fx_check.cpp)
    target_link_libraries(mich_fx_check PRIVATE mich_core)

    add_executable(mich_send_check tools/send_check.cpp)
    target_link_libraries(mich_send_check PRIVATE mich_core)

    add_executable(mich_reverb_check tools/reverb_check.cpp)
    target_link_libraries(mich_reverb_check PRIVATE mich_core)

    add_executable(mich_delay_check tools/delay_check.cpp)
    target_link_libraries(mich_delay_check PRIVATE mich_core)

    add_executable(mich_effects_switch_check tools/effects_switch_check.cpp)
    target_link_libraries(mich_effects_switch_check PRIVATE mich_core)

    add_executable(mich_grid_check tools/grid_check.cpp)
    target_link_libraries(mich_grid_check PRIVATE mich_core)

    add_executable(mich_machine_check tools/machine_check.cpp)
    target_link_libraries(mich_machine_check PRIVATE mich_core)

    add_executable(mich_machine_ui tools/machine_ui.cpp)
    target_link_libraries(mich_machine_ui PRIVATE mich_core)

    add_executable(mich_ui_audit tools/ui_audit.cpp)
    target_link_libraries(mich_ui_audit PRIVATE mich_core)

    add_executable(mich_theme_check tools/theme_check.cpp)
    target_link_libraries(mich_theme_check PRIVATE mich_core)

    add_executable(mich_ui_layout_check tools/ui_layout_check.cpp)
    target_link_libraries(mich_ui_layout_check PRIVATE mich_core)

    add_executable(mich_host_sync_check tools/host_sync_check.cpp)
    target_link_libraries(mich_host_sync_check PRIVATE mich_core)

    add_executable(mich_step_page_check tools/step_page_check.cpp)
    target_link_libraries(mich_step_page_check PRIVATE mich_core)

    add_executable(mich_step_record_check tools/step_record_check.cpp)
    target_link_libraries(mich_step_record_check PRIVATE mich_core)

    add_executable(mich_version_check tools/version_check.cpp)
    target_link_libraries(mich_version_check PRIVATE mich_core)

    add_executable(mich_promo_project tools/promo_project.cpp)
    target_link_libraries(mich_promo_project PRIVATE mich_core)

    set(MICH_TESTS
        mich_plock_check
        mich_drum_check
        mich_audio_file_check
        mich_project_check
        mich_project_library_check
        mich_export_check
        mich_mod_check
        mich_polyphony_check
        mich_chord_check
        mich_swing_check
        mich_midi_fx_check
        mich_trig_check
        mich_midi_check
        mich_midi_route_check
        mich_fx_check
        mich_send_check
        mich_reverb_check
        mich_delay_check
        mich_effects_switch_check
        mich_grid_check
        mich_machine_check
        mich_theme_check
        mich_ui_layout_check
        mich_host_sync_check
        mich_step_page_check
        mich_step_record_check
        mich_version_check)
    foreach(test ${MICH_TESTS})
        add_test(NAME ${test} COMMAND ${test})
    endforeach()
endif()

if(MICH_BUILD_VST3)
    set(JUCE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(JUCE_BUILD_EXTRAS OFF CACHE BOOL "" FORCE)
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/third_party/JUCE/CMakeLists.txt)
        add_subdirectory(third_party/JUCE)
    else()
        include(FetchContent)
        FetchContent_Declare(JUCE
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG 7.0.12
            GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(JUCE)
    endif()
    add_subdirectory(plugin)
endif()
