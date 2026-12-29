# K2VAST: the standalone app, the VST3 and (on a Mac) the Audio Unit. JUCE is not in the repository: configure with
# -DFETCHCONTENT_SOURCE_DIR_JUCE=<a JUCE 8.0.16-security folder>, else it is downloaded into the build folder.
include(FetchContent)
FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE GIT_TAG 8.0.16-security GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(juce)

set(FORMATS Standalone VST3)
if(APPLE)
  list(APPEND FORMATS AU)
endif()
# The codes are fixed for good: a DAW finds the plug-in of a saved project by these.
juce_add_plugin(K2VAST
  PRODUCT_NAME "K2VAST"
  VERSION ${PROJECT_VERSION}
  BUNDLE_ID com.k2vast.k2vast
  ICON_BIG ${CMAKE_CURRENT_SOURCE_DIR}/resources/icon.png
  COMPANY_NAME "K2VAST"
  COMPANY_COPYRIGHT "Copyright (C) 2026 the K2VAST authors. Licensed under AGPL-3.0."
  PLUGIN_MANUFACTURER_CODE K2va
  PLUGIN_CODE K2vs
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  FORMATS ${FORMATS}
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  MICROPHONE_PERMISSION_ENABLED FALSE)

file(GLOB RESOURCES CONFIGURE_DEPENDS resources/*.ttf)
juce_add_binary_data(k2vast_resources HEADER_NAME Resources.h NAMESPACE Resources SOURCES ${RESOURCES})
set_target_properties(k2vast_resources PROPERTIES POSITION_INDEPENDENT_CODE ON)

file(GLOB APP_SOURCES CONFIGURE_DEPENDS source/*.cpp source/*.h)
set(APP_DEFS K2VAST_VERSION="${PROJECT_VERSION}" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_sources(K2VAST PRIVATE ${APP_SOURCES})
target_compile_definitions(K2VAST PUBLIC ${APP_DEFS})
target_link_libraries(K2VAST PRIVATE k2vast_player k2vast_resources juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags)

# Checks of the plug-in without a DAW. With a folder as an argument it also saves pictures of the window.
juce_add_console_app(k2vast_app_tests PRODUCT_NAME "k2vast_app_tests" VERSION ${PROJECT_VERSION})
target_sources(k2vast_app_tests PRIVATE tests/app_tests.cpp ${APP_SOURCES})
target_include_directories(k2vast_app_tests PRIVATE source ../tests)
target_compile_definitions(k2vast_app_tests PRIVATE ${APP_DEFS} JucePlugin_Name="K2VAST" K2VAST_TESTS=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(k2vast_app_tests PRIVATE k2vast_player k2vast_resources juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags)
add_test(NAME app COMMAND k2vast_app_tests)
