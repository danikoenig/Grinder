cmake_minimum_required(VERSION 3.22)

project(Grinder VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: lokaler Pfad (-DJUCE_PATH=...) oder automatischer Download
if(DEFINED JUCE_PATH)
    add_subdirectory(${JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

# CLAP (Bitwig, Reaper u.a.) ueber clap-juce-extensions
if(NOT GRINDER_NO_CLAP)
    include(FetchContent)
    FetchContent_Declare(
        clap-juce-extensions
        GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
        GIT_TAG main
        GIT_SUBMODULES_RECURSE TRUE
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(clap-juce-extensions)
endif()

# Zwei Varianten aus demselben Code:
#  Grinder             MIDI-Effekt (Bitwig, Logic MIDI FX, Reaper ...)
#  Grinder Instrument  Instrument mit MIDI-Ausgang (Ableton Live: auf eigener Spur, andere Spuren holen "MIDI From")
function(grinder_target target product code bundle au_type is_instr)
    if(is_instr)
        set(midi_fx FALSE)
        set(synth TRUE)
        set(cats Instrument Generator)
    else()
        set(midi_fx TRUE)
        set(synth FALSE)
        set(cats Fx Generator)
    endif()

    juce_add_plugin(${target}
        COMPANY_NAME "Dani Koenig"
        BUNDLE_ID "ch.danikoenig.${bundle}"
        PLUGIN_MANUFACTURER_CODE Dkng
        PLUGIN_CODE ${code}
        FORMATS ${GRINDER_FORMATS}
        AU_MAIN_TYPE ${au_type}
        PRODUCT_NAME "${product}"
        IS_SYNTH ${synth}
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT TRUE
        IS_MIDI_EFFECT ${midi_fx}
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_CATEGORIES ${cats})

    target_sources(${target} PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/Look.cpp)

    target_compile_definitions(${target} PUBLIC
        GRINDER_INSTRUMENT=$<IF:$<BOOL:${is_instr}>,1,0>
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

    target_link_libraries(${target}
        PRIVATE
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endfunction()

if(APPLE)
    set(GRINDER_FORMATS VST3 AU)
else()
    set(GRINDER_FORMATS VST3)
endif()

grinder_target(Grinder     "Grinder"            Grn1 grinder     kAudioUnitType_MIDIProcessor FALSE)
grinder_target(GrinderInst "Grinder Instrument" Grn2 grinderinst kAudioUnitType_MusicDevice   TRUE)

if(NOT GRINDER_NO_CLAP)
    clap_juce_extensions_plugin(TARGET Grinder
        CLAP_ID "ch.danikoenig.grinder"
        CLAP_FEATURES note-effect)

    clap_juce_extensions_plugin(TARGET GrinderInst
        CLAP_ID "ch.danikoenig.grinderinst"
        CLAP_FEATURES instrument note-effect)
endif()

# Optionaler Test (nur lokal): -DGRINDER_TEST_SRC=tests/GuiSnapshot.cpp
if(GRINDER_TEST_SRC)
    add_executable(GrinderTest ${GRINDER_TEST_SRC})
    target_link_libraries(GrinderTest PRIVATE Grinder)
    target_include_directories(GrinderTest PRIVATE $<TARGET_PROPERTY:Grinder,INCLUDE_DIRECTORIES>)
    target_compile_definitions(GrinderTest PRIVATE $<TARGET_PROPERTY:Grinder,COMPILE_DEFINITIONS> JUCE_MODAL_LOOPS_PERMITTED=1)

    # dieselbe Pruefung fuer die Instrument-Variante (Stereo-Ausgang, GRINDER_INSTRUMENT=1)
    add_executable(GrinderInstTest ${GRINDER_TEST_SRC})
    target_link_libraries(GrinderInstTest PRIVATE GrinderInst)
    target_include_directories(GrinderInstTest PRIVATE $<TARGET_PROPERTY:GrinderInst,INCLUDE_DIRECTORIES>)
    target_compile_definitions(GrinderInstTest PRIVATE $<TARGET_PROPERTY:GrinderInst,COMPILE_DEFINITIONS> JUCE_MODAL_LOOPS_PERMITTED=1)
endif()
