cmake_minimum_required(VERSION 3.22)

project(Orbitalis VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(ORBITALIS_CORE_ONLY "Build standalone spatial tests without JUCE" OFF)
option(ORBITALIS_HOST_TEST "Build offline VST3 integration test" OFF)
if(ORBITALIS_CORE_ONLY OR ORBITALIS_HOST_TEST)
    enable_testing()
    add_executable(ModifierTests Tests/ModifierTests.cpp Source/MotionEngine.cpp)
    target_include_directories(ModifierTests PRIVATE Source)
    add_test(NAME ModifierTests COMMAND ModifierTests)
    add_executable(SpatialTests Tests/SpatialTests.cpp Source/SpatialPanner.cpp)
    add_executable(DspTests Tests/DspTests.cpp Source/MotionEngine.cpp Source/AcousticProcessor.cpp)
    target_include_directories(DspTests PRIVATE Source)
    add_test(NAME DspTests COMMAND DspTests)
    target_include_directories(SpatialTests PRIVATE Source)
    add_test(NAME SpatialTests COMMAND SpatialTests)
endif()
if(ORBITALIS_CORE_ONLY)
    return()
endif()

set(JUCE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../JUCE" CACHE PATH "JUCE source tree")
if(EXISTS "${JUCE_PATH}/CMakeLists.txt")
    add_subdirectory("${JUCE_PATH}" juce)
else()
    find_package(JUCE CONFIG QUIET)
    if(NOT JUCE_FOUND)
        message(FATAL_ERROR "JUCE missing. Set -DJUCE_PATH=/path/to/JUCE or use -DORBITALIS_CORE_ONLY=ON for spatial tests.")
    endif()
endif()

set(ORBITALIS_VST3_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../VST Debug" CACHE PATH "VST3 staging directory")
option(ORBITALIS_ENABLE_AAX "Build AAX with adjacent SDK" OFF)
set(orbitalis_formats VST3)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../aax-sdk-2-10-0")
    if(ORBITALIS_ENABLE_AAX)
        juce_set_aax_sdk_path("${CMAKE_CURRENT_SOURCE_DIR}/../aax-sdk-2-10-0")
        list(APPEND orbitalis_formats AAX)
    endif()
elseif(ORBITALIS_ENABLE_AAX)
    message(FATAL_ERROR "Missing ../aax-sdk-2-10-0")
endif()
juce_add_binary_data(OrbitalisAssets
    SOURCES
        Source/Assets/G14Studio.svg)
set_target_properties(OrbitalisAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

juce_add_plugin(Orbitalis
    COMPANY_NAME "G14 Sound"
    BUNDLE_ID "com.orbitalis.orbitalis"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    VST3_COPY_DIR "${ORBITALIS_VST3_DIR}"
    PLUGIN_MANUFACTURER_CODE ORBL
    PLUGIN_CODE ORB1
    FORMATS ${orbitalis_formats}
    PRODUCT_NAME "Orbitalis"
    VERSION 1.0.0)

target_sources(Orbitalis PRIVATE
    Source/SpatialPanner.cpp Source/MotionEngine.cpp Source/AcousticProcessor.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(Orbitalis PRIVATE Source)

target_compile_definitions(Orbitalis PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Orbitalis
    PRIVATE
        OrbitalisAssets
        juce::juce_audio_utils
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

if(ORBITALIS_HOST_TEST)
    juce_add_console_app(OrbitalisHost PRODUCT_NAME "OrbitalisHost")
    target_sources(OrbitalisHost PRIVATE Tests/Host.cpp)
    target_include_directories(OrbitalisHost PRIVATE Source)
    target_compile_definitions(OrbitalisHost PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(OrbitalisHost PRIVATE juce::juce_audio_processors)
    enable_testing()
    add_test(NAME OrbitalisHost COMMAND OrbitalisHost "$<TARGET_BUNDLE_DIR:Orbitalis_VST3>")
endif()

if(APPLE AND TARGET Orbitalis_VST3)
    option(ORBITALIS_INSTALL_RELEASE "Install Release VST3 into the system plugin directory" ON)
    if(ORBITALIS_INSTALL_RELEASE)
        add_custom_command(TARGET Orbitalis_VST3 POST_BUILD
            COMMAND /bin/bash "${CMAKE_CURRENT_SOURCE_DIR}/InstallRelease.sh"
                "$<TARGET_BUNDLE_DIR:Orbitalis_VST3>" "$<CONFIG>"
            VERBATIM)
    endif()
endif()
