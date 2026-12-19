#pragma once
// 형식 변환 내부 도구 (Convert · Processing · Codec 이 함께 쓴다).

#include <imagoryta/processing/Convert.hpp>

#include "core/Internal.hpp"

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE::detail {

// 고정소수점 휘도 가중치 (합 = 65536 → 회색 픽셀은 정확히 같은 값)
struct LumaFixed {
    u32 r, g, b;
};
[[nodiscard]] inline LumaFixed lumaFixed(LumaWeights w) noexcept {
    switch (w) {
    case LumaWeights::Rec601: return {19595, 38470, 7471};
    case LumaWeights::Average: return {21845, 21846, 21845};
    case LumaWeights::Rec709: break;
    }
    return {13933, 46871, 4732};
}
struct LumaFloat {
    f32 r, g, b;
};
[[nodiscard]] inline LumaFloat lumaFloat(LumaWeights w) noexcept {
    switch (w) {
    case LumaWeights::Rec601: return {0.299f, 0.587f, 0.114f};
    case LumaWeights::Average: return {1.0f / 3.0f, 1.0f / 3.0f, 1.0f / 3.0f};
    case LumaWeights::Rec709: break;
    }
    return {0.2126f, 0.7152f, 0.0722f};
}

[[nodiscard]] inline bool isValidLuma(LumaWeights w) noexcept {
    return static_cast<u32>(w) <= static_cast<u32>(LumaWeights::Average);
}

// 변환 가능한 형식 쌍인가 (0.1.0 형식끼리는 모두 가능)
[[nodiscard]] Result<void> convertPixelsUnchecked(ConstImageView source, ImageView destination,
                                                  const ConvertOptions& options);

} // namespace imagoryta::detail
