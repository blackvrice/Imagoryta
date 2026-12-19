# Installation

## 바이너리 패키지

| 파일 | 내용 |
|---|---|
| `Imagoryta-0.1.0-windows-x64-msvc.zip` | 정적 라이브러리 (Debug `Imagorytad.lib` + Release `Imagoryta.lib`), `/MD` 런타임 |
| `Imagoryta-0.1.0-windows-x64-msvc-shared.zip` | DLL (`bin/Imagoryta.dll` · `Imagorytad.dll`) + import library (`lib/`) |
| `*-symbols.zip` | PDB |
| `*.sha256` | 아카이브 체크섬 |

패키지 구조:

```
Imagoryta-0.1.0-windows-x64-msvc/
├── include/imagoryta/...          공개 헤더 (C++ · C)
├── lib/                           Imagoryta[d].lib
│   └── cmake/Imagoryta/           ImagorytaConfig.cmake · Version · Targets · axiontela.lock.json · AxiontelaDependency.cmake
├── bin/                           (shared) Imagoryta[d].dll
├── share/imagoryta/examples/      예제 소스 (독립 CMake 프로젝트)
├── docs/                          문서
├── licenses/                      Imagoryta · stb 라이선스, THIRD_PARTY_NOTICES.md
├── README.md · CHANGELOG.md · LICENSE · VERSION
├── manifest.json                  버전 · 컴파일러 · ABI · 코덱 · 의존성 · 라이브러리 SHA-256
└── checksums.sha256               모든 파일의 SHA-256
```

CMake 설정은 형제 SDK 규칙대로 `lib/cmake/Imagoryta` 에 있다 (`find_package` 는 `<prefix>/lib/cmake/<name>` 을 자동으로 찾는다).

## 사용

```cmake
find_package(Imagoryta 0.1 CONFIG REQUIRED)
target_link_libraries(MyApplication PRIVATE Imagoryta::Imagoryta)
```

```powershell
cmake -S . -B build -G "Ninja Multi-Config" -DCMAKE_PREFIX_PATH=C:/sdk/Imagoryta-0.1.0-windows-x64-msvc
```

- **Axiontela**: `ImagorytaConfig.cmake` 가 `find_package(Axiontela 0.3.0 EXACT COMPONENTS Base IO)` 를 시도하고, 없으면 패키지 안의 lockfile 로
  고정 패키지를 받아 SHA-256 을 확인한 뒤 캐시한다 (`%LOCALAPPDATA%/axiontela/cache`). 직접 관리하려면 `-DIMAGORYTA_RESOLVE_AXIONTELA=OFF` 로 끄고 Axiontela 를 먼저 찾는다.
- **공유 라이브러리**: 실행 파일 옆에 DLL 을 둔다. 예: `add_custom_command(TARGET app POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:app> $<TARGET_FILE_DIR:app> COMMAND_EXPAND_LISTS)`.
  `IMAGORYTA_SHARED` 정의는 타깃이 자동으로 전파한다.
- **구성 매핑**: Debug ↔ `Imagorytad`, Release · RelWithDebInfo · MinSizeRel ↔ `Imagoryta`.
- **런타임**: 패키지는 `/MD` · `/MDd`. 소비자도 같은 런타임을 써야 한다.

제공 변수: `Imagoryta_VERSION`, `Imagoryta_LIBRARY_TYPE` (static/shared), `Imagoryta_CODECS` (`PNG;JPEG;BMP`), `Imagoryta_HAS_C_API`,
`Imagoryta_C_ABI_VERSION`, `Imagoryta_AXIONTELA_VERSION`, `Imagoryta_GIT_COMMIT`.

## 호환성

0.x 는 같은 MAJOR.MINOR 만 호환된다 (`SameMinorVersion`). C++ API 는 같은 컴파일러 계열 · 표준 라이브러리 · 런타임으로 빌드해야 한다 (공유 라이브러리 포함).
컴파일러와 무관한 경계가 필요하면 C ABI 를 쓴다 ([C_API.md](C_API.md), [Versioning.md](Versioning.md)).

## 소스에서 설치

```powershell
.\build.cmd --build --preset windows-msvc-release
```
```powershell
.\build.cmd --install build/windows-msvc --config Release --prefix C:/sdk/Imagoryta
```
