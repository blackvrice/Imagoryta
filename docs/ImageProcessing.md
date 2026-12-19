# Image Processing

0.1.0 의 모든 연산은 CPU 스칼라 구현이며 8개 형식 모두에서 동작한다 (합성은 아래 조합만). 결과를 새 `Image` 로 돌려주는 함수는
`ImageCreateOptions` (할당자 · 행 정렬) 를 받고, `...Into` 함수는 호출자 메모리에 쓴다 (할당 없음).

## 상태

| 기능 | 함수 | 상태 |
|---|---|---|
| Crop | `crop` (복사) · `ImageView::subView` (복사 없음) | Implemented |
| Flip H/V/Both | `flip` · `flipInPlace` | Implemented |
| Rotate 90/180/270 (시계 방향) | `rotate` | Implemented |
| Resize Nearest · Bilinear | `resize` · `resizeInto` | Implemented |
| Grayscale | `toGrayscale` | Implemented |
| 형식 변환 | `convertFormat` · `convertPixels` | Implemented |
| Threshold (Binary · BinaryInverted · Truncate · ToZero · ToZeroInverted) | `threshold` · `thresholdInto` | Implemented |
| Alpha Premultiply / Unpremultiply | `premultiplyAlpha` · `unpremultiplyAlpha` | Implemented |
| 통계 · 히스토그램 · 백분위 | `computeStatistics` · `computeHistogram` · `histogramPercentile` | Implemented |
| Source-Over 합성 | `blendOver` | Implemented |
| 이미지 비교 (MSE 등) | `compareImages` | Implemented (기본) |
| Rotate 임의 각 · Affine · Perspective · Warp · Remap · Pyramid | — | Planned (0.2.0+) |
| Bicubic · Lanczos · Area · Mitchell | — | Planned (0.2.0) |
| Translate · Padding · Canvas Resize · Thumbnail (종횡비 유지) | — | Planned (0.2.0) — 0.1.0 은 `resize` + `subView` + `copyPixels` 로 조합 |
| 필터 (Blur · Median · Sobel · Morphology · Convolution …) | — | Planned (0.2.0) |
| 색 조정 · 산술 · Adaptive/Otsu Threshold · Histogram Equalization · CLAHE · LUT | — | Planned (0.2.0) |
| PSNR · SSIM · Connected Components · Contour · Moments | — | Planned (0.5.0 / 0.7.0) |

## 변환

**좌표 규칙**: 픽셀 `(x, y)` 의 중심은 `(x + 0.5, y + 0.5)`. 크기 조정은 중심을 맞춘다 (half-pixel):
`srcX = (dstX + 0.5) × (srcW / dstW) − 0.5`.

- **Nearest**: `floor((dstX + 0.5) × srcW / dstW)` 를 `[0, w−1]` 로 자른다. 값을 만들지 않으므로 모든 형식에서 비트 단위로 원본 값만 나온다.
- **Bilinear**: 경계 밖 표본은 가장자리 값 (Clamp). 정수 형식은 반올림 후 `[0, max]` 로 자른다. 2배 넘게 축소하면 앨리어싱이 생긴다 (Area 는 0.2.0).
- **알파** (`ResizeOptions::alpha`): `Auto` (기본) — Straight 알파면 Premultiplied 로 보간 후 되돌림 (투명 픽셀의 색이 번지지 않는다, 시험됨), `Premultiply`, `Separate`.
- **경계 모드**: 0.1.0 은 Clamp 만. Constant · Reflect · Mirror · Wrap 은 필터와 함께 0.2.0.
- **Rotate90** 은 시계 방향 (결과 너비 = 원본 높이). Flip · Rotate 는 바이트 복사라 모든 형식에서 손실이 없다.
- `resizeInto` 는 source 와 destination 메모리가 겹치면 거부한다. `flipInPlace` 는 제자리.

## Grayscale · Threshold

