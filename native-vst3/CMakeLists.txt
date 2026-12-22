cmake_minimum_required(VERSION 3.22)
project(SpaceInfinity VERSION 0.9.27 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
include(FetchContent)
FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.7)
FetchContent_MakeAvailable(juce)
juce_add_plugin(SpaceInfinity COMPANY_NAME "Orbital Audio" BUNDLE_ID "com.orbitalaudio.spaceinfinity" PLUGIN_MANUFACTURER_CODE Orbt PLUGIN_CODE SInf FORMATS VST3 Standalone PRODUCT_NAME "SPACE INFINITY" PLUGIN_NAME "Infinity" DESCRIPTION "Infinity synthesiser" IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE COPY_PLUGIN_AFTER_BUILD FALSE)
# Stage the version-compatible factory bank as a VST3 resource, not C++ data.
# This keeps the large preset states out of the audio binary; installation uses
# the existing safe preset migration and backup path in PresetLibrary.
set(SPACE_INFINITY_PREMIUM_FACTORY_BANK "${CMAKE_CURRENT_SOURCE_DIR}/Presets/Space-Infinity-Factory-Batch.zip")
if(NOT EXISTS "${SPACE_INFINITY_PREMIUM_FACTORY_BANK}")
    message(FATAL_ERROR "Missing 0.9.27 premium factory bank")
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/prepare_factory_0927.py" "${SPACE_INFINITY_PREMIUM_FACTORY_BANK}"
    RESULT_VARIABLE factory_result)
if(NOT factory_result EQUAL 0)
    message(FATAL_ERROR "0.9.27 factory generation/verification failed")
endif()
add_custom_command(TARGET SpaceInfinity_VST3 POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:SpaceInfinity_VST3>/../Resources"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${SPACE_INFINITY_PREMIUM_FACTORY_BANK}" "$<TARGET_FILE_DIR:SpaceInfinity_VST3>/../Resources/Space-Infinity-Factory-Batch.zip"
    VERBATIM)
