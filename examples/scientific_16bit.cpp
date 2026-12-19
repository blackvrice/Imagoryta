// 예제: 16비트 과학 이미지 — 정밀도 보존 저장 (PNG 16비트 + sBIT), 표시용 변환, 원본 불변 확인
#include <cmath>

#include "ExampleUtil.hpp"

using namespace imagoryta;
using example::check;

int main() {
    // 14비트 검출기의 가우시안 스팟 (R16, significantBits 14)
    ImageDescriptor d{256, 256, PixelFormat::R16};
    d.significantBits = 14;
    Image raw = check(Image::create(d), "create");
    for (u32 y = 0; y < 256; ++y) {
        for (u32 x = 0; x < 256; ++x) {
            const f64 r2 = (x - 128.0) * (x - 128.0) + (y - 100.0) * (y - 100.0);
            const f64 v = 200.0 + 15000.0 * std::exp(-r2 / (2.0 * 20.0 * 20.0));
            check(writePixel(raw, x, y, Pixel{{std::round(v)}, 1}), "write");
        }
    }
    check(validatePixelValues(raw), "14-bit range");

    // PNG 16비트로 저장 — sBIT 청크에 14비트를 기록한다
    check(saveImage("example_scientific.png", raw), "save PNG");
    DecodeOptions o;
    o.restoreSignificantBits = true; // 원래 14비트 값으로 되돌린다
    Image loaded = check(loadImage("example_scientific.png", o), "load PNG");
    std::printf("PNG 16-bit round trip identical: %s (significantBits %u)\n", pixelsEqual(raw, loaded) ? "yes" : "no",
                loaded.descriptor().significantBits);

    // JPEG 은 16비트를 담을 수 없다 → 기본 정책은 거부
    auto jpg = saveImage("example_scientific.jpg", raw);
    std::printf("save 16-bit as JPEG (default policy): %s\n", jpg ? "saved" : "rejected (as intended)");

    // 표시용 8비트 (2^14-1 을 255 로 정규화) — 원본은 바뀌지 않는다
    Image display = check(convertFormat(raw, PixelFormat::R8), "display");
    check(saveImage("example_scientific_display.png", display), "save display");
    ImageStatistics rs = check(computeStatistics(raw), "raw stats");
    ImageStatistics ds = check(computeStatistics(display), "display stats");
    std::printf("raw: min %.0f max %.0f mean %.2f | display: min %.0f max %.0f\n", rs.channels[0].minimum,
                rs.channels[0].maximum, rs.channels[0].mean, ds.channels[0].minimum, ds.channels[0].maximum);

    // ROI 강도 측정
    ConstImageView spot = check(raw.constView().subView({118, 90, 20, 20}), "roi");
    ImageStatistics ss = check(computeStatistics(spot), "roi stats");
    std::printf("spot ROI integrated intensity %.0f, peak %.0f\n", ss.channels[0].sum, ss.channels[0].maximum);
    return pixelsEqual(raw, loaded) ? 0 : 1;
}
