cmake_minimum_required(VERSION 3.22)

# Must be set before project() so it applies to every target on macOS.
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(NexGen VERSION 2.1.3 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------------------------------
# Options (the NexGen Builder sets these for you)
#   NEXGEN_DEVELOPER_BUILD  ON  = unlocked forever, no trial (for you while developing)
#                           OFF = release build: 30-day trial, then the OCR Audio license key
#   NEXGEN_BANK_DIR         folder of sounds compiled into the plugin (Builder > SOUND BANK > Select)
# ---------------------------------------------------------------------------------------------------
option(NEXGEN_DEVELOPER_BUILD "Unlocked developer build (no licensing)" ON)
option(NEXGEN_BUILD_TESTS "Build the offline render test" OFF)
set(NEXGEN_BANK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/BankSource" CACHE PATH "Sound bank folder compiled into the plugin")
option(NEXGEN_EMBED_BANK "Copy the sound bank into every plugin bundle (off for installers, which install it once to a shared folder)" ON)
set(NEXGEN_PREBUILT_BANK "" CACHE FILEPATH "A ready-made NexGen.ngbank to use instead of compiling NEXGEN_BANK_DIR (the cloud build uses this)")
set(NEXGEN_JUCE_TAG "9.0.6" CACHE STRING "JUCE git tag to download")

# JUCE: use ./JUCE if present, otherwise download it (needs git + internet the first time).
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG ${NEXGEN_JUCE_TAG} GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(NEXGEN_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND NEXGEN_FORMATS AU)
endif()

juce_add_plugin(NexGen
    PRODUCT_NAME "NexGen"
    COMPANY_NAME "OCR Audio"
    DESCRIPTION "NexGen PCM sound module by OCR Audio"
    BUNDLE_ID "com.ocraudio.nexgen"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/nexgen_icon.png"
    PLUGIN_MANUFACTURER_CODE Ocra
    PLUGIN_CODE Nxg1
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Sampler
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    FORMATS ${NEXGEN_FORMATS})

# Fonts, logo and factory presets are compiled into the plugin
file(GLOB NEXGEN_PRESET_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Bank/Presets/Factory/*.json")
juce_add_binary_data(NexGenData SOURCES
    assets/nexgen_crown_amber.png
    assets/fonts/BarlowSemiCondensed-Medium.ttf
    assets/fonts/BarlowSemiCondensed-SemiBold.ttf
    assets/fonts/BarlowSemiCondensed-Bold.ttf
    assets/fonts/BarlowSemiCondensed-Black.ttf
    assets/fonts/BarlowSemiCondensed-BlackItalic.ttf
    ${NEXGEN_PRESET_FILES})

set(NEXGEN_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Parameters.cpp
    Source/engine/SampleBank.cpp
    Source/engine/Voice.cpp
    Source/engine/NexGenSynth.cpp
    Source/engine/Machine.cpp
    Source/engine/FXRack.cpp
    Source/engine/NoteFX.cpp
    Source/engine/CharacterFX.cpp
    Source/engine/MixBus.cpp
    Source/presets/PresetManager.cpp
    Source/ocr_licensing/OCRLicensing.cpp
    Source/gui/Theme.cpp
    Source/gui/Neon.cpp
    Source/gui/NexGenLookAndFeel.cpp
    Source/gui/LCDDisplay.cpp
    Source/gui/Controls.cpp
    Source/gui/Pages.cpp
    Source/gui/Browser.cpp
    Source/gui/BankPanel.cpp)

target_sources(NexGen PRIVATE ${NEXGEN_SOURCES})
target_include_directories(NexGen PRIVATE Source)
target_compile_definitions(NexGen PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    OCR_FORCE_DEVELOPER_BUILD=$<BOOL:${NEXGEN_DEVELOPER_BUILD}>)
target_link_libraries(NexGen
    PRIVATE
        NexGenData
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_cryptography
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(NEXGEN_DEVELOPER_BUILD)
    message(STATUS "NexGen: DEVELOPER build (unlocked, no licensing)")
else()
    message(STATUS "NexGen: RELEASE build (30-day trial + OCR Audio license)")
endif()

# ---------------------------------------------------------------------------------------------------
# Sound bank: NexGenBankCompiler packs NEXGEN_BANK_DIR into NexGen.ngbank, which is copied into every
# plugin format (VST3/AU/app bundles: Contents/Resources, Windows app: next to the .exe).
# ---------------------------------------------------------------------------------------------------
juce_add_console_app(NexGenBankCompiler PRODUCT_NAME "NexGenBankCompiler")
target_sources(NexGenBankCompiler PRIVATE tools/bankc/NexGenBankCompiler.cpp)
target_compile_definitions(NexGenBankCompiler PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_FLAC=1)
target_link_libraries(NexGenBankCompiler PRIVATE juce::juce_audio_formats PUBLIC juce::juce_recommended_config_flags)

set(NEXGEN_BANK_FILE "${CMAKE_BINARY_DIR}/NexGen.ngbank")
set(NEXGEN_HAVE_BANK OFF)
if(NEXGEN_PREBUILT_BANK AND EXISTS "${NEXGEN_PREBUILT_BANK}")
    message(STATUS "NexGen: using the ready-made sound bank ${NEXGEN_PREBUILT_BANK}")
    add_custom_target(NexGenBank ALL
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${NEXGEN_PREBUILT_BANK}" "${NEXGEN_BANK_FILE}"
        COMMENT "Copying the NexGen sound bank"
        VERBATIM)
    set(NEXGEN_HAVE_BANK ON)
elseif(IS_DIRECTORY "${NEXGEN_BANK_DIR}")
    message(STATUS "NexGen: compiling sound bank from ${NEXGEN_BANK_DIR}")
    add_custom_target(NexGenBank ALL
        COMMAND NexGenBankCompiler --in "${NEXGEN_BANK_DIR}" --meta "${CMAKE_CURRENT_SOURCE_DIR}/Bank/bank.json"
                                   --presets "${CMAKE_CURRENT_SOURCE_DIR}/Bank/Presets/Factory"
                                   --out "${NEXGEN_BANK_FILE}"
        COMMENT "Compiling the NexGen sound bank"
        VERBATIM)
    add_dependencies(NexGenBank NexGenBankCompiler)
    set(NEXGEN_HAVE_BANK ON)
endif()
if(NEXGEN_HAVE_BANK AND NOT NEXGEN_EMBED_BANK)
    message(STATUS "NexGen: sound bank NOT copied into the plugins (NEXGEN_EMBED_BANK=OFF) - the installer puts it in the shared folder")
elseif(NEXGEN_HAVE_BANK)

    foreach(fmt IN LISTS NEXGEN_FORMATS)
        if(TARGET NexGen_${fmt})
            add_dependencies(NexGen_${fmt} NexGenBank)
            get_target_property(artefact NexGen_${fmt} JUCE_PLUGIN_ARTEFACT_FILE)
            if(fmt STREQUAL "Standalone" AND NOT APPLE)
                set(bank_dest "$<TARGET_FILE_DIR:NexGen_Standalone>")                  # next to NexGen.exe
            elseif(fmt STREQUAL "Standalone" AND APPLE)
                set(bank_dest "$<TARGET_BUNDLE_DIR:NexGen_Standalone>/Contents/Resources")
            elseif(artefact)
                set(bank_dest "${artefact}/Contents/Resources")                       # VST3 / AU bundles
            else()
                set(bank_dest "$<TARGET_BUNDLE_DIR:NexGen_${fmt}>/Contents/Resources")
            endif()
            add_custom_command(TARGET NexGen_${fmt} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "${bank_dest}"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${NEXGEN_BANK_FILE}" "${bank_dest}/NexGen.ngbank"
                COMMENT "Putting the sound bank into NexGen ${fmt}")
        endif()
    endforeach()
elseif(NEXGEN_EMBED_BANK)
    message(WARNING "NexGen: no sound bank folder at ${NEXGEN_BANK_DIR}. "
                    "Add your banks in the NexGen Builder (SOUND BANKS > Add bank folder(s)) - the plugin will load without sounds.")
endif()

# ---------------------------------------------------------------------------------------------------
# Optional offline render test: cmake -DNEXGEN_BUILD_TESTS=ON
# ---------------------------------------------------------------------------------------------------
if(NEXGEN_BUILD_TESTS)
    juce_add_console_app(NexGenRenderTest PRODUCT_NAME "NexGenRenderTest")
    target_sources(NexGenRenderTest PRIVATE tests/RenderTest.cpp ${NEXGEN_SOURCES})
    target_include_directories(NexGenRenderTest PRIVATE Source)
    target_compile_definitions(NexGenRenderTest PRIVATE
        JucePlugin_Name="NexGen" JucePlugin_VersionString="${PROJECT_VERSION}"
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 OCR_FORCE_DEVELOPER_BUILD=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(NexGenRenderTest PRIVATE NexGenData
        juce::juce_audio_utils juce::juce_audio_formats juce::juce_cryptography juce::juce_dsp
        juce::juce_recommended_config_flags)
    if(NEXGEN_HAVE_BANK)
        add_dependencies(NexGenRenderTest NexGenBank)
        add_custom_command(TARGET NexGenRenderTest POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${NEXGEN_BANK_FILE}" "$<TARGET_FILE_DIR:NexGenRenderTest>/NexGen.ngbank")
    endif()
endif()
