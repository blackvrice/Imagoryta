#pragma once
// 이미지 기술자 · 영역. docs/ImageCore.md

#include <imagoryta/color/ColorSpace.hpp>
#include <imagoryta/pixel/PixelFormat.hpp>

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

// 이미지의 논리 정보 (메모리 배치 — 행 간격 · 시작 주소 — 는 ImageView / Image 가 가진다).
struct ImageDescriptor {
    u32 width = 0;
    u32 height = 0;
    PixelFormat format = PixelFormat::Unknown;
    ColorSpace colorSpace = ColorSpace::Unspecified;
    AlphaMode alphaMode = AlphaMode::None; // 알파가 있는 형식에서 None 이면 Straight 로 취급한다
    // 정수 형식의 실제 유효 비트 수 (LSB 정렬). 0 = 컨테이너 전체 (8 / 16).
    // 예: 16비트 컨테이너에 저장한 12비트 카메라 데이터 → format R16, significantBits 12, 값 범위 0..4095.
    // 정규화 (형식 변환 · 히스토그램 기본 범위) 는 2^significantBits - 1 을 최댓값으로 쓴다. Float 형식은 0 이어야 한다.
    u32 significantBits = 0;

    friend bool operator==(const ImageDescriptor&, const ImageDescriptor&) = default;
};

// 이미지 안의 사각형 영역 (픽셀 단위, 왼쪽 위 원점, x · y 는 포함 · 끝은 x + width 미포함)
struct ImageRegion {
    u32 x = 0;
    u32 y = 0;
    u32 width = 0;
    u32 height = 0;

    friend bool operator==(const ImageRegion&, const ImageRegion&) = default;
};

// 유효 비트 수 (significantBits 0 이면 컨테이너 비트 수). Float 형식은 0.
[[nodiscard]] u32 effectiveSignificantBits(const ImageDescriptor& desc) noexcept;
// 정규화 최댓값: UNORM 정수 형식은 2^effectiveSignificantBits - 1, Float 는 1.0
[[nodiscard]] f64 normalizationMax(const ImageDescriptor& desc) noexcept;
// 알파 의미 (알파가 없는 형식은 None, 알파가 있는데 None 이면 Straight)
[[nodiscard]] AlphaMode effectiveAlphaMode(const ImageDescriptor& desc) noexcept;

// 한 행의 최소 바이트 수 (width × bytesPerPixel). 넘침 · 잘못된 형식이면 오류.
[[nodiscard]] Result<usize> minRowBytes(const ImageDescriptor& desc);
// 기술자 검사: 크기 0 · 잘못된 형식 · significantBits 범위 · 제한 초과 · 크기 계산 넘침.
[[nodiscard]] Result<void> validateDescriptor(const ImageDescriptor& desc, const ImageLimits& limits = {});
// 주어진 행 간격 (rowStride) 으로 필요한 버퍼 바이트 수: (height - 1) × rowStride + minRowBytes. 넘침이면 오류.
[[nodiscard]] Result<usize> requiredBufferBytes(const ImageDescriptor& desc, usize rowStride);
// region 이 width × height 이미지 안에 있는가 (넓이 0 은 거부)
[[nodiscard]] bool regionFits(const ImageRegion& region, u32 width, u32 height) noexcept;

} // namespace imagoryta
