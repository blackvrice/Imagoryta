# Platform Support

상태: **Verified** = 이 저장소에서 실제로 빌드 · 시험 실행 / **Unverified** = 프리셋 · CI 정의만 있음, 실행 결과 없음 / **SKIPPED** = 도구가 없어 실행 못 함.

## 0.1.0 검증 결과 (2026-12-19, 로컬)

| 플랫폼 | 컴파일러 | 구성 | 상태 |
|---|---|---|---|
| Windows 11 x64 | MSVC 19.44 (VS 2022 17.14) | 정적 Debug · Release — 빌드 · 단위/C ABI/퍼즈 시험 · 예제 11개 실행 · 벤치마크 | **Verified** |
| Windows 11 x64 | MSVC 19.44 | 공유 (DLL) Debug · Release — 빌드 · 시험 | **Verified** |
| Windows 11 x64 | MSVC 19.44 | AddressSanitizer Debug — 빌드 · 시험 (퍼즈 포함) | **Verified** |
| Windows 11 x64 | MSVC 19.44 | minimal (코덱 · C API 없음) Debug | **Verified** |
| Windows 11 x64 | MSVC 19.44 | 정적 · 공유 바이너리 패키지 생성 + 패키지만으로 외부 소비자 (C++ · C) Debug/Release · 패키지 예제 빌드 실행 | **Verified** |
| Windows x64 | clang-cl | 프리셋 `windows-clang-cl` | **SKIPPED** — 이 머신에 clang-cl (VS LLVM 구성 요소) 이 설치되어 있지 않음 |
| Windows ARM64 | MSVC | — | **Unverified** (프리셋 없음, Axiontela ARM64 패키지 없음) |
| Linux x64 | GCC 14 · Clang 18 | 프리셋 · CI (ASan+UBSan 포함) | **Unverified** |
| Linux ARM64 | GCC · Clang | — | **Unverified** |
| macOS ARM64 (Apple Silicon) | Apple Clang | 프리셋 · CI (`macos-14`) | **Unverified** |
| macOS x64 | Apple Clang | — | **Unverified** |

GitHub Actions 워크플로 (`.github/workflows/ci.yml`) 는 작성되어 있으나 원격에서 실행된 결과가 아직 없다 (저장소가 원격에 올라가지 않음).

## 이식성 설계

- 표준 C++23 + C11 만 사용. 플랫폼별 코드 없음 (파일 IO 는 Axiontela 가 추상화).
- 엔디언: 다중 바이트 표본은 호스트 엔디언, 파일 형식 변환은 바이트 단위로 명시 (빅 엔디언 호스트는 미검증 — x86-64 · ARM64 는 모두 리틀 엔디언).
- 비정렬 접근 없음 (`memcpy` 기반 표본 접근) — ARM64 에서도 안전하도록.
- 정수 경로는 고정소수점 · 정확한 반올림이라 플랫폼 간 결과가 같아야 한다. Float 경로는 컴파일러의 FMA 축약에 따라 마지막 비트가 다를 수 있다.
- 공유 라이브러리: Windows 는 `WINDOWS_EXPORT_ALL_SYMBOLS` (C++ API) + `IMGT_API` (C ABI). Linux/macOS 는 기본 가시성 (C++ API 전체 공개) — 심볼 가시성 축소는 0.9.0 API 안정화 때.

## 알려진 플랫폼 제약

- Axiontela lockfile 에 Windows x64 패키지만 있다 → Linux · macOS 는 Axiontela 를 소스에서 빌드해야 한다 (CI 는 v0.3.0 을 받아 설치한 뒤 `SYSTEM` 모드).
- `std::expected` (C++23) 가 필요하다: GCC 12+, Clang 16+ (libc++ 17+), MSVC 19.33+, Apple Clang 15+ 예상 (미검증).
