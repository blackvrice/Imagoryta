#include <imagoryta/transform/Transform.hpp>

#include <algorithm>
#include <cstring>
#include <string>

#include "core/Internal.hpp"

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {
namespace {

Result<Image> createLike(ConstImageView source, u32 width, u32 height, const ImageCreateOptions& createOptions) {
    ImageDescriptor d = source.descriptor();
    d.width = width;
    d.height = height;
    ImageCreateOptions opts = createOptions;
    opts.zeroInitialize = opts.rowAlignment > 1;
    return Image::create(d, opts);
}

// 픽셀 하나를 bpp 바이트 복사 (bpp 는 1 · 2 · 3 · 4 · 6 · 8)
inline void copyPixel(std::byte* d, const std::byte* s, usize bpp) noexcept {
    std::memcpy(d, s, bpp);
}

void reverseRow(std::byte* row, u32 width, usize bpp) noexcept {
    std::byte tmp[16];
    u32 i = 0;
    u32 j = width - 1;
    while (i < j) {
        std::byte* a = row + static_cast<usize>(i) * bpp;
        std::byte* b = row + static_cast<usize>(j) * bpp;
        std::memcpy(tmp, a, bpp);
        std::memcpy(a, b, bpp);
        std::memcpy(b, tmp, bpp);
        ++i;
        --j;
    }
}

bool isValidAxis(FlipAxis axis) noexcept {
    return static_cast<u32>(axis) <= static_cast<u32>(FlipAxis::Both);
}

} // namespace

Result<Image> crop(ConstImageView source, const ImageRegion& region, const ImageCreateOptions& createOptions) {
    auto sub = source.subView(region);
    if (!sub) {
        return std::unexpected(sub.error());
    }
    return Image::copyFrom(*sub, createOptions);
}

Result<void> flipInPlace(ImageView image, FlipAxis axis) {
    if (auto ok = validateView(image); !ok) {
        return ok;
    }
    if (!isValidAxis(axis)) {
        return makeError(ErrorCode::InvalidArgument, "invalid flip axis");
    }
    const usize bpp = image.formatInfo().bytesPerPixel;
    const usize rowBytes = image.rowBytes();
    if (axis == FlipAxis::Horizontal || axis == FlipAxis::Both) {
        for (u32 y = 0; y < image.height(); ++y) {
            reverseRow(image.row(y), image.width(), bpp);
        }
    }
    if (axis == FlipAxis::Vertical || axis == FlipAxis::Both) {
        // 행 교환: 작은 고정 버퍼로 나눠 바꾼다 (할당 없음)
        std::byte tmp[1024];
        for (u32 y = 0; y < image.height() / 2; ++y) {
            std::byte* a = image.row(y);
            std::byte* b = image.row(image.height() - 1 - y);
            for (usize off = 0; off < rowBytes; off += sizeof(tmp)) {
                const usize n = std::min(sizeof(tmp), rowBytes - off);
                std::memcpy(tmp, a + off, n);
                std::memcpy(a + off, b + off, n);
                std::memcpy(b + off, tmp, n);
            }
        }
    }
    return {};
}

Result<Image> flip(ConstImageView source, FlipAxis axis, const ImageCreateOptions& createOptions) {
    if (auto ok = validateView(source); !ok) {
        return std::unexpected(ok.error());
    }
    if (!isValidAxis(axis)) {
        return makeError(ErrorCode::InvalidArgument, "invalid flip axis");
    }
    auto image = createLike(source, source.width(), source.height(), createOptions);
    if (!image) {
        return image;
    }
    ImageView dst = image->view();
    const usize bpp = source.formatInfo().bytesPerPixel;
    const u32 w = source.width();
    const u32 h = source.height();
    const bool fx = axis != FlipAxis::Vertical;
    const bool fy = axis != FlipAxis::Horizontal;
    for (u32 y = 0; y < h; ++y) {
        const std::byte* s = source.row(fy ? h - 1 - y : y);
        std::byte* d = dst.row(y);
        if (!fx) {
            std::memcpy(d, s, source.rowBytes());
            continue;
        }
        for (u32 x = 0; x < w; ++x) {
            copyPixel(d + static_cast<usize>(x) * bpp, s + static_cast<usize>(w - 1 - x) * bpp, bpp);
        }
    }
    return image;
}

Result<Image> rotate(ConstImageView source, Rotation rotation, const ImageCreateOptions& createOptions) {
    if (auto ok = validateView(source); !ok) {
        return std::unexpected(ok.error());
    }
    if (rotation == Rotation::Rotate180) {
        return flip(source, FlipAxis::Both, createOptions);
    }
    if (rotation != Rotation::Rotate90 && rotation != Rotation::Rotate270) {
        return makeError(ErrorCode::InvalidArgument, "rotation must be 90, 180 or 270 degrees");
    }
    const u32 w = source.width();
    const u32 h = source.height();
    auto image = createLike(source, h, w, createOptions);
    if (!image) {
        return image;
    }
    ImageView dst = image->view();
    const usize bpp = source.formatInfo().bytesPerPixel;
    // 캐시 친화적인 블록 단위 전치
    constexpr u32 kBlock = 32;
    for (u32 by = 0; by < h; by += kBlock) {
        const u32 yEnd = std::min(h, by + kBlock);
        for (u32 bx = 0; bx < w; bx += kBlock) {
            const u32 xEnd = std::min(w, bx + kBlock);
            for (u32 y = by; y < yEnd; ++y) {
                const std::byte* s = source.row(y);
                for (u32 x = bx; x < xEnd; ++x) {
                    // 시계 방향 90°: 원본 (x, y) → 결과 (h-1-y, x). 270°: (y, w-1-x)
                    u32 dx;
                    u32 dy;
                    if (rotation == Rotation::Rotate90) {
                        dx = h - 1 - y;
                        dy = x;
                    } else {
                        dx = y;
                        dy = w - 1 - x;
                    }
                    copyPixel(dst.row(dy) + static_cast<usize>(dx) * bpp, s + static_cast<usize>(x) * bpp, bpp);
                }
            }
        }
    }
    return image;
}

} // namespace imagoryta
