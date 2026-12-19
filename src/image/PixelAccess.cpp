#include <imagoryta/image/PixelAccess.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "core/Internal.hpp"

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {
namespace {

f64 readSample(const std::byte* p, ComponentType type) noexcept {
    switch (type) {
    case ComponentType::UNorm8: return static_cast<f64>(detail::loadSample<u8>(p));
    case ComponentType::UNorm16: return static_cast<f64>(detail::loadSample<u16>(p));
    case ComponentType::Float32: return static_cast<f64>(detail::loadSample<f32>(p));
    case ComponentType::Unknown: break;
    }
    return 0.0;
}

void writeSample(std::byte* p, ComponentType type, f64 v) noexcept {
    switch (type) {
    case ComponentType::UNorm8: detail::storeSample<u8>(p, detail::roundClampTo<u8>(v, 255.0)); break;
    case ComponentType::UNorm16: detail::storeSample<u16>(p, detail::roundClampTo<u16>(v, 65535.0)); break;
    case ComponentType::Float32: detail::storeSample<f32>(p, static_cast<f32>(v)); break;
    case ComponentType::Unknown: break;
    }
}

Result<void> checkPixel(ConstImageView view, u32 x, u32 y) {
    if (auto ok = validateView(view); !ok) {
        return ok;
    }
    if (x >= view.width() || y >= view.height()) {
        return makeError(ErrorCode::OutOfRange, "pixel (" + std::to_string(x) + "," + std::to_string(y) +
                                                    ") is outside the image");
    }
    return {};
}

Result<void> checkSameShape(ConstImageView a, ConstImageView b) {
    if (auto ok = validateView(a); !ok) {
        return ok;
    }
    if (auto ok = validateView(b); !ok) {
        return ok;
    }
    if (!detail::sameSize(a, b) || a.format() != b.format()) {
        return makeError(ErrorCode::InvalidArgument, "images differ in size or pixel format");
    }
    return {};
}

} // namespace

Result<Pixel> readPixel(ConstImageView view, u32 x, u32 y) {
    if (auto ok = checkPixel(view, x, y); !ok) {
        return std::unexpected(ok.error());
    }
    const auto& info = view.formatInfo();
    Pixel px;
    px.channelCount = info.channelCount;
    const std::byte* p = view.pixelAddress(x, y);
    for (u32 c = 0; c < info.channelCount; ++c) {
        px.values[c] = readSample(p + c * info.bytesPerChannel, info.componentType);
    }
    return px;
}

Result<void> writePixel(ImageView view, u32 x, u32 y, const Pixel& pixel) {
    if (auto ok = checkPixel(view, x, y); !ok) {
        return ok;
    }
    const auto& info = view.formatInfo();
    if (pixel.channelCount != info.channelCount) {
        return makeError(ErrorCode::InvalidArgument, "pixel has " + std::to_string(pixel.channelCount) +
                                                         " channels, format needs " + std::to_string(info.channelCount));
    }
    std::byte* p = view.pixelAddress(x, y);
    for (u32 c = 0; c < info.channelCount; ++c) {
        writeSample(p + c * info.bytesPerChannel, info.componentType, pixel.values[c]);
    }
    return {};
}

Result<void> fill(ImageView view, const Pixel& pixel) {
    if (auto ok = validateView(view); !ok) {
        return ok;
    }
    const auto& info = view.formatInfo();
    if (pixel.channelCount != info.channelCount) {
        return makeError(ErrorCode::InvalidArgument, "pixel has " + std::to_string(pixel.channelCount) +
                                                         " channels, format needs " + std::to_string(info.channelCount));
    }
    std::byte encoded[16]{};
    for (u32 c = 0; c < info.channelCount; ++c) {
        writeSample(encoded + c * info.bytesPerChannel, info.componentType, pixel.values[c]);
    }
    const usize bpp = info.bytesPerPixel;
    // 첫 행을 만든 뒤 나머지 행에 복사
    std::byte* first = view.row(0);
    for (u32 x = 0; x < view.width(); ++x) {
        std::memcpy(first + static_cast<usize>(x) * bpp, encoded, bpp);
    }
    for (u32 y = 1; y < view.height(); ++y) {
        std::memcpy(view.row(y), first, view.rowBytes());
    }
    return {};
}

Result<void> clear(ImageView view) {
    if (auto ok = validateView(view); !ok) {
        return ok;
    }
    for (u32 y = 0; y < view.height(); ++y) {
        std::memset(view.row(y), 0, view.rowBytes());
    }
    return {};
}

Result<void> copyPixels(ConstImageView source, ImageView destination) {
    if (auto ok = checkSameShape(source, destination); !ok) {
        return ok;
    }
    const usize rowBytes = source.rowBytes();
    if (source.data() == destination.data() && source.rowStride() == destination.rowStride()) {
        return {};
    }
    // 겹치는 경우: 대상이 뒤쪽이면 아래 행부터 복사해야 위쪽 원본이 덮이지 않는다
    const bool backwards = destination.data() > source.data();
    for (u32 i = 0; i < source.height(); ++i) {
        const u32 y = backwards ? source.height() - 1 - i : i;
        std::memmove(destination.row(y), source.row(y), rowBytes);
    }
    return {};
}

bool pixelsEqual(ConstImageView a, ConstImageView b) noexcept {
    if (!checkSameShape(a, b)) {
        return false;
    }
    const usize rowBytes = a.rowBytes();
    for (u32 y = 0; y < a.height(); ++y) {
        if (std::memcmp(a.row(y), b.row(y), rowBytes) != 0) {
            return false;
        }
    }
    return true;
}

Result<ImageDifference> compareImages(ConstImageView a, ConstImageView b) {
    if (auto ok = checkSameShape(a, b); !ok) {
        return std::unexpected(ok.error());
    }
    const auto& info = a.formatInfo();
    ImageDifference diff;
    f64 sumAbs = 0.0;
    f64 sumSq = 0.0;
    const u32 samplesPerRow = a.width() * info.channelCount;
    for (u32 y = 0; y < a.height(); ++y) {
        const std::byte* pa = a.row(y);
        const std::byte* pb = b.row(y);
        for (u32 i = 0; i < samplesPerRow; ++i) {
            const f64 va = readSample(pa + static_cast<usize>(i) * info.bytesPerChannel, info.componentType);
            const f64 vb = readSample(pb + static_cast<usize>(i) * info.bytesPerChannel, info.componentType);
            ++diff.sampleCount;
            if (std::isnan(va) && std::isnan(vb)) {
                continue;
            }
            const f64 d = std::abs(va - vb);
            if (d != 0.0 || std::isnan(d)) {
                ++diff.differingSamples;
            }
            if (std::isnan(d)) {
                diff.maxAbsDifference = std::numeric_limits<f64>::infinity();
                continue;
            }
            diff.maxAbsDifference = std::max(diff.maxAbsDifference, d);
            sumAbs += d;
            sumSq += d * d;
        }
    }
    if (diff.sampleCount > 0) {
        diff.meanAbsDifference = sumAbs / static_cast<f64>(diff.sampleCount);
        diff.meanSquaredError = sumSq / static_cast<f64>(diff.sampleCount);
    }
    return diff;
}

Result<void> validatePixelValues(ConstImageView view) {
    if (auto ok = validateView(view); !ok) {
        return ok;
    }
    const auto& info = view.formatInfo();
    const u32 samplesPerRow = view.width() * info.channelCount;
    if (info.isFloat) {
        for (u32 y = 0; y < view.height(); ++y) {
            const std::byte* p = view.row(y);
            for (u32 i = 0; i < samplesPerRow; ++i) {
                const f32 v = detail::loadSample<f32>(p + static_cast<usize>(i) * 4);
                if (!std::isfinite(v)) {
                    return makeError(ErrorCode::ValidationFailed,
                                     "non-finite sample at row " + std::to_string(y), "sample " + std::to_string(i));
                }
            }
        }
        return {};
    }
    const u32 bits = effectiveSignificantBits(view.descriptor());
    if (bits >= info.bitsPerChannel) {
        return {};
    }
    const u32 maxValue = (1u << bits) - 1;
    for (u32 y = 0; y < view.height(); ++y) {
        const std::byte* p = view.row(y);
        for (u32 i = 0; i < samplesPerRow; ++i) {
            const u32 v = info.bytesPerChannel == 1 ? detail::loadSample<u8>(p + i)
                                                    : detail::loadSample<u16>(p + static_cast<usize>(i) * 2);
            if (v > maxValue) {
                return makeError(ErrorCode::ValidationFailed,
                                 "sample value " + std::to_string(v) + " exceeds " + std::to_string(bits) +
                                     "-bit range",
                                 "row " + std::to_string(y));
            }
        }
    }
    return {};
}

} // namespace imagoryta
