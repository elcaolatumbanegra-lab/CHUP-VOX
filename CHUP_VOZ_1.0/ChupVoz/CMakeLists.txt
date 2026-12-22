cmake_minimum_required(VERSION 3.22)
project(ChupVoz VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(MSVC)
  add_compile_options(/utf-8)
endif()

# JUCE: usa -DJUCE_DIR=/ruta/a/JUCE, o se descarga solo.
if(JUCE_DIR)
  add_subdirectory(${JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.14 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

set(FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND FORMATS AU)
endif()

juce_add_plugin(ChupVoz
  PRODUCT_NAME "CHUP VOZ"
  COMPANY_NAME "Gil Audio"
  BUNDLE_ID com.gilaudio.chupvoz
  PLUGIN_MANUFACTURER_CODE Gila
  PLUGIN_CODE Chvz
  FORMATS ${FORMATS}
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT TRUE
  VST3_CATEGORIES Fx
  AU_MAIN_TYPE kAudioUnitType_MusicEffect
  MICROPHONE_PERMISSION_ENABLED TRUE
  COPY_PLUGIN_AFTER_BUILD FALSE)

set(SOURCES Source/Engine.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_sources(ChupVoz PRIVATE ${SOURCES})

set(DEFS JUCE_WEB_BROWSER=0 JUCE_MODAL_LOOPS_PERMITTED=$<IF:$<STREQUAL:$<TARGET_PROPERTY:NAME>,ChupVozTests>,1,0> JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
set(LIBS juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp)
target_compile_definitions(ChupVoz PUBLIC ${DEFS})
target_link_libraries(ChupVoz PRIVATE ${LIBS}
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

option(CHUP_BUILD_TESTS "Compilar pruebas" ON)
if(CHUP_BUILD_TESTS)
  juce_add_console_app(ChupVozTests)
  target_sources(ChupVozTests PRIVATE ${SOURCES} Tests/Tests.cpp)
  target_compile_definitions(ChupVozTests PRIVATE ${DEFS} JucePlugin_Name="CHUP VOZ")
  target_link_libraries(ChupVozTests PRIVATE ${LIBS} juce::juce_recommended_config_flags)
  enable_testing()
  add_test(NAME dsp COMMAND ChupVozTests)
endif()
