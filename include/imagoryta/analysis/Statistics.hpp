#pragma once
// 이미지 통계 · 히스토그램. docs/ImageProcessing.md "분석"
//
// - 채널별로 계산한다 (메모리 순서). 값은 저장 단위.
// - ROI 는 view.subView(region) 으로 넘긴다 (복사 없음). 마스크는 같은 크기의 R8 뷰 — 0 이 아닌 픽셀만 포함한다.
// - 분산은 모집단 분산 (N 으로 나눔). 행 단위 두 번 통과 + Chan 병합으로 수치적으로 안정하게 계산한다.
// - Float32 의 NaN 은 통계에서 빼고 nanCount 로 센다. 무한대는 min/max 에 들어가며 평균 · 분산을 무한대 / NaN 으로 만든다.

#include <array>
#include <optional>
#include <vector>

#include <imagoryta/image/ImageView.hpp>

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

struct ChannelStatistics {
    u64 count = 0;     // 포함된 표본 수 (NaN 제외)
    u64 nanCount = 0;
    f64 minimum = 0.0;
    f64 maximum = 0.0;
    f64 sum = 0.0;
    f64 mean = 0.0;
    f64 variance = 0.0;
    f64 standardDeviation = 0.0;
};

struct ImageStatistics {
    u32 channelCount = 0;
    std::array<ChannelStatistics, 4> channels{};
};

struct StatisticsOptions {
    std::optional<ConstImageView> mask; // R8, source 와 같은 크기
};

[[nodiscard]] Result<ImageStatistics> computeStatistics(ConstImageView source, const StatisticsOptions& options = {});

struct HistogramOptions {
    // 0 = 자동: 정수 형식은 값마다 한 칸 (2^significantBits 칸 — 8비트 256 · 16비트 65536), Float32 는 256 칸.
    u32 binCount = 0;
    // 범위 [rangeMin, rangeMax] (저장 단위, 양 끝 포함). 둘 다 비우면: 정수 [0, 2^bits-1], Float32 [0, 1].
    std::optional<f64> rangeMin;
    std::optional<f64> rangeMax;
    std::optional<ConstImageView> mask; // R8, source 와 같은 크기
};

struct Histogram {
    u32 channelCount = 0;
    u32 binCount = 0;
    f64 rangeMin = 0.0;
    f64 rangeMax = 0.0;
    // 정수 형식: 값 v 는 구간 [v, v+1) 을 대표하므로 칸 폭은 (rangeMax - rangeMin + 1) / binCount.
    // Float32: 칸 폭은 (rangeMax - rangeMin) / binCount.
    bool integerSamples = false;
    std::vector<u64> counts;              // channel-major: counts[channel * binCount + bin]
    std::array<u64, 4> belowRange{};       // rangeMin 미만
    std::array<u64, 4> aboveRange{};       // rangeMax 초과
    std::array<u64, 4> nanCount{};         // Float32 NaN

    [[nodiscard]] u64 at(u32 channel, u32 bin) const noexcept { return counts[static_cast<usize>(channel) * binCount + bin]; }
    // 칸의 아래 경계 (저장 단위)
    [[nodiscard]] f64 binLowerBound(u32 bin) const noexcept;
};

// 칸 배정: bin = floor((v - rangeMin) / (rangeMax - rangeMin) × binCount), v == rangeMax 는 마지막 칸.
// 정수 형식에서 칸 수가 범위의 정수 개수와 같으면 bin = v - rangeMin (정확히 한 값 한 칸).
[[nodiscard]] Result<Histogram> computeHistogram(ConstImageView source, const HistogramOptions& options = {});

// 히스토그램에서 백분위수 (0 ≤ percentile ≤ 100) 에 해당하는 칸의 아래 경계 값. 정수 · 값당 한 칸이면 정확한 표본 값.
// 범위 밖 · NaN 표본은 세지 않는다. 표본이 없으면 OutOfRange.
[[nodiscard]] Result<f64> histogramPercentile(const Histogram& histogram, u32 channel, f64 percentile);

} // namespace imagoryta
