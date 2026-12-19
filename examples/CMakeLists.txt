# Imagoryta 예제. 소스 트리 안 (Imagoryta 빌드의 일부) 과 설치 패키지 밖 (독립 프로젝트) 모두에서 빌드된다.
#   독립 빌드: cmake -S <package>/share/imagoryta/examples -B build -DCMAKE_PREFIX_PATH=<package>
if(NOT TARGET Imagoryta::Imagoryta)
    cmake_minimum_required(VERSION 3.28)
    project(ImagorytaExamples LANGUAGES C CXX)
    set(CMAKE_CXX_STANDARD 23)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
    if(MSVC)
        add_compile_options(/utf-8)
    endif()
    find_package(Imagoryta 0.1 CONFIG REQUIRED)
    set(_imgt_has_c_api ${Imagoryta_HAS_C_API})
    set(_imgt_codecs ${Imagoryta_CODECS})
else()
    set(_imgt_has_c_api ${IMAGORYTA_ENABLE_C_API})
    set(_imgt_codecs "")
    foreach(_c IN ITEMS PNG JPEG BMP)
        if(IMAGORYTA_ENABLE_${_c})
            list(APPEND _imgt_codecs ${_c})
        endif()
    endforeach()
endif()

set(_imgt_examples
    image_information
    format_conversion
    image_resize
    image_crop_rotate
    histogram
    image_composition
    roi_statistics
    camera_buffer)
# 코덱이 필요한 예제
if("PNG" IN_LIST _imgt_codecs AND "JPEG" IN_LIST _imgt_codecs AND "BMP" IN_LIST _imgt_codecs)
    list(APPEND _imgt_examples load_save scientific_16bit)
endif()

foreach(name IN LISTS _imgt_examples)
    add_executable(example_${name} ${name}.cpp)
    target_link_libraries(example_${name} PRIVATE Imagoryta::Imagoryta)
endforeach()

if(_imgt_has_c_api AND "PNG" IN_LIST _imgt_codecs)
    add_executable(example_c_api c_api_example.c)
    set_target_properties(example_c_api PROPERTIES LINKER_LANGUAGE CXX)
    target_link_libraries(example_c_api PRIVATE Imagoryta::Imagoryta)
    list(APPEND _imgt_examples c_api)
endif()

# Windows 공유 라이브러리 패키지로 독립 빌드할 때: 실행 파일 옆에 DLL 을 복사한다
if(WIN32 AND Imagoryta_LIBRARY_TYPE STREQUAL "shared")
    foreach(name IN LISTS _imgt_examples)
        add_custom_command(TARGET example_${name} POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different $<TARGET_RUNTIME_DLLS:example_${name}>
                    $<TARGET_FILE_DIR:example_${name}>
            COMMAND_EXPAND_LISTS)
    endforeach()
endif()
