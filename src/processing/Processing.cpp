#include <imagoryta/processing/Processing.hpp>

#include <cmath>
#include <string>
#include <vector>

#include "processing/ConvertKernels.hpp"

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {
namespace {

bool isValidThresholdType(ThresholdType t) noexcept {
    return static_cast<u32>(t) <= static_cast<u32>(ThresholdType::ToZeroInverted);
}

template <class T>
T applyThreshold(T v, f64 t, T maxValue, T truncValue, ThresholdType type) noexcept {
    const bool above = static_cast<f64>(v) > t; // NaN → false
    switch (type) {
    case ThresholdType::Binary: return above ? maxValue : T{0};
    case ThresholdType::BinaryInverted: return above ? T{0} : maxValue;
    case ThresholdType::Truncate: return above ? truncValue : v;
    case ThresholdType::ToZero: return above ? v : T{0};
    case ThresholdType::ToZeroInverted: return above ? T{0} : v;
    }
    return v;
}

template <class T>
void thresholdKernel(ConstImageView source, ImageView destination, const ThresholdOptions& o, f64 maxValue) {
    const auto& info = source.formatInfo();
    const u32 channels = info.channelCount;
    const i32 alphaIndex = info.alphaIndex;
    const u32 width = source.width();
    if constexpr (std::is_integral_v<T>) {
        // 정수: 모든 값에 대한 조회표 (u8 256 · u16 65536 칸)
        constexpr usize kValues = usize{1} << (sizeof(T) * 8);
        const T maxV = detail::roundClampTo<T>(maxValue, static_cast<f64>(std::numeric_limits<T>::max()));
        const T truncV = detail::roundClampTo<T>(std::floor(o.threshold), static_cast<f64>(std::numeric_limits<T>::max()));
        std::vector<T> lut(kValues);
        for (usize v = 0; v < kValues; ++v) {
            lut[v] = applyThreshold<T>(static_cast<T>(v), o.threshold, maxV, truncV, o.type);
        }
        for (u32 y = 0; y < source.height(); ++y) {
            const std::byte* s = source.row(y);
            std::byte* d = destination.row(y);
            for (u32 x = 0; x < width; ++x) {
                for (u32 c = 0; c < channels; ++c) {
                    const usize off = (static_cast<usize>(x) * channels + c) * sizeof(T);
                    const T v = detail::loadSample<T>(s + off);
                    detail::storeSample<T>(d + off, static_cast<i32>(c) == alphaIndex ? v : lut[v]);
                }
            }
        }
    } else {
        const T maxV = static_cast<T>(maxValue);
        const T truncV = static_cast<T>(o.threshold);
        for (u32 y = 0; y < source.height(); ++y) {
            const std::byte* s = source.row(y);
            std::byte* d = destination.row(y);
            for (u32 x = 0; x < width; ++x) {
                for (u32 c = 0; c < channels; ++c) {
                    const usize off = (static_cast<usize>(x) * channels + c) * sizeof(T);
                    const T v = detail::loadSample<T>(s + off);
                    detail::storeSample<T>(d + off, static_cast<i32>(c) == alphaIndex
                                                        ? v
                                                        : applyThreshold<T>(v, o.threshold, maxV, truncV, o.type));
                }
            }
        }
    }
}

template <class T>
void premultiplyKernel(ImageView image, bool inverse) noexcept {
    const auto& info = image.formatInfo();
    const u32 channels = info.channelCount;
    const auto alphaIndex = static_cast<u32>(info.alphaIndex);
    const u64 maxV = static_cast<u64>(std::numeric_limits<T>::max());
    for (u32 y = 0; y < image.height(); ++y) {
        std::byte* row = image.row(y);
        for (u32 x = 0; x < image.width(); ++x) {
            std::byte* p = row + static_cast<usize>(x) * channels * sizeof(T);
            const u64 a = detail::loadSample<T>(p + alphaIndex * sizeof(T));
            for (u32 c = 0; c < channels; ++c) {
                if (c == alphaIndex) {
                    continue;
                }
                const u64 v = detail::loadSample<T>(p + c * sizeof(T));
                u64 out;
                if (!inverse) {
                    out = (v * a + maxV / 2) / maxV;
                } else if (a == 0) {
                    out = 0;
                } else {
                    out = (v * maxV + a / 2) / a;
                    if (out > maxV) {
                        out = maxV;
                    }
                }
                detail::storeSample<T>(p + c * sizeof(T), static_cast<T>(out));
            }
        }
    }
}

Result<ImageView> premultiplyImpl(ImageView image, bool inverse) {
    if (auto ok = validateView(image); !ok) {
        return std::unexpected(ok.error());
    }
    const auto& info = image.formatInfo();
    if (!info.hasAlpha) {
        return makeError(ErrorCode::InvalidArgument,
                         std::string(pixelFormatName(image.format())) + " has no alpha channel");
    }
    const AlphaMode mode = effectiveAlphaMode(image.descriptor());
    const AlphaMode want = inverse ? AlphaMode::Premultiplied : AlphaMode::Straight;
    if (mode != want) {
        return makeError(ErrorCode::InvalidArgument, std::string("image alpha mode is ") +
                                                         std::string(alphaModeName(mode)) + ", expected " +
                                                         std::string(alphaModeName(want)));
    }
    if (info.componentType == ComponentType::UNorm8) {
        premultiplyKernel<u8>(image, inverse);
    } else {
        premultiplyKernel<u16>(image, inverse);
    }
    return image.withAlphaMode(inverse ? AlphaMode::Straight : AlphaMode::Premultiplied);
}

} // namespace

Result<Image> toGrayscale(ConstImageView source, LumaWeights weights, const ImageCreateOptions& createOptions) {
    if (auto ok = validateView(source); !ok) {
        return std::unexpected(ok.error());
    }
    const auto target = findPixelFormat(1, source.formatInfo().componentType);
    if (!target) {
        return makeError(ErrorCode::Unsupported, "no single-channel format for " +
                                                     std::string(pixelFormatName(source.format())));
    }
    ConvertOptions options;
    options.lumaWeights = weights;
    return convertFormat(source, *target, options, createOptions);
}

Result<void> thresholdInto(ConstImageView source, ImageView destination, const ThresholdOptions& options) {
    return detail::guarded("threshold", [&]() -> Result<void> {
        if (auto ok = validateView(source); !ok) {
            return ok;
        }
        if (auto ok = validateView(destination); !ok) {
            return ok;
        }
        if (!detail::sameSize(source, destination) || source.format() != destination.format()) {
            return makeError(ErrorCode::InvalidArgument, "threshold destination must match the source size and format");
        }
        if (!isValidThresholdType(options.type)) {
            return makeError(ErrorCode::InvalidArgument, "invalid threshold type");
        }
        if (std::isnan(options.threshold) || std::isnan(options.maxValue)) {
            return makeError(ErrorCode::InvalidArgument, "threshold values must not be NaN");
        }
        const bool sameMemory = source.data() == destination.data() && source.rowStride() == destination.rowStride();
        if (!sameMemory && detail::viewsOverlap(source, destination)) {
            return makeError(ErrorCode::InvalidArgument, "source and destination partially overlap");
        }
        const f64 maxValue = options.maxValue < 0.0 ? normalizationMax(source.descriptor()) : options.maxValue;
        switch (source.formatInfo().componentType) {
        case ComponentType::UNorm8: thresholdKernel<u8>(source, destination, options, maxValue); break;
        case ComponentType::UNorm16: thresholdKernel<u16>(source, destination, options, maxValue); break;
        case ComponentType::Float32: thresholdKernel<f32>(source, destination, options, maxValue); break;
        case ComponentType::Unknown: return makeError(ErrorCode::InvalidArgument, "unknown component type");
        }
        return {};
    });
}

Result<Image> threshold(ConstImageView source, const ThresholdOptions& options, const ImageCreateOptions& createOptions) {
    if (auto ok = validateView(source); !ok) {
        return std::unexpected(ok.error());
    }
    ImageCreateOptions opts = createOptions;
    opts.zeroInitialize = opts.rowAlignment > 1;
    auto image = Image::create(source.descriptor(), opts);
    if (!image) {
        return image;
    }
    if (auto ok = thresholdInto(source, image->view(), options); !ok) {
        return std::unexpected(ok.error());
    }
    return image;
}

Result<ImageView> premultiplyAlpha(ImageView image) {
    return premultiplyImpl(image, false);
}

Result<ImageView> unpremultiplyAlpha(ImageView image) {
    return premultiplyImpl(image, true);
}

} // namespace imagoryta
