juce_add_plugin(Michanisma
    COMPANY_NAME "tkleisas"
    COMPANY_WEBSITE "https://github.com/tkleisas/michanisma"
    PRODUCT_NAME "Michanisma"
    PLUGIN_MANUFACTURER_CODE Tkls
    PLUGIN_CODE Mich
    BUNDLE_ID "com.tkleisas.michanisma"
    FORMATS VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES "Instrument|Synth"
)

target_sources(Michanisma PRIVATE
    PluginProcessor.cpp
    PluginEditor.cpp
)

target_compile_definitions(Michanisma PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    # JUCE otherwise exposes 16 x 130 MIDI-CC automation parameters on top of
    # our macros. Hosts that build a control per parameter (YAWN) then create
    # thousands of widgets and stall. MIDI CC input still reaches processBlock.
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0
)

target_include_directories(Michanisma PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../core/include
)

target_link_libraries(Michanisma PRIVATE
    mich_core
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_gui_basics
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
)

if(NOT MSVC)
    target_compile_options(Michanisma PRIVATE
        -Wno-float-equal
        -Wno-unused-parameter
    )
endif()

juce_add_console_app(MichanismaPluginCheck PRODUCT_NAME "Michanisma Plugin Check")
target_sources(MichanismaPluginCheck PRIVATE
    PluginProcessor.cpp
    PluginEditor.cpp
    tests/plugin_check.cpp
)
target_compile_definitions(MichanismaPluginCheck PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
)
target_include_directories(MichanismaPluginCheck PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../core/include
)
target_link_libraries(MichanismaPluginCheck PRIVATE
    mich_core
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_gui_basics
    juce::juce_recommended_config_flags
)
if(NOT MSVC)
    target_compile_options(MichanismaPluginCheck PRIVATE
        -Wno-float-equal -Wno-unused-parameter)
endif()
add_test(NAME mich_plugin_check COMMAND MichanismaPluginCheck)
