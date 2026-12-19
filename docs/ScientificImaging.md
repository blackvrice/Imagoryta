# Scientific Imaging

전용 과학 영상 모듈 (`IMAGORYTA_ENABLE_SCIENTIFIC`) 은 **0.4.0 계획**이다. 0.1.0 은 산업용 카메라 · 현미경 데이터를 정밀도 손실 없이 다루기 위한 **기반**을 제공한다.

## 0.1.0 에서 쓸 수 있는 것

| 요구 | 0.1.0 방법 | 상태 |
|---|---|---|
| 8 / 16비트 정수, 32비트 Float 데이터 | `R8` · `R16` · `RGB16` · `RGBA16` · `R32F` | Implemented |
| 10 / 12 / 14비트 데이터 (16비트 컨테이너, LSB 정렬) | `ImageDescriptor::significantBits` — 정규화 · 히스토그램 · Threshold 가 `2^bits − 1` 을 최댓값으로 쓴다 | Implemented |
| 카메라 버퍼 무복사 연결 (패딩된 행) | `ConstImageView::wrap(ptr, bytes, desc, rowStride)` | Implemented |
| 원본 보존 + 화면 표시용 8비트 | `convertFormat(raw, R8)` 은 새 이미지 — 원본 불변 (시험 · 예제) | Implemented |
| 16비트 무손실 저장 · 유효 비트 기록 | PNG 16비트 + `sBIT`, `restoreSignificantBits` 로 비트 단위 복원 | Implemented |
| 고정밀 데이터의 손실 저장 방지 | `PrecisionPolicy::Reject` (기본) | Implemented |
| ROI 통계 · 마스크 통계 · 강도 적분 | `subView` + `computeStatistics` (`sum` = 적분 강도), `StatisticsOptions::mask` | Implemented |
| 히스토그램 (값마다 한 칸, 12비트면 4096 칸) · 백분위 | `computeHistogram` · `histogramPercentile` | Implemented |
| 값 범위 검사 (유효 비트 초과 · NaN/Inf) | `validatePixelValues` | Implemented |
| 자동 감마 · 색 변환 금지 | 라이브러리 전체 정책 ([ColorManagement.md](ColorManagement.md)) | Implemented |
| 2×2 Binning (근사) | `resize` Bilinear ½ 는 2×2 평균과 같다 (half-pixel 중심 · 짝수 크기). 합 (sum) Binning 은 아님 | Partially Implemented |

```cpp
// 12비트 카메라 프레임 → 원본은 그대로, 표시용 8비트는 따로
auto raw = ConstImageView::wrap(frame, bytes, {w, h, PixelFormat::R16, ColorSpace::Unspecified, AlphaMode::None, 12}, stride);
auto stats = computeStatistics(*raw);                 // 0..4095 단위
auto display = convertFormat(*raw, PixelFormat::R8);  // round(v × 255 / 4095)
auto spot = raw->subView({x, y, 32, 32});
auto spotStats = computeStatistics(*spot);            // spotStats->channels[0].sum = 적분 강도
```

전체 예: [examples/scientific_16bit.cpp](../examples/scientific_16bit.cpp) · [examples/camera_buffer.cpp](../examples/camera_buffer.cpp) · [examples/roi_statistics.cpp](../examples/roi_statistics.cpp)

## 정밀도 원칙

- 원본 측정 데이터는 어떤 연산도 제자리에서 바꾸지 않는다 (제자리 함수는 이름에 `InPlace` / `Into` 가 있고 호출자가 고른다).
- 누적은 충분한 정밀도로: 통계는 64비트 정수 개수 + `double` 합 · Chan 병합, 히스토그램은 64비트 개수.
- 16비트 → 8비트 표시 변환은 정확한 정수 반올림. 표시용 대비 조정 (윈도/레벨, 자동 대비) 은 0.2.0 (Normalize · Auto Contrast).

## 계획 (0.4.0)

Packed 10/12/14비트 · Bayer 포맷과 Demosaicing, Dark Frame Subtraction, Flat Field Correction (보정 이미지 크기 · 형식 · 유효 범위 검증 포함),
Hot/Dead Pixel Correction, Frame Averaging · Accumulation · Temporal Median, Binning (합 · 평균), Intensity Calibration, Line Profile,
Pseudo Color Mapping, Multi-channel Merge, Max/Min/Average Intensity Projection, Multi-page TIFF · OME-TIFF · FITS, 과학용 메타데이터 (물리 픽셀 크기 · 노출 · 게인).
모두 **Planned** — 0.1.0 에 해당 API 는 없다.
