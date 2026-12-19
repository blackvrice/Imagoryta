# Color Management

## 0.1.0 범위

색 공간 · 색 표현 모델 · 저장 형식을 분리해서 관리한다. 0.1.0 은 **태그와 정책**만 제공하며 색 공간 변환은 하지 않는다.

| 개념 | 0.1.0 | 상태 |
|---|---|---|
| `ColorSpace` 태그: `Unspecified` · `SRGB` · `LinearSRGB` | 기술자에 기록 · 전파 · 코덱 연동 (PNG `sRGB` 청크) | Implemented |
| `AlphaMode` 태그: `None` · `Straight` · `Premultiplied` | 합성 · 크기 조정 · 코덱이 따른다 | Implemented |
| Alpha Premultiply / Unpremultiply | `premultiplyAlpha` · `unpremultiplyAlpha` (제자리) | Implemented |
| Grayscale (휘도 가중합) | 저장 값 기준 Rec.709 / Rec.601 / 평균 | Implemented |
| Channel Swizzle (RGBA ↔ BGRA) | `convertFormat` | Implemented |
| sRGB ↔ Linear · Gamma · Transfer Function | — | Planned (0.2.0) |
| Display P3 · Adobe RGB · Rec.709 · Rec.2020 · XYZ · CIELAB · HSV · HSL · YCbCr | — | Planned (0.5.0) |
| White Balance · Color Matrix · Channel Extract/Merge | — | Planned (0.2.0 / 0.4.0) |
| ICC Profile · HDR Tone Mapping · Dithering | — | Planned (0.5.0) |

## 기본 정책

1. **색 공간 정보가 없는 이미지는 `ColorSpace::Unspecified`** 다. SDK 는 sRGB 라고 추측하지 않는다.
   PNG 는 `sRGB` 청크가 있을 때만 `SRGB` 로 읽는다. JPEG · BMP 는 0.1.0 에서 항상 `Unspecified` (ICC · EXIF 색 정보는 아직 읽지 않는다).
2. **자동 감마 · 색 공간 변환을 하지 않는다.** 형식 변환 · Grayscale · 크기 조정 · 합성 · 통계는 모두 저장된 값으로 계산한다.
   과학 · 측정 데이터가 몰래 바뀌지 않게 하기 위해서다. 그 결과:
   - sRGB 데이터의 Bilinear 크기 조정 · 합성은 감마 공간에서 이뤄진다 (일반적인 이미지 도구와 같은 동작, 물리적으로 선형은 아님).
   - Grayscale 은 "감마 압축된 값의 가중합" (luma, Y') 이다 — 선형 휘도 (Y) 가 아니다.
3. 태그는 연산을 따라 전파된다 (알파가 사라지면 `AlphaMode::None`). 태그만 바꾸려면 `Image::setColorSpace` · `ImageView::withColorSpace`.
4. PNG 인코딩은 태그가 `SRGB` 일 때만 `sRGB` 청크를 쓴다.

## 알파

- 알파가 있는 형식에서 `AlphaMode::None` 은 `Straight` 로 취급한다 (`effectiveAlphaMode`).
- 디코딩 결과: 알파 있는 이미지는 `Straight` (PNG · BMP 규격).
- 크기 조정: 기본 (`ResizeAlpha::Auto`) 은 Straight 알파를 Premultiplied 로 바꿔 보간한 뒤 되돌린다 (투명 가장자리 색 번짐 방지).
- 합성: [ImageProcessing.md](ImageProcessing.md#합성).
- `unpremultiplyAlpha` 에서 알파 0 인 픽셀의 색은 0 이 된다.
