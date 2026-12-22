cmake_minimum_required(VERSION 3.22)
project(InfinityGinProbe VERSION 0.1.0 LANGUAGES C CXX)
include(FetchContent)
# Exact revisions recorded by FigBug/Wavetable's git submodules.
# Diagnostic only: never linked into the production synth or installer.
FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 654bdbc7a9db0dae90849b44abe91f339e9f0768)
FetchContent_Declare(gin GIT_REPOSITORY https://github.com/FigBug/Gin.git GIT_TAG b9a3fd448201f1ba87a4bd159eeedd8a1c92ac53 SOURCE_SUBDIR probe-do-not-build-gin-examples GIT_SUBMODULES "")
FetchContent_MakeAvailable(juce gin)
juce_add_modules(
    "${gin_SOURCE_DIR}/modules/gin"
    "${gin_SOURCE_DIR}/modules/gin_simd"
    "${gin_SOURCE_DIR}/modules/gin_dsp")
juce_add_console_app(InfinityGinProbe PRODUCT_NAME "Infinity Gin Probe")
set(infinity_source "${CMAKE_CURRENT_LIST_DIR}/../../native-vst3/Source")
target_sources(InfinityGinProbe PRIVATE main.cpp "${infinity_source}/UnisonTableAvx2.cpp")
target_include_directories(InfinityGinProbe PRIVATE "${infinity_source}")
target_compile_features(InfinityGinProbe PRIVATE cxx_std_20)
target_compile_definitions(InfinityGinProbe PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(InfinityGinProbe PRIVATE gin_dsp gin_simd gin juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
if(MSVC)
    set_source_files_properties("${infinity_source}/UnisonTableAvx2.cpp" PROPERTIES COMPILE_OPTIONS "/arch:AVX2")
endif()
