#pragma once
// 픽셀 형식 변환. docs/PixelFormats.md "변환 규칙"
//
// 깊이 변환 (저장 단위 → 저장 단위):
//   UNorm8 → UNorm16 : v × 257 (정확, 0 → 0, 255 → 65535)
//   UNorm16 → UNorm8 : round(v × 255 / 65535) — 정수 연산으로 정확히 반올림
//   UNorm → Float32  : v / max   (max = 2^significantBits - 1)
//   Float32 → UNorm  : round(clamp(v, 0, 1) × max), NaN → 0
//   significantBits 가 있는 원본 (예: 12비트 R16) 은 2^bits - 1 을 1.0 으로 정규화한다.
// 채널 변환:
//   1 → 3/4 : 회색 값을 R · G · B 에 복제, 알파는 최댓값 (불투명)
//   3/4 → 1 : 휘도 가중합 (기본 Rec.709: 0.2126 R + 0.7152 G + 0.0722 B) — 저장 값에 그대로 적용 (선형화 없음)
//   4 → 1/3 : 알파를 버린다 (합성하지 않는다 — 배경 합성은 composition 의 blendOver 를 쓴다)
//   RGBA ↔ BGRA : 채널 순서만 바꾼다
// 색 공간 · 알파 태그는 그대로 옮긴다 (알파가 없어지면 AlphaMode::None). 감마 · 색 공간 변환은 하지 않는다.

#include <imagoryta/image/Image.hpp>

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

enum class LumaWeights : u32 {
    Rec709 = 0, // 0.2126, 0.7152, 0.0722 (sRGB · HDTV)
    Rec601 = 1, // 0.299, 0.587, 0.114 (SDTV · JPEG YCbCr)
    Average = 2 // 1/3 씩
};

struct ConvertOptions {
    LumaWeights lumaWeights = LumaWeights::Rec709;
};

// 같은 크기의 두 뷰 사이 변환 (destination 형식으로). source 와 destination 메모리가 겹치면 InvalidArgument.
[[nodiscard]] Result<void> convertPixels(ConstImageView source, ImageView destination, const ConvertOptions& options = {});

// 새 Image 로 변환
[[nodiscard]] Result<Image> convertFormat(ConstImageView source, PixelFormat target, const ConvertOptions& options = {},
                                          const ImageCreateOptions& createOptions = {});

} // namespace imagoryta
