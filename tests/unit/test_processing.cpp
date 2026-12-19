// 형식 변환 · Grayscale · Threshold · Premultiply 시험 (직접 계산 가능한 소형 이미지)
#include "TestUtil.hpp"

using namespace imagoryta;
using namespace imgt_test;

TEST_CASE("Convert: 8-bit to 16-bit and back is exact") {
    Image src = makePattern(17, 9, PixelFormat::RGB8);
    auto wide = convertFormat(src, PixelFormat::RGB16);
    REQUIRE(wide.has_value());
    CHECK(at(*wide, 0, 0).values[0] == at(src, 0, 0).values[0] * 257);
    auto back = convertFormat(*wide, PixelFormat::RGB8);
    REQUIRE(back.has_value());
    CHECK(pixelsEqual(src, *back));
}

TEST_CASE("Convert: 16-bit to 8-bit rounds to nearest") {
    auto img = Image::create({4, 1, PixelFormat::R16});
    REQUIRE(img.has_value());
    const f64 in[4] = {0, 128, 129, 65535}; // 128/257 = 0.498 → 0, 129/257 = 0.502 → 1
    for (u32 x = 0; x < 4; ++x) {
        REQUIRE(writePixel(*img, x, 0, px({in[x]})).has_value());
    }
    auto out = convertFormat(*img, PixelFormat::R8);
    REQUIRE(out.has_value());
    CHECK(at(*out, 0, 0).values[0] == 0);
    CHECK(at(*out, 1, 0).values[0] == 0);
    CHECK(at(*out, 2, 0).values[0] == 1);
    CHECK(at(*out, 3, 0).values[0] == 255);
}

TEST_CASE("Convert: 12-bit data in a 16-bit container normalizes by 4095") {
    auto img = Image::create({3, 1, PixelFormat::R16});
    REQUIRE(img.has_value());
    REQUIRE(img->setSignificantBits(12).has_value());
    REQUIRE(writePixel(*img, 0, 0, px({0})).has_value());
    REQUIRE(writePixel(*img, 1, 0, px({2048})).has_value());
    REQUIRE(writePixel(*img, 2, 0, px({4095})).has_value());
    auto f = convertFormat(*img, PixelFormat::R32F);
    REQUIRE(f.has_value());
    CHECK(at(*f, 2, 0).values[0] == doctest::Approx(1.0));
    CHECK(at(*f, 1, 0).values[0] == doctest::Approx(2048.0 / 4095.0));
    auto display = convertFormat(*img, PixelFormat::R8); // 화면 표시용 — 원본은 그대로
    REQUIRE(display.has_value());
    CHECK(at(*display, 2, 0).values[0] == 255);
    CHECK(at(*display, 1, 0).values[0] == 128); // round(2048 × 255 / 4095) = 127.5..→128
    CHECK(at(*img, 2, 0).values[0] == 4095);
    // 같은 성분 형식이면 유효 비트를 유지한다
    auto rgb = convertFormat(*img, PixelFormat::RGB16);
    REQUIRE(rgb.has_value());
    CHECK(rgb->descriptor().significantBits == 12);
    CHECK(at(*rgb, 2, 0).values[1] == 4095);
    // 전체 범위 16비트로 늘리기 (명시적 대상 뷰)
    auto full = Image::create({3, 1, PixelFormat::R16});
    REQUIRE(full.has_value());
    REQUIRE(convertPixels(*img, *full).has_value());
    CHECK(at(*full, 2, 0).values[0] == 65535);
}

TEST_CASE("Convert: float clamps, rounds and maps NaN to zero") {
    auto img = Image::create({4, 1, PixelFormat::R32F});
    REQUIRE(img.has_value());
    const f64 in[4] = {-0.5, 0.5, 2.0, std::numeric_limits<f64>::quiet_NaN()};
    for (u32 x = 0; x < 4; ++x) {
        REQUIRE(writePixel(*img, x, 0, px({in[x]})).has_value());
    }
    auto out = convertFormat(*img, PixelFormat::R16);
    REQUIRE(out.has_value());
    CHECK(at(*out, 0, 0).values[0] == 0);
    CHECK(at(*out, 1, 0).values[0] == 32768);
    CHECK(at(*out, 2, 0).values[0] == 65535);
    CHECK(at(*out, 3, 0).values[0] == 0);
}

