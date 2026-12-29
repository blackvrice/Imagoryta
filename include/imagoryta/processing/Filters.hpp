#pragma once
// 이미지 공간 필터링 및 색조 보정 유틸리티 (Processing 모듈, v0.2.0).
//
// - RGBA8 이미지에 대한 박스 블러(boxBlur), Sobel 엣지 검출(sobelEdge),
//   밝기/대비 보정(adjustBrightnessContrast)을 제공한다.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include <imagoryta/core/Base.hpp>
#include <imagoryta/image/Image.hpp>

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

namespace detail {
inline u8 clampU8(f32 v) noexcept {
    if (v <= 0.0f) return 0u;
    if (v >= 255.0f) return 255u;
    return static_cast<u8>(v + 0.5f);
}
} // namespace detail

// RGBA8 박스 블러 (반경 radius, 경계 클램핑)
[[nodiscard]] inline Result<Image> boxBlur(const Image& src, u32 radius) {
    if (src.empty() || src.format() != PixelFormat::RGBA8) {
        return std::unexpected(Error{ErrorCode::InvalidArgument, "boxBlur: requires non-empty RGBA8 image"});
    }
    if (radius == 0) return src.clone();

    auto dst = Image::create(src.descriptor());
    if (!dst) return std::unexpected(dst.error());

    const i32 w = static_cast<i32>(src.width());
    const i32 h = static_cast<i32>(src.height());
    const i32 r = static_cast<i32>(radius);
    const usize srcStride = src.rowStride();
    const usize dstStride = dst->rowStride();
    const auto* sp = reinterpret_cast<const u8*>(src.data());
    auto* dp = reinterpret_cast<u8*>(dst->data());

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            u32 sum[4]{0, 0, 0, 0};
            u32 cnt = 0;
            for (i32 dy = -r; dy <= r; ++dy) {
                const i32 sy = std::clamp(y + dy, 0, h - 1);
                const u8* row = sp + static_cast<usize>(sy) * srcStride;
                for (i32 dx = -r; dx <= r; ++dx) {
                    const i32 sx = std::clamp(x + dx, 0, w - 1);
                    const u8* px = row + static_cast<usize>(sx) * 4u;
                    sum[0] += px[0]; sum[1] += px[1]; sum[2] += px[2]; sum[3] += px[3];
                    ++cnt;
                }
            }
            u8* out = dp + static_cast<usize>(y) * dstStride + static_cast<usize>(x) * 4u;
            for (int c = 0; c < 4; ++c) out[c] = static_cast<u8>(sum[c] / cnt);
        }
    }
    return dst;
}

// RGBA8 Sobel 엣지 검출 (휘도 기반 3x3 기울기 크기 -> RGBA8 출력)
[[nodiscard]] inline Result<Image> sobelEdge(const Image& src) {
    if (src.empty() || src.format() != PixelFormat::RGBA8) {
        return std::unexpected(Error{ErrorCode::InvalidArgument, "sobelEdge: requires non-empty RGBA8 image"});
    }
    auto dst = Image::create(src.descriptor());
    if (!dst) return std::unexpected(dst.error());

    const i32 w = static_cast<i32>(src.width());
    const i32 h = static_cast<i32>(src.height());
    const usize srcStride = src.rowStride();
    const usize dstStride = dst->rowStride();
    const auto* sp = reinterpret_cast<const u8*>(src.data());
    auto* dp = reinterpret_cast<u8*>(dst->data());

    auto luma = [&](i32 x, i32 y) -> f32 {
        const i32 cx = std::clamp(x, 0, w - 1);
        const i32 cy = std::clamp(y, 0, h - 1);
        const u8* px = sp + static_cast<usize>(cy) * srcStride + static_cast<usize>(cx) * 4u;
        return 0.299f * px[0] + 0.587f * px[1] + 0.114f * px[2];
    };

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            const f32 gx = -luma(x - 1, y - 1) + luma(x + 1, y - 1)
                           - 2.0f * luma(x - 1, y) + 2.0f * luma(x + 1, y)
                           - luma(x - 1, y + 1) + luma(x + 1, y + 1);
            const f32 gy = -luma(x - 1, y - 1) - 2.0f * luma(x, y - 1) - luma(x + 1, y - 1)
                           + luma(x - 1, y + 1) + 2.0f * luma(x, y + 1) + luma(x + 1, y + 1);
            const u8 mag = detail::clampU8(std::sqrt(gx * gx + gy * gy));
            u8* out = dp + static_cast<usize>(y) * dstStride + static_cast<usize>(x) * 4u;
            out[0] = mag; out[1] = mag; out[2] = mag; out[3] = 255u;
        }
    }
    return dst;
}

// RGBA8 밝기(-255..+255) 및 대비(1.0 = 원본) 보정
[[nodiscard]] inline Result<Image> adjustBrightnessContrast(const Image& src, f32 brightness, f32 contrast) {
    if (src.empty() || src.format() != PixelFormat::RGBA8) {
        return std::unexpected(Error{ErrorCode::InvalidArgument, "adjustBrightnessContrast: requires non-empty RGBA8 image"});
    }
    auto dst = Image::create(src.descriptor());
    if (!dst) return std::unexpected(dst.error());

    const u32 w = src.width();
    const u32 h = src.height();
    const auto* sp = reinterpret_cast<const u8*>(src.data());
    auto* dp = reinterpret_cast<u8*>(dst->data());

    for (u32 y = 0; y < h; ++y) {
        const u8* srow = sp + static_cast<usize>(y) * src.rowStride();
        u8* drow = dp + static_cast<usize>(y) * dst->rowStride();
        for (u32 x = 0; x < w; ++x) {
            for (u32 c = 0; c < 3; ++c) {
                const f32 v = (static_cast<f32>(srow[x * 4u + c]) - 128.0f) * contrast + 128.0f + brightness;
                drow[x * 4u + c] = detail::clampU8(v);
            }
            drow[x * 4u + 3u] = srow[x * 4u + 3u];
        }
    }
    return dst;
}

} // namespace imagoryta
