#pragma once
// 기본 이미지 처리: Grayscale · Threshold · 알파 Premultiply. docs/ImageProcessing.md

#include <imagoryta/processing/Convert.hpp>

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

// 회색조 변환: RGB8/RGBA8/BGRA8 → R8, RGB16/RGBA16 → R16, 단일 채널은 복사. 알파는 버린다.
// 가중치는 저장 값에 그대로 적용한다 (선형화 없음 — docs/ColorManagement.md).
[[nodiscard]] Result<Image> toGrayscale(ConstImageView source, LumaWeights weights = LumaWeights::Rec709,
                                        const ImageCreateOptions& createOptions = {});

enum class ThresholdType : u32 {
    Binary = 0,         // v > t ? maxValue : 0
    BinaryInverted = 1, // v > t ? 0 : maxValue
    Truncate = 2,       // v > t ? t : v
    ToZero = 3,         // v > t ? v : 0
    ToZeroInverted = 4, // v > t ? 0 : v
};

struct ThresholdOptions {
    f64 threshold = 0.0; // 저장 단위 (8비트 0..255 · 16비트 0..65535 · Float 그대로)
    f64 maxValue = -1.0; // 저장 단위. 음수 = 형식의 정규화 최댓값 (significantBits 반영)
    ThresholdType type = ThresholdType::Binary;
};

// 모든 색 채널에 적용한다 (알파 채널은 그대로 둔다). 결과 형식은 원본과 같다.
// Float 의 NaN 은 비교가 거짓이므로 "t 이하" 로 처리된다 (Binary → 0).
[[nodiscard]] Result<Image> threshold(ConstImageView source, const ThresholdOptions& options,
                                      const ImageCreateOptions& createOptions = {});
// 같은 형식 · 크기의 destination 에 쓴다 (source 와 destination 이 같은 메모리여도 된다 — 픽셀 단위 제자리 연산)
[[nodiscard]] Result<void> thresholdInto(ConstImageView source, ImageView destination, const ThresholdOptions& options);

// 알파 Premultiply / Unpremultiply (제자리). 알파가 있는 형식만. AlphaMode 태그도 바꾼다 (뷰는 값이므로 결과 태그를 돌려준다).
// Unpremultiply 에서 알파 0 인 픽셀의 색은 0 이 된다.
[[nodiscard]] Result<ImageView> premultiplyAlpha(ImageView image);
[[nodiscard]] Result<ImageView> unpremultiplyAlpha(ImageView image);

} // namespace imagoryta
