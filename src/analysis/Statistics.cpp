#include <imagoryta/analysis/Statistics.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>

#include "core/Internal.hpp"

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {
namespace {

Result<void> checkMask(ConstImageView source, const std::optional<ConstImageView>& mask) {
    if (!mask) {
        return {};
    }
    if (auto ok = validateView(*mask); !ok) {
        return ok;
    }
    if (mask->format() != PixelFormat::R8) {
        return makeError(ErrorCode::InvalidArgument, "mask must be R8");
    }
    if (!detail::sameSize(source, *mask)) {
        return makeError(ErrorCode::InvalidArgument, "mask size must match the image size");
    }
    return {};
}

// 채널 누적기 (Chan 병합)
struct Accum {
    u64 count = 0;
    u64 nan = 0;
    f64 mean = 0.0;
    f64 m2 = 0.0;
    f64 sum = 0.0;
    f64 minV = std::numeric_limits<f64>::infinity();
    f64 maxV = -std::numeric_limits<f64>::infinity();

    void merge(u64 n, f64 rowMean, f64 rowM2, f64 rowSum) noexcept {
        if (n == 0) {
            return;
        }
        const u64 total = count + n;
        const f64 delta = rowMean - mean;
        mean += delta * static_cast<f64>(n) / static_cast<f64>(total);
        m2 += rowM2 + delta * delta * static_cast<f64>(count) * static_cast<f64>(n) / static_cast<f64>(total);
        sum += rowSum;
        count = total;
    }
};

template <class T>
void statisticsKernel(ConstImageView source, const std::optional<ConstImageView>& mask, std::array<Accum, 4>& acc) {
    const u32 channels = source.formatInfo().channelCount;
    const u32 width = source.width();
    for (u32 y = 0; y < source.height(); ++y) {
        const std::byte* row = source.row(y);
        const std::byte* m = mask ? mask->row(y) : nullptr;
        for (u32 c = 0; c < channels; ++c) {
            // 1차: 합 · 개수 · 최솟값 · 최댓값
            f64 sum = 0.0;
            u64 n = 0;
            u64 nan = 0;
            f64 mn = acc[c].minV;
            f64 mx = acc[c].maxV;
            for (u32 x = 0; x < width; ++x) {
                if (m != nullptr && m[x] == std::byte{0}) {
                    continue;
                }
                const f64 v = static_cast<f64>(detail::loadSample<T>(row + (static_cast<usize>(x) * channels + c) * sizeof(T)));
                if constexpr (std::is_floating_point_v<T>) {
                    if (std::isnan(v)) {
                        ++nan;
                        continue;
                    }
                }
                sum += v;
                ++n;
                mn = std::min(mn, v);
                mx = std::max(mx, v);
            }
            acc[c].nan += nan;
            acc[c].minV = mn;
            acc[c].maxV = mx;
            if (n == 0) {
                continue;
            }
            // 2차: 행 평균 기준 제곱 편차 (캐시에 있는 행을 다시 읽는다)
            const f64 rowMean = sum / static_cast<f64>(n);
            f64 m2 = 0.0;
            for (u32 x = 0; x < width; ++x) {
                if (m != nullptr && m[x] == std::byte{0}) {
                    continue;
                }
                const f64 v = static_cast<f64>(detail::loadSample<T>(row + (static_cast<usize>(x) * channels + c) * sizeof(T)));
                if constexpr (std::is_floating_point_v<T>) {
                    if (std::isnan(v)) {
                        continue;
                    }
                }
                const f64 d = v - rowMean;
                m2 += d * d;
            }
            acc[c].merge(n, rowMean, m2, sum);
        }
    }
}

struct BinMapper {
    f64 lo = 0.0;
    f64 hi = 0.0;
    u32 bins = 0;
    bool exactInteger = false; // bin = v - lo
    i64 loI = 0;
    f64 scale = 0.0;

    // 0..bins-1, -1 = 아래, -2 = 위
    [[nodiscard]] i64 map(f64 v) const noexcept {
        if (v < lo) {
            return -1;
        }
        if (v > hi) {
            return -2;
        }
        if (exactInteger) {
            return static_cast<i64>(v) - loI;
        }
        auto b = static_cast<i64>((v - lo) * scale);
        return std::min<i64>(b, static_cast<i64>(bins) - 1);
    }
};

template <class T>
void histogramKernel(ConstImageView source, const std::optional<ConstImageView>& mask, const BinMapper& mapper,
                     Histogram& h) {
    const u32 channels = source.formatInfo().channelCount;
    const u32 width = source.width();
    // 정수 · 값당 한 칸 · 범위가 형식 전체면 바로 셈 (가장 흔한 경우)
    const bool direct = std::is_integral_v<T> && mapper.exactInteger && mapper.loI == 0 &&
                        mapper.bins == (usize{1} << (sizeof(T) * 8));
    for (u32 y = 0; y < source.height(); ++y) {
        const std::byte* row = source.row(y);
        const std::byte* m = mask ? mask->row(y) : nullptr;
        for (u32 x = 0; x < width; ++x) {
            if (m != nullptr && m[x] == std::byte{0}) {
                continue;
            }
            for (u32 c = 0; c < channels; ++c) {
                const T raw = detail::loadSample<T>(row + (static_cast<usize>(x) * channels + c) * sizeof(T));
                u64* counts = h.counts.data() + static_cast<usize>(c) * h.binCount;
                if constexpr (std::is_integral_v<T>) {
                    if (direct) {
                        ++counts[raw];
                        continue;
                    }
                } else {
                    if (std::isnan(raw)) {
                        ++h.nanCount[c];
                        continue;
                    }
                }
                const i64 b = mapper.map(static_cast<f64>(raw));
                if (b >= 0) {
                    ++counts[b];
                } else if (b == -1) {
                    ++h.belowRange[c];
                } else {
                    ++h.aboveRange[c];
                }
            }
        }
    }
}

} // namespace

Result<ImageStatistics> computeStatistics(ConstImageView source, const StatisticsOptions& options) {
    if (auto ok = validateView(source); !ok) {
        return std::unexpected(ok.error());
    }
    if (auto ok = checkMask(source, options.mask); !ok) {
        return std::unexpected(ok.error());
    }
    std::array<Accum, 4> acc{};
    switch (source.formatInfo().componentType) {
    case ComponentType::UNorm8: statisticsKernel<u8>(source, options.mask, acc); break;
    case ComponentType::UNorm16: statisticsKernel<u16>(source, options.mask, acc); break;
    case ComponentType::Float32: statisticsKernel<f32>(source, options.mask, acc); break;
    case ComponentType::Unknown: return makeError(ErrorCode::InvalidArgument, "unknown component type");
    }
    ImageStatistics stats;
    stats.channelCount = source.formatInfo().channelCount;
    for (u32 c = 0; c < stats.channelCount; ++c) {
        ChannelStatistics& s = stats.channels[c];
        s.count = acc[c].count;
        s.nanCount = acc[c].nan;
        if (s.count == 0) {
            continue;
        }
        s.minimum = acc[c].minV;
        s.maximum = acc[c].maxV;
        s.sum = acc[c].sum;
        s.mean = acc[c].mean;
        s.variance = acc[c].m2 / static_cast<f64>(s.count);
        s.standardDeviation = std::sqrt(s.variance);
    }
    return stats;
}

f64 Histogram::binLowerBound(u32 bin) const noexcept {
    if (binCount == 0) {
        return rangeMin;
    }
    const f64 width = integerSamples ? rangeMax - rangeMin + 1.0 : rangeMax - rangeMin;
    return rangeMin + width * static_cast<f64>(bin) / static_cast<f64>(binCount);
}

Result<Histogram> computeHistogram(ConstImageView source, const HistogramOptions& options) {
    return detail::guarded("computeHistogram", [&]() -> Result<Histogram> {
        if (auto ok = validateView(source); !ok) {
            return std::unexpected(ok.error());
        }
        if (auto ok = checkMask(source, options.mask); !ok) {
            return std::unexpected(ok.error());
        }
        const auto& info = source.formatInfo();
        const bool isInt = !info.isFloat;
        BinMapper mapper;
        if (options.rangeMin.has_value() != options.rangeMax.has_value()) {
            return makeError(ErrorCode::InvalidArgument, "histogram range needs both rangeMin and rangeMax");
        }
        if (options.rangeMin) {
            mapper.lo = *options.rangeMin;
            mapper.hi = *options.rangeMax;
        } else {
            mapper.lo = 0.0;
            mapper.hi = normalizationMax(source.descriptor());
        }
        if (!std::isfinite(mapper.lo) || !std::isfinite(mapper.hi) || !(mapper.hi > mapper.lo)) {
            return makeError(ErrorCode::InvalidArgument, "histogram range must be finite with rangeMax > rangeMin");
        }
        u32 bins = options.binCount;
        if (bins == 0) {
            if (isInt) {
                const f64 span = std::floor(mapper.hi) - std::ceil(mapper.lo) + 1.0;
                if (span > static_cast<f64>(1u << 24)) {
                    return makeError(ErrorCode::InvalidArgument, "automatic bin count would exceed 2^24 bins");
                }
                bins = static_cast<u32>(span);
            } else {
                bins = 256;
            }
        }
        if (bins == 0 || bins > (1u << 24)) {
            return makeError(ErrorCode::InvalidArgument, "binCount must be 1..16777216");
        }
        mapper.bins = bins;
        if (isInt && std::floor(mapper.lo) == mapper.lo && std::floor(mapper.hi) == mapper.hi &&
            mapper.hi - mapper.lo + 1.0 == static_cast<f64>(bins)) {
            mapper.exactInteger = true;
            mapper.loI = static_cast<i64>(mapper.lo);
        } else if (isInt) {
            // 정수 값 v 는 구간 [v, v+1) 을 대표한다고 보고 범위를 [lo, hi+1) 로 나눈다
            mapper.scale = static_cast<f64>(bins) / (mapper.hi - mapper.lo + 1.0);
        } else {
            mapper.scale = static_cast<f64>(bins) / (mapper.hi - mapper.lo);
        }
        Histogram h;
        h.channelCount = info.channelCount;
        h.binCount = bins;
        h.rangeMin = mapper.lo;
        h.rangeMax = mapper.hi;
        h.integerSamples = isInt;
        h.counts.assign(static_cast<usize>(bins) * info.channelCount, 0);
        switch (info.componentType) {
        case ComponentType::UNorm8: histogramKernel<u8>(source, options.mask, mapper, h); break;
        case ComponentType::UNorm16: histogramKernel<u16>(source, options.mask, mapper, h); break;
        case ComponentType::Float32: histogramKernel<f32>(source, options.mask, mapper, h); break;
        case ComponentType::Unknown: return makeError(ErrorCode::InvalidArgument, "unknown component type");
        }
        return h;
    });
}

Result<f64> histogramPercentile(const Histogram& histogram, u32 channel, f64 percentile) {
    if (channel >= histogram.channelCount) {
        return makeError(ErrorCode::InvalidArgument, "channel out of range");
    }
    if (!(percentile >= 0.0 && percentile <= 100.0)) {
        return makeError(ErrorCode::InvalidArgument, "percentile must be in [0, 100]");
    }
    u64 total = 0;
    for (u32 b = 0; b < histogram.binCount; ++b) {
        total += histogram.at(channel, b);
    }
    if (total == 0) {
        return makeError(ErrorCode::OutOfRange, "histogram has no samples in range");
    }
    // 가장 작은 k 로 누적 ≥ ceil(p/100 × total) (최소 1)
    auto target = static_cast<u64>(std::ceil(percentile / 100.0 * static_cast<f64>(total)));
    target = std::max<u64>(target, 1);
    u64 cumulative = 0;
    for (u32 b = 0; b < histogram.binCount; ++b) {
        cumulative += histogram.at(channel, b);
        if (cumulative >= target) {
            return histogram.binLowerBound(b);
        }
    }
    return histogram.binLowerBound(histogram.binCount - 1);
}

} // namespace imagoryta
