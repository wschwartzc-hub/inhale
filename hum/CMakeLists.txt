# HUM: de la voz a los acordes (hermano de INHALE y EXHALE).
# Se compila desde el CMakeLists.txt de la raíz, que ya trae JUCE.

project(Hum VERSION 0.1.0 LANGUAGES C CXX)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/product.env" HUM_ENV_LINES REGEX "^[A-Z_]+=")
foreach(line IN LISTS HUM_ENV_LINES)
    if (line MATCHES "^([A-Z_]+)=\"?([^\"]*)\"?$")
        set(HUM_${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
    endif()
endforeach()

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)

# Teoría y géneros: no dependen del audio ni de la interfaz.
set(HUM_GENRE_DATA
    Source/genres/data/Pop.cpp
    Source/genres/data/Trap.cpp
    Source/genres/data/RnB.cpp
    Source/genres/data/NeoSoul.cpp
    Source/genres/data/Reggaeton.cpp
    Source/genres/data/Dembow.cpp
    Source/genres/data/Afrobeats.cpp
    Source/genres/data/Amapiano.cpp
    Source/genres/data/House.cpp
    Source/genres/data/LoFi.cpp
    Source/genres/data/Gospel.cpp
    Source/genres/data/Drill.cpp
    Source/genres/data/Bachata.cpp
    Source/genres/data/Corridos.cpp
    Source/genres/data/Salsa.cpp
    Source/genres/data/Balada.cpp
    Source/genres/data/Edm.cpp
    Source/genres/data/Cine.cpp
    Source/genres/data/Jazz.cpp
    Source/genres/data/Rock.cpp)

set(HUM_CORE
    Source/theory/Theory.cpp
    Source/genres/Genres.cpp
    ${HUM_GENRE_DATA})

set(HUM_ANALYSIS
    Source/analysis/Pitch.cpp
    Source/analysis/Notes.cpp)

set(HUM_ENGINE
    Source/engine/Colors.cpp
    Source/engine/Harmonizer.cpp
    Source/engine/Voicing.cpp
    Source/engine/Performance.cpp)

# ---------------------------------------------------------------------------------------------
# Prueba del motor de armonía en los 20 géneros (HumEngineCheck --show muestra lo que propone).
if (INHALE_BUILD_TESTS)
    juce_add_console_app(HumEngineCheck PRODUCT_NAME "HumEngineCheck")
    target_sources(HumEngineCheck PRIVATE tests/EngineCheck.cpp ${HUM_CORE} ${HUM_ANALYSIS} ${HUM_ENGINE})
    target_include_directories(HumEngineCheck PRIVATE Source)
    target_compile_definitions(HumEngineCheck PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
    if (MSVC)
        target_compile_options(HumEngineCheck PRIVATE /utf-8)
    endif()
    target_link_libraries(HumEngineCheck PRIVATE
        juce::juce_audio_basics
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
endif()

# ---------------------------------------------------------------------------------------------
# Prueba del análisis de la voz con tarareos sintéticos (o: HumAnalysisCheck toma.wav).
if (INHALE_BUILD_TESTS)
    juce_add_console_app(HumAnalysisCheck PRODUCT_NAME "HumAnalysisCheck")
    target_sources(HumAnalysisCheck PRIVATE tests/AnalysisCheck.cpp Source/theory/Theory.cpp ${HUM_ANALYSIS})
    target_include_directories(HumAnalysisCheck PRIVATE Source)
    target_compile_definitions(HumAnalysisCheck PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
    if (MSVC)
        target_compile_options(HumAnalysisCheck PRIVATE /utf-8)
    endif()
    target_link_libraries(HumAnalysisCheck PRIVATE
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
endif()

# ---------------------------------------------------------------------------------------------
# Comprobación de la teoría y de la biblioteca de géneros (compila en segundos).
#   HumGenreCheck                 todo
#   HumGenreCheck --genre pop     solo un género
#   HumGenreCheck --dump pop C    lista las progresiones de un género en una tonalidad
if (INHALE_BUILD_TESTS)
    juce_add_console_app(HumGenreCheck PRODUCT_NAME "HumGenreCheck")
    target_sources(HumGenreCheck PRIVATE tests/GenreCheck.cpp ${HUM_CORE})
    target_include_directories(HumGenreCheck PRIVATE Source)
    target_compile_definitions(HumGenreCheck PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
    if (MSVC)
        target_compile_options(HumGenreCheck PRIVATE /utf-8)
    endif()
    target_link_libraries(HumGenreCheck PRIVATE
        juce::juce_core
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
endif()

# ---------------------------------------------------------------------------------------------
# Sonido de prueba (piano, piano eléctrico, pad, cuerdas, órgano y pluck): lo usa el plugin.
#   HumSynthCheck            revisa los 6 sonidos a 44.1 y 96 kHz
#   HumSynthCheck carpeta    además guarda un WAV por sonido
set(HUM_SYNTH Source/synth/PreviewSynth.cpp)
# Prueba del sonido de prueba (genera WAV para escucharlo).
if (INHALE_BUILD_TESTS)
    juce_add_console_app(HumSynthCheck PRODUCT_NAME "HumSynthCheck")
    target_sources(HumSynthCheck PRIVATE tests/SynthCheck.cpp Source/synth/PreviewSynth.cpp)
    target_include_directories(HumSynthCheck PRIVATE Source)
    target_compile_definitions(HumSynthCheck PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
    if (MSVC)
        target_compile_options(HumSynthCheck PRIVATE /utf-8)
    endif()
    target_link_libraries(HumSynthCheck PRIVATE
        juce::juce_audio_basics
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
endif()

# ---------------------------------------------------------------------------------------------
# El plugin. Recibe la voz (entrada de audio), deja pasar el audio y manda acordes, bajo y melodía
# como MIDI; además los hace sonar con el sonido de prueba.
set(HUM_FORMATS VST3 Standalone)
if (APPLE)
    list(APPEND HUM_FORMATS AU)
endif()

set(HUM_ICON "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png")
if (NOT EXISTS "${HUM_ICON}")
    set(HUM_ICON "${CMAKE_CURRENT_SOURCE_DIR}/../Resources/icon.png")
endif()

juce_add_plugin(Hum
    VERSION                 ${PROJECT_VERSION}
    COMPANY_NAME            "${HUM_COMPANY_NAME}"
    COMPANY_WEBSITE         "${INHALE_WEBSITE}"
    COMPANY_EMAIL           "${INHALE_CONTACT_EMAIL}"
    COMPANY_COPYRIGHT       "Copyright ${INHALE_YEAR} ${HUM_COMPANY_NAME}. All rights reserved."
    BUNDLE_ID               "${HUM_BUNDLE_ID}"
    PLUGIN_MANUFACTURER_CODE Ecoa
    PLUGIN_CODE             Humc
    FORMATS                 ${HUM_FORMATS}
    PRODUCT_NAME            "${HUM_PRODUCT_NAME}"
    ICON_BIG                "${HUM_ICON}"
    DESCRIPTION             "From voice to chords: sing or hum and get MIDI chords, bass and melody"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "HUM listens to your voice to turn what you sing into chords."
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       TRUE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${INHALE_COPY_AFTER_BUILD}
    VST3_CATEGORIES         Fx Generator
    AU_MAIN_TYPE            kAudioUnitType_MusicEffect)

set(HUM_SHARED
    ${ROOT}/Source/I18n.cpp
    ${ROOT}/Source/dsp/Take.cpp
    ${ROOT}/Source/ui/Theme.cpp
    ${ROOT}/Source/ui/Controls.cpp)

set(HUM_SOURCES
    ${HUM_SHARED}
    ${HUM_CORE}
    ${HUM_ANALYSIS}
    ${HUM_ENGINE}
    ${HUM_SYNTH}
    Source/HumParams.cpp
    Source/HumPresets.cpp
    Source/HumProcessor.cpp
    Source/HumEditor.cpp
    Source/ui/HumDisplays.cpp
    Source/ui/HumToolbar.cpp)

target_sources(Hum PRIVATE ${HUM_SOURCES})
target_include_directories(Hum PRIVATE Source ${ROOT}/Source)

set(HUM_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_FLAC=1
    JUCE_USE_OGGVORBIS=1
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    INHALE_YEAR=${INHALE_YEAR}
    ECO_PANEL_ARGB=0xff553a3c
    "ECO_APP_NAME=\"HUM\"")

target_compile_definitions(Hum PUBLIC ${HUM_DEFINITIONS})
if (MSVC)
    target_compile_options(Hum PRIVATE /utf-8)
endif()

target_link_libraries(Hum
    PRIVATE
        InhaleAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------------------------
# Pruebas del plugin entero: estado, de un tarareo a acordes, MIDI exportado y capturas de la interfaz.
if (INHALE_BUILD_TESTS)
    juce_add_console_app(HumTests PRODUCT_NAME "HumTests")
    target_sources(HumTests PRIVATE tests/HumTests.cpp ${HUM_SOURCES})
    target_include_directories(HumTests PRIVATE Source ${ROOT}/Source)
    target_compile_definitions(HumTests PRIVATE
        ${HUM_DEFINITIONS}
        "JucePlugin_Name=\"${HUM_PRODUCT_NAME}\""
        "JucePlugin_Manufacturer=\"${HUM_COMPANY_NAME}\""
        "JucePlugin_VersionString=\"${PROJECT_VERSION}\""
        JucePlugin_Build_Standalone=0
        JUCE_MODAL_LOOPS_PERMITTED=1
        INHALE_TESTS=1
        HUM_TESTS=1)
    if (MSVC)
        target_compile_options(HumTests PRIVATE /utf-8)
    endif()
    target_link_libraries(HumTests PRIVATE
        InhaleAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
endif()
