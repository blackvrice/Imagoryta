# Architecture

## 목표와 경계

Imagoryta 는 **이미지 데이터의 표현 · 디코딩/인코딩 · 픽셀 연산**을 담당한다. 그래픽 API · 엔진 · 창 시스템 · 에셋 수명 관리는 다루지 않는다.
CPU 스칼라 구현만으로 모든 기능이 동작하며 (GPU 없는 서버 포함), 가속 백엔드는 이후 버전에서 선택적으로 붙는다.

## 모듈 구조 (0.1.0)

하나의 라이브러리 타깃 `Imagoryta::Imagoryta` (정적 또는 공유) 안에 다음 모듈이 있다. 헤더는 `include/imagoryta/<모듈>/`.

```
core        Base.hpp (정수 별칭 · Result/Error · ImageAllocator · ImageLimits) · VersionInfo · Version.hpp(생성)
pixel       PixelFormat (포맷 표)
color       ColorSpace · AlphaMode (태그만, 변환 없음)
image       ImageDescriptor · ImageView/ConstImageView · Image · PixelAccess
processing  Convert (형식 변환 · 휘도 가중치) · Processing (Grayscale · Threshold · Premultiply)
transform   Crop · Flip · Rotate · Resize
analysis    Statistics · Histogram · Percentile
composition Blend (Source-Over)
codec       ImageCodec 인터페이스 · CodecRegistry · decode/encode/probe
io          파일 입출력 (Axiontela IO 위)
c_api       imagoryta.h (C ABI)
```

의존 방향 (아래로만): `c_api → io → codec → {transform, processing, analysis, composition} → image → pixel/color → core`.

`src/` 구성:

| 경로 | 내용 |
|---|---|
| `src/core` | 버전 · 내부 도우미 (`Internal.hpp`: overflow 검사 · 표본 load/store · 예외 경계 `guarded`) |
| `src/pixel`, `src/image` | 포맷 표 · 기술자 검증 · 뷰 · 소유 이미지 · 픽셀 접근 |
| `src/processing`, `src/transform`, `src/analysis`, `src/composition` | 스칼라 커널 (`ConvertKernels.hpp` 를 변환 · 그레이 · 인코더가 공유) |
| `src/codecs` | `CodecRegistry`, 헤더 파서 (`HeaderProbe.cpp`), `PngCodec` · `JpegCodec` · `BmpCodec`, stb 를 감싼 유일한 번역 단위 `StbBackend.cpp` |
| `src/io` | `loadImage` · `saveImage` · `probeImageFile` |
| `src/c_api` | C ABI 구현 (예외 → 오류 코드, 스레드별 마지막 오류) |

디렉터리 계획의 `src/backends/{scalar,simd,compute}` · `src/interop` · `include/imagoryta/{filter,metadata,texture,acceleration,pipeline,interop}` 는
해당 기능이 구현될 때 만든다 (빈 디렉터리 · 빈 헤더를 공개하지 않는다).

## 설계 원칙

- **소유와 참조 분리**: `Image` 만 메모리를 소유한다. 모든 연산은 `ConstImageView` 를 받고, 결과를 새 `Image` 로 돌려주거나 (`resize`, `convertFormat` …)
  호출자가 준 `ImageView` 에 쓴다 (`resizeInto`, `thresholdInto`, `copyPixels` …). 외부 메모리 (카메라 버퍼 · 다른 라이브러리의 이미지) 는 `wrap` 으로 복사 없이 연결한다.
- **명시적 오류**: 실패할 수 있는 모든 공개 함수는 `Result<T>` (= `std::expected<T, axiontela::Error>`) 를 돌려준다. 예외를 던지지 않는다
  (내부에서 `std::bad_alloc` 등은 잡아서 오류로 바꾼다). C ABI 는 정수 오류 코드.
