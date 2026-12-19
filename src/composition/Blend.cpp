#include <imagoryta/composition/Blend.hpp>

#include <algorithm>
#include <cmath>
#include <string>

#include "core/Internal.hpp"

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {
namespace {

bool compatible(PixelFormat src, PixelFormat dst) noexcept {
    switch (src) {
    case PixelFormat::RGBA8: return dst == PixelFormat::RGBA8 || dst == PixelFormat::RGB8;
    case PixelFormat::BGRA8: return dst == PixelFormat::BGRA8;
    case PixelFormat::RGBA16: return dst == PixelFormat::RGBA16 || dst == PixelFormat::RGB16;
    default: return false;
    }
}

template <class T>
void blendKernel(ConstImageView src, ImageView dst, u32 sx0, u32 sy0, u32 dx0, u32 dy0, u32 w, u32 h, f32 opacity,
                 bool premultiplied) noexcept {
    const f32 maxV = static_cast<f32>(std::numeric_limits<T>::max());
    const f32 inv = 1.0f / maxV;
    const u32 dstChannels = dst.formatInfo().channelCount;
    const bool dstAlpha = dst.formatInfo().hasAlpha;
    for (u32 y = 0; y < h; ++y) {
        const std::byte* s = src.row(sy0 + y) + static_cast<usize>(sx0) * 4 * sizeof(T);
        std::byte* d = dst.row(dy0 + y) + static_cast<usize>(dx0) * dstChannels * sizeof(T);
        for (u32 x = 0; x < w; ++x) {
            const std::byte* ps = s + static_cast<usize>(x) * 4 * sizeof(T);
            std::byte* pd = d + static_cast<usize>(x) * dstChannels * sizeof(T);
            const f32 aS = static_cast<f32>(detail::loadSample<T>(ps + 3 * sizeof(T))) * inv * opacity;
            if (aS <= 0.0f && !premultiplied) {
                continue; // 완전 투명 → 대상 그대로
            }
            const f32 aD = dstAlpha ? static_cast<f32>(detail::loadSample<T>(pd + 3 * sizeof(T))) * inv : 1.0f;
            const f32 oneMinus = 1.0f - aS;
            const f32 aO = aS + aD * oneMinus;
            for (u32 c = 0; c < 3; ++c) {
                const f32 cS = static_cast<f32>(detail::loadSample<T>(ps + c * sizeof(T))) * inv;
                const f32 cD = static_cast<f32>(detail::loadSample<T>(pd + c * sizeof(T))) * inv;
                f32 cO;
                if (premultiplied) {
                    cO = cS * opacity + cD * oneMinus;
                } else {
                    cO = aO > 0.0f ? (cS * aS + cD * aD * oneMinus) / aO : 0.0f;
                }
                detail::storeSample<T>(pd + c * sizeof(T), detail::roundClampTo<T>(cO * maxV, maxV));
            }
            if (dstAlpha) {
                detail::storeSample<T>(pd + 3 * sizeof(T), detail::roundClampTo<T>(aO * maxV, maxV));
            }
        }
    }
}

} // namespace

Result<void> blendOver(ConstImageView source, ImageView destination, const BlendOptions& options) {
    if (auto ok = validateView(source); !ok) {
        return ok;
    }
    if (auto ok = validateView(destination); !ok) {
        return ok;
    }
    if (!compatible(source.format(), destination.format())) {
        return makeError(ErrorCode::Unsupported, "blendOver does not support " +
                                                     std::string(pixelFormatName(source.format())) + " over " +
                                                     std::string(pixelFormatName(destination.format())));
    }
    if (detail::viewsOverlap(source, destination)) {
        return makeError(ErrorCode::InvalidArgument, "blend source and destination memory overlap");
    }
    if (std::isnan(options.opacity)) {
        return makeError(ErrorCode::InvalidArgument, "opacity must not be NaN");
    }
    const AlphaMode sMode = effectiveAlphaMode(source.descriptor());
    const bool premultiplied = sMode == AlphaMode::Premultiplied;
    if (destination.formatInfo().hasAlpha && effectiveAlphaMode(destination.descriptor()) != sMode) {
        return makeError(ErrorCode::InvalidArgument, "source and destination alpha modes differ");
    }
    const f32 opacity = std::clamp(options.opacity, 0.0f, 1.0f);
    // 겹치는 사각형 계산 (64비트로 — 넘침 없음)
    const i64 dx0 = std::max<i64>(0, options.x);
    const i64 dy0 = std::max<i64>(0, options.y);
    const i64 dx1 = std::min<i64>(destination.width(), i64{options.x} + source.width());
    const i64 dy1 = std::min<i64>(destination.height(), i64{options.y} + source.height());
    if (dx1 <= dx0 || dy1 <= dy0) {
        return {}; // 겹치지 않음
    }
    const auto sx0 = static_cast<u32>(dx0 - options.x);
    const auto sy0 = static_cast<u32>(dy0 - options.y);
    const auto w = static_cast<u32>(dx1 - dx0);
    const auto h = static_cast<u32>(dy1 - dy0);
    if (source.formatInfo().componentType == ComponentType::UNorm8) {
        blendKernel<u8>(source, destination, sx0, sy0, static_cast<u32>(dx0), static_cast<u32>(dy0), w, h, opacity,
                        premultiplied);
    } else {
        blendKernel<u16>(source, destination, sx0, sy0, static_cast<u32>(dx0), static_cast<u32>(dy0), w, h, opacity,
                         premultiplied);
    }
    return {};
}

} // namespace imagoryta
