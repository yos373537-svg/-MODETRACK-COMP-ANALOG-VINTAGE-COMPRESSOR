cmake_minimum_required(VERSION 3.22)
project(ModeTrackComp VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(MODETRACK_TESTS "Compilar pruebas" OFF)
set(JUCE_DIR_PATH "" CACHE PATH "Copia local de JUCE (opcional)")

if(JUCE_DIR_PATH)
  add_subdirectory(${JUCE_DIR_PATH} JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

set(FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND FORMATS AU)
endif()

juce_add_plugin(ModeTrackComp
  COMPANY_NAME "ModeTrack"
  PLUGIN_MANUFACTURER_CODE Mdtk
  PLUGIN_CODE Mtc1
  FORMATS ${FORMATS}
  VST3_CATEGORIES Fx Dynamics
  PRODUCT_NAME "ModeTrack Comp")

target_sources(ModeTrackComp PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(ModeTrackComp PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(ModeTrackComp
  PRIVATE juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(MODETRACK_TESTS)
  add_executable(dsp_tests Tests/dsp_tests.cpp)
  add_executable(plugin_tests Tests/plugin_tests.cpp)
  target_link_libraries(plugin_tests PRIVATE ModeTrackComp juce::juce_audio_utils juce::juce_dsp)
  target_include_directories(plugin_tests PRIVATE Source
    $<TARGET_PROPERTY:ModeTrackComp,INCLUDE_DIRECTORIES>)
  target_compile_definitions(plugin_tests PRIVATE $<TARGET_PROPERTY:ModeTrackComp,COMPILE_DEFINITIONS> JUCE_MODAL_LOOPS_PERMITTED=1)
endif()
