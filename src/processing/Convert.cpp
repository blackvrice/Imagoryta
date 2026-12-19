#include <imagoryta/processing/Convert.hpp>

#include <cstring>
#include <string>

#include "processing/ConvertKernels.hpp"

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {
namespace detail {
namespace {

// 논리 채널 (R, G, B, A) 의 메모리 위치
struct Layout {
    u32 bpp = 0;     // 바이트
    i32 r = -1, g = -1, b = -1, a = -1;
    bool gray = false;
    bool alpha = false;
};

Layout layoutOf(const PixelFormatInfo& info) noexcept {
    Layout l;
    l.bpp = info.bytesPerPixel;
    for (u32 i = 0; i < info.channelCount; ++i) {
        switch (info.channels[i]) {
        case Channel::R: l.r = static_cast<i32>(i); break;
        case Channel::G: l.g = static_cast<i32>(i); break;
        case Channel::B: l.b = static_cast<i32>(i); break;
        case Channel::A: l.a = static_cast<i32>(i); break;
        case Channel::None: break;
        }
    }
    l.gray = info.channelCount == 1;
    l.alpha = l.a >= 0;
    return l;
}

// 깊이 변환 S → D (저장 단위)
template <class S, class D>
struct Depth {
    u64 srcMax = 0; // 정수 원본의 정규화 최댓값 (significantBits 반영)
    u64 dstMax = 0; // 정수 대상의 최댓값
    f64 invSrcMax = 0.0;

    [[nodiscard]] D operator()(S v) const noexcept {
        if constexpr (std::is_floating_point_v<S> && std::is_floating_point_v<D>) {
            return v;
        } else if constexpr (std::is_integral_v<S> && std::is_integral_v<D>) {
            u64 x = static_cast<u64>(v);
            if (x > srcMax) {
                x = srcMax; // 유효 비트를 넘는 값은 최댓값으로 (정규화 범위 밖)
            }
            if (srcMax == dstMax) {
                return static_cast<D>(x);
            }
            return static_cast<D>((x * dstMax + srcMax / 2) / srcMax);
        } else if constexpr (std::is_integral_v<S>) { // → f32
            return static_cast<D>(static_cast<f64>(v) * invSrcMax);
        } else { // f32 → 정수
            return roundClampTo<D>(static_cast<f64>(v) * static_cast<f64>(dstMax), static_cast<f64>(dstMax));
        }
    }
};

template <class S>
struct Luma {
    LumaFixed fixed{};
    LumaFloat flt{};
    [[nodiscard]] S operator()(S r, S g, S b) const noexcept {
        if constexpr (std::is_integral_v<S>) {
            const u64 y = u64{fixed.r} * r + u64{fixed.g} * g + u64{fixed.b} * b + 32768u;
            return static_cast<S>(y >> 16);
        } else {
            return flt.r * r + flt.g * g + flt.b * b;
        }
    }
};

template <class S, class D>
void convertRowGeneric(const std::byte* src, std::byte* dst, u32 width, const Layout& sl, const Layout& dl,
                       const Depth<S, D>& depth, const Luma<S>& luma, D dstAlphaMax) noexcept {
    for (u32 x = 0; x < width; ++x) {
        const std::byte* ps = src + static_cast<usize>(x) * sl.bpp;
        std::byte* pd = dst + static_cast<usize>(x) * dl.bpp;
        S r;
        S g;
        S b;
        if (sl.gray) {
            r = g = b = loadSample<S>(ps);
        } else {
            r = loadSample<S>(ps + sl.r * sizeof(S));
            g = loadSample<S>(ps + sl.g * sizeof(S));
            b = loadSample<S>(ps + sl.b * sizeof(S));
        }
        if (dl.gray) {
            const S y = sl.gray ? r : luma(r, g, b);
            storeSample<D>(pd, depth(y));
        } else {
            storeSample<D>(pd + dl.r * sizeof(D), depth(r));
            storeSample<D>(pd + dl.g * sizeof(D), depth(g));
            storeSample<D>(pd + dl.b * sizeof(D), depth(b));
        }
        if (dl.alpha) {
            const D a = sl.alpha ? depth(loadSample<S>(ps + sl.a * sizeof(S))) : dstAlphaMax;
            storeSample<D>(pd + dl.a * sizeof(D), a);
        }
    }
}

template <class S, class D>
void convertGeneric(ConstImageView source, ImageView destination, const ConvertOptions& options) noexcept {
    const Layout sl = layoutOf(source.formatInfo());
    const Layout dl = layoutOf(destination.formatInfo());
    Depth<S, D> depth;
    if constexpr (std::is_integral_v<S>) {
        depth.srcMax = static_cast<u64>(normalizationMax(source.descriptor()));
        depth.invSrcMax = 1.0 / static_cast<f64>(depth.srcMax);
    }
    if constexpr (std::is_integral_v<D>) {
        depth.dstMax = static_cast<u64>(normalizationMax(destination.descriptor()));
    }
    Luma<S> luma{lumaFixed(options.lumaWeights), lumaFloat(options.lumaWeights)};
    D alphaMax;
    if constexpr (std::is_integral_v<D>) {
        alphaMax = static_cast<D>(depth.dstMax);
    } else {
        alphaMax = D{1};
    }
    for (u32 y = 0; y < source.height(); ++y) {
        convertRowGeneric<S, D>(source.row(y), destination.row(y), source.width(), sl, dl, depth, luma, alphaMax);
    }
}

template <class S>
void dispatchDestination(ConstImageView source, ImageView destination, const ConvertOptions& options) noexcept {
    switch (destination.formatInfo().componentType) {
    case ComponentType::UNorm8: convertGeneric<S, u8>(source, destination, options); break;
    case ComponentType::UNorm16: convertGeneric<S, u16>(source, destination, options); break;
    case ComponentType::Float32: convertGeneric<S, f32>(source, destination, options); break;
    case ComponentType::Unknown: break;
    }
}

void swapRB8(ConstImageView source, ImageView destination) noexcept {
    for (u32 y = 0; y < source.height(); ++y) {
        const std::byte* s = source.row(y);
        std::byte* d = destination.row(y);
        for (u32 x = 0; x < source.width(); ++x) {
            const std::byte p0 = s[0], p1 = s[1], p2 = s[2], p3 = s[3];
            d[0] = p2;
            d[1] = p1;
            d[2] = p0;
            d[3] = p3;
            s += 4;
            d += 4;
        }
    }
}

} // namespace

Result<void> convertPixelsUnchecked(ConstImageView source, ImageView destination, const ConvertOptions& options) {
    const PixelFormat sf = source.format();
    const PixelFormat df = destination.format();
    const bool sameBits = effectiveSignificantBits(source.descriptor()) ==
                          effectiveSignificantBits(destination.descriptor());
    if (sf == df && sameBits) {
        const usize rowBytes = source.rowBytes();
        for (u32 y = 0; y < source.height(); ++y) {
            std::memcpy(destination.row(y), source.row(y), rowBytes);
        }
        return {};
    }
    if (((sf == PixelFormat::RGBA8 && df == PixelFormat::BGRA8) || (sf == PixelFormat::BGRA8 && df == PixelFormat::RGBA8)) &&
        sameBits) {
        swapRB8(source, destination);
        return {};
    }
    switch (source.formatInfo().componentType) {
    case ComponentType::UNorm8: dispatchDestination<u8>(source, destination, options); break;
    case ComponentType::UNorm16: dispatchDestination<u16>(source, destination, options); break;
    case ComponentType::Float32: dispatchDestination<f32>(source, destination, options); break;
    case ComponentType::Unknown: return makeError(ErrorCode::InvalidArgument, "unknown component type");
    }
    return {};
}

} // namespace detail

Result<void> convertPixels(ConstImageView source, ImageView destination, const ConvertOptions& options) {
    if (auto ok = validateView(source); !ok) {
        return ok;
    }
    if (auto ok = validateView(destination); !ok) {
        return ok;
    }
    if (!detail::sameSize(source, destination)) {
        return makeError(ErrorCode::InvalidArgument, "source and destination sizes differ");
    }
    if (!detail::isValidLuma(options.lumaWeights)) {
        return makeError(ErrorCode::InvalidArgument, "invalid luma weights");
    }
    if (detail::viewsOverlap(source, destination)) {
        return makeError(ErrorCode::InvalidArgument, "source and destination memory overlap");
    }
    return detail::convertPixelsUnchecked(source, destination, options);
}

Result<Image> convertFormat(ConstImageView source, PixelFormat target, const ConvertOptions& options,
                            const ImageCreateOptions& createOptions) {
    return detail::guarded("convertFormat", [&]() -> Result<Image> {
        if (auto ok = validateView(source); !ok) {
            return std::unexpected(ok.error());
        }
        if (!isValidPixelFormat(target)) {
            return makeError(ErrorCode::InvalidArgument, "invalid target pixel format");
        }
        if (!detail::isValidLuma(options.lumaWeights)) {
            return makeError(ErrorCode::InvalidArgument, "invalid luma weights");
        }
        ImageDescriptor d = source.descriptor();
        const auto& sInfo = source.formatInfo();
        const auto& tInfo = pixelFormatInfo(target);
        d.format = target;
        // 같은 성분 형식이면 유효 비트를 유지한다 (12비트 RGB16 → 12비트 R16)
        if (sInfo.componentType != tInfo.componentType) {
            d.significantBits = 0;
        }
        if (!tInfo.hasAlpha) {
            d.alphaMode = AlphaMode::None;
        } else if (!sInfo.hasAlpha) {
            d.alphaMode = AlphaMode::Straight;
        }
        ImageCreateOptions opts = createOptions;
        opts.zeroInitialize = opts.rowAlignment > 1;
        auto image = Image::create(d, opts);
        if (!image) {
            return image;
        }
        if (auto ok = detail::convertPixelsUnchecked(source, image->view(), options); !ok) {
            return std::unexpected(ok.error());
        }
        return image;
    });
}

} // namespace imagoryta
