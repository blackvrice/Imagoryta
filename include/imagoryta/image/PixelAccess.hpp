#pragma once
// 픽셀 단위 접근 · 채우기 · 복사 · 비교 · 값 검사. docs/ImageCore.md
//
// Pixel 의 값은 "저장 단위" 이다: UNorm8 은 0..255, UNorm16 은 0..65535, Float32 는 저장된 실수 그대로.
// 채널 순서는 형식의 메모리 순서 (BGRA8 이면 values[0] = B).
// 정수 형식에 쓸 때는 반올림하고 [0, 최댓값] 으로 자른다 (NaN 은 0). Float32 는 그대로 쓴다.

#include <array>

#include <imagoryta/image/ImageView.hpp>

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

struct Pixel {
    std::array<f64, 4> values{};
    u32 channelCount = 0;
};

[[nodiscard]] Result<Pixel> readPixel(ConstImageView view, u32 x, u32 y);
[[nodiscard]] Result<void> writePixel(ImageView view, u32 x, u32 y, const Pixel& pixel);

// 모든 픽셀을 같은 값으로 (영역만 채우려면 subView 를 쓴다). pixel.channelCount 는 형식의 채널 수와 같아야 한다.
[[nodiscard]] Result<void> fill(ImageView view, const Pixel& pixel);
// 모든 바이트를 0 으로 (행 사이 패딩은 건드리지 않는다)
[[nodiscard]] Result<void> clear(ImageView view);

// 같은 크기 · 형식의 두 뷰 사이 픽셀 복사. 메모리가 겹쳐도 된다 (행 단위 memmove).
[[nodiscard]] Result<void> copyPixels(ConstImageView source, ImageView destination);

// 크기 · 형식이 같고 모든 픽셀 바이트가 같으면 true (행 패딩은 비교하지 않는다. 색 공간 태그도 비교하지 않는다)
[[nodiscard]] bool pixelsEqual(ConstImageView a, ConstImageView b) noexcept;

struct ImageDifference {
    u64 sampleCount = 0;
    u64 differingSamples = 0;
    f64 maxAbsDifference = 0.0;   // 저장 단위
    f64 meanAbsDifference = 0.0;  // 저장 단위
    f64 meanSquaredError = 0.0;   // 저장 단위의 제곱
};
// 크기 · 형식이 같은 두 이미지의 차이 (손실 코덱 허용 오차 검사 · 회귀 시험용). NaN 끼리는 같다고 본다.
[[nodiscard]] Result<ImageDifference> compareImages(ConstImageView a, ConstImageView b);

// 정수 형식에서 significantBits 를 넘는 값이 있으면 ValidationFailed (보정 · 카메라 데이터 확인용).
// Float 형식은 NaN · 무한대가 있으면 ValidationFailed.
[[nodiscard]] Result<void> validatePixelValues(ConstImageView view);

} // namespace imagoryta
