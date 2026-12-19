# Pixel Formats

`PixelFormat` 은 **저장 형식**만 나타낸다. 색 공간 (`ColorSpace`) · 알파 의미 (`AlphaMode`) · 유효 비트 (`significantBits`) 는 `ImageDescriptor` 에 따로 있다.
열거 값은 C ABI (`IMGT_PIXEL_FORMAT_*`) 와 같고, 끝에 추가만 한다.

## 0.1.0 형식

| 형식 | 값 | 채널 (메모리 순서) | 성분 | 채널 비트 | 픽셀 바이트 | 알파 | 정규화 | 평면 | 상태 |
|---|---:|---|---|---:|---:|---|---|---:|---|
| R8 | 1 | R | UNorm8 | 8 | 1 | — | 0..255 → 0..1 | 1 | Implemented |
| RGB8 | 2 | R G B | UNorm8 | 8 | 3 | — | ✔ | 1 | Implemented |
| RGBA8 | 3 | R G B A | UNorm8 | 8 | 4 | index 3 | ✔ | 1 | Implemented |
| BGRA8 | 4 | B G R A | UNorm8 | 8 | 4 | index 3 | ✔ | 1 | Implemented |
| R16 | 5 | R | UNorm16 | 16 | 2 | — | 0..65535 → 0..1 | 1 | Implemented |
| RGB16 | 6 | R G B | UNorm16 | 16 | 6 | — | ✔ | 1 | Implemented |
| RGBA16 | 7 | R G B A | UNorm16 | 16 | 8 | index 3 | ✔ | 1 | Implemented |
| R32F | 8 | R | Float32 (IEEE 754) | 32 | 4 | — | 없음 (값 그대로) | 1 | Implemented |

`pixelFormatInfo(f)` 가 채널 수 · 채널 비트 · 픽셀 비트/바이트 · 성분 형식 · 정규화 · 알파 위치 · 채널 의미 · 평면 수를 돌려준다.
`pixelFormatName` / `parsePixelFormat` 으로 이름과 변환한다. 다중 바이트 표본은 호스트 엔디언.

## 저장 비트와 유효 비트

`ImageDescriptor::significantBits` 는 정수 형식의 **실제 유효 비트 수 (LSB 정렬)** 다. 0 이면 컨테이너 전체.

```cpp
// 16비트 컨테이너에 담긴 12비트 카메라 데이터: 값 범위 0..4095
ImageDescriptor d{1280, 1024, PixelFormat::R16, ColorSpace::Unspecified, AlphaMode::None, 12};
```

- 정규화 최댓값 `normalizationMax = 2^bits − 1` (12비트 → 4095). 형식 변환 · 히스토그램 기본 범위 · Threshold 기본 `maxValue` 가 이를 쓴다.
- 값 자체는 바꾸지 않는다 (원본 정밀도 유지). `validatePixelValues` 로 범위를 넘는 값을 찾을 수 있다.
- PNG 는 `sBIT` 청크로 기록 · 복원한다 ([Codecs.md](Codecs.md)).

## 변환 규칙 (`convertFormat` / `convertPixels`)

| 변환 | 규칙 |
|---|---|
| UNorm8 → UNorm16 (같은 유효 비트) | `v × 257` (정확: 0 → 0, 255 → 65535) |
| UNorm16 → UNorm8 | `round(v × 255 / 65535)` — 정수 연산, 정확한 반올림 (half-up) |
| 일반 UNorm → UNorm | `round(v × dstMax / srcMax)` (srcMax · dstMax 는 각 기술자의 `normalizationMax`) |
| UNorm → Float32 | `v / srcMax` |
| Float32 → UNorm | `round(clamp(v, 0, 1) × dstMax)`, NaN → 0 |
| 1채널 → 3/4채널 | 회색을 R · G · B 에 복제, 알파 = 최댓값 |
| 3/4채널 → 1채널 | 휘도 가중합 (기본 Rec.709) — **저장 값에 그대로** (선형화 없음) |
| 알파 있음 → 없음 | 알파를 버린다 (합성하지 않음 — 배경 합성은 `blendOver`) |
| RGBA ↔ BGRA | 채널 순서만 |

휘도 가중치 (고정소수점, 합 65536 — 회색 입력이 정확히 보존된다):

| `LumaWeights` | R | G | B |
|---|---|---|---|
| `Rec709` (기본) | 0.2126 | 0.7152 | 0.0722 |
| `Rec601` | 0.299 | 0.587 | 0.114 |
| `Average` | 1/3 | 1/3 | 1/3 |

8 → 16 → 8 비트 왕복은 항상 원래 값으로 돌아온다 (시험으로 전 범위 확인).

## 계획된 형식 (Planned)

RG8 · BGR8 · RG16 · R32_UINT · R32_SINT · R16F · RG16F · RGB16F · RGBA16F · RG32F · RGB32F · RGBA32F · R64F (0.2.0~0.5.0),
YUV420 · YUV422 · YUV444 · NV12 · P010 (Planar — `ImagePlane` 과 함께), Bayer RGGB/BGGR/GRBG/GBRG · Packed 10/12/14비트 (0.4.0),
RGB565 · RGBA4444 · RGB10A2 (0.6.0). 0.1.0 에는 이 열거 값이 **없다** (미구현 형식을 공개하지 않는다).
