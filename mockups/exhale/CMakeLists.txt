# Maqueta de la interfaz de EXHALE (solo dibujo, sin audio). Genera PNG de la interfaz y el catálogo en Markdown.
#
#   cmake -S mockups/exhale -B build-mockup -DJUCE_PATH=/ruta/a/JUCE   (o sin JUCE_PATH: se descarga)
#   cmake --build build-mockup
#   build-mockup/ExhaleMockup_artefacts/ExhaleMockup mockups/exhale/renders --doc mockups/exhale/EFECTOS.md
#
# En Linux sin pantalla: xvfb-run -a <comando>
cmake_minimum_required(VERSION 3.22)
project(ExhaleMockup VERSION 0.0.1 LANGUAGES C CXX)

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

juce_add_console_app(ExhaleMockup PRODUCT_NAME "ExhaleMockup")
target_sources(ExhaleMockup PRIVATE Mockup.cpp ${ROOT}/exhale/Source/Catalog.cpp ui/Theme.cpp)
target_include_directories(ExhaleMockup PRIVATE ${ROOT}/exhale/Source)
target_compile_definitions(ExhaleMockup PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(ExhaleMockup PRIVATE
    InhaleAssets
    juce::juce_gui_basics
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
