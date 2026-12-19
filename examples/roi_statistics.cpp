// 예제: ROI · 마스크 통계 (복사 없음)
#include "ExampleUtil.hpp"

using namespace imagoryta;
using example::check;

int main() {
    Image img = example::makeGradient(400, 300, PixelFormat::RGB8);

    ImageStatistics whole = check(computeStatistics(img), "stats");
    ConstImageView roi = check(img.constView().subView({300, 200, 100, 100}), "roi");
    ImageStatistics part = check(computeStatistics(roi), "roi stats");

    // 원형 마스크 (R8, 0 이 아닌 픽셀만 포함)
    Image mask = check(Image::create({400, 300, PixelFormat::R8}), "mask");
    for (u32 y = 0; y < 300; ++y) {
        for (u32 x = 0; x < 400; ++x) {
            const f64 dx = x - 200.0;
            const f64 dy = y - 150.0;
            if (dx * dx + dy * dy < 80.0 * 80.0) {
                check(writePixel(mask, x, y, Pixel{{255}, 1}), "mask");
            }
        }
    }
    StatisticsOptions o;
    o.mask = mask.constView();
    ImageStatistics circle = check(computeStatistics(img, o), "masked stats");

    const char* names[] = {"R", "G", "B"};
    for (u32 c = 0; c < 3; ++c) {
        std::printf("%s: whole mean %.2f (sd %.2f) | ROI mean %.2f [%.0f..%.0f] | circle mean %.2f (n=%llu)\n", names[c],
                    whole.channels[c].mean, whole.channels[c].standardDeviation, part.channels[c].mean,
                    part.channels[c].minimum, part.channels[c].maximum, circle.channels[c].mean,
                    static_cast<unsigned long long>(circle.channels[c].count));
    }
    return 0;
}
