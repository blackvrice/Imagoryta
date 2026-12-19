# Build

## 요구 사항

| 항목 | 버전 |
|---|---|
| CMake | 3.28 이상 |
| 생성기 | Ninja (프리셋은 Ninja Multi-Config) |
| 컴파일러 | C++23 + C11. 확인: MSVC 19.44 (VS 2022 17.14). 정의만 있음 (미검증): clang-cl, GCC 14, Clang 18, Apple Clang |
| Axiontela | 0.3.0 (Base · IO) — 자동으로 받는다 |

외부 코덱 라이브러리는 필요하지 않다 (stb 를 내장).

## Windows (MSVC)

```powershell
.\build.cmd --preset windows-msvc
```
```powershell
.\build.cmd --build --preset windows-msvc-debug
```
```powershell
.\build.cmd ctest --preset windows-msvc-debug
```

`build.cmd` 는 `vswhere` 로 VS 를 찾아 `vcvars64.bat` 를 부른 뒤 `cmake` (기본) / `ctest` (`ctest ...`) / 임의 프로그램 (`run ...`) 을 실행한다.
이미 개발자 명령 프롬프트 안이라면 `cmake --preset ...` 을 직접 써도 된다.

## 프리셋

| 구성 프리셋 | 내용 | 0.1.0 검증 |
|---|---|---|
| `windows-msvc` | x64 정적 라이브러리 (기본) | ✅ Debug · Release |
| `windows-msvc-shared` | x64 DLL | ✅ Debug · Release |
| `windows-msvc-asan` | AddressSanitizer | ✅ Debug |
| `windows-msvc-minimal` | 코덱 · C API · 예제 · 벤치마크 끔 (선택 기능 분리 확인) | ✅ Debug |
| `windows-msvc-source` | Axiontela 를 `../Axiontela` 소스에서 빌드 | 미검증 |
| `windows-clang-cl` | clang-cl | SKIPPED — 이 머신에 clang-cl 없음 |
| `linux-gcc` · `linux-clang` · `linux-clang-asan` (ASan+UBSan) | Axiontela SOURCE 모드 | 미검증 |
| `macos-clang` | Axiontela SOURCE 모드 | 미검증 |

빌드 프리셋 / 시험 프리셋 이름은 `<구성 프리셋>-debug` · `-release`.

## CMake 옵션

| 옵션 | 기본 | 설명 |
|---|---|---|
| `IMAGORYTA_BUILD_SHARED` | OFF | 공유 라이브러리 |
| `IMAGORYTA_BUILD_STATIC` | `NOT SHARED` | 정적 라이브러리. SHARED 와 정확히 하나만 ON 이어야 한다 (한 빌드 트리에 한 종류) |
| `IMAGORYTA_BUILD_TESTS` · `_EXAMPLES` · `_BENCHMARKS` | 최상위 프로젝트면 ON | |
| `IMAGORYTA_INSTALL` | ON | install · export 규칙 |
| `IMAGORYTA_WARNINGS_AS_ERRORS` | OFF (프리셋은 ON) | `/W4 /WX` · `-Wall -Wextra -Werror` |
| `IMAGORYTA_ENABLE_SANITIZERS` | OFF | MSVC ASan, GCC/Clang ASan+UBSan |
| `IMAGORYTA_MSVC_STATIC_RUNTIME` | OFF | `/MT` (Axiontela 도 같은 런타임이어야 한다 — 고정 패키지는 `/MD`) |
| `IMAGORYTA_ENABLE_PNG` · `_JPEG` · `_BMP` | ON | 내장 코덱 |
| `IMAGORYTA_ENABLE_C_API` | ON | C ABI |
| `IMAGORYTA_AXIONTELA_MODE` | PACKAGE | `PACKAGE` (lockfile 패키지) · `SYSTEM` (설치된 Axiontela) · `SOURCE` (`IMAGORYTA_AXIONTELA_SOURCE_DIR`, 기본 `../Axiontela`) |
| `IMAGORYTA_ENABLE_TIFF` · `_WEBP` · `_AVIF` · `_OPENEXR` · `_SCIENTIFIC` · `_TEXTURE` · `_COMPUTORYTA` · `_GRAPHORYTA_INTEROP` | OFF | **예약** — 켜면 "구현되지 않음" 오류로 구성이 멈춘다 |

## 시험

| 시험 (ctest 이름) | 라벨 | 내용 |
|---|---|---|
| `imagoryta_tests` | unit | doctest 단위 시험 79개 (코어 · 변환 · 처리 · 분석 · 합성 · 코덱 · 파일 · 스레드) |
| `imagoryta_c_api_tests` | c_api | 순수 C 로 컴파일한 C ABI 시험 |
| `imagoryta_codec_fuzz` | fuzz | 결정적 변이 퍼즈 (20000회, seed 12345) — 손상 입력에서 충돌 · 누수 없이 오류를 내는가 |

minimal 구성 (코덱 · C API 없음) 에서는 `imagoryta_tests` 만 빌드되며 코덱 시험이 빠진다.

## 패키지 만들기

```powershell
.\build.cmd --build --preset windows-msvc-debug
```
```powershell
.\build.cmd --build --preset windows-msvc-release
```
```powershell
.\build.cmd -DPRESET=windows-msvc -P tools/package.cmake
```
```powershell
.\build.cmd -DPACKAGE_DIR=out/packages/Imagoryta-0.1.0-windows-x64-msvc -P tools/test_consumer.cmake
```

`tools/package.cmake` 는 Debug + Release 를 한 폴더에 설치하고 개발 환경 절대 경로가 남지 않았는지 검사한 뒤 `manifest.json` · `checksums.sha256` 과
`.zip` (Windows) / `.tar.gz` 아카이브, PDB 심볼 아카이브를 만든다. `tools/test_consumer.cmake` 는 체크섬 · 소스 유출을 검사하고
`tests/consumer` (C++ · 순수 C) 와 패키지 안의 예제를 패키지만으로 빌드 · 실행한다. 공유 라이브러리는 `-DPRESET=windows-msvc-shared` → `...-shared` 패키지.
