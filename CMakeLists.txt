cmake_minimum_required(VERSION 3.20)
project(GenerativeArena VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- FFGL SDK (Resolume), versão fixa
include(FetchContent)
FetchContent_Declare(ffgl
    GIT_REPOSITORY https://github.com/resolume/ffgl.git
    GIT_TAG        5b6e07840277df9ec35a228b9eb067636316350f
    SOURCE_SUBDIR  _sem_cmake_   # só queremos as fontes; o CMake do SDK não é usado
)
FetchContent_MakeAvailable(ffgl)
set(FFGL_LIB ${ffgl_SOURCE_DIR}/source/lib)

set(SOURCES
    src/GenerativeArena.cpp
    src/GenerativeShader.h
    src/AudioAnalyzer.h
    ${FFGL_LIB}/FFGLSDK.cpp
)

if(WIN32)
    add_library(GenerativeArena SHARED ${SOURCES} src/GenerativeArena.def)
    target_compile_definitions(GenerativeArena PRIVATE GLEW_STATIC _CRT_SECURE_NO_WARNINGS NOMINMAX)
    target_include_directories(GenerativeArena PRIVATE ${ffgl_SOURCE_DIR}/deps/glew-2.1.0/include)
    target_link_libraries(GenerativeArena PRIVATE
        ${ffgl_SOURCE_DIR}/deps/glew-2.1.0/lib/Release/x64/glew32s.lib
        opengl32)
    # runtime estático: não precisa do Visual C++ Redistributable
    set_property(TARGET GenerativeArena PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    set_target_properties(GenerativeArena PROPERTIES PREFIX "" OUTPUT_NAME "GenerativeArena")
elseif(APPLE)
    add_library(GenerativeArena MODULE ${SOURCES})
    set_target_properties(GenerativeArena PROPERTIES
        BUNDLE TRUE
        BUNDLE_EXTENSION bundle
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/cmake/Info.plist.in
        MACOSX_BUNDLE_GUI_IDENTIFIER com.tiagoventura.generativearena
        XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER com.tiagoventura.generativearena
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION})
    target_compile_definitions(GenerativeArena PRIVATE GL_SILENCE_DEPRECATION TARGET_OS_MAC=1)
    target_link_libraries(GenerativeArena PRIVATE "-framework OpenGL" "-framework Cocoa")
else()
    # Linux: só para testar a compilação (o Resolume não corre em Linux)
    find_package(GLEW REQUIRED)
    find_package(OpenGL REQUIRED)
    add_library(GenerativeArena SHARED ${SOURCES})
    target_link_libraries(GenerativeArena PRIVATE GLEW::GLEW OpenGL::GL)
endif()

target_include_directories(GenerativeArena PRIVATE ${FFGL_LIB} src)
