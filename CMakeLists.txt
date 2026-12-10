cmake_minimum_required(VERSION 3.25)

# Mac: one build for Apple silicon and Intel. Set before project() so they take effect.
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Mac architectures")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Oldest supported macOS")

project(OOZ3 VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Link the C++ runtime statically, so the plugin runs on PCs without the Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Build JUCE from source at a pinned release so builds are reproducible.
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.15
    GIT_SHALLOW    ON
)
FetchContent_MakeAvailable(JUCE)

set(OOZ3_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND OOZ3_FORMATS AU) # Logic and GarageBand
endif()

juce_add_plugin(OOZ3
    COMPANY_NAME            "OOZ3"
    PLUGIN_MANUFACTURER_CODE Ooz3
    PLUGIN_CODE             Oz3s
    PRODUCT_NAME            "OOZ3"
    IS_SYNTH                TRUE
    NEEDS_MIDI_INPUT        TRUE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    BUNDLE_ID               "com.ooz3.synth"
    AU_MAIN_TYPE            kAudioUnitType_MusicDevice
    FORMATS                 ${OOZ3_FORMATS}
    VST3_CATEGORIES         Instrument Synth
    COPY_PLUGIN_AFTER_BUILD FALSE
)

target_sources(OOZ3 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Parameters.cpp
    Source/DSP/WavetableBank.cpp
    Source/DSP/SynthVoice.cpp
    Source/DSP/OozSynth.cpp
    Source/DSP/SampleSlot.cpp
    Source/DSP/SampleLibrary.cpp
    Source/DSP/Arpeggiator.cpp
    Source/DSP/Effects.cpp
    Source/Presets/PresetManager.cpp
    Source/Presets/FactoryPresets.cpp
    Source/Presets/FactoryPresets2.cpp
    Source/Presets/FactoryTuning.cpp
    Source/UI/Theme.cpp
    Source/UI/LookAndFeel.cpp
    Source/UI/Components.cpp
    Source/UI/Live.cpp
    Source/UI/MainPanel.cpp
    Source/UI/Browser.cpp
)

juce_add_binary_data(OOZ3Assets SOURCES
    Resources/Fonts/BarlowSemiCondensed-Medium.ttf
    Resources/Fonts/BarlowSemiCondensed-SemiBold.ttf
    Resources/Fonts/BarlowSemiCondensed-Bold.ttf
)

target_compile_definitions(OOZ3 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(OOZ3
    PRIVATE
        OOZ3Assets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# Ship the factory one-shot library inside the VST3 bundle and next to the Standalone app.
# The library is third-party content and is not in the public repo: skip the copy when Samples/ is absent.
set(OOZ3_SAMPLES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Samples")
if(EXISTS "${OOZ3_SAMPLES_DIR}")
add_custom_command(TARGET OOZ3_VST3 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E rm -rf "$<TARGET_FILE_DIR:OOZ3_VST3>/../Resources/Samples"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${OOZ3_SAMPLES_DIR}" "$<TARGET_FILE_DIR:OOZ3_VST3>/../Resources/Samples"
    COMMENT "Copying factory samples into the VST3 bundle")
if(APPLE)
    set(OOZ3_STANDALONE_SAMPLES "$<TARGET_FILE_DIR:OOZ3_Standalone>/../Resources/Samples")
    add_custom_command(TARGET OOZ3_AU POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E rm -rf "$<TARGET_FILE_DIR:OOZ3_AU>/../Resources/Samples"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${OOZ3_SAMPLES_DIR}" "$<TARGET_FILE_DIR:OOZ3_AU>/../Resources/Samples"
        COMMENT "Copying factory samples into the AU bundle")
else()
    set(OOZ3_STANDALONE_SAMPLES "$<TARGET_FILE_DIR:OOZ3_Standalone>/Samples")
endif()
add_custom_command(TARGET OOZ3_Standalone POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${OOZ3_STANDALONE_SAMPLES}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${OOZ3_SAMPLES_DIR}" "${OOZ3_STANDALONE_SAMPLES}"
    COMMENT "Copying factory samples for the Standalone app")
endif()

# Offline DSP render test (not shipped).
juce_add_console_app(OOZ3Tests PRODUCT_NAME "OOZ3Tests")
target_sources(OOZ3Tests PRIVATE
    Tests/RenderTest.cpp
    Source/Presets/PresetManager.cpp
    Source/Presets/FactoryPresets.cpp
    Source/Presets/FactoryPresets2.cpp
    Source/Presets/FactoryTuning.cpp
    Source/Parameters.cpp
    Source/DSP/WavetableBank.cpp
    Source/DSP/SynthVoice.cpp
    Source/DSP/OozSynth.cpp
    Source/DSP/SampleSlot.cpp
    Source/DSP/SampleLibrary.cpp
    Source/DSP/Arpeggiator.cpp
    Source/DSP/Effects.cpp
)
target_compile_definitions(OOZ3Tests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    OOZ3_DEV_SAMPLES_DIR="${OOZ3_SAMPLES_DIR}")
target_link_libraries(OOZ3Tests
    PRIVATE juce::juce_audio_processors juce::juce_audio_formats juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags
)

# Offscreen UI snapshot tool (not shipped).
juce_add_console_app(OOZ3Snapshot PRODUCT_NAME "OOZ3Snapshot")
target_sources(OOZ3Snapshot PRIVATE
    Tests/UISnapshot.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Parameters.cpp
    Source/DSP/WavetableBank.cpp
    Source/DSP/SynthVoice.cpp
    Source/DSP/OozSynth.cpp
    Source/DSP/SampleSlot.cpp
    Source/DSP/SampleLibrary.cpp
    Source/DSP/Arpeggiator.cpp
    Source/DSP/Effects.cpp
    Source/Presets/PresetManager.cpp
    Source/Presets/FactoryPresets.cpp
    Source/Presets/FactoryPresets2.cpp
    Source/Presets/FactoryTuning.cpp
    Source/UI/Theme.cpp
    Source/UI/LookAndFeel.cpp
    Source/UI/Components.cpp
    Source/UI/Live.cpp
    Source/UI/MainPanel.cpp
    Source/UI/Browser.cpp
)
target_compile_definitions(OOZ3Snapshot PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
    OOZ3_DEV_SAMPLES_DIR="${OOZ3_SAMPLES_DIR}"
    JucePlugin_Name="OOZ3" JucePlugin_VersionString="${PROJECT_VERSION}"
)
target_link_libraries(OOZ3Snapshot
    PRIVATE OOZ3Assets juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags
)
