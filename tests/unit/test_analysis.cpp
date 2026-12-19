// 통계 · 히스토그램 · 합성 시험
#include <cmath>

#include "TestUtil.hpp"

using namespace imagoryta;
using namespace imgt_test;

TEST_CASE("Statistics: known values on a small image") {
    auto img = Image::create({4, 1, PixelFormat::R8});
    REQUIRE(img.has_value());
    const f64 vals[4] = {1, 2, 3, 10};
    for (u32 x = 0; x < 4; ++x) {
        REQUIRE(writePixel(*img, x, 0, px({vals[x]})).has_value());
    }
    auto s = computeStatistics(*img);
    REQUIRE(s.has_value());
    const auto& c = s->channels[0];
    CHECK(c.count == 4);
    CHECK(c.minimum == 1);
    CHECK(c.maximum == 10);
    CHECK(c.sum == 16);
    CHECK(c.mean == doctest::Approx(4.0));
    CHECK(c.variance == doctest::Approx(12.5)); // ((9+4+1+36)/4)
    CHECK(c.standardDeviation == doctest::Approx(std::sqrt(12.5)));
}

TEST_CASE("Statistics: per channel, ROI and mask") {
    auto img = Image::create({3, 2, PixelFormat::RGB16});
    REQUIRE(img.has_value());
    for (u32 y = 0; y < 2; ++y) {
        for (u32 x = 0; x < 3; ++x) {
            REQUIRE(writePixel(*img, x, y, px({static_cast<f64>(x), 1000.0 + y, 65535})).has_value());
        }
    }
    auto s = computeStatistics(*img);
    REQUIRE(s.has_value());
    CHECK(s->channelCount == 3);
    CHECK(s->channels[0].mean == doctest::Approx(1.0));
    CHECK(s->channels[1].mean == doctest::Approx(1000.5));
    CHECK(s->channels[2].variance == doctest::Approx(0.0));
    // ROI
    auto roi = img->view().subView({2, 0, 1, 2});
    REQUIRE(roi.has_value());
    auto sr = computeStatistics(*roi);
    REQUIRE(sr.has_value());
    CHECK(sr->channels[0].mean == doctest::Approx(2.0));
    // 마스크: (0,0) 과 (2,1) 만
    auto mask = Image::create({3, 2, PixelFormat::R8});
    REQUIRE(mask.has_value());
    REQUIRE(writePixel(*mask, 0, 0, px({1})).has_value());
    REQUIRE(writePixel(*mask, 2, 1, px({255})).has_value());
    StatisticsOptions o;
    o.mask = mask->constView();
    auto sm = computeStatistics(*img, o);
    REQUIRE(sm.has_value());
    CHECK(sm->channels[0].count == 2);
    CHECK(sm->channels[0].mean == doctest::Approx(1.0));
    CHECK(sm->channels[1].mean == doctest::Approx(1000.5));
    auto badMask = Image::create({2, 2, PixelFormat::R8});
    REQUIRE(badMask.has_value());
    o.mask = badMask->constView();
    CHECK(computeStatistics(*img, o).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("Statistics: float NaN excluded and large-offset data stays accurate") {
    auto f = Image::create({3, 1, PixelFormat::R32F});
    REQUIRE(f.has_value());
    REQUIRE(writePixel(*f, 0, 0, px({std::numeric_limits<f64>::quiet_NaN()})).has_value());
    REQUIRE(writePixel(*f, 1, 0, px({1.0})).has_value());
    REQUIRE(writePixel(*f, 2, 0, px({3.0})).has_value());
    auto s = computeStatistics(*f);
    REQUIRE(s.has_value());
    CHECK(s->channels[0].nanCount == 1);
    CHECK(s->channels[0].count == 2);
    CHECK(s->channels[0].mean == doctest::Approx(2.0));
    // 16비트 큰 값 + 작은 분산 (단순 합-제곱 공식이면 정밀도를 잃는다)
    auto w = Image::create({1000, 100, PixelFormat::R16});
    REQUIRE(w.has_value());
    for (u32 y = 0; y < 100; ++y) {
        for (u32 x = 0; x < 1000; ++x) {
            REQUIRE(writePixel(*w, x, y, px({65000.0 + ((x + y) % 2)})).has_value());
        }
    }
    auto sw = computeStatistics(*w);
    REQUIRE(sw.has_value());
    CHECK(sw->channels[0].mean == doctest::Approx(65000.5));
    CHECK(sw->channels[0].variance == doctest::Approx(0.25).epsilon(1e-9));
}

TEST_CASE("Histogram: exact integer bins and totals") {
    Image img = makePattern(31, 17, PixelFormat::RGBA8, 4);
    auto h = computeHistogram(img);
    REQUIRE(h.has_value());
    CHECK(h->binCount == 256);
    CHECK(h->channelCount == 4);
    for (u32 c = 0; c < 4; ++c) {
        u64 total = 0;
        for (u32 b = 0; b < 256; ++b) {
            total += h->at(c, b);
        }
        CHECK(total == 31 * 17);
    }
    // 직접 계산과 비교
    std::array<u64, 256> expected{};
    for (u32 y = 0; y < 17; ++y) {
        for (u32 x = 0; x < 31; ++x) {
            ++expected[static_cast<usize>(at(img, x, y).values[2])];
        }
    }
    for (u32 b = 0; b < 256; ++b) {
        CHECK(h->at(2, b) == expected[b]);
    }
}

TEST_CASE("Histogram: 16-bit with significant bits, custom bins, range and percentile") {
    auto img = Image::create({4, 1, PixelFormat::R16});
    REQUIRE(img.has_value());
    REQUIRE(img->setSignificantBits(12).has_value());
    const f64 vals[4] = {0, 1000, 4095, 2048};
    for (u32 x = 0; x < 4; ++x) {
        REQUIRE(writePixel(*img, x, 0, px({vals[x]})).has_value());
    }
    auto h = computeHistogram(*img);
    REQUIRE(h.has_value());
    CHECK(h->binCount == 4096);
    CHECK(h->at(0, 4095) == 1);
    CHECK(h->at(0, 1000) == 1);
    HistogramOptions o;
    o.binCount = 4; // 4096 / 4 = 1024 값씩
    auto h4 = computeHistogram(*img, o);
    REQUIRE(h4.has_value());
    CHECK(h4->at(0, 0) == 2); // 0, 1000
    CHECK(h4->at(0, 2) == 1); // 2048
    CHECK(h4->at(0, 3) == 1); // 4095
    CHECK(h4->binLowerBound(2) == doctest::Approx(2048));
    o.binCount = 0;
    o.rangeMin = 500.0;
    o.rangeMax = 2047.0;
    auto hr = computeHistogram(*img, o);
    REQUIRE(hr.has_value());
    CHECK(hr->binCount == 1548);
    CHECK(hr->belowRange[0] == 1);
    CHECK(hr->aboveRange[0] == 2);
    CHECK(hr->at(0, 500) == 1); // 1000 - 500
    auto median = histogramPercentile(*h, 0, 50.0);
    REQUIRE(median.has_value());
    CHECK(*median == 1000);
    auto p100 = histogramPercentile(*h, 0, 100.0);
    REQUIRE(p100.has_value());
    CHECK(*p100 == 4095);
    CHECK_FALSE(histogramPercentile(*h, 1, 50.0).has_value());
}

TEST_CASE("Histogram: float bins, NaN and mask") {
    auto f = Image::create({5, 1, PixelFormat::R32F});
    REQUIRE(f.has_value());
    const f64 vals[5] = {0.0, 0.49, 0.5, 1.0, 1.5};
    for (u32 x = 0; x < 5; ++x) {
        REQUIRE(writePixel(*f, x, 0, px({vals[x]})).has_value());
    }
    HistogramOptions o;
    o.binCount = 2;
    auto h = computeHistogram(*f, o);
    REQUIRE(h.has_value());
    CHECK(h->at(0, 0) == 2);
    CHECK(h->at(0, 1) == 2); // 0.5, 1.0 (끝 포함)
    CHECK(h->aboveRange[0] == 1);
    o.rangeMin = 1.0;
    CHECK(computeHistogram(*f, o).error().code == ErrorCode::InvalidArgument); // rangeMax 없음
}

TEST_CASE("Blend: straight alpha source-over known values") {
    auto dst = Image::create({2, 1, PixelFormat::RGBA8});
    REQUIRE(dst.has_value());
    REQUIRE(fill(*dst, px({0, 0, 255, 255})).has_value()); // 불투명 파랑
    auto src = Image::create({1, 1, PixelFormat::RGBA8});
    REQUIRE(src.has_value());
    REQUIRE(writePixel(*src, 0, 0, px({255, 0, 0, 128})).has_value()); // 반투명 빨강
    BlendOptions o;
    o.x = 1;
    REQUIRE(blendOver(*src, *dst, o).has_value());
    CHECK(at(*dst, 0, 0).values == std::array<f64, 4>{0, 0, 255, 255}); // 겹치지 않은 곳
    Pixel p = at(*dst, 1, 0);
    CHECK(p.values[0] == 128); // 255 × 0.502
    CHECK(p.values[2] == 127);
    CHECK(p.values[3] == 255);
}

TEST_CASE("Blend: transparent destination, opacity, RGB destination, clipping") {
    auto dst = Image::create({2, 2, PixelFormat::RGBA16});
    REQUIRE(dst.has_value());
    auto src = Image::create({2, 2, PixelFormat::RGBA16});
    REQUIRE(src.has_value());
    REQUIRE(fill(*src, px({65535, 32768, 0, 65535})).has_value());
    BlendOptions o;
    o.opacity = 0.5f;
    REQUIRE(blendOver(*src, *dst, o).has_value());
    Pixel p = at(*dst, 0, 0);
    CHECK(p.values[0] == 65535); // 투명 대상 위: 색은 원본 그대로
    CHECK(p.values[3] == 32768);
    // RGB 대상 (불투명 배경), 음수 위치로 잘림
    auto rgb = Image::create({2, 2, PixelFormat::RGB8});
    REQUIRE(rgb.has_value());
    auto s8 = Image::create({2, 2, PixelFormat::RGBA8});
    REQUIRE(s8.has_value());
    REQUIRE(fill(*s8, px({200, 100, 50, 255})).has_value());
    BlendOptions neg;
    neg.x = -1;
    neg.y = -1;
    REQUIRE(blendOver(*s8, *rgb, neg).has_value());
    CHECK(at(*rgb, 0, 0).values == std::array<f64, 4>{200, 100, 50, 0});
    CHECK(at(*rgb, 1, 1).values == std::array<f64, 4>{0, 0, 0, 0});
    BlendOptions far;
    far.x = 100;
    CHECK(blendOver(*s8, *rgb, far).has_value()); // 겹치지 않으면 아무 일도 없음
    CHECK(blendOver(*rgb, *s8).error().code == ErrorCode::Unsupported);
}

TEST_CASE("Blend: premultiplied mode and mismatch rejection") {
    auto dst = Image::create({1, 1, PixelFormat::RGBA8});
    REQUIRE(dst.has_value());
    dst->setAlphaMode(AlphaMode::Premultiplied);
    REQUIRE(fill(*dst, px({0, 0, 200, 200})).has_value());
    auto src = Image::create({1, 1, PixelFormat::RGBA8});
    REQUIRE(src.has_value());
    src->setAlphaMode(AlphaMode::Premultiplied);
    REQUIRE(fill(*src, px({100, 0, 0, 100})).has_value());
    REQUIRE(blendOver(*src, *dst).has_value());
    Pixel p = at(*dst, 0, 0);
    CHECK(p.values[0] == 100);
    CHECK(p.values[2] == doctest::Approx(200 * (1 - 100.0 / 255)).epsilon(0.01));
    CHECK(p.values[3] == doctest::Approx(100 + 200 * (1 - 100.0 / 255)).epsilon(0.01));
    src->setAlphaMode(AlphaMode::Straight);
    CHECK(blendOver(*src, *dst).error().code == ErrorCode::InvalidArgument);
}
