#include <imagoryta/transform/Transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "core/Internal.hpp"

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {
namespace {

struct Tap {
    u32 i0 = 0;
    u32 i1 = 0;
    f32 w1 = 0.0f; // i1 의 가중치 (i0 은 1 - w1)
};

// half-pixel 중심 맞춤 · Clamp 경계
std::vector<Tap> bilinearTaps(u32 srcSize, u32 dstSize) {
    std::vector<Tap> taps(dstSize);
    const f64 scale = static_cast<f64>(srcSize) / static_cast<f64>(dstSize);
    for (u32 d = 0; d < dstSize; ++d) {
        const f64 s = (static_cast<f64>(d) + 0.5) * scale - 0.5;
        Tap t;
        if (s <= 0.0) {
            t = {0, 0, 0.0f};
        } else {
            const f64 fl = std::floor(s);
            const auto i0 = static_cast<u32>(fl);
            if (i0 >= srcSize - 1) {
                t = {srcSize - 1, srcSize - 1, 0.0f};
            } else {
                t = {i0, i0 + 1, static_cast<f32>(s - fl)};
            }
        }
        taps[d] = t;
    }
    return taps;
}

std::vector<u32> nearestIndices(u32 srcSize, u32 dstSize) {
    std::vector<u32> idx(dstSize);
    const f64 scale = static_cast<f64>(srcSize) / static_cast<f64>(dstSize);
    for (u32 d = 0; d < dstSize; ++d) {
        const auto s = static_cast<u64>(std::floor((static_cast<f64>(d) + 0.5) * scale));
        idx[d] = static_cast<u32>(std::min<u64>(s, srcSize - 1));
    }
    return idx;
}

void resizeNearest(ConstImageView src, ImageView dst) {
    const usize bpp = src.formatInfo().bytesPerPixel;
    const auto xs = nearestIndices(src.width(), dst.width());
    const auto ys = nearestIndices(src.height(), dst.height());
    for (u32 y = 0; y < dst.height(); ++y) {
        const std::byte* s = src.row(ys[y]);
        std::byte* d = dst.row(y);
        if (y > 0 && ys[y] == ys[y - 1]) { // 같은 원본 행 → 이전 결과 행 복사
            std::memcpy(d, dst.row(y - 1), dst.rowBytes());
            continue;
        }
        for (u32 x = 0; x < dst.width(); ++x) {
            std::memcpy(d + static_cast<usize>(x) * bpp, s + static_cast<usize>(xs[x]) * bpp, bpp);
        }
    }
}

template <class T>
class BilinearResizer {
public:
    BilinearResizer(ConstImageView src, ImageView dst, bool premultiply)
        : src_(src), dst_(dst), channels_(src.formatInfo().channelCount), alpha_(src.formatInfo().alphaIndex),
          premultiply_(premultiply && alpha_ >= 0), xTaps_(bilinearTaps(src.width(), dst.width())),
          yTaps_(bilinearTaps(src.height(), dst.height())) {
        if constexpr (std::is_integral_v<T>) {
            maxValue_ = static_cast<f32>(std::numeric_limits<T>::max());
        } else {
            maxValue_ = 1.0f;
        }
        const usize n = static_cast<usize>(dst.width()) * channels_;
        rowA_.resize(n);
        rowB_.resize(n);
    }

    void run() {
        i64 cachedA = -1;
        i64 cachedB = -1;
        for (u32 y = 0; y < dst_.height(); ++y) {
            const Tap& ty = yTaps_[y];
            // 필요한 두 원본 행의 수평 보간 결과를 캐시한다 (연속한 결과 행이 같은 원본 행을 쓴다)
            if (static_cast<i64>(ty.i0) == cachedB) {
                std::swap(rowA_, rowB_);
                std::swap(cachedA, cachedB);
            }
            if (static_cast<i64>(ty.i0) != cachedA) {
                horizontal(ty.i0, rowA_);
                cachedA = ty.i0;
            }
            if (ty.i1 != ty.i0 && static_cast<i64>(ty.i1) != cachedB) {
                horizontal(ty.i1, rowB_);
                cachedB = ty.i1;
            }
            const std::vector<f32>& b = ty.i1 == ty.i0 ? rowA_ : rowB_;
            writeRow(y, ty.w1, b);
        }
    }

private:
    [[nodiscard]] f32 load(const std::byte* row, u32 x, u32 c) const noexcept {
        return static_cast<f32>(detail::loadSample<T>(row + (static_cast<usize>(x) * channels_ + c) * sizeof(T)));
    }

    void horizontal(u32 sy, std::vector<f32>& out) const noexcept {
        const std::byte* row = src_.row(sy);
        const u32 n = channels_;
        for (u32 x = 0; x < dst_.width(); ++x) {
            const Tap& t = xTaps_[x];
            const f32 w0 = 1.0f - t.w1;
            f32* o = out.data() + static_cast<usize>(x) * n;
            if (!premultiply_) {
                for (u32 c = 0; c < n; ++c) {
                    o[c] = load(row, t.i0, c) * w0 + load(row, t.i1, c) * t.w1;
                }
            } else {
                const auto ai = static_cast<u32>(alpha_);
                const f32 a0 = load(row, t.i0, ai);
                const f32 a1 = load(row, t.i1, ai);
                const f32 pa0 = a0 / maxValue_;
                const f32 pa1 = a1 / maxValue_;
                for (u32 c = 0; c < n; ++c) {
                    if (c == ai) {
                        o[c] = a0 * w0 + a1 * t.w1;
                    } else {
                        o[c] = load(row, t.i0, c) * pa0 * w0 + load(row, t.i1, c) * pa1 * t.w1;
                    }
                }
            }
        }
    }

    void writeRow(u32 y, f32 w1, const std::vector<f32>& b) const noexcept {
        const f32 w0 = 1.0f - w1;
        const u32 n = channels_;
        std::byte* d = dst_.row(y);
        for (u32 x = 0; x < dst_.width(); ++x) {
            const f32* pa = rowA_.data() + static_cast<usize>(x) * n;
            const f32* pb = b.data() + static_cast<usize>(x) * n;
            f32 v[4]{};
            for (u32 c = 0; c < n; ++c) {
                v[c] = pa[c] * w0 + pb[c] * w1;
            }
            if (premultiply_) {
                const auto ai = static_cast<u32>(alpha_);
                const f32 a = v[ai];
                const f32 inv = a > 0.0f ? maxValue_ / a : 0.0f;
                for (u32 c = 0; c < n; ++c) {
                    if (c != ai) {
                        v[c] *= inv;
                    }
                }
            }
            for (u32 c = 0; c < n; ++c) {
                std::byte* p = d + (static_cast<usize>(x) * n + c) * sizeof(T);
                if constexpr (std::is_integral_v<T>) {
                    detail::storeSample<T>(p, detail::roundClampTo<T>(v[c], maxValue_));
                } else {
                    detail::storeSample<T>(p, v[c]);
                }
            }
        }
    }

    ConstImageView src_;
    ImageView dst_;
    u32 channels_;
    i32 alpha_;
    bool premultiply_;
    f32 maxValue_ = 1.0f;
    std::vector<Tap> xTaps_;
    std::vector<Tap> yTaps_;
    std::vector<f32> rowA_;
    std::vector<f32> rowB_;
};

bool usePremultiply(ConstImageView src, ResizeAlpha mode) noexcept {
    if (!src.formatInfo().hasAlpha) {
        return false;
    }
    switch (mode) {
    case ResizeAlpha::Auto: return effectiveAlphaMode(src.descriptor()) == AlphaMode::Straight;
    case ResizeAlpha::Premultiply: return effectiveAlphaMode(src.descriptor()) == AlphaMode::Straight;
    case ResizeAlpha::Separate: return false;
    }
    return false;
}

} // namespace

Result<void> resizeInto(ConstImageView source, ImageView destination, const ResizeOptions& options) {
    return detail::guarded("resize", [&]() -> Result<void> {
        if (auto ok = validateView(source); !ok) {
            return ok;
        }
        if (auto ok = validateView(destination); !ok) {
            return ok;
        }
        if (source.format() != destination.format()) {
            return makeError(ErrorCode::InvalidArgument, "resize source and destination formats differ");
        }
        if (detail::viewsOverlap(source, destination)) {
            return makeError(ErrorCode::InvalidArgument, "resize source and destination memory overlap");
        }
        if (static_cast<u32>(options.filter) > static_cast<u32>(ResizeFilter::Bilinear) ||
            static_cast<u32>(options.alpha) > static_cast<u32>(ResizeAlpha::Separate)) {
            return makeError(ErrorCode::InvalidArgument, "invalid resize options");
        }
        if (detail::sameSize(source, destination)) {
            for (u32 y = 0; y < source.height(); ++y) {
                std::memcpy(destination.row(y), source.row(y), source.rowBytes());
            }
            return {};
        }
        if (options.filter == ResizeFilter::Nearest) {
            resizeNearest(source, destination);
            return {};
        }
        const bool premul = usePremultiply(source, options.alpha);
        switch (source.formatInfo().componentType) {
        case ComponentType::UNorm8: BilinearResizer<u8>(source, destination, premul).run(); break;
        case ComponentType::UNorm16: BilinearResizer<u16>(source, destination, premul).run(); break;
        case ComponentType::Float32: BilinearResizer<f32>(source, destination, false).run(); break;
        case ComponentType::Unknown: return makeError(ErrorCode::InvalidArgument, "unknown component type");
        }
        return {};
    });
}

Result<Image> resize(ConstImageView source, u32 width, u32 height, const ResizeOptions& options,
                     const ImageCreateOptions& createOptions) {
    if (auto ok = validateView(source); !ok) {
        return std::unexpected(ok.error());
    }
    if (width == 0 || height == 0) {
        return makeError(ErrorCode::InvalidArgument, "resize target size must be non-zero");
    }
    ImageDescriptor d = source.descriptor();
    d.width = width;
    d.height = height;
    ImageCreateOptions opts = createOptions;
    opts.zeroInitialize = opts.rowAlignment > 1;
    auto image = Image::create(d, opts);
    if (!image) {
        return image;
    }
    if (auto ok = resizeInto(source, image->view(), options); !ok) {
        return std::unexpected(ok.error());
    }
    return image;
}

} // namespace imagoryta
