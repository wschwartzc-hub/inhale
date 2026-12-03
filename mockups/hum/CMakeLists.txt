# Maqueta de la interfaz de HUM (solo dibujo, sin audio): usa las piezas reales de INHALE/EXHALE (Source/ui)
# y guarda la interfaz en PNG, en español e inglés, con cada color de panel propuesto.
#
#   cmake -S mockups/hum -B build-hum-mockup -G Ninja -DJUCE_PATH=/ruta/a/JUCE   (o sin JUCE_PATH: se descarga)
#   cmake --build build-hum-mockup
#   xvfb-run -a build-hum-mockup/HumMockupOliva_artefacts/HumMockupOliva mockups/hum/renders -oliva
#
# En Linux sin pantalla: xvfb-run -a <comando>
cmake_minimum_required(VERSION 3.22)
project(HumMockup VERSION 0.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(JUCE_PATH "" CACHE PATH "Ruta a una copia local de JUCE (opcional)")
if (JUCE_PATH)
    add_subdirectory(${JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.15
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
juce_add_binary_data(InhaleAssets
    HEADER_NAME InhaleAssets.h
    NAMESPACE   InhaleAssets
    SOURCES
        ${ROOT}/Resources/fonts/Jost-Regular.ttf
        ${ROOT}/Resources/fonts/Jost-Medium.ttf)

# Un programa por color de panel (el color es fijo en cada compilación, como en los plugins).
foreach(variant IN ITEMS "Oliva;0xff4c5140" "Salvia;0xff46524d" "Granate;0xff553a3c")
    list(GET variant 0 name)
    list(GET variant 1 argb)
    set(target HumMockup${name})
    juce_add_console_app(${target} PRODUCT_NAME "${target}")
    target_sources(${target} PRIVATE Mockup.cpp ${ROOT}/Source/ui/Theme.cpp ${ROOT}/Source/ui/Controls.cpp)
    target_include_directories(${target} PRIVATE ${ROOT}/Source)
    target_compile_definitions(${target} PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 ECO_PANEL_ARGB=${argb})
    target_link_libraries(${target} PRIVATE
        InhaleAssets
        juce::juce_audio_processors
        juce::juce_gui_basics
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
endforeach()
