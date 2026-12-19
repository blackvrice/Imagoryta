# Image Core

## 타입

| 타입 | 역할 | 상태 |
|---|---|---|
| `ImageDescriptor` | 논리 정보: `width` · `height` · `format` · `colorSpace` · `alphaMode` · `significantBits` | Implemented |
| `ImageRegion` | 사각형 영역 (`x` · `y` 포함, 끝 미포함) | Implemented |
| `ImageView` / `ConstImageView` | 비소유 뷰: 시작 주소 + 기술자 + 행 간격 (`BasicImageView<std::byte>` / `<const std::byte>`) | Implemented |
| `Image` | 소유 이미지 (RAII, 이동 전용) | Implemented |
| `Pixel` | 한 픽셀의 값 (`values[4]` 저장 단위, `channelCount`) | Implemented |
| `PixelFormat` · `PixelFormatInfo` | [PixelFormats.md](PixelFormats.md) | Implemented |
| `ColorSpace` · `AlphaMode` | 태그 ([ColorManagement.md](ColorManagement.md)) | Implemented |
| `ImageAllocator` | `std::pmr::memory_resource` 별칭 | Implemented |
| `ImageLimits` | 최대 너비/높이 (65536) · 픽셀 수 (2^28) · 이미지 바이트 (4 GiB) · 인코딩 입력 바이트 (2 GiB) | Implemented |
| `ImageResult<T>` · `ImageError` | `Result<T>` · `axiontela::Error` 별칭 | Implemented |
| `ImageInfo` | 코덱 헤더 정보 ([Codecs.md](Codecs.md)) | Implemented |
| `ImageBuffer` · `ImagePlane` · `ImageSequence` · `ImageMetadata` | Planar · 다중 프레임 · 메타데이터 | Planned (0.2.0 / 0.4.0) — 0.1.0 의 모든 형식은 Interleaved 단일 평면 |

## 메모리 배치

- **Interleaved** 단일 평면. 픽셀 `(x, y)` 의 주소 = `data + y × rowStride + x × bytesPerPixel`.
- **Row Stride**: 행 시작 사이 바이트 수. `rowStride ≥ width × bytesPerPixel`. 차이는 패딩이며 연산은 패딩을 읽거나 쓰지 않는다.
- **정렬**: `Image` 의 시작 주소는 64바이트 정렬. `ImageCreateOptions::rowAlignment` (2의 거듭제곱, ≤ 4096) 로 행 간격을 올린다.
  외부 메모리 뷰는 정렬을 요구하지 않는다 (모든 표본 접근은 `memcpy` 기반이라 비정렬 주소에서도 안전).
- **크기 계산**: `requiredBufferBytes = (height − 1) × rowStride + width × bytesPerPixel` — 마지막 행 뒤 패딩은 필요 없다. 모든 곱셈 · 덧셈은 overflow 검사.
- **엔디언**: 다중 바이트 표본 (16비트 · Float) 은 **호스트 엔디언** (x86-64 · ARM64 모두 리틀 엔디언). 파일 형식의 엔디언은 코덱이 변환한다.

## 생성

```cpp
auto a = Image::create({w, h, PixelFormat::RGB8});                    // 0 으로 초기화
ImageCreateOptions o; o.rowAlignment = 64; o.zeroInitialize = false;
auto b = Image::create({w, h, PixelFormat::RGBA16}, o);               // 행 64바이트 정렬, 초기화 생략
auto c = Image::copyFrom(someView);                                    // 깊은 복사
auto d = a->clone();                                                   // 같은 할당자로 깊은 복사
```

실패 (`OutOfMemory`, `InvalidArgument`, `OutOfRange`) 시 부분 초기화된 객체는 나오지 않는다.

## 뷰 · ROI

```cpp
ImageView full = img.view();
auto roi = full.subView({100, 50, 64, 64});    // 복사 없음, 같은 rowStride (isContiguous() == false 일 수 있다)
auto tagged = full.withColorSpace(ColorSpace::SRGB);   // 메타 태그만 바꾼 새 뷰 (값 타입)
std::span<std::byte> r = full.rowSpan(3);      // 한 행 (패딩 제외)
```

`ImageView` → `ConstImageView` 는 암시적 변환, 반대는 불가. `Image` 는 두 뷰로 암시적 변환된다.

## 픽셀 접근 · 기본 연산 (`PixelAccess.hpp`)

| 함수 | 설명 |
|---|---|
| `readPixel` / `writePixel` | 범위 검사. 저장 단위 값, 메모리 채널 순서 (BGRA8 → `values[0]` = B). 정수 쓰기는 반올림 · 클램프 (NaN → 0) |
| `fill` · `clear` | 전체를 한 값 / 0 으로 (영역은 `subView` 로) |
| `copyPixels` | 같은 크기 · 형식 뷰 사이 복사 (겹쳐도 됨 — 행 단위 memmove) |
| `pixelsEqual` · `compareImages` | 바이트 비교 · 최대/평균 절대 차이 · MSE (패딩 · 색 태그 제외) |
| `validatePixelValues` | `significantBits` 초과 값 · NaN/Inf 검출 |

## 유효성 검사

`validateDescriptor` 는 크기 0, 알 수 없는 형식, `significantBits` 범위 (정수: 1..컨테이너, Float: 0), `ImageLimits` 초과, 크기 계산 overflow 를 거부한다.
`ImageView::wrap` 은 추가로 `data != nullptr`, `rowStride ≥ 행 바이트`, 버퍼 크기 충분을 검사한다. 모든 공개 연산은 입력 뷰를 다시 검사한다.

## 오류 코드 (Axiontela `ErrorCode`)

| 상황 | 코드 |
|---|---|
| 잘못된 인자 · 크기 불일치 · 겹치는 메모리 · 형식 불일치 | `InvalidArgument` |
| 제한 초과 · 범위 밖 ROI · 좌표 | `OutOfRange` |
| 지원하지 않는 형식 조합 · 손실 저장 거부 | `Unsupported` |
| 손상된 파일 · 잘린 데이터 | `ParseError` |
| 할당 실패 | `OutOfMemory` |
| 값 검사 실패 | `ValidationFailed` |
| 파일 시스템 | Axiontela IO 의 시스템 오류 |

자세한 소유권 규칙은 [MemoryOwnership.md](MemoryOwnership.md).
