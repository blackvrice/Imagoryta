# 패키지 소비자 시험 — 설치된 (또는 압축을 푼) Imagoryta 패키지만으로 빌드한다. 소스 트리를 보지 않는다.
#   cmake -S tests/consumer -B build/consumer -DCMAKE_PREFIX_PATH=<package dir>
cmake_minimum_required(VERSION 3.28)
project(ImagorytaConsumer LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
if(MSVC)
    add_compile_options(/utf-8)
endif()

find_package(Imagoryta 0.1 CONFIG REQUIRED)
message(STATUS "Imagoryta ${Imagoryta_VERSION} (${Imagoryta_LIBRARY_TYPE}, codecs: ${Imagoryta_CODECS}, C API: ${Imagoryta_HAS_C_API}) — Axiontela ${Imagoryta_AXIONTELA_VERSION}")

add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE Imagoryta::Imagoryta)

enable_testing()
add_test(NAME consumer COMMAND consumer)

if(Imagoryta_HAS_C_API)
    # 순수 C 소비자 (C 컴파일러로 imagoryta.h 만 포함). C++ 런타임 링크를 위해 링커 언어는 CXX.
    add_executable(consumer_c main.c)
    target_link_libraries(consumer_c PRIVATE Imagoryta::Imagoryta)
    set_target_properties(consumer_c PROPERTIES LINKER_LANGUAGE CXX)
    add_test(NAME consumer_c COMMAND consumer_c)
endif()

# 공유 라이브러리 패키지: 실행 파일 옆에 DLL 을 복사한다
if(WIN32 AND Imagoryta_LIBRARY_TYPE STREQUAL "shared")
    foreach(t consumer consumer_c)
        if(TARGET ${t})
            add_custom_command(TARGET ${t} POST_BUILD
                COMMAND "${CMAKE_COMMAND}" -E copy_if_different $<TARGET_RUNTIME_DLLS:${t}> $<TARGET_FILE_DIR:${t}>
                COMMAND_EXPAND_LISTS)
        endif()
    endforeach()
endif()
