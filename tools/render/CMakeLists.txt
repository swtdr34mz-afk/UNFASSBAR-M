# The panel as a picture, headless (Linux):  cmake -S tools/render -B build-render -DUM_JUCE_DIR=/path/to/JUCE
cmake_minimum_required(VERSION 3.22)
project(UMRender VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(UM_JUCE_DIR "" CACHE PATH "a JUCE checkout (empty: from GitHub)")
if(UM_JUCE_DIR)
    add_subdirectory(${UM_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.9 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()
set(R ${CMAKE_CURRENT_SOURCE_DIR}/../..)
file(STRINGS ${R}/VERSION UM_VERSION LIMIT_COUNT 1)
set(SRCS ${R}/swtd-remote/SwtdRemote.cpp ${R}/src/PluginProcessor.cpp ${R}/src/PluginEditor.cpp ${R}/src/PanelView.cpp ${R}/src/Palette.cpp ${R}/src/Art.cpp
    ${R}/dsp/um.c ${R}/dsp/params.c ${R}/dsp/presets.c ${R}/dsp/wavetables.c)
juce_add_binary_data(UMRenderData SOURCES
    ${R}/fonts/Poppins-Medium.ttf ${R}/fonts/Poppins-Bold.ttf ${R}/fonts/BarlowCondensed-SemiBold.ttf
    ${R}/fonts/AnonymousPro-Bold.ttf ${R}/res/swtdr34mz-tag.png
    ${R}/res/baked/panel.jpg ${R}/res/baked/faders.jpg ${R}/res/baked/led0.png ${R}/res/baked/led1.png ${R}/res/baked/cap0.png ${R}/res/baked/cap1.png ${R}/res/baked/cap2.png ${R}/res/baked/cap3.png ${R}/res/baked/glass_panel.png ${R}/res/baked/glass_faders.png)
set(DEFS JucePlugin_Name="UNFASSBAR M" JucePlugin_VersionString="${UM_VERSION}" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1
    JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_EditorRequiresKeyboardFocus=0
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_JACK=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0
    JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XSHM=0 JUCE_USE_XRENDER=0 JUCE_USE_XCURSOR=0 JUCE_MODAL_LOOPS_PERMITTED=0)
juce_add_console_app(um_render PRODUCT_NAME "um_render")
target_sources(um_render PRIVATE render.cpp ${SRCS})
target_include_directories(um_render PRIVATE ${R}/dsp ${R}/src ${R}/swtd-remote)
target_compile_definitions(um_render PRIVATE ${DEFS})
target_link_libraries(um_render PRIVATE UMRenderData juce::juce_audio_utils juce::juce_recommended_config_flags)

juce_add_console_app(um_ui_test PRODUCT_NAME "um_ui_test")
target_sources(um_ui_test PRIVATE ui_test.cpp ${SRCS})
target_include_directories(um_ui_test PRIVATE ${R}/dsp ${R}/src ${R}/swtd-remote)
target_compile_definitions(um_ui_test PRIVATE ${DEFS})
target_link_libraries(um_ui_test PRIVATE UMRenderData juce::juce_audio_utils juce::juce_recommended_config_flags)
