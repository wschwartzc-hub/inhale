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