- `toGrayscale`: RGB/RGBA/BGRA → 같은 깊이의 1채널 (RGB8 → R8, RGBA16 → R16). 휘도 가중합을 **저장 값에 그대로** 적용 (선형화 없음, [ColorManagement.md](ColorManagement.md)). 1채널 입력은 복사.
- `threshold`: 모든 색 채널에 적용, 알파는 그대로. `threshold` · `maxValue` 는 저장 단위 (8비트 0..255, 16비트 0..65535, Float 그대로).
  `maxValue < 0` 이면 형식의 정규화 최댓값 (`significantBits` 반영 — 12비트면 4095). 비교는 `v > t`. Float NaN 은 "t 이하" (Binary → 0).
  `thresholdInto` 는 source 와 destination 이 같은 메모리여도 된다.

| 종류 | `v > t` | 그 밖 |
|---|---|---|
| Binary | maxValue | 0 |
| BinaryInverted | 0 | maxValue |
| Truncate | t | v |
| ToZero | v | 0 |
| ToZeroInverted | 0 | v |

## 분석

- 채널별 (메모리 순서), 저장 단위. ROI 는 `subView`, 마스크는 같은 크기의 R8 뷰 (0 이 아닌 픽셀만 포함).
- **통계** (`ChannelStatistics`): count · NaN 수 · min · max · sum · mean · **모집단** 분산 (N 으로 나눔) · 표준편차.
  행 단위 두 번 통과 + Chan 병합으로 큰 오프셋 데이터에서도 수치적으로 안정 (시험됨). Float NaN 은 제외하고 `nanCount` 로, 무한대는 포함.
- **히스토그램**: `binCount = 0` (자동) 이면 정수 형식은 값마다 한 칸 (`2^significantBits` 칸), Float 는 256 칸.
  범위 기본값: 정수 `[0, 2^bits − 1]`, Float `[0, 1]`. 칸: `floor((v − min) / (max − min) × bins)`, `v == max` 는 마지막 칸.
  정수에서 칸 수가 범위의 정수 개수와 같으면 정확히 한 값 한 칸. 범위 밖은 `belowRange` · `aboveRange`, NaN 은 `nanCount`.
- **백분위** (`histogramPercentile`): 누적 개수가 처음으로 `p%` 에 닿는 칸의 아래 경계. 정수 · 값당 한 칸이면 정확한 표본 값.
- 정수 누적은 64비트 정수 (오버플로 없음), 합 · 분산은 `double`.

## 합성

Porter-Duff **Source-Over** (`blendOver(source, destination, {x, y, opacity})`):

- Straight (기본): `aO = aS + aD(1 − aS)`, `cO = (cS·aS + cD·aD(1 − aS)) / aO` (`aO = 0` → 0)
- Premultiplied: `cO = cS + cD(1 − aS)`, `aO = aS + aD(1 − aS)`. source 와 destination 의 `AlphaMode` 가 다르면 `InvalidArgument`.
- `opacity` 는 원본 알파에 곱한다 (Premultiplied 면 색에도). `[0, 1]` 로 자른다.
- 지원 조합: RGBA8 → RGBA8 · RGB8, BGRA8 → BGRA8, RGBA16 → RGBA16 · RGB16. 알파 없는 destination 은 불투명 배경.
- `(x, y)` 는 destination 안에서 source 의 왼쪽 위 (음수 가능), 바깥은 잘린다.
- 저장 값 그대로 계산 (sRGB 데이터는 감마 공간에서 섞인다). 정수 결과는 반올림.
- Multiply · Screen · Overlay 등 Blend Mode, 마스크 합성, 레이어는 0.5.0.

## 정수 · Float 정책

- 정수 결과는 항상 반올림 후 `[0, 형식 최댓값]` 으로 자른다 (Saturation). 중간 계산은 `double` 또는 64비트 정수 — 8/16비트 overflow 없음.
- Float32 → 정수: `clamp [0, 1]` 후 반올림, NaN → 0. Float32 연산 결과의 NaN · Inf 는 그대로 전파된다 (Threshold 제외).
- 0 으로 나누기는 0.1.0 연산에 없다 (Unpremultiply 의 알파 0 → 색 0, 합성의 `aO = 0` → 0).
- In-place: `flipInPlace` · `thresholdInto` · `premultiplyAlpha` · `unpremultiplyAlpha` · `copyPixels` 는 겹친 메모리 안전. `convertPixels` · `resizeInto` 는 겹치면 거부.
