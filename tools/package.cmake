# 바이너리 SDK 패키지를 만든다 (Debug + Release 를 한 패키지에, 심볼은 별도 아카이브).
#
#   cmake -DPRESET=windows-msvc [-DOUTPUT_DIR=out/packages] -P tools/package.cmake
#
# 앞서 빌드되어 있어야 한다: cmake --build --preset <PRESET>-debug / -release (스크립트가 다시 빌드하지 않는다)
# 결과 (OUTPUT_DIR):
#   Imagoryta-<ver>-<platform>[-shared]/            include · lib · bin · lib/cmake/Imagoryta · docs · licenses ·
#                                                   share/imagoryta/examples · manifest.json · checksums.sha256
#   Imagoryta-<ver>-<platform>[-shared].zip         (Windows) / .tar.gz (그 밖)
#   Imagoryta-<ver>-<platform>[-shared]-symbols.zip (MSVC — PDB)
#   *.sha256                                        아카이브 자체의 체크섬
# Axiontela 는 패키지에 넣지 않는다 — lib/cmake/Imagoryta/axiontela.lock.json 이 고정 버전 · SHA-256 을 가리킨다.
# stb 는 라이브러리 안에 정적으로 컴파일되어 있다 (헤더를 배포하지 않는다, 라이선스는 licenses/ 에).
cmake_minimum_required(VERSION 3.28)

get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
if(NOT PRESET)
    message(FATAL_ERROR "usage: cmake -DPRESET=<configure preset> -P tools/package.cmake")
endif()
if(NOT OUTPUT_DIR)
    set(OUTPUT_DIR "${ROOT}/out/packages")
endif()
get_filename_component(OUTPUT_DIR "${OUTPUT_DIR}" ABSOLUTE BASE_DIR "${ROOT}")
set(BUILD_DIR "${ROOT}/build/${PRESET}")
if(NOT EXISTS "${BUILD_DIR}/CMakeCache.txt")
    message(FATAL_ERROR "not configured: ${BUILD_DIR} (run cmake --preset ${PRESET})")
endif()

