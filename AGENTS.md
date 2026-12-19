# AGENTS.md — Imagoryta 이미지 처리 SDK 개발 가이드

AI 에이전트와 개발자가 Imagoryta 저장소에서 안전하게 작업하기 위한 규칙.

## 1. 개요

- **이름**: Imagoryta (크로스 플랫폼 범용 이미지 처리 SDK), 현재 0.1.0
- **네임스페이스**: `imagoryta` (ABI 인라인 네임스페이스 `abi_v0_1`, 내부 구현 `imagoryta::detail`)
- **언어 / 빌드**: C++23 + C11, CMake 3.28+, Ninja Multi-Config
- **타깃**: `Imagoryta::Imagoryta` (정적 또는 공유 — 한 빌드 트리에 한 종류), C ABI 헤더 `imagoryta/c_api/imagoryta.h`
- **필수 SDK**: Axiontela 0.3.0 (Base · IO), `axiontela.lock.json` 에 버전 · SHA-256 고정
- **의존 금지**: Mathoryta · Computoryta · Graphoryta · Thesoryta · Serivexa 등 다른 자체 SDK 에 필수 의존을 추가하지 않는다 (선택 연동은 빌드 옵션으로, 계획은 ROADMAP.md).
  다른 SDK · Sandbox 저장소의 소스를 복사하거나 수정하지 않는다.

## 2. 절대 규칙

- **구현되지 않은 기능을 지원한다고 표시하지 않는다.** 빈 클래스 · 빈 함수 · TODO 스텁을 공개 API 에 두지 않는다. 미래 기능은 ROADMAP.md · 문서의 상태 표기로만.
- **측정하지 않은 성능 수치를 쓰지 않는다.** docs/Performance.md 의 숫자는 `imagoryta_bench` 실측만.
- **입력 데이터를 신뢰하지 않는다.** 코덱은 stb 에 넘기기 전에 자체 헤더 파서로 크기 · 형식 · 잘림 · `ImageLimits` 를 검사한다. 모든 크기 계산은 overflow 검사 (`detail::mulOverflow` · `addOverflow`).
- **정밀도를 몰래 버리지 않는다.** 손실 저장은 `PrecisionPolicy::AllowLossy` 필요. 자동 감마 · 색 공간 변환 금지.
- **예외를 공개 경계 밖으로 내보내지 않는다.** 공개 함수는 `Result<T>`. 할당 등 내부 예외는 `detail::guarded` 로 오류로 바꾼다. C ABI 는 `guard` 로 모두 잡는다.
- **C ABI 는 추가만 한다.** 열거 값 · 함수 · 구조체 필드 순서를 바꾸지 않는다. 깨지는 변경은 `IMAGORYTA_C_ABI_VERSION` 을 올린다.
- stb 는 `src/codecs/StbBackend.cpp` 한 곳에서만 포함한다 (공개 헤더 · 다른 소스에 넣지 않는다).

## 3. 빌드 · 시험 (Windows MSVC)

```powershell
.\build.cmd --preset windows-msvc
.\build.cmd --build --preset windows-msvc-debug
.\build.cmd ctest --preset windows-msvc-debug
```

변경 후 최소 확인: `windows-msvc` Debug · Release `ctest`. 코덱 · 경계 검사를 바꿨다면 `windows-msvc-asan` 도. 공개 API · 패키징을 바꿨다면
`tools/package.cmake` → `tools/test_consumer.cmake` (정적 · `windows-msvc-shared` 둘 다).

## 4. 코드 규칙

- 경고 0 (`/W4 /WX`, 프리셋 기본). 주석 · 문서는 한국어, 식별자는 영어.
- 표본 접근은 `detail::loadSample` / `storeSample` (memcpy) — 비정렬 외부 메모리에서도 안전해야 한다.
- 결과를 새로 만드는 함수는 `ImageCreateOptions` 를 받고, 할당 없는 `...Into` 변형을 함께 고려한다.
- 정수 결과는 반올림 + 자르기 (`detail::roundClampTo`). 중간값은 `double` 또는 64비트 정수.
- 새 기능에는 직접 계산 가능한 소형 이미지 시험 (1×1 · 홀수 크기 · ROI · stride 포함) 을 붙인다.

## 5. 문서

기능 상태 (Implemented · Partially Implemented · Experimental · Planned · Unsupported · Unverified) 를 README · ROADMAP · docs/*.md 에서 실제 코드와 일치시킨다.
