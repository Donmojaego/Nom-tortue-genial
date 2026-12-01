cmake_minimum_required(VERSION 3.22)

project(TortueGenial VERSION 0.5.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "macOS minimum")
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")
endif()

# Visual Studio : symboles de débogage (.pdb) aussi en Release, livrés à part
if(MSVC)
    add_compile_options($<$<CONFIG:Release>:/Zi>)
    add_link_options($<$<CONFIG:Release>:/DEBUG> $<$<CONFIG:Release>:/OPT:REF> $<$<CONFIG:Release>:/OPT:ICF>)
endif()

# ---------------------------------------------------------------------------
# JUCE : dossier local (TG_JUCE_DIR) ou téléchargement automatique
# ---------------------------------------------------------------------------
if(DEFINED TG_JUCE_DIR)
    add_subdirectory(${TG_JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------------------
# Plugin
# ---------------------------------------------------------------------------
juce_add_plugin(TortueGenial
    COMPANY_NAME "Room Labs"
    COMPANY_WEBSITE "https://7throomacademy.fr"
    COMPANY_COPYRIGHT "Copyright 2026 Room Labs"
    BUNDLE_ID com.roomlabs.tortuegenial
    PLUGIN_NAME "Tortue Genial"
    PRODUCT_NAME "TortueGenial"
    DESCRIPTION "Tortue Genial - sample player by Room Labs"
    VERSION ${PROJECT_VERSION}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Rmlb
    PLUGIN_CODE TgSp
    FORMATS VST3 AU Standalone
    VST3_CATEGORIES Instrument Sampler
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    NEEDS_WEB_BROWSER TRUE
    NEEDS_WEBVIEW2 TRUE)

# Interface web (le même dossier que l'aperçu en ligne) + presets d'usine embarqués
file(GLOB TG_UI_FILES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/index.html
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/assets/*.webp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/assets/*.svg
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/assets/*.png)
file(GLOB_RECURSE TG_PRESET_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/presets/factory/*.json)
juce_add_binary_data(TortueGenialData SOURCES ${TG_UI_FILES} ${TG_PRESET_FILES})

target_sources(TortueGenial PRIVATE
    source/PluginProcessor.cpp
    source/PluginEditor.cpp
    source/engine/FactorySounds.cpp
    source/engine/SampleEngine.cpp
    source/engine/FxRack.cpp
    source/engine/SessionFx.cpp
    source/presets/PresetManager.cpp)

target_include_directories(TortueGenial PRIVATE source)

# Sources en UTF-8 (accents corrects avec Visual Studio)
if(MSVC)
    target_compile_options(TortueGenial PRIVATE /utf-8)
endif()

# Licence Moonbase : préparée, désactivée tant que le compte Room Labs n'est pas prêt
option(TG_LICENCE_MOONBASE "Activer la licence Moonbase" OFF)
set(TG_MOONBASE_PRODUCT_ID "" CACHE STRING "Identifiant produit Moonbase (vide tant que le compte n'existe pas)")

target_compile_definitions(TortueGenial PUBLIC
    JUCE_USE_CURL=0
    JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    TG_VERSION_STRING="${PROJECT_VERSION}"
    TG_LICENCE_MOONBASE=$<BOOL:${TG_LICENCE_MOONBASE}>
    TG_MOONBASE_PRODUCT_ID="${TG_MOONBASE_PRODUCT_ID}")

target_link_libraries(TortueGenial
    PRIVATE
        TortueGenialData
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Outil de test hors DAW (rend un fichier WAV pour vérifier le moteur)
# ---------------------------------------------------------------------------
option(TG_BUILD_TESTS "Construire l'outil de rendu de test" OFF)
if(TG_BUILD_TESTS)
    juce_add_console_app(TortueGenialRenderTest PRODUCT_NAME "TortueGenialRenderTest")
    target_sources(TortueGenialRenderTest PRIVATE
        tests/RenderTest.cpp
        source/PluginProcessor.cpp
        source/engine/FactorySounds.cpp
        source/engine/SampleEngine.cpp
        source/engine/FxRack.cpp
        source/engine/SessionFx.cpp
        source/presets/PresetManager.cpp)
    target_include_directories(TortueGenialRenderTest PRIVATE source)
    target_compile_definitions(TortueGenialRenderTest PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0 TG_HEADLESS=1 TG_VERSION_STRING="${PROJECT_VERSION}" JucePlugin_Name="Tortue Genial" TG_SAMPLES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/samples")
    target_link_libraries(TortueGenialRenderTest PRIVATE
        TortueGenialData juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
        juce::juce_recommended_config_flags)
endif()