load_cache("${BUILD_DIR}" READ_WITH_PREFIX C_ IMAGORYTA_MSVC_STATIC_RUNTIME)
file(STRINGS "${BUILD_DIR}/CMakeFiles/imagoryta-package-info.txt" info_lines)
foreach(line IN LISTS info_lines)
    if(line MATCHES "^([A-Z_]+)=(.*)$")
        set(INFO_${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
    endif()
endforeach()

set(name "Imagoryta-${INFO_VERSION}-${INFO_PLATFORM}")
if(INFO_LIBRARY_TYPE STREQUAL "shared")
    string(APPEND name "-shared")
endif()
set(stage "${OUTPUT_DIR}/${name}")
set(symstage "${OUTPUT_DIR}/${name}-symbols")
file(REMOVE_RECURSE "${stage}" "${symstage}")

foreach(config Debug Release)
    execute_process(COMMAND "${CMAKE_COMMAND}" --install "${BUILD_DIR}" --config ${config} --prefix "${stage}"
        --component Development RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "install (${config}) failed — build it first: cmake --build --preset ${PRESET}-<config>")
    endif()
    if(INFO_MSVC)
        execute_process(COMMAND "${CMAKE_COMMAND}" --install "${BUILD_DIR}" --config ${config} --prefix "${symstage}"
            --component Symbols RESULT_VARIABLE rc)
    endif()
endforeach()

# 개발 환경의 절대 경로가 남지 않았는가 (텍스트 파일: CMake 설정 · 헤더 · 문서 · 예제)
file(GLOB_RECURSE text_files "${stage}/*.cmake" "${stage}/*.hpp" "${stage}/*.h" "${stage}/*.md" "${stage}/*.txt"
    "${stage}/*.json")
foreach(root_path IN ITEMS "${ROOT}" "${BUILD_DIR}")
    string(REPLACE "/" "\\" root_native "${root_path}")
    foreach(f IN LISTS text_files)
        file(READ "${f}" content)
        string(FIND "${content}" "${root_path}" p1)
        string(FIND "${content}" "${root_native}" p2)
        if(NOT p1 EQUAL -1 OR NOT p2 EQUAL -1)
            message(FATAL_ERROR "absolute development path '${root_path}' found in ${f}")
        endif()
    endforeach()
endforeach()

# 라이브러리 목록 · 체크섬
file(GLOB_RECURSE all_files RELATIVE "${stage}" "${stage}/*")
list(SORT all_files)
set(checksums "")
set(libs_json "")
foreach(f IN LISTS all_files)
    file(SHA256 "${stage}/${f}" h)
    string(APPEND checksums "${h}  ${f}\n")
    if(f MATCHES "^(lib|bin)/[^/]+\\.(lib|a|dll|so[.0-9]*|dylib)$")
        if(libs_json)
            string(APPEND libs_json ",\n    ")
        endif()
        string(APPEND libs_json "{\"file\": \"${f}\", \"sha256\": \"${h}\"}")
    endif()
endforeach()

set(codecs_json "")
foreach(c IN LISTS INFO_CODECS)
    if(codecs_json)
        string(APPEND codecs_json ", ")
    endif()
    string(APPEND codecs_json "\"${c}\"")
endforeach()
file(READ "${ROOT}/axiontela.lock.json" lock)
string(JSON ax_sha ERROR_VARIABLE ax_err GET "${lock}" sdks Axiontela packages ${INFO_PLATFORM} sha256)
if(ax_err)
    set(ax_sha "")
endif()
if(INFO_C_API)
    set(c_api_json "{\"header\": \"include/imagoryta/c_api/imagoryta.h\", \"abiVersion\": ${INFO_C_ABI_VERSION}}")
else()
    set(c_api_json "null")
endif()

string(TIMESTAMP now "%Y-%m-%dT%H:%M:%SZ" UTC)
set(runtime "n/a")
if(INFO_MSVC)
    if(C_IMAGORYTA_MSVC_STATIC_RUNTIME)
        set(runtime "static (/MT, /MTd)")
    else()
        set(runtime "dynamic (/MD, /MDd)")
    endif()
endif()
file(WRITE "${stage}/manifest.json" "{
  \"format\": 1,
  \"name\": \"Imagoryta\",
  \"version\": \"${INFO_VERSION}\",
  \"gitCommit\": \"${INFO_GIT_COMMIT}\",
  \"createdUtc\": \"${now}\",
  \"os\": \"${INFO_OS}\",
  \"architecture\": \"${INFO_ARCH}\",
  \"compiler\": {\"id\": \"${INFO_COMPILER_ID}\", \"version\": \"${INFO_COMPILER_VERSION}\"},
  \"cxxStandard\": 23,
  \"abi\": {\"tag\": \"${INFO_ABI_TAG}\", \"compatibility\": \"same MAJOR.MINOR (0.x)\", \"msvcRuntime\": \"${runtime}\"},
  \"configurations\": [\"Debug\", \"Release\"],
  \"debugPostfix\": \"d\",
  \"libraryType\": \"${INFO_LIBRARY_TYPE}\",
  \"target\": \"Imagoryta::Imagoryta\",
  \"codecs\": [${codecs_json}],
  \"backends\": [\"scalar\"],
  \"cApi\": ${c_api_json},
  \"dependencies\": [{\"name\": \"Axiontela\", \"version\": \"${INFO_AXIONTELA_VERSION}\", \"components\": [\"Base\", \"IO\"], \"match\": \"exact\", \"packageSha256\": \"${ax_sha}\", \"lockfile\": \"lib/cmake/Imagoryta/axiontela.lock.json\"}],
  \"embeddedThirdParty\": [{\"name\": \"stb_image\", \"version\": \"2.34\"}, {\"name\": \"stb_image_write\", \"version\": \"1.19\"}],
  \"libraries\": [
    ${libs_json}
  ],
  \"checksums\": \"checksums.sha256\"
}
")
file(SHA256 "${stage}/manifest.json" mh)
string(APPEND checksums "${mh}  manifest.json\n")
file(WRITE "${stage}/checksums.sha256" "${checksums}")

if(INFO_OS STREQUAL "windows")
    set(ext zip)
    set(fmt zip)
else()
    set(ext tar.gz)
    set(fmt gnutar)
endif()
function(make_archive dir out)
    get_filename_component(base "${dir}" NAME)
    file(REMOVE "${out}")
    if(fmt STREQUAL "zip")
        execute_process(COMMAND "${CMAKE_COMMAND}" -E tar cf "${out}" --format=zip "${base}"
            WORKING_DIRECTORY "${OUTPUT_DIR}" RESULT_VARIABLE rc)
    else()
        execute_process(COMMAND "${CMAKE_COMMAND}" -E tar czf "${out}" "${base}"
            WORKING_DIRECTORY "${OUTPUT_DIR}" RESULT_VARIABLE rc)
    endif()
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "archive failed: ${out}")
    endif()
    file(SHA256 "${out}" h)
    get_filename_component(fname "${out}" NAME)
    file(WRITE "${out}.sha256" "${h}  ${fname}\n")
    message(STATUS "package: ${out}")
endfunction()
make_archive("${stage}" "${OUTPUT_DIR}/${name}.${ext}")
if(INFO_MSVC AND EXISTS "${symstage}")
    make_archive("${symstage}" "${OUTPUT_DIR}/${name}-symbols.${ext}")
endif()