TEST_CASE("Convert: RGBA8 <-> BGRA8 swaps channels and keeps alpha") {
    auto img = Image::create({1, 1, PixelFormat::RGBA8});
    REQUIRE(img.has_value());
    REQUIRE(writePixel(*img, 0, 0, px({10, 20, 30, 40})).has_value());
    auto bgra = convertFormat(*img, PixelFormat::BGRA8);
    REQUIRE(bgra.has_value());
    CHECK(at(*bgra, 0, 0).values == std::array<f64, 4>{30, 20, 10, 40});
    auto back = convertFormat(*bgra, PixelFormat::RGBA8);
    REQUIRE(back.has_value());
    CHECK(pixelsEqual(*img, *back));
}

TEST_CASE("Convert: channel expansion and reduction") {
    auto gray = Image::create({1, 1, PixelFormat::R8});
    REQUIRE(gray.has_value());
    REQUIRE(writePixel(*gray, 0, 0, px({77})).has_value());
    auto rgba = convertFormat(*gray, PixelFormat::RGBA16);
    REQUIRE(rgba.has_value());
    CHECK(at(*rgba, 0, 0).values == std::array<f64, 4>{77 * 257, 77 * 257, 77 * 257, 65535});
    CHECK(rgba->descriptor().alphaMode == AlphaMode::Straight);
    // 회색 RGB → R 은 정확히 같은 값 (가중치 합 = 1)
    auto back = convertFormat(*rgba, PixelFormat::R8);
    REQUIRE(back.has_value());
    CHECK(at(*back, 0, 0).values[0] == 77);
    CHECK(back->descriptor().alphaMode == AlphaMode::None);
}

