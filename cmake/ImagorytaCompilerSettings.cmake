# 컴파일러 설정 — Axiontela · Sonoryta 와 같은 기준 (C++23 · 경고 · 런타임 · 새니타이저).
if(NOT CMAKE_CXX_STANDARD)
    set(CMAKE_CXX_STANDARD 23)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
if(NOT CMAKE_C_STANDARD)
    set(CMAKE_C_STANDARD 11) # C ABI 예제 · 시험 (C11)
endif()
set(CMAKE_DEBUG_POSTFIX d)

# Axiontela 패키지와 같은 MSVC 런타임 (/MD) — 섞으면 링크가 깨진다
option(IMAGORYTA_MSVC_STATIC_RUNTIME "Use the static MSVC runtime (/MT) — Axiontela must match" OFF)
if(IMAGORYTA_MSVC_STATIC_RUNTIME)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
endif()

if(IMAGORYTA_BUILD_SHARED)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    set(CMAKE_VISIBILITY_INLINES_HIDDEN OFF)
    if(NOT CMAKE_RUNTIME_OUTPUT_DIRECTORY)
        # 시험 · 예제 실행 파일이 DLL 을 찾도록 한 폴더에 모은다
        set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
    endif()
endif()

add_library(imagoryta_warnings INTERFACE)
if(MSVC)
    target_compile_options(imagoryta_warnings INTERFACE
        $<$<COMPILE_LANGUAGE:CXX>:/W4 /permissive- /Zc:__cplusplus /Zc:preprocessor>
        $<$<COMPILE_LANGUAGE:C>:/W4>)
    if(IMAGORYTA_WARNINGS_AS_ERRORS)
        target_compile_options(imagoryta_warnings INTERFACE /WX)
    endif()
else()
    target_compile_options(imagoryta_warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow
        $<$<COMPILE_LANGUAGE:CXX>:-Wnon-virtual-dtor -Wold-style-cast -Woverloaded-virtual>)
    if(IMAGORYTA_WARNINGS_AS_ERRORS)
        target_compile_options(imagoryta_warnings INTERFACE -Werror)
    endif()
endif()
if(MSVC)
    add_compile_options(/utf-8)
endif()

if(IMAGORYTA_ENABLE_SANITIZERS)
    if(MSVC)
        add_compile_options(/fsanitize=address)
        # 미리 빌드된 Axiontela 패키지 (ASan 아님) 와 링크하려면 컨테이너 주석을 꺼야 한다 (LNK2038 annotate_*).
        add_compile_definitions(_DISABLE_VECTOR_ANNOTATION _DISABLE_STRING_ANNOTATION)
    else()
        add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
        add_link_options(-fsanitize=address,undefined)
    endif()
endif()
