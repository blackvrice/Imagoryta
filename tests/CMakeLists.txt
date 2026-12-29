add_library(imagoryta_doctest_main STATIC main.cpp)
target_include_directories(imagoryta_doctest_main SYSTEM PUBLIC third_party)
target_compile_definitions(imagoryta_doctest_main PUBLIC DOCTEST_CONFIG_USE_STD_HEADERS)
target_compile_features(imagoryta_doctest_main PUBLIC cxx_std_23)

set(_imgt_unit_sources
    unit/test_core.cpp
    unit/test_processing.cpp
    unit/test_transform.cpp
    unit/test_analysis.cpp
    unit/test_threads.cpp
    unit/test_v0_2.cpp)
if(IMAGORYTA_ENABLE_PNG AND IMAGORYTA_ENABLE_JPEG AND IMAGORYTA_ENABLE_BMP)
    list(APPEND _imgt_unit_sources unit/test_codec.cpp unit/test_codec_variants.cpp)
endif()
add_executable(imagoryta_tests ${_imgt_unit_sources})
target_include_directories(imagoryta_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(imagoryta_tests PRIVATE Imagoryta::Imagoryta imagoryta_doctest_main imagoryta_warnings)
find_package(Threads REQUIRED)
target_link_libraries(imagoryta_tests PRIVATE Threads::Threads)
if(NOT (IMAGORYTA_ENABLE_PNG AND IMAGORYTA_ENABLE_JPEG AND IMAGORYTA_ENABLE_BMP))
    # 코덱 없는 빌드에서는 코덱을 쓰는 스레드 시험을 건너뛴다
    target_compile_definitions(imagoryta_tests PRIVATE IMAGORYTA_TESTS_NO_CODECS=1)
endif()
add_test(NAME imagoryta_tests COMMAND imagoryta_tests)
set_tests_properties(imagoryta_tests PROPERTIES LABELS unit)

if(IMAGORYTA_ENABLE_C_API AND IMAGORYTA_ENABLE_PNG AND IMAGORYTA_ENABLE_JPEG)
    add_executable(imagoryta_c_api_tests c_api/test_c_api.c)
    set_target_properties(imagoryta_c_api_tests PROPERTIES LINKER_LANGUAGE CXX) # 정적 라이브러리의 C++ 런타임
    target_link_libraries(imagoryta_c_api_tests PRIVATE Imagoryta::Imagoryta imagoryta_warnings)
    add_test(NAME imagoryta_c_api_tests COMMAND imagoryta_c_api_tests WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(imagoryta_c_api_tests PROPERTIES LABELS "c_api")
endif()

if(IMAGORYTA_ENABLE_PNG AND IMAGORYTA_ENABLE_JPEG AND IMAGORYTA_ENABLE_BMP)
    add_executable(imagoryta_codec_fuzz fuzz/codec_fuzz.cpp)
    target_link_libraries(imagoryta_codec_fuzz PRIVATE Imagoryta::Imagoryta imagoryta_warnings)
    add_test(NAME imagoryta_codec_fuzz COMMAND imagoryta_codec_fuzz 20000 12345)
    set_tests_properties(imagoryta_codec_fuzz PROPERTIES LABELS fuzz)
endif()
