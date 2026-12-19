# Dependencies

## 요약

| 의존성 | 버전 | 종류 | 링크 | 라이선스 | 패키지에 포함 |
|---|---|---|---|---|---|
| Axiontela (Base · IO) | 0.3.0 (정확히) | 필수 | 정적 (Base: PUBLIC — 공개 헤더가 `axiontela::Error` / `Result` 를 쓴다, IO: PRIVATE) | MIT | 아니오 — lockfile 로 받는다 |
| stb_image | 2.34 | 내장 | 정적 (한 번역 단위, `static` 심볼) | Public Domain / MIT | 라이브러리 안에 컴파일됨 (헤더 미포함), 라이선스 `licenses/stb-LICENSE.txt` |
| stb_image_write | 1.19 | 내장 | 위와 같음 | Public Domain / MIT | 위와 같음 |
| doctest | 2.5.0 | 시험 전용 | — | MIT | 아니오 |
| C++ 표준 라이브러리 · 운영체제 | — | 시스템 | 동적 (MSVC `/MD`) | — | — |

외부 코덱 라이브러리 (libpng · libjpeg-turbo · zlib 등) 에 의존하지 않는다.

## Axiontela 고정

`axiontela.lock.json` 이 버전 · 플랫폼별 다운로드 URL · SHA-256 을 고정한다. `cmake/AxiontelaDependency.cmake` (Axiontela 가 소비자용으로 배포하는 스크립트) 가
`PACKAGE` (기본, 받아서 검증 · 캐시) · `SYSTEM` (설치된 것) · `SOURCE` (소스 트리) 모드를 제공한다. 현재 lockfile 에는 **windows-x64-msvc 패키지만** 있어
Linux · macOS 는 `SOURCE` 또는 `SYSTEM` 모드가 필요하다.

Axiontela 에서 쓰는 것: `axiontela::Error` · `ErrorCode` · `Result` · `makeError` (Base), `readFile` · `writeFileAtomic` · 경로 표시 (IO).
쓰지 않는 것: 할당자 (표준 `std::pmr` 로 충분), 스레딩 · 작업 스케줄러 (내부 병렬 처리 없음), 로깅 (라이브러리가 로그를 남기지 않는다), Math.

## 다른 SDK

Mathoryta · Computoryta · Graphoryta · Thesoryta · Serivexa 에는 0.1.0 에서 의존하지 않는다. 이유와 계획은 [Architecture.md](Architecture.md#기존-sdk-와의-관계).
선택 연동은 각각 빌드 옵션 (`IMAGORYTA_ENABLE_COMPUTORYTA` · `IMAGORYTA_ENABLE_GRAPHORYTA_INTEROP`) 으로 분리하며, 0.1.0 에서는 예약만 되어 있다.

## 라이선스 · 재배포 검토

- Imagoryta: MIT. 상업적 사용 · 수정 · 재배포 가능, 저작권 · 라이선스 고지 필요.
- 바이너리 재배포 시 포함할 고지: `licenses/Imagoryta-LICENSE.txt`, `licenses/stb-LICENSE.txt` (stb 는 Public Domain 선택 시 고지 의무 없음), Axiontela 의 MIT 고지 (Axiontela 패키지의 라이선스 파일).
- copyleft (GPL · LGPL) 구성 요소 없음.
- 특허: PNG · BMP · JPEG (baseline · progressive) 만 포함. 특허 검토가 필요한 형식 (HEIF/HEVC 등) 은 이후 선택 옵션으로 분리한다. 이 문서는 법률 자문이 아니다.

자세한 고지: [../THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md)
