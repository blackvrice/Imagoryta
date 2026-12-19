cmake_minimum_required(VERSION 3.28)
project(Imagoryta VERSION 0.1.0 DESCRIPTION "Cross-platform high-performance image processing SDK" LANGUAGES C CXX)

# Imagoryta — 독립 C++23 이미지 처리 SDK. docs/Architecture.md
#
# 타깃: Imagoryta::Imagoryta (정적 또는 공유 — 하나만 빌드한다)
#   Image Core · Pixel Format · ImageView · 코덱 (PNG · JPEG · BMP) · 변환 · 처리 · 통계 · 합성 · C ABI
#
# 필수 의존성: Axiontela (Base: Result/Error, IO: 파일 읽기 · 원자적 쓰기) — cmake/AxiontelaDependency.cmake
# 내장 서드파티: stb_image / stb_image_write (third_party/stb, 공개 도메인 또는 MIT) — 구현 파일 안에 정적으로만 포함한다.

set(IMAGORYTA_IS_TOP_LEVEL ${PROJECT_IS_TOP_LEVEL})

# --- 라이브러리 형태 -------------------------------------------------------------
option(IMAGORYTA_BUILD_SHARED "Build Imagoryta as a shared library" OFF)
# STATIC 의 기본값은 SHARED 의 반대 (처음 구성할 때 정해진다)
if(IMAGORYTA_BUILD_SHARED)
    set(_imgt_static_default OFF)
else()
    set(_imgt_static_default ON)
endif()
option(IMAGORYTA_BUILD_STATIC "Build Imagoryta as a static library" ${_imgt_static_default})
if(IMAGORYTA_BUILD_SHARED AND IMAGORYTA_BUILD_STATIC)
    message(FATAL_ERROR "Imagoryta: IMAGORYTA_BUILD_SHARED and IMAGORYTA_BUILD_STATIC are exclusive (one build tree = one library type)")
endif()
if(NOT IMAGORYTA_BUILD_SHARED AND NOT IMAGORYTA_BUILD_STATIC)
    message(FATAL_ERROR "Imagoryta: enable IMAGORYTA_BUILD_SHARED or IMAGORYTA_BUILD_STATIC")
endif()
set(BUILD_SHARED_LIBS ${IMAGORYTA_BUILD_SHARED})

option(IMAGORYTA_BUILD_TESTS "Build Imagoryta tests" ${IMAGORYTA_IS_TOP_LEVEL})
option(IMAGORYTA_BUILD_EXAMPLES "Build Imagoryta examples" ${IMAGORYTA_IS_TOP_LEVEL})
option(IMAGORYTA_BUILD_BENCHMARKS "Build Imagoryta benchmarks" ${IMAGORYTA_IS_TOP_LEVEL})
option(IMAGORYTA_INSTALL "Generate install rules" ON)
option(IMAGORYTA_WARNINGS_AS_ERRORS "Treat warnings as errors" OFF)
option(IMAGORYTA_ENABLE_SANITIZERS "ASan (+UBSan on GCC/Clang)" OFF)

# --- 0.1.0 에 구현된 선택 기능 --------------------------------------------------------
option(IMAGORYTA_ENABLE_PNG "PNG codec (stb_image decode, Imagoryta encoder)" ON)
option(IMAGORYTA_ENABLE_JPEG "JPEG codec (stb_image decode, stb_image_write encode)" ON)
option(IMAGORYTA_ENABLE_BMP "BMP codec (stb_image decode, Imagoryta encoder)" ON)
option(IMAGORYTA_ENABLE_C_API "C ABI (imagoryta/c_api/imagoryta.h)" ON)

# --- 예약된 선택 기능 (0.1.0 에는 구현이 없다 — 켜면 구성 단계에서 실패한다) ---------------------
foreach(_imgt_reserved IN ITEMS TIFF WEBP AVIF OPENEXR SCIENTIFIC TEXTURE COMPUTORYTA GRAPHORYTA_INTEROP)
    option(IMAGORYTA_ENABLE_${_imgt_reserved} "Reserved — not implemented in Imagoryta ${PROJECT_VERSION} (see ROADMAP.md)" OFF)
    if(IMAGORYTA_ENABLE_${_imgt_reserved})
        message(FATAL_ERROR "Imagoryta ${PROJECT_VERSION}: IMAGORYTA_ENABLE_${_imgt_reserved} is not implemented yet (see ROADMAP.md)")
    endif()
endforeach()

set(IMAGORYTA_AXIONTELA_MODE "PACKAGE" CACHE STRING "Axiontela dependency mode: PACKAGE | SYSTEM | SOURCE")
set(IMAGORYTA_AXIONTELA_SOURCE_DIR "${PROJECT_SOURCE_DIR}/../Axiontela" CACHE PATH "Axiontela checkout (SOURCE mode)")

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(cmake/ImagorytaCompilerSettings.cmake)
include(cmake/AxiontelaDependency.cmake)

axiontela_dependency(
    MODE ${IMAGORYTA_AXIONTELA_MODE}
    LOCKFILE "${PROJECT_SOURCE_DIR}/axiontela.lock.json"
    SOURCE_DIR "${IMAGORYTA_AXIONTELA_SOURCE_DIR}"
    COMPONENTS Base IO)

