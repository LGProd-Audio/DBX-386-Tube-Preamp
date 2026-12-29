cmake_minimum_required(VERSION 3.22)

# Forcer le mode Release par defaut pour les performances DSP temps reel (-O3)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Choose the type of build." FORCE)
endif()

# Compilation Universal Binary macOS (Apple Silicon + Intel)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)

project(DBX386_Clone VERSION 2.0.1)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Utilisation du dossier local JUCE
add_subdirectory(JUCE)

juce_add_plugin(DBX386_Clone
    COMPANY_NAME "LGProd-Audio"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    PLUGIN_MANUFACTURER_CODE Vstd
    PLUGIN_CODE D386
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "DBX 386 Tube Preamp"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/AppIcon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/AppIcon.png" 
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "DBX 386 Tube Preamp a besoin d'acceder a votre interface audio."
)

target_sources(DBX386_Clone
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/DSP/DBX386Engine.h
)

target_compile_definitions(DBX386_Clone
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(DBX386_Clone
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
