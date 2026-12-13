cmake_minimum_required(VERSION 3.22)
project(SwellTubeEQ VERSION 0.2.0 LANGUAGES C CXX)

# Swell Tube EQ : égaliseur passif à lampes. Interface entièrement rendue par le code (textures procédurales,
# ombres, verre, aiguille VU physique), aucune image bitmap ni SVG.

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "")
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

include(FetchContent)
# Pour compiler hors ligne avec une copie locale : -DFETCHCONTENT_SOURCE_DIR_JUCE=deps/juce
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.5 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
# Monocypher (BSD-2 / CC0) : vérification Ed25519 des fichiers de licence Swell.
# Pas de CMakeLists chez Monocypher : SOURCE_SUBDIR inexistant = télécharger seulement, la cible est déclarée ici.
FetchContent_Declare(monocypher GIT_REPOSITORY https://github.com/LoupVaillant/Monocypher.git GIT_TAG 4.0.3 GIT_SHALLOW TRUE SOURCE_SUBDIR none)
FetchContent_MakeAvailable(monocypher)
add_library(monocypher STATIC "${monocypher_SOURCE_DIR}/src/monocypher.c" "${monocypher_SOURCE_DIR}/src/optional/monocypher-ed25519.c")
target_include_directories(monocypher PUBLIC "${monocypher_SOURCE_DIR}/src" "${monocypher_SOURCE_DIR}/src/optional")
set_target_properties(monocypher PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(PLUGIN_FORMATS VST3)
if(APPLE)
  list(APPEND PLUGIN_FORMATS AU)
endif()

set(COMMON_SOURCES
  Source/Common/AnalogLook.cpp
  Source/Common/AnalogComponents.cpp
  Source/Common/AnalogProcessorBase.cpp
  Source/Common/PresetBar.cpp
  Source/Licence/SwellLicence.cpp)

function(swell_plugin target code product bundle icon)
  # Ne jamais changer PLUGIN_CODE / BUNDLE_ID après la sortie : les sessions perdraient le plugin.
  juce_add_plugin(${target}
    COMPANY_NAME "Swell-audio" BUNDLE_ID "fr.swell-audio.${bundle}"
    PLUGIN_MANUFACTURER_CODE Swel PLUGIN_CODE ${code}
    FORMATS ${PLUGIN_FORMATS} PRODUCT_NAME "${product}" ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/${icon}"
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)
  target_compile_definitions(${target} PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
  target_include_directories(${target} PRIVATE Source)
  target_link_libraries(${target}
    PRIVATE monocypher juce::juce_audio_utils juce::juce_dsp juce::juce_cryptography
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
endfunction()

swell_plugin(SwellTubeEQ Stq1 "Swell Tube EQ" tubeeq tubeeq-icon.png)
target_sources(SwellTubeEQ PRIVATE ${COMMON_SOURCES} Source/Eq/EqProcessor.cpp Source/Eq/EqEditor.cpp)
if(MSVC)
  target_compile_options(SwellTubeEQ PRIVATE /utf-8)
endif()

# Outils : tests audio et capture de l'interface (rendu hors ligne en PNG).
enable_testing()
juce_add_console_app(SnapshotTubeEQ PRODUCT_NAME "Snapshot TubeEQ")
target_sources(SnapshotTubeEQ PRIVATE Tools/Snapshot.cpp)
juce_add_console_app(TestTubeEQ PRODUCT_NAME "Test TubeEQ")
target_sources(TestTubeEQ PRIVATE Tests/AudioTest.cpp)
foreach(tool SnapshotTubeEQ TestTubeEQ)
  target_include_directories(${tool} PRIVATE "${juce_SOURCE_DIR}/modules" Source)
  target_compile_definitions(${tool} PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
  target_link_libraries(${tool} PRIVATE SwellTubeEQ)
  if(MSVC)
    target_compile_options(${tool} PRIVATE /utf-8)
  endif()
endforeach()
add_test(NAME AudioTubeEQ COMMAND TestTubeEQ)
