#pragma once
// 기본 알파 합성 (Porter-Duff Source-Over). docs/ImageProcessing.md "합성"
//
// 규칙:
// - 합성은 저장된 값 그대로 계산한다 (색 공간 변환 · 선형화 없음 — sRGB 데이터는 감마 공간에서 섞인다).
// - Straight 알파 (기본):   aO = aS + aD (1 - aS),  cO = (cS aS + cD aD (1 - aS)) / aO   (aO = 0 → 0)
// - Premultiplied 알파:     cO = cS + cD (1 - aS),  aO = aS + aD (1 - aS)
//   source 와 destination 의 AlphaMode 가 다르면 InvalidArgument.
// - opacity 는 원본 알파에 곱한다 (Premultiplied 면 색에도 곱한다). [0, 1] 로 자른다.
// - 지원 조합: RGBA8 → RGBA8 · RGB8, BGRA8 → BGRA8, RGBA16 → RGBA16 · RGB16. destination 이 알파가 없으면 불투명 배경으로 본다.
// - (x, y) 는 destination 안에서 source 왼쪽 위의 위치 (음수 가능). 겹치지 않는 부분은 잘린다.

#include <imagoryta/image/ImageView.hpp>

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

struct BlendOptions {
    i32 x = 0;
    i32 y = 0;
    f32 opacity = 1.0f;
};

[[nodiscard]] Result<void> blendOver(ConstImageView source, ImageView destination, const BlendOptions& options = {});

} // namespace imagoryta
