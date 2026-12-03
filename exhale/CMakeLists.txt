# EXHALE: throws de efecto sobre palabras de una toma (hermano de INHALE).
# Se compila desde el CMakeLists.txt de la raíz, que ya trae JUCE.

project(Exhale VERSION 0.1.0 LANGUAGES C CXX)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/product.env" EXHALE_ENV_LINES REGEX "^[A-Z_]+=")
foreach(line IN LISTS EXHALE_ENV_LINES)
    if (line MATCHES "^([A-Z_]+)=\"?([^\"]*)\"?$")
        set(EXHALE_${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
    endif()
endforeach()

set(EXHALE_FORMATS VST3 Standalone)
if (APPLE)
    list(APPEND EXHALE_FORMATS AU)
endif()

set(EXHALE_ICON "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png")
if (NOT EXISTS "${EXHALE_ICON}")
    set(EXHALE_ICON "${CMAKE_CURRENT_SOURCE_DIR}/../Resources/icon.png")
endif()

juce_add_plugin(Exhale
    VERSION                 ${PROJECT_VERSION}
    COMPANY_NAME            "${EXHALE_COMPANY_NAME}"
    COMPANY_WEBSITE         "${INHALE_WEBSITE}"
    COMPANY_EMAIL           "${INHALE_CONTACT_EMAIL}"
    COMPANY_COPYRIGHT       "Copyright ${INHALE_YEAR} ${EXHALE_COMPANY_NAME}. All rights reserved."
    BUNDLE_ID               "${EXHALE_BUNDLE_ID}"
    PLUGIN_MANUFACTURER_CODE Ecoa
    PLUGIN_CODE             Exhl
    FORMATS                 ${EXHALE_FORMATS}
    PRODUCT_NAME            "${EXHALE_PRODUCT_NAME}"
    ICON_BIG                "${EXHALE_ICON}"
    DESCRIPTION             "Throw generator: momentary effects on single words of a take"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "EXHALE records your voice so you can put effects on single words."
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${INHALE_COPY_AFTER_BUILD}
    VST3_CATEGORIES         Fx Delay
    AU_MAIN_TYPE            kAudioUnitType_Effect)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)

# Código compartido con INHALE (toma, ritmos, piezas de DSP, idioma, dibujo y controles)
set(EXHALE_SHARED
    ${ROOT}/Source/I18n.cpp
    ${ROOT}/Source/Params.cpp
    ${ROOT}/Source/dsp/Take.cpp
    ${ROOT}/Source/dsp/Patterns.cpp
    ${ROOT}/Source/dsp/Blocks.cpp
    ${ROOT}/Source/ui/Theme.cpp
    ${ROOT}/Source/ui/Controls.cpp)

set(EXHALE_FX
    Source/fx/ExDsp.cpp
    Source/fx/Effects.cpp
    Source/fx/Echo.cpp
    Source/fx/Space.cpp
    Source/fx/Motion.cpp
    Source/fx/Stereo.cpp
    Source/fx/Pitch.cpp
    Source/fx/Texture.cpp
    Source/fx/Rhythm.cpp
    Source/fx/Filter.cpp
    Source/fx/Special.cpp)

set(EXHALE_SOURCES
    ${EXHALE_SHARED}
    ${EXHALE_FX}
    Source/Catalog.cpp
    Source/ExParams.cpp
    Source/ExPresets.cpp
    Source/Render.cpp
    Source/ExProcessor.cpp
    Source/ExEditor.cpp
    Source/ui/ExDisplays.cpp
    Source/ui/ExToolbar.cpp)

target_sources(Exhale PRIVATE ${EXHALE_SOURCES})
target_include_directories(Exhale PRIVATE Source ${ROOT}/Source)

set(EXHALE_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_FLAC=1
    JUCE_USE_OGGVORBIS=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    INHALE_YEAR=${INHALE_YEAR}
    ECO_PANEL_ARGB=0xff4d4f51
    "ECO_APP_NAME=\"EXHALE\"")

target_compile_definitions(Exhale PUBLIC ${EXHALE_DEFINITIONS})
if (MSVC)
    target_compile_options(Exhale PRIVATE /utf-8)
endif()

target_link_libraries(Exhale
    PRIVATE
        InhaleAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------------------------
# Pruebas: todos los efectos, el render y el estado; también genera capturas de la interfaz.
if (INHALE_BUILD_TESTS)
    juce_add_console_app(ExhaleTests PRODUCT_NAME "ExhaleTests")
    target_sources(ExhaleTests PRIVATE tests/ExhaleTests.cpp ${EXHALE_SOURCES})
    target_include_directories(ExhaleTests PRIVATE Source ${ROOT}/Source)
    target_compile_definitions(ExhaleTests PRIVATE
        ${EXHALE_DEFINITIONS}
        "JucePlugin_Name=\"${EXHALE_PRODUCT_NAME}\""
        "JucePlugin_Manufacturer=\"${EXHALE_COMPANY_NAME}\""
        "JucePlugin_VersionString=\"${PROJECT_VERSION}\""
        JucePlugin_Build_Standalone=0
        JUCE_MODAL_LOOPS_PERMITTED=1
        INHALE_TESTS=1
        EXHALE_TESTS=1)
    if (MSVC)
        target_compile_options(ExhaleTests PRIVATE /utf-8)
    endif()
    target_link_libraries(ExhaleTests PRIVATE
        InhaleAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
endif()

# Prueba rápida solo de los efectos (compila en segundos; no necesita la interfaz).
if (INHALE_BUILD_TESTS)
    juce_add_console_app(ExhaleFxCheck PRODUCT_NAME "ExhaleFxCheck")
    target_sources(ExhaleFxCheck PRIVATE tests/FxCheck.cpp ${EXHALE_FX} Source/Catalog.cpp
        ${ROOT}/Source/dsp/Patterns.cpp ${ROOT}/Source/dsp/Blocks.cpp ${ROOT}/Source/Params.cpp ${ROOT}/Source/I18n.cpp)
    target_include_directories(ExhaleFxCheck PRIVATE Source ${ROOT}/Source)
    target_compile_definitions(ExhaleFxCheck PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 INHALE_TESTS=1
        "JucePlugin_Name=\"EXHALE\"" JucePlugin_Build_Standalone=0)
    if (MSVC)
        target_compile_options(ExhaleFxCheck PRIVATE /utf-8)
    endif()
    target_link_libraries(ExhaleFxCheck PRIVATE
        juce::juce_audio_processors
        juce::juce_audio_formats
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
endif()
