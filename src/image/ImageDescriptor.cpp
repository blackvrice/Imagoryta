#include <imagoryta/image/ImageDescriptor.hpp>

#include <string>

#include "core/Internal.hpp"

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

u32 effectiveSignificantBits(const ImageDescriptor& desc) noexcept {
    const auto& info = pixelFormatInfo(desc.format);
    if (info.isFloat || info.format == PixelFormat::Unknown) {
        return 0;
    }
    return desc.significantBits == 0 ? info.bitsPerChannel : desc.significantBits;
}

f64 normalizationMax(const ImageDescriptor& desc) noexcept {
    const auto& info = pixelFormatInfo(desc.format);
    if (info.isFloat) {
        return 1.0;
    }
    const u32 bits = effectiveSignificantBits(desc);
    return bits == 0 ? 0.0 : static_cast<f64>((u64{1} << bits) - 1);
}

AlphaMode effectiveAlphaMode(const ImageDescriptor& desc) noexcept {
    if (!pixelFormatInfo(desc.format).hasAlpha) {
        return AlphaMode::None;
    }
    return desc.alphaMode == AlphaMode::None ? AlphaMode::Straight : desc.alphaMode;
}

Result<usize> minRowBytes(const ImageDescriptor& desc) {
    if (!isValidPixelFormat(desc.format)) {
        return makeError(ErrorCode::InvalidArgument, "invalid pixel format");
    }
    usize bytes = 0;
    if (detail::mulOverflow(desc.width, pixelFormatInfo(desc.format).bytesPerPixel, bytes)) {
        return makeError(ErrorCode::OutOfRange, "row size overflows");
    }
    return bytes;
}

Result<void> validateDescriptor(const ImageDescriptor& desc, const ImageLimits& limits) {
    if (!isValidPixelFormat(desc.format)) {
        return makeError(ErrorCode::InvalidArgument, "invalid pixel format " + std::to_string(static_cast<u32>(desc.format)));
    }
    if (desc.width == 0 || desc.height == 0) {
        return makeError(ErrorCode::InvalidArgument, "image width and height must be non-zero");
    }
    if (static_cast<u32>(desc.colorSpace) > static_cast<u32>(ColorSpace::LinearSRGB)) {
        return makeError(ErrorCode::InvalidArgument, "invalid color space");
    }
    if (static_cast<u32>(desc.alphaMode) > static_cast<u32>(AlphaMode::Premultiplied)) {
        return makeError(ErrorCode::InvalidArgument, "invalid alpha mode");
    }
    const auto& info = pixelFormatInfo(desc.format);
    if (desc.significantBits != 0) {
        if (info.isFloat) {
            return makeError(ErrorCode::InvalidArgument, "significantBits must be 0 for float formats");
        }
        if (desc.significantBits > info.bitsPerChannel) {
            return makeError(ErrorCode::InvalidArgument,
                             "significantBits " + std::to_string(desc.significantBits) + " exceeds container bits " +
                                 std::to_string(info.bitsPerChannel));
        }
    }
    if (desc.width > limits.maxWidth || desc.height > limits.maxHeight) {
        return makeError(ErrorCode::OutOfRange, "image size " + std::to_string(desc.width) + "x" +
                                                    std::to_string(desc.height) + " exceeds limits");
    }
    const u64 pixels = u64{desc.width} * u64{desc.height}; // u32 × u32 는 u64 에 들어간다
    if (pixels > limits.maxPixels) {
        return makeError(ErrorCode::OutOfRange, "pixel count " + std::to_string(pixels) + " exceeds limit");
    }
    auto row = minRowBytes(desc);
    if (!row) {
        return std::unexpected(row.error());
    }
    auto total = requiredBufferBytes(desc, *row);
    if (!total) {
        return std::unexpected(total.error());
    }
    if (*total > limits.maxImageBytes) {
        return makeError(ErrorCode::OutOfRange, "image byte size " + std::to_string(*total) + " exceeds limit");
    }
    return {};
}

Result<usize> requiredBufferBytes(const ImageDescriptor& desc, usize rowStride) {
    auto row = minRowBytes(desc);
    if (!row) {
        return std::unexpected(row.error());
    }
    if (desc.height == 0 || desc.width == 0) {
        return usize{0};
    }
    if (rowStride < *row) {
        return makeError(ErrorCode::InvalidArgument,
                         "row stride " + std::to_string(rowStride) + " is smaller than row size " + std::to_string(*row));
    }
    usize body = 0;
    usize total = 0;
    if (detail::mulOverflow(static_cast<usize>(desc.height - 1), rowStride, body) ||
        detail::addOverflow(body, *row, total)) {
        return makeError(ErrorCode::OutOfRange, "image buffer size overflows");
    }
    return total;
}

bool regionFits(const ImageRegion& region, u32 width, u32 height) noexcept {
    if (region.width == 0 || region.height == 0) {
        return false;
    }
    return u64{region.x} + region.width <= width && u64{region.y} + region.height <= height;
}

} // namespace imagoryta
