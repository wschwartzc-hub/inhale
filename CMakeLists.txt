cmake_minimum_required(VERSION 3.22)

project(Inhale VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (APPLE)
    # Binario universal (Apple Silicon + Intel), macOS 11 o más nuevo
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
    if (NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()

# ---------------------------------------------------------------------------------------------
# JUCE: se descarga solo. Si ya lo tienes, pasa -DINHALE_JUCE_PATH=/ruta/a/JUCE
set(INHALE_JUCE_PATH "" CACHE PATH "Ruta a una copia local de JUCE (opcional)")

if (INHALE_JUCE_PATH)
    add_subdirectory(${INHALE_JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.15
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------------------------------------
# Nombre, fabricante e identificador salen de product.env
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/product.env" INHALE_ENV_LINES REGEX "^[A-Z_]+=")
foreach(line IN LISTS INHALE_ENV_LINES)
    if (line MATCHES "^([A-Z_]+)=\"?([^\"]*)\"?$")
        set(INHALE_${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
    endif()
endforeach()
string(TIMESTAMP INHALE_YEAR "%Y")

set(INHALE_FORMATS VST3 Standalone)
if (APPLE)
    list(APPEND INHALE_FORMATS AU)
endif()

# En Mac copiamos el plugin a ~/Library/Audio/Plug-Ins al compilar (no en servidores de CI).
set(INHALE_COPY_AFTER_BUILD FALSE)
if (APPLE AND NOT DEFINED ENV{CI})
    set(INHALE_COPY_AFTER_BUILD TRUE)
endif()

juce_add_plugin(Inhale
    COMPANY_NAME            "${INHALE_COMPANY_NAME}"
    COMPANY_WEBSITE         "${INHALE_WEBSITE}"
    COMPANY_EMAIL           "${INHALE_CONTACT_EMAIL}"
    COMPANY_COPYRIGHT       "Copyright ${INHALE_YEAR} ${INHALE_COMPANY_NAME}. All rights reserved."
    BUNDLE_ID               "${INHALE_BUNDLE_ID}"
    PLUGIN_MANUFACTURER_CODE Ecoa
    PLUGIN_CODE             Inhl
    FORMATS                 ${INHALE_FORMATS}
    PRODUCT_NAME            "${INHALE_PRODUCT_NAME}"
    ICON_BIG                "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png"
    DESCRIPTION             "Swell generator: the effect that plays before the word"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "INHALE records your voice to build the swell that plays before each word."
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${INHALE_COPY_AFTER_BUILD}
    VST3_CATEGORIES         Fx Reverb
    AU_MAIN_TYPE            kAudioUnitType_Effect)

set(INHALE_SOURCES
    Source/I18n.cpp
    Source/Params.cpp
    Source/Presets.cpp
    Source/dsp/Take.cpp
    Source/dsp/Patterns.cpp
    Source/dsp/Blocks.cpp
    Source/dsp/SwellRenderer.cpp
    Source/ui/Theme.cpp
    Source/ui/Controls.cpp
    Source/ui/Displays.cpp
    Source/ui/Toolbar.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_sources(Inhale PRIVATE ${INHALE_SOURCES})

# Tipografía de la interfaz (se incrusta dentro del plugin)
juce_add_binary_data(InhaleAssets
    HEADER_NAME InhaleAssets.h
    NAMESPACE   InhaleAssets
    SOURCES
        Resources/fonts/Jost-Regular.ttf
        Resources/fonts/Jost-Medium.ttf)
set_target_properties(InhaleAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(INHALE_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_FLAC=1
    JUCE_USE_OGGVORBIS=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    INHALE_YEAR=${INHALE_YEAR})

target_compile_definitions(Inhale PUBLIC ${INHALE_DEFINITIONS})

# Los textos tienen acentos: en Windows hay que decirle al compilador que el código está en UTF-8.
if (MSVC)
    target_compile_options(Inhale PRIVATE /utf-8)
endif()

target_link_libraries(Inhale
    PRIVATE
        InhaleAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------------------------
# Herramienta de pruebas (opcional): verifica el audio y genera capturas de la interfaz.
option(INHALE_BUILD_TESTS "Compilar la herramienta de pruebas" OFF)

if (INHALE_BUILD_TESTS)
    juce_add_console_app(InhaleTests PRODUCT_NAME "InhaleTests")
    target_sources(InhaleTests PRIVATE tests/InhaleTests.cpp ${INHALE_SOURCES})
    target_include_directories(InhaleTests PRIVATE Source)
    target_compile_definitions(InhaleTests PRIVATE
        ${INHALE_DEFINITIONS}
        "JucePlugin_Name=\"${INHALE_PRODUCT_NAME}\""
        "JucePlugin_Manufacturer=\"${INHALE_COMPANY_NAME}\""
        "JucePlugin_VersionString=\"${PROJECT_VERSION}\""
        JucePlugin_Build_Standalone=0
        JUCE_MODAL_LOOPS_PERMITTED=1
        INHALE_TESTS=1)
    if (MSVC)
        target_compile_options(InhaleTests PRIVATE /utf-8)
    endif()
    target_link_libraries(InhaleTests PRIVATE
        InhaleAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
endif()

# ---------------------------------------------------------------------------------------------
# EXHALE (throws de efecto sobre palabras): plugin hermano, comparte la toma, los ritmos y las piezas de la interfaz.
option(ECO_BUILD_EXHALE "Compilar también EXHALE" ON)
if (ECO_BUILD_EXHALE)
    add_subdirectory(exhale)
endif()

# ---------------------------------------------------------------------------------------------
# HUM (de la voz a los acordes): plugin hermano, comparte la toma y las piezas de la interfaz.
option(ECO_BUILD_HUM "Compilar también HUM" ON)
if (ECO_BUILD_HUM)
    add_subdirectory(hum)
endif()