# --- 버전 헤더 ---------------------------------------------------------------
set(IMAGORYTA_GENERATED_INCLUDE_DIR "${PROJECT_BINARY_DIR}/generated/include")
if(NOT DEFINED IMAGORYTA_GIT_COMMIT)
    find_package(Git QUIET)
    set(IMAGORYTA_GIT_COMMIT "unknown")
    if(GIT_FOUND AND EXISTS "${PROJECT_SOURCE_DIR}/.git")
        execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse HEAD WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
            OUTPUT_VARIABLE IMAGORYTA_GIT_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        if(NOT IMAGORYTA_GIT_COMMIT)
            set(IMAGORYTA_GIT_COMMIT "unknown")
        endif()
    endif()
endif()
set(IMAGORYTA_C_ABI_VERSION 1)
configure_file(cmake/Version.hpp.in "${IMAGORYTA_GENERATED_INCLUDE_DIR}/imagoryta/core/Version.hpp" @ONLY)

# --- 라이브러리 ---------------------------------------------------------------
add_library(Imagoryta
    src/core/Version.cpp
    src/pixel/PixelFormat.cpp
    src/image/ImageDescriptor.cpp
    src/image/ImageView.cpp
    src/image/Image.cpp
    src/image/PixelAccess.cpp
    src/processing/Convert.cpp
    src/processing/Processing.cpp
    src/transform/Transform.cpp
    src/transform/Resize.cpp
    src/analysis/Statistics.cpp
    src/composition/Blend.cpp
    src/codecs/CodecRegistry.cpp
    src/codecs/HeaderProbe.cpp
    src/io/ImageFile.cpp)
add_library(Imagoryta::Imagoryta ALIAS Imagoryta)
set_target_properties(Imagoryta PROPERTIES
    EXPORT_NAME Imagoryta
    OUTPUT_NAME Imagoryta
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR})

set(_imgt_codec_defs "")
if(IMAGORYTA_ENABLE_PNG OR IMAGORYTA_ENABLE_JPEG OR IMAGORYTA_ENABLE_BMP)
    target_sources(Imagoryta PRIVATE src/codecs/StbBackend.cpp)
    # stb 의 쓰이지 않는 static 함수 경고는 번역 단위 끝에서 나오므로 파일 단위로 끈다
    if(MSVC)
        set_source_files_properties(src/codecs/StbBackend.cpp PROPERTIES COMPILE_OPTIONS "/wd4505")
    else()
        set_source_files_properties(src/codecs/StbBackend.cpp PROPERTIES COMPILE_OPTIONS
            "-Wno-unused-function;-Wno-unused-but-set-variable;-Wno-unused-parameter")
    endif()
endif()
if(IMAGORYTA_ENABLE_PNG)
    target_sources(Imagoryta PRIVATE src/codecs/PngCodec.cpp)
    list(APPEND _imgt_codec_defs IMAGORYTA_HAS_PNG=1)
endif()
if(IMAGORYTA_ENABLE_JPEG)
    target_sources(Imagoryta PRIVATE src/codecs/JpegCodec.cpp)
    list(APPEND _imgt_codec_defs IMAGORYTA_HAS_JPEG=1)
endif()
if(IMAGORYTA_ENABLE_BMP)
    target_sources(Imagoryta PRIVATE src/codecs/BmpCodec.cpp)
    list(APPEND _imgt_codec_defs IMAGORYTA_HAS_BMP=1)
endif()
target_compile_definitions(Imagoryta PRIVATE ${_imgt_codec_defs})

if(IMAGORYTA_ENABLE_C_API)
    target_sources(Imagoryta PRIVATE src/c_api/CApi.cpp)
endif()

if(BUILD_SHARED_LIBS)
    # C ABI 는 명시적으로 내보낸다 (IMGT_API). C++ API 는 CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS 로 내보낸다.
    target_compile_definitions(Imagoryta PUBLIC IMAGORYTA_SHARED PRIVATE IMAGORYTA_BUILDING)
    set_target_properties(Imagoryta PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
endif()

if(MSVC)
    set_target_properties(Imagoryta PROPERTIES
        COMPILE_PDB_NAME Imagoryta
        COMPILE_PDB_NAME_DEBUG Imagorytad
        COMPILE_PDB_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/pdb/$<CONFIG>")
endif()
target_include_directories(Imagoryta PUBLIC
    "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
    "$<BUILD_INTERFACE:${IMAGORYTA_GENERATED_INCLUDE_DIR}>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
target_include_directories(Imagoryta PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_include_directories(Imagoryta SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party/stb")
target_compile_features(Imagoryta PUBLIC cxx_std_23)
# 공개 헤더가 axiontela::Result / Error 를 쓴다 → Base 는 PUBLIC. 파일 입출력 (IO) 은 구현에서만.
target_link_libraries(Imagoryta
    PUBLIC Axiontela::Base
    PRIVATE Axiontela::IO $<BUILD_INTERFACE:imagoryta_warnings>)

if(IMAGORYTA_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
if(IMAGORYTA_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()
if(IMAGORYTA_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()
if(IMAGORYTA_INSTALL)
    include(cmake/ImagorytaInstall.cmake)
endif()
