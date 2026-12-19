# Versioning

## 번호

[Semantic Versioning](https://semver.org/lang/ko/). 현재 **0.1.0**. 버전은 `CMakeLists.txt` 의 `project(VERSION)` 한 곳에서 정해지고
`VERSION` 파일 · 생성 헤더 `imagoryta/core/Version.hpp` (`IMAGORYTA_VERSION_MAJOR/MINOR/PATCH/STRING`) · 패키지 `manifest.json` 에 반영된다.
런타임: `imagoryta::libraryVersion()` · `libraryVersionString()` · `imgt_get_version()`.

## 0.x 호환 정책

| 경계 | 정책 |
|---|---|
| C++ 소스 API | MINOR (0.1 → 0.2) 마다 바뀔 수 있다. PATCH 는 호환 |
| C++ ABI | 같은 MAJOR.MINOR 에서만. 인라인 네임스페이스 `imagoryta::abi_v0_1` 가 MINOR 마다 바뀌어 서로 다른 MINOR 를 섞으면 링크 오류가 난다. MSVC 는 `#pragma detect_mismatch` 로 헤더/라이브러리 버전 불일치도 링크 단계에서 잡는다 |
| C++ 공유 라이브러리 | 같은 컴파일러 계열 · 표준 라이브러리 · 런타임 (`/MD`) 필요 |
| C ABI | `IMGT_ABI_VERSION` (현재 1). 같은 ABI 버전 안에서는 함수 · 구조체 필드를 **추가만** 한다 (열거 값 끝에 추가, 구조체는 `struct_size` 로 확장). 깨지는 변경은 ABI 버전을 올린다 |
| CMake 패키지 | `SameMinorVersion` — `find_package(Imagoryta 0.1)` 은 0.1.x 만 받는다 |
| 파일 형식 출력 | 같은 입력 · 옵션이면 PATCH 사이에서 디코딩 결과가 같도록 유지한다. 인코딩 바이트는 압축기 개선으로 달라질 수 있다 (픽셀은 무손실 형식에서 같다) |

1.0.0 부터: 공개 C++ API 는 MAJOR 안에서 소스 호환, C ABI 는 장기 호환 (이전 ABI 버전 유지 정책은 0.9.0 에서 확정).

## 상태 표기

문서의 기능 상태는 다음 중 하나다: **Implemented** (구현 · 시험됨) · **Partially Implemented** · **Experimental** · **Planned** (코드 없음) ·
**Unsupported** (지원 계획 없음) · **Unverified** (코드는 있으나 해당 환경에서 실행 검증 안 됨).

## 릴리스 절차 (0.1.0 기준)

1. `CHANGELOG.md` · `ROADMAP.md` · 문서 상태 갱신
2. 지원 프리셋 Debug/Release 빌드 · `ctest`
3. `tools/package.cmake` → `tools/test_consumer.cmake` (체크섬 · 절대 경로 · 외부 소비자 · 패키지 예제)
4. 벤치마크 실행 → [Performance.md](Performance.md) 갱신 (실측만)
5. 태그 `v<버전>` · 패키지 아카이브와 `.sha256` 게시