TEST_CASE("Convert: rejects overlapping memory and size mismatch") {
    Image a = makePattern(4, 4, PixelFormat::RGBA8);
    auto view = ImageView::wrap(a.data(), a.sizeBytes(), {4, 4, PixelFormat::BGRA8});
    REQUIRE(view.has_value());
    CHECK(convertPixels(a, *view).error().code == ErrorCode::InvalidArgument);
    auto small = Image::create({3, 4, PixelFormat::RGBA8});
    REQUIRE(small.has_value());
    CHECK(convertPixels(a, *small).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("Convert: every format pair produces a valid image") {
    const PixelFormat all[] = {PixelFormat::R8,  PixelFormat::RGB8,  PixelFormat::RGBA8,  PixelFormat::BGRA8,
                               PixelFormat::R16, PixelFormat::RGB16, PixelFormat::RGBA16, PixelFormat::R32F};
    for (PixelFormat s : all) {
        Image src = makePattern(5, 3, s);
        for (PixelFormat t : all) {
            CAPTURE(pixelFormatName(s));
            CAPTURE(pixelFormatName(t));
            auto out = convertFormat(src, t);
            REQUIRE(out.has_value());
            CHECK(out->format() == t);
        }
    }
}

TEST_CASE("Grayscale: Rec.709 weights on stored values") {
    auto img = Image::create({3, 1, PixelFormat::RGB8});
    REQUIRE(img.has_value());
    REQUIRE(writePixel(*img, 0, 0, px({255, 0, 0})).has_value());
    REQUIRE(writePixel(*img, 1, 0, px({0, 255, 0})).has_value());
    REQUIRE(writePixel(*img, 2, 0, px({0, 0, 255})).has_value());
    auto g = toGrayscale(*img);
    REQUIRE(g.has_value());
    CHECK(g->format() == PixelFormat::R8);
    CHECK(at(*g, 0, 0).values[0] == 54);  // 0.2126 × 255 = 54.2
    CHECK(at(*g, 1, 0).values[0] == 182); // 0.7152 × 255 = 182.4
    CHECK(at(*g, 2, 0).values[0] == 18);  // 0.0722 × 255 = 18.4
    auto g601 = toGrayscale(*img, LumaWeights::Rec601);
    REQUIRE(g601.has_value());
    CHECK(at(*g601, 0, 0).values[0] == 76); // 0.299 × 255 = 76.2
    auto g16 = toGrayscale(makePattern(4, 4, PixelFormat::RGBA16));
    REQUIRE(g16.has_value());
    CHECK(g16->format() == PixelFormat::R16);
}

TEST_CASE("Threshold: binary and variants on 8-bit") {
    auto img = Image::create({4, 1, PixelFormat::R8});
    REQUIRE(img.has_value());
    const f64 in[4] = {0, 100, 101, 255};
    for (u32 x = 0; x < 4; ++x) {
        REQUIRE(writePixel(*img, x, 0, px({in[x]})).has_value());
    }
    ThresholdOptions o;
    o.threshold = 100;
    auto bin = threshold(*img, o);
    REQUIRE(bin.has_value());
    CHECK(at(*bin, 1, 0).values[0] == 0);
    CHECK(at(*bin, 2, 0).values[0] == 255);
    o.type = ThresholdType::BinaryInverted;
    o.maxValue = 7;
    auto inv = threshold(*img, o);
    REQUIRE(inv.has_value());
    CHECK(at(*inv, 0, 0).values[0] == 7);
    CHECK(at(*inv, 3, 0).values[0] == 0);
    o.type = ThresholdType::Truncate;
    auto tr = threshold(*img, o);
    REQUIRE(tr.has_value());
    CHECK(at(*tr, 3, 0).values[0] == 100);
    CHECK(at(*tr, 0, 0).values[0] == 0);
    o.type = ThresholdType::ToZero;
    auto tz = threshold(*img, o);
    REQUIRE(tz.has_value());
    CHECK(at(*tz, 1, 0).values[0] == 0);
    CHECK(at(*tz, 3, 0).values[0] == 255);
    o.type = ThresholdType::ToZeroInverted;
    auto tzi = threshold(*img, o);
    REQUIRE(tzi.has_value());
    CHECK(at(*tzi, 1, 0).values[0] == 100);
    CHECK(at(*tzi, 3, 0).values[0] == 0);
}

TEST_CASE("Threshold: leaves alpha untouched, supports 16-bit with significant bits and in-place") {
    auto img = Image::create({1, 1, PixelFormat::RGBA8});
    REQUIRE(img.has_value());
    REQUIRE(writePixel(*img, 0, 0, px({200, 50, 128, 99})).has_value());
    ThresholdOptions o;
    o.threshold = 127;
    REQUIRE(thresholdInto(*img, *img, o).has_value()); // 제자리
    CHECK(at(*img, 0, 0).values == std::array<f64, 4>{255, 0, 255, 99});

    auto w = Image::create({2, 1, PixelFormat::R16});
    REQUIRE(w.has_value());
    REQUIRE(w->setSignificantBits(12).has_value());
    REQUIRE(writePixel(*w, 0, 0, px({3000})).has_value());
    REQUIRE(writePixel(*w, 1, 0, px({1000})).has_value());
    o.threshold = 2000;
    auto out = threshold(*w, o);
    REQUIRE(out.has_value());
    CHECK(at(*out, 0, 0).values[0] == 4095); // maxValue 기본 = 2^12 - 1
    CHECK(at(*out, 1, 0).values[0] == 0);
    o.threshold = std::numeric_limits<f64>::quiet_NaN();
    CHECK(threshold(*w, o).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("Threshold: float NaN counts as not above") {
    auto img = Image::create({2, 1, PixelFormat::R32F});
    REQUIRE(img.has_value());
    REQUIRE(writePixel(*img, 0, 0, px({std::numeric_limits<f64>::quiet_NaN()})).has_value());
    REQUIRE(writePixel(*img, 1, 0, px({0.75})).has_value());
    ThresholdOptions o;
    o.threshold = 0.5;
    auto out = threshold(*img, o);
    REQUIRE(out.has_value());
    CHECK(at(*out, 0, 0).values[0] == 0.0);
    CHECK(at(*out, 1, 0).values[0] == 1.0);
}

TEST_CASE("Premultiply: round trip within one step and alpha-zero handling") {
    auto img = Image::create({2, 1, PixelFormat::RGBA8});
    REQUIRE(img.has_value());
    img->setAlphaMode(AlphaMode::Straight);
    REQUIRE(writePixel(*img, 0, 0, px({200, 100, 50, 128})).has_value());
    REQUIRE(writePixel(*img, 1, 0, px({200, 100, 50, 0})).has_value());
    auto pm = premultiplyAlpha(*img);
    REQUIRE(pm.has_value());
    CHECK(pm->descriptor().alphaMode == AlphaMode::Premultiplied);
    CHECK(at(*img, 0, 0).values[0] == 100); // 200 × 128 / 255 = 100.4
    CHECK(at(*img, 1, 0).values[0] == 0);
    CHECK(premultiplyAlpha(*pm).error().code == ErrorCode::InvalidArgument); // 이미 premultiplied
    auto um = unpremultiplyAlpha(*pm);
    REQUIRE(um.has_value());
    CHECK(std::abs(at(*img, 0, 0).values[0] - 200) <= 2);
    CHECK(at(*img, 1, 0).values[0] == 0);
    auto rgb = Image::create({1, 1, PixelFormat::RGB8});
    REQUIRE(rgb.has_value());
    CHECK(premultiplyAlpha(*rgb).error().code == ErrorCode::InvalidArgument);
}