- **신뢰하지 않는 입력**: 코덱은 픽셀을 디코딩하기 전에 자체 헤더 파서로 크기 · 형식 · 잘림을 검사하고 `ImageLimits` 를 적용한다.
  모든 크기 계산은 overflow 검사를 거친다.
- **정밀도 보존**: 16비트 · Float 데이터를 자동으로 줄이지 않는다. 손실이 생기는 저장은 `PrecisionPolicy::AllowLossy` 를 명시해야 한다.
  색 공간 · 감마를 자동 변환하지 않는다 (과학 데이터 보호).
- **결정성**: 정수 경로는 고정소수점 · 정확한 반올림으로 플랫폼과 무관하게 같은 결과를 낸다 (Float 경로는 IEEE 754 범위에서).

## 기존 SDK 와의 관계

| SDK | 확인한 버전 | 0.1.0 연동 | 근거 |
|---|---|---|---|
| **Axiontela** | 0.3.0 | **필수 — 연동됨.** `Axiontela::Base` (PUBLIC: `Result` · `Error` · `ErrorCode`), `Axiontela::IO` (PRIVATE: `readFile` · `writeFileAtomic`) | 형제 SDK (Sonoryta 등) 와 같은 lockfile · `AxiontelaDependency.cmake` 규칙. 오류 타입 · 파일 IO 를 중복 구현하지 않는다. Axiontela 의 할당자 · 스레딩 · 로깅은 0.1.0 에 필요하지 않아 쓰지 않는다 (`ImageAllocator` 는 표준 `std::pmr::memory_resource`). |
| Mathoryta (Math SDK) | 0.1.0 | 연동 안 함 | Axiontela 0.1.0 을 정확히 요구해 0.3.0 과 함께 쓸 수 없다. 0.1.0 의 보간 · 통계는 스칼라 산술뿐이라 필요하지 않다. 0.2.0 (Affine/Perspective) 이후 재검토. |
| Computoryta | 0.1.0 | 연동 안 함 (0.3.0 계획) | 선택적 가속 백엔드. `IMAGORYTA_ENABLE_COMPUTORYTA` 는 예약 옵션. |
| Graphoryta | 0.3.1 | 연동 안 함 (0.6.0 계획) | 별도 Interop 모듈로 분리 예정. |
| Thesoryta | 0.2.0 | 연동 안 함 | 역할 분담: Thesoryta 가 에셋 수명 · 캐시를, Imagoryta 는 디코딩 · 처리를 맡는다. Imagoryta 는 Thesoryta 에 의존하지 않는다 (반대 방향만 허용). |
| Serivexa | 0.2.0 | 연동 안 함 | 처리 설정 · 메타데이터 직렬화가 생길 때 (0.2.0+) 선택적으로. |

다른 SDK 의 소스를 복사하지 않았다 (`cmake/AxiontelaDependency.cmake` 는 Axiontela 가 소비자용으로 배포하는 스크립트다). 순환 의존 · 상위 SDK 필수 의존이 없다.

## 서드파티

stb_image / stb_image_write 를 `StbBackend.cpp` 한 곳에서만 정적 (`static`) 으로 포함한다. 공개 헤더 · 패키지에 stb 가 드러나지 않으므로
이후 libpng · libjpeg-turbo 같은 외부 코덱으로 바꿔도 공개 API 가 바뀌지 않는다. [Dependencies.md](Dependencies.md)

## 확장 지점

- **코덱**: `ImageCodec` 를 구현해 `CodecRegistry::registerCodec` 으로 등록한다 (전역 레지스트리 또는 별도 인스턴스). 형식 감지는 시그니처 우선, 확장자 보조.
- **할당자**: `ImageCreateOptions::allocator` / `DecodeOptions::allocator` 에 `std::pmr::memory_resource` 를 넘긴다.
- **제한**: `ImageLimits` (최대 너비 · 높이 · 픽셀 수 · 이미지 바이트 · 인코딩 입력 바이트).
