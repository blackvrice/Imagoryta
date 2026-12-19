# 설치 · export. 빌드 트리와 설치 트리가 같은 타깃 이름 (Imagoryta::Imagoryta) 을 쓴다.
# tools/package.cmake 가 이 규칙으로 Debug + Release 를 한 패키지에 담는다.

set(IMAGORYTA_CMAKE_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/cmake/Imagoryta")

install(TARGETS Imagoryta
    EXPORT ImagorytaTargets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT Development
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT Development
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT Development
    INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")

install(DIRECTORY "${PROJECT_SOURCE_DIR}/include/imagoryta"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}" COMPONENT Development
    FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h")
install(FILES "${IMAGORYTA_GENERATED_INCLUDE_DIR}/imagoryta/core/Version.hpp"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/imagoryta/core" COMPONENT Development)

# 디버그 심볼 (MSVC 정적 라이브러리의 컴파일 PDB · 공유 라이브러리의 링크 PDB) — 별도 컴포넌트 Symbols
if(MSVC)
    install(DIRECTORY "${PROJECT_BINARY_DIR}/pdb/$<CONFIG>/"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT Symbols
        FILES_MATCHING PATTERN "*.pdb")
    if(BUILD_SHARED_LIBS)
        install(FILES "$<TARGET_PDB_FILE:Imagoryta>" DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT Symbols OPTIONAL)
    endif()
endif()

install(EXPORT ImagorytaTargets
    NAMESPACE Imagoryta::
    DESTINATION "${IMAGORYTA_CMAKE_INSTALL_DIR}"
    COMPONENT Development)

file(READ "${PROJECT_SOURCE_DIR}/axiontela.lock.json" _imgt_lock)
string(JSON IMAGORYTA_AXIONTELA_VERSION GET "${_imgt_lock}" sdks Axiontela version)
if(BUILD_SHARED_LIBS)
    set(IMAGORYTA_LIBRARY_TYPE shared)
else()
    set(IMAGORYTA_LIBRARY_TYPE static)
endif()
set(IMAGORYTA_CODECS "")
foreach(_c IN ITEMS PNG JPEG BMP)
    if(IMAGORYTA_ENABLE_${_c})
        list(APPEND IMAGORYTA_CODECS ${_c})
    endif()
endforeach()
set(IMAGORYTA_HAS_C_API ${IMAGORYTA_ENABLE_C_API})
configure_package_config_file(cmake/ImagorytaConfig.cmake.in
    "${PROJECT_BINARY_DIR}/ImagorytaConfig.cmake"
    INSTALL_DESTINATION "${IMAGORYTA_CMAKE_INSTALL_DIR}")
# 0.x: MINOR 가 같아야 호환 (ABI 가 MINOR 마다 바뀔 수 있다)
write_basic_package_version_file("${PROJECT_BINARY_DIR}/ImagorytaConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMinorVersion)
install(FILES
    "${PROJECT_BINARY_DIR}/ImagorytaConfig.cmake"
    "${PROJECT_BINARY_DIR}/ImagorytaConfigVersion.cmake"
    "${PROJECT_SOURCE_DIR}/axiontela.lock.json"
    "${PROJECT_SOURCE_DIR}/cmake/AxiontelaDependency.cmake"
    DESTINATION "${IMAGORYTA_CMAKE_INSTALL_DIR}"
    COMPONENT Development)

install(FILES LICENSE README.md CHANGELOG.md VERSION DESTINATION "." COMPONENT Development)
install(FILES THIRD_PARTY_NOTICES.md DESTINATION "licenses" COMPONENT Development)
install(FILES LICENSE DESTINATION "licenses" RENAME Imagoryta-LICENSE.txt COMPONENT Development)
install(FILES third_party/stb/LICENSE DESTINATION "licenses" RENAME stb-LICENSE.txt COMPONENT Development)
install(DIRECTORY "${PROJECT_SOURCE_DIR}/docs/" DESTINATION "docs" COMPONENT Development FILES_MATCHING PATTERN "*.md")
# 사용 예제 소스 (패키지만으로 빌드할 수 있는 독립 CMake 프로젝트)
install(DIRECTORY "${PROJECT_SOURCE_DIR}/examples/" DESTINATION "share/imagoryta/examples" COMPONENT Development
    FILES_MATCHING PATTERN "*.cpp" PATTERN "*.c" PATTERN "*.hpp" PATTERN "CMakeLists.txt")

# tools/package.cmake 가 읽는 패키지 식별 정보 (Axiontela 와 같은 플랫폼 ID 규칙)
_axiontela_dep_platform_id(_imgt_platform)
string(REGEX MATCH "^[a-z]+" _imgt_os "${_imgt_platform}")
string(REGEX REPLACE "^[a-z]+-([a-z0-9_]+)-.*$" "\\1" _imgt_arch "${_imgt_platform}")
if(MSVC)
    set(_imgt_is_msvc 1)
else()
    set(_imgt_is_msvc "")
endif()
file(WRITE "${PROJECT_BINARY_DIR}/CMakeFiles/imagoryta-package-info.txt"
"VERSION=${PROJECT_VERSION}
PLATFORM=${_imgt_platform}
OS=${_imgt_os}
ARCH=${_imgt_arch}
COMPILER_ID=${CMAKE_CXX_COMPILER_ID}
COMPILER_VERSION=${CMAKE_CXX_COMPILER_VERSION}
ABI_TAG=${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
C_ABI_VERSION=${IMAGORYTA_C_ABI_VERSION}
GIT_COMMIT=${IMAGORYTA_GIT_COMMIT}
LIBRARY_TYPE=${IMAGORYTA_LIBRARY_TYPE}
AXIONTELA_VERSION=${IMAGORYTA_AXIONTELA_VERSION}
CODECS=${IMAGORYTA_CODECS}
C_API=${IMAGORYTA_ENABLE_C_API}
MSVC=${_imgt_is_msvc}
")