file(GLOB TRANCE_SAMPLE_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Samples/Trance/*.wav")
juce_add_binary_data(SpaceInfinitySamples SOURCES ${TRANCE_SAMPLE_FILES}
    Samples/Orbital_Choir_Ah_Chord_F2.wav
    Samples/Ethereal_Choir_Ooh_C3.wav
    Samples/Choir_claudia_ah.wav
    Samples/Choir_claudia_ih.wav
    Samples/Choir_claudia_oh.wav
    Samples/Choir_mirko_ah.wav
    Samples/Choir_mirko_oh.wav
    Samples/Choir_sven_ah.wav
    Samples/Choir_sven_ih.wav
    Samples/Choir_sven_oh.wav
    Samples/VCSL_Bowed_Psaltery.wav
    Samples/VCSL_FM_Clavi.wav
    Samples/VCSL_FM_Piano.wav
    Samples/VCSL_Glockenspiel.wav
    Samples/VCSL_Lute_Pluck.wav
    Samples/VCSL_Marimba.wav
    Samples/VCSL_Recorder_Stab.wav
    Samples/VCSL_Vibraphone.wav
)
juce_add_binary_data(SpaceInfinityFactoryBank HEADER_NAME FactoryBankData.h NAMESPACE FactoryBankData SOURCES Presets/TranceFactoryBank.json)
# Retain old retirement fingerprints for migration. The current bank travels with Setup.
juce_add_binary_data(SpaceInfinityExtraBanks HEADER_NAME ExtraBankData.h NAMESPACE ExtraBankData SOURCES Presets/FactoryRetirement.json)
file(GLOB REFERENCE_INSTRUMENT_PACKS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Samples/Mapped/Infinity_Reference_Pack*.zip")
juce_add_binary_data(SpaceInfinityAcoustic HEADER_NAME AcousticData.h NAMESPACE AcousticData SOURCES Samples/Mapped/Infinity_Nylon_Guitar.zip ${REFERENCE_INSTRUMENT_PACKS})
target_link_libraries(SpaceInfinity PRIVATE SpaceInfinityAcoustic)
target_link_libraries(SpaceInfinity PRIVATE SpaceInfinityExtraBanks)
juce_generate_juce_header(SpaceInfinity)
juce_add_binary_data(SpaceInfinityArtwork HEADER_NAME Artwork.h NAMESPACE Artwork SOURCES Assets/Fonts/BarlowCondensedRegular.ttf Assets/Fonts/BarlowCondensedSemiBold.ttf Assets/Fonts/IBMPlexMonoRegular.ttf Assets/Fonts/BarlowRegular.ttf Assets/Fonts/BarlowSemiBold.ttf Assets/InfinityWordmark.svg Assets/InfinityMetalBadge.png Assets/OrbitalTranceBrand.png Assets/InfinityLogo.png Assets/Hardware/KnobSilver.png Assets/Hardware/KnobViolet.png Assets/Hardware/BrushedGrain.png)
file(GLOB SPACE_STACK_IMPULSES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Samples/SpaceStackIR/*.wav")
juce_add_binary_data(SpaceStackIR HEADER_NAME SpaceStackIR.h NAMESPACE SpaceStackIRData SOURCES ${SPACE_STACK_IMPULSES})
target_link_libraries(SpaceInfinity PRIVATE SpaceStackIR)
target_sources(SpaceInfinity PRIVATE Source/GateShapes.cpp Source/UnisonSawCpu.cpp Source/UnisonSawAvx2.cpp Source/PluginProcessor.cpp Source/MappedSamples.cpp Source/PluginEditor.cpp Source/ExtendedProcessor.cpp Source/StudioProcessor.cpp Source/StudioRack.cpp Source/HardwareTheme.cpp Source/SpaceStackFx.cpp)
# Isolate ISA-specific code. The detector and all other sources remain at the
# platform baseline ISA, including machines with no AVX OS context support.
if(MSVC)
    if(CMAKE_SIZEOF_VOID_P EQUAL 8 AND NOT CMAKE_GENERATOR_PLATFORM MATCHES "ARM" AND NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(ARM64|arm64|aarch64)$")
        set_source_files_properties(Source/UnisonSawAvx2.cpp PROPERTIES COMPILE_OPTIONS "/arch:AVX2;/fp:precise")
    endif()
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(Source/UnisonSawAvx2.cpp PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")
endif()
target_compile_definitions(SpaceInfinity PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(SpaceInfinity PRIVATE SpaceInfinityFactoryBank SpaceInfinityArtwork SpaceInfinitySamples juce::juce_audio_utils juce::juce_dsp juce::juce_cryptography juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

option(SPACE_INFINITY_BUILD_TESTS "Build native smoke tests on other desktop platforms" OFF)
if(WIN32 OR SPACE_INFINITY_BUILD_TESTS)
    juce_add_console_app(SpaceInfinitySmoke PRODUCT_NAME "Space Infinity Smoke")
    juce_generate_juce_header(SpaceInfinitySmoke)
    target_sources(SpaceInfinitySmoke PRIVATE Tests/Smoke.cpp Tests/BassSmoke.cpp Tests/AcidSmoke.cpp Tests/CreativeSmoke.cpp Tests/UsabilitySmoke.cpp Tests/ExtendedSmoke.cpp Tests/PresetSmoke.cpp Tests/StudioSmoke.cpp Tests/TranceBankSmoke.cpp Tests/WorkflowSmoke.cpp Tests/RhythmWorkflowSmoke.cpp Tests/DualLfoSmoke.cpp Tests/OscillatorWorkflowSmoke.cpp Tests/AnalogueExpansionSmoke.cpp Tests/NoiseModeSmoke.cpp Tests/ModulationWorkflowSmoke.cpp Tests/ChorusMeltSmoke.cpp Tests/PitchTravelSmoke.cpp Tests/SoundCharacterSmoke.cpp Tests/SamplerHybridSmoke.cpp Tests/InstalledBankSmoke.cpp Tests/LowWeightSmoke.cpp Tests/EnsembleUnisonSmoke.cpp Tests/SoundUsabilitySmoke.cpp Tests/SecondPassSmoke.cpp Tests/StudioWorkflowSmoke.cpp)
    target_compile_definitions(SpaceInfinitySmoke PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 SPACE_INFINITY_TEST_PRESET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/Presets")
    target_link_libraries(SpaceInfinitySmoke PRIVATE SpaceInfinity SpaceInfinitySamples juce::juce_audio_utils juce::juce_dsp)
    if(APPLE)
        enable_language(OBJCXX)
        target_sources(SpaceInfinitySmoke PRIVATE Tests/MacNativeKeyboardFixture.mm)
        set_property(TARGET SpaceInfinitySmoke PROPERTY OBJCXX_STANDARD 17)
        target_link_libraries(SpaceInfinitySmoke PRIVATE "-framework AppKit")
    endif()
    juce_add_console_app(SpaceInfinitySoundAudit PRODUCT_NAME "Infinity Sound Audit")
    juce_generate_juce_header(SpaceInfinitySoundAudit)
    target_sources(SpaceInfinitySoundAudit PRIVATE Tests/SoundQualityAudit.cpp)
    target_compile_definitions(SpaceInfinitySoundAudit PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(SpaceInfinitySoundAudit PRIVATE SpaceInfinity SpaceInfinitySamples juce::juce_audio_utils juce::juce_dsp)
    add_executable(SpaceInfinityFrameReadCore Tests/FrameReadCore.cpp)
    add_test(NAME SpaceInfinityFrameReadCore COMMAND SpaceInfinityFrameReadCore)
    add_executable(SpaceInfinityRealtimeMediaMailboxCore Tests/RealtimeMediaMailboxCore.cpp)
    target_include_directories(SpaceInfinityRealtimeMediaMailboxCore PRIVATE Source)
    find_package(Threads REQUIRED)
    target_link_libraries(SpaceInfinityRealtimeMediaMailboxCore PRIVATE Threads::Threads)
    add_test(NAME SpaceInfinityRealtimeMediaMailboxCore COMMAND SpaceInfinityRealtimeMediaMailboxCore)
    add_test(NAME SpaceInfinityMediaContention COMMAND SpaceInfinitySmoke --media-contention-tests)

    add_executable(SpaceInfinityAvx2ParityCore Tests/UnisonSawAvx2Core.cpp Source/UnisonSawAvx2.cpp Source/UnisonSawCpu.cpp)
    target_include_directories(SpaceInfinityAvx2ParityCore PRIVATE Source)
    if(MSVC)
        target_compile_options(SpaceInfinityAvx2ParityCore PRIVATE /fp:precise)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(SpaceInfinityAvx2ParityCore PRIVATE -ffp-contract=off)
    endif()
    add_test(NAME SpaceInfinityAvx2ParityCore COMMAND SpaceInfinityAvx2ParityCore)
    add_executable(SpaceInfinityTopMipBoundaryCore Tests/TopMipBoundaryCore.cpp)
    target_include_directories(SpaceInfinityTopMipBoundaryCore PRIVATE Source)
    add_test(NAME SpaceInfinityTopMipBoundaryCore COMMAND SpaceInfinityTopMipBoundaryCore)
    if(APPLE)
        add_executable(SpaceInfinityNeonParityCore Tests/NeonParityCore.cpp)
        add_test(NAME SpaceInfinityNeonParityCore COMMAND SpaceInfinityNeonParityCore)
    endif()
    add_executable(SpaceInfinityFourXVoiceCore Tests/FourXVoiceCore.cpp)
    add_test(NAME SpaceInfinityFourXVoiceCore COMMAND SpaceInfinityFourXVoiceCore)
    add_executable(SpaceInfinitySoundRefinementCore Tests/SoundRefinementCore.cpp)
    add_test(NAME SpaceInfinitySoundRefinementCore COMMAND SpaceInfinitySoundRefinementCore)
    add_executable(SpaceInfinityAnaloguePrecisionCore Tests/AnaloguePrecisionCore.cpp)
    add_test(NAME SpaceInfinityAnaloguePrecisionCore COMMAND SpaceInfinityAnaloguePrecisionCore)
    juce_add_console_app(SpaceInfinityAnalogueWaveProbe PRODUCT_NAME "Infinity Analogue Wave Probe")
    juce_generate_juce_header(SpaceInfinityAnalogueWaveProbe)
    target_sources(SpaceInfinityAnalogueWaveProbe PRIVATE Tests/AnalogueWaveProbe.cpp)
    target_compile_definitions(SpaceInfinityAnalogueWaveProbe PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(SpaceInfinityAnalogueWaveProbe PRIVATE SpaceInfinity SpaceInfinitySamples juce::juce_audio_utils juce::juce_dsp)
    add_test(NAME SpaceInfinityAnalogueWaveProbe COMMAND SpaceInfinityAnalogueWaveProbe)
    add_executable(SpaceInfinityDelayRepeatCore Tests/DelayRepeatCore.cpp)
    add_test(NAME SpaceInfinityDelayRepeatCore COMMAND SpaceInfinityDelayRepeatCore)
    add_executable(SpaceInfinitySampleReadCore Tests/SampleReadCore.cpp)
    add_test(NAME SpaceInfinitySampleReadCore COMMAND SpaceInfinitySampleReadCore)
    add_executable(SpaceInfinitySampleFidelityCore Tests/SampleFidelityCore.cpp)
    add_test(NAME SpaceInfinitySampleFidelityCore COMMAND SpaceInfinitySampleFidelityCore)
    add_executable(SpaceInfinityAnalogueResponseCore Tests/AnalogueResponseCore.cpp)
    add_test(NAME SpaceInfinityAnalogueResponseCore COMMAND SpaceInfinityAnalogueResponseCore)
    juce_add_console_app(SpaceInfinityMappedSampleTests PRODUCT_NAME "Infinity Mapped Sample Tests")
    juce_generate_juce_header(SpaceInfinityMappedSampleTests)
    target_sources(SpaceInfinityMappedSampleTests PRIVATE Tests/MappedSamples.cpp)
    target_compile_definitions(SpaceInfinityMappedSampleTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(SpaceInfinityMappedSampleTests PRIVATE SpaceInfinity SpaceInfinitySamples juce::juce_audio_utils juce::juce_dsp)
    add_test(NAME SpaceInfinityMappedSamples COMMAND SpaceInfinityMappedSampleTests)
    add_executable(SpaceInfinityAnalogueProbe Tests/AnalogueProbe.cpp)
    add_executable(SpaceInfinityExtendedCore Tests/ExtendedCore.cpp)
    add_executable(SpaceInfinityCharacterFilterCore Tests/CharacterFilterCore.cpp)
    add_executable(SpaceInfinityCpuStage2Core Tests/CpuStage2Core.cpp)
    add_test(NAME SpaceInfinityCpuStage2Core COMMAND SpaceInfinityCpuStage2Core)
    add_executable(SpaceInfinityCpuStage3Core Tests/CpuStage3Core.cpp)
    add_test(NAME SpaceInfinityCpuStage3Core COMMAND SpaceInfinityCpuStage3Core)
    add_executable(SpaceInfinitySignatureCore Tests/SignatureVoicingCore.cpp)
    add_test(NAME SpaceInfinitySignatureCore COMMAND SpaceInfinitySignatureCore)
    add_test(NAME SpaceInfinitySignatureHost COMMAND SpaceInfinitySmoke --signature-sound-tests)
    add_executable(SpaceInfinityVoiceExtensionsCore Tests/VoiceExtensionsCore.cpp)
    add_test(NAME SpaceInfinityVoiceExtensionsCore COMMAND SpaceInfinityVoiceExtensionsCore)
    add_executable(SpaceInfinityMusicalTailCore Tests/MusicalTailCore.cpp)
    add_test(NAME SpaceInfinityMusicalTailCore COMMAND SpaceInfinityMusicalTailCore)
    add_executable(SpaceInfinityPremiumDryCore Tests/PremiumDryCore.cpp)
    add_test(NAME SpaceInfinityPremiumDryCore COMMAND SpaceInfinityPremiumDryCore)
    add_executable(SpaceInfinityPremiumFilterMotionCore Tests/PremiumFilterMotionCore.cpp)
    add_test(NAME SpaceInfinityPremiumFilterMotionCore COMMAND SpaceInfinityPremiumFilterMotionCore)
    # Full bank audit is opt-in because it renders all 119 sounds, including chords.
    add_custom_target(SpaceInfinityPremiumFactoryAudit
        COMMAND $<TARGET_FILE:SpaceInfinitySoundAudit> "${CMAKE_CURRENT_BINARY_DIR}/PremiumFactoryAudit" collection-premium-dry 1 501 "${SPACE_INFINITY_PREMIUM_FACTORY_BANK}"
        DEPENDS SpaceInfinitySoundAudit VERBATIM)
    add_test(NAME SpaceInfinityPremiumDryHost COMMAND SpaceInfinitySmoke --premium-dry-tests)
    add_test(NAME SpaceInfinityCharacterFilterCore COMMAND SpaceInfinityCharacterFilterCore)
    if(MSVC)
        target_compile_options(SpaceInfinityExtendedCore PRIVATE /UNDEBUG)
    else()
        target_compile_options(SpaceInfinityExtendedCore PRIVATE -UNDEBUG)
    endif()
    enable_testing()
    add_test(NAME SpaceInfinityPresetFxRack COMMAND SpaceInfinitySmoke --preset-fx-rack-tests)
    target_sources(SpaceInfinitySmoke PRIVATE Tests/SpaceStackSmoke.cpp)
    add_test(NAME SpaceInfinitySpaceStack COMMAND SpaceInfinitySmoke --space-stack-tests "${CMAKE_CURRENT_SOURCE_DIR}/Tests/fixtures/LegacyParameters096.json")
    add_test(NAME SpaceInfinitySecondPass COMMAND SpaceInfinitySmoke --second-pass-tests)
    add_test(NAME SpaceInfinityStudioWorkflow COMMAND SpaceInfinitySmoke --studio-workflow-tests)
    add_test(NAME SpaceInfinityTranceArp COMMAND SpaceInfinitySmoke --arp-tests)
    add_test(NAME SpaceInfinitySamplePan COMMAND SpaceInfinitySmoke --sample-pan-tests)
    add_test(NAME SpaceInfinityLowWeight COMMAND SpaceInfinitySmoke --low-weight-tests)
    add_test(NAME SpaceInfinityLiveEdits COMMAND SpaceInfinitySmoke --live-edit-tests)
    add_test(NAME SpaceInfinityCircuitVoicing COMMAND SpaceInfinitySmoke --circuit-voicing-tests)
    add_test(NAME SpaceInfinityEnsembleUnison COMMAND SpaceInfinitySmoke --ensemble-unison-tests)
    add_test(NAME SpaceInfinityUnisonCache COMMAND SpaceInfinitySmoke --unison-render-tests)
    add_test(NAME SpaceInfinitySoundUsability COMMAND SpaceInfinitySmoke --sound-usability-tests)
    juce_add_console_app(SpaceInfinityReview PRODUCT_NAME "Infinity Bank Review")
    juce_generate_juce_header(SpaceInfinityReview)
    target_sources(SpaceInfinityReview PRIVATE ../scripts/overhaul20261202/ReviewBank.cpp)
    target_compile_definitions(SpaceInfinityReview PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(SpaceInfinityReview PRIVATE SpaceInfinity SpaceInfinitySamples juce::juce_audio_utils juce::juce_dsp)
    add_test(NAME SpaceInfinityInstalledBank COMMAND SpaceInfinitySmoke --installed-bank-tests "${CMAKE_CURRENT_SOURCE_DIR}/Presets/FactoryRetirement.json")
    add_test(NAME SpaceInfinitySamplerHybrid COMMAND SpaceInfinitySmoke --sampler-hybrid-tests)
    add_test(NAME SpaceInfinityHeritageBank COMMAND SpaceInfinitySmoke --bank-zip-tests "${CMAKE_CURRENT_SOURCE_DIR}/Presets/Heritage200/SPACE_INFINITY_Heritage_200.zip")
    add_test(NAME SpaceInfinityExtendedCore COMMAND SpaceInfinityExtendedCore)
    add_test(NAME SpaceInfinityLushBank COMMAND SpaceInfinitySmoke --lush-bank-tests "${CMAKE_CURRENT_SOURCE_DIR}/Presets/Lush20/SPACE_INFINITY_Lush_Trance_20.zip")
    add_test(NAME SpaceInfinitySoundCharacter COMMAND SpaceInfinitySmoke --sound-character-tests)
    # The four retired-bank audition suites remain historical source fixtures.
    # Core DSP, sampler, FX and the Init-only migration suite stay active.
    add_test(NAME SpaceInfinityAcidDrive COMMAND SpaceInfinitySmoke --acid-tests)
    add_test(NAME SpaceInfinityCreativeWorkflow COMMAND SpaceInfinitySmoke --creative-tests)
    add_test(NAME SpaceInfinityUsability COMMAND SpaceInfinitySmoke --usability-tests)
    add_test(NAME SpaceInfinitySmoke COMMAND SpaceInfinitySmoke)
    add_test(NAME SpaceInfinityHardwareUI COMMAND SpaceInfinitySmoke --ui-only)
    add_test(NAME SpaceInfinityPresetManagement COMMAND SpaceInfinitySmoke --preset-tests)
    add_test(NAME SpaceInfinityExtendedSmoke COMMAND SpaceInfinitySmoke --extended-tests)
    add_test(NAME SpaceInfinityAnalogueExpansion COMMAND SpaceInfinitySmoke --analogue-expansion-tests)
    add_test(NAME SpaceInfinityOscillatorWorkflow COMMAND SpaceInfinitySmoke --oscillator-workflow-tests)
    add_test(NAME SpaceInfinityPitchTravel COMMAND SpaceInfinitySmoke --pitch-travel-tests)
    add_test(NAME SpaceInfinityChorusMelt COMMAND SpaceInfinitySmoke --chorus-melt-tests)
    add_test(NAME SpaceInfinityModulationWorkflow COMMAND SpaceInfinitySmoke --modulation-workflow-tests)
    add_test(NAME SpaceInfinityNoiseModes COMMAND SpaceInfinitySmoke --noise-mode-tests)
    add_test(NAME SpaceInfinityDualLFO COMMAND SpaceInfinitySmoke --dual-lfo-tests)
    add_test(NAME SpaceInfinityRhythmWorkflow COMMAND SpaceInfinitySmoke --rhythm-workflow-tests)
    add_test(NAME SpaceInfinityWorkflow COMMAND SpaceInfinitySmoke --workflow-tests)
    add_test(NAME SpaceInfinityStudioSmoke COMMAND SpaceInfinitySmoke --studio-tests)
    add_test(NAME SpaceInfinityAnalogueProbe COMMAND SpaceInfinityAnalogueProbe)
    # These two capture real desktop windows. Keep other windows from obscuring
    # the native DPI/logo checks while independent DSP/state checks run in pairs.
    # InstalledBank writes a synthetic sidecar in the shared Smoke executable
    # resource directory; SamplerHybrid and other tests expect it absent.
    # Serialize the writer against all other tests instead of weakening the checks.
    set_tests_properties(SpaceInfinitySmoke SpaceInfinityHardwareUI SpaceInfinityInstalledBank SpaceInfinityMediaContention PROPERTIES RUN_SERIAL TRUE)
endif()




