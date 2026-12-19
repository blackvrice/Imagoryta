// 예제: 히스토그램 · 백분위수 · Threshold
#include "ExampleUtil.hpp"

using namespace imagoryta;
using example::check;

int main() {
    Image gray = check(toGrayscale(example::makeGradient(256, 64, PixelFormat::RGB8)), "grayscale");

    HistogramOptions o;
    o.binCount = 8;
    Histogram h = check(computeHistogram(gray, o), "histogram");
    std::printf("8-bin histogram of a horizontal gradient:\n");
    for (u32 b = 0; b < h.binCount; ++b) {
        std::printf("  [%6.1f, %6.1f) %6llu\n", h.binLowerBound(b), b + 1 < h.binCount ? h.binLowerBound(b + 1) : 256.0,
                    static_cast<unsigned long long>(h.at(0, b)));
    }
    Histogram full = check(computeHistogram(gray), "full histogram");
    const f64 median = check(histogramPercentile(full, 0, 50.0), "median");
    const f64 p95 = check(histogramPercentile(full, 0, 95.0), "p95");
    std::printf("median %.0f, 95th percentile %.0f\n", median, p95);

    ThresholdOptions t;
    t.threshold = median;
    Image binary = check(threshold(gray, t), "threshold");
    ImageStatistics s = check(computeStatistics(binary), "stats");
    std::printf("after threshold at the median: %.1f%% white\n", 100.0 * s.channels[0].mean / 255.0);
    return 0;
}
