// Crop · Flip · Rotate · Resize 시험
#include "TestUtil.hpp"

using namespace imagoryta;
using namespace imgt_test;

namespace {

// 픽셀 값 = x + 10·y (R8)
Image coordImage(u32 w, u32 h) {
    auto img = Image::create({w, h, PixelFormat::R8});
    REQUIRE(img.has_value());
    for (u32 y = 0; y < h; ++y) {
        for (u32 x = 0; x < w; ++x) {
            REQUIRE(writePixel(*img, x, y, px({static_cast<f64>(x + 10 * y)})).has_value());
        }
    }
    return std::move(*img);
}

f64 v(ConstImageView img, u32 x, u32 y) {
    return at(img, x, y).values[0];
}

} // namespace

TEST_CASE("Crop: copies the region") {
    Image img = coordImage(5, 4);
    auto c = crop(img, {1, 2, 3, 2});
    REQUIRE(c.has_value());
    CHECK(c->width() == 3);
    CHECK(c->height() == 2);
    CHECK(v(*c, 0, 0) == 21);
    CHECK(v(*c, 2, 1) == 33);
    CHECK(crop(img, {4, 0, 2, 1}).error().code == ErrorCode::OutOfRange);
}

TEST_CASE("Flip: horizontal, vertical, both, and in place") {
    Image img = coordImage(3, 2);
    auto h = flip(img, FlipAxis::Horizontal);
    REQUIRE(h.has_value());
    CHECK(v(*h, 0, 0) == 2);
    CHECK(v(*h, 2, 1) == 10);
    auto vv = flip(img, FlipAxis::Vertical);
    REQUIRE(vv.has_value());
    CHECK(v(*vv, 0, 0) == 10);
    auto b = flip(img, FlipAxis::Both);
    REQUIRE(b.has_value());
    CHECK(v(*b, 0, 0) == 12);
    REQUIRE(flipInPlace(img, FlipAxis::Both).has_value());
    CHECK(pixelsEqual(img, *b));
    // 다중 바이트 픽셀 · 홀수 너비
    Image rgba = makePattern(5, 3, PixelFormat::RGBA16);
    auto f1 = flip(rgba, FlipAxis::Horizontal);
    REQUIRE(f1.has_value());
    CHECK(at(*f1, 0, 1).values == at(rgba, 4, 1).values);
    CHECK(at(*f1, 2, 1).values == at(rgba, 2, 1).values);
    auto f2 = flip(*f1, FlipAxis::Horizontal);
    REQUIRE(f2.has_value());
    CHECK(pixelsEqual(rgba, *f2));
}

TEST_CASE("Rotate: 90/180/270 clockwise") {
    Image img = coordImage(3, 2); // 0 1 2 / 10 11 12
    auto r90 = rotate(img, Rotation::Rotate90);
    REQUIRE(r90.has_value());
    CHECK(r90->width() == 2);
    CHECK(r90->height() == 3);
    // 시계 방향: 왼쪽 아래 (10) 가 왼쪽 위로
    CHECK(v(*r90, 0, 0) == 10);
    CHECK(v(*r90, 1, 0) == 0);
    CHECK(v(*r90, 0, 2) == 12);
    auto r270 = rotate(img, Rotation::Rotate270);
    REQUIRE(r270.has_value());
    CHECK(v(*r270, 0, 0) == 2);
    CHECK(v(*r270, 1, 2) == 10);
    auto r180 = rotate(img, Rotation::Rotate180);
    REQUIRE(r180.has_value());
    CHECK(v(*r180, 0, 0) == 12);
    CHECK(rotate(img, static_cast<Rotation>(45)).error().code == ErrorCode::InvalidArgument);
    // 네 번 돌리면 원래대로 (큰 블록 경계 포함)
    Image big = makePattern(70, 33, PixelFormat::RGB8);
    auto a = rotate(big, Rotation::Rotate90);
    auto b = rotate(*a, Rotation::Rotate90);
    auto c = rotate(*b, Rotation::Rotate90);
    auto d = rotate(*c, Rotation::Rotate90);
    REQUIRE(d.has_value());
    CHECK(pixelsEqual(big, *d));
    auto e = rotate(big, Rotation::Rotate270);
    REQUIRE(e.has_value());
    CHECK(pixelsEqual(*e, *c));
}

TEST_CASE("Resize: nearest picks pixel centers") {
    Image img = coordImage(4, 4);
    ResizeOptions o;
    o.filter = ResizeFilter::Nearest;
    auto half = resize(img, 2, 2, o);
    REQUIRE(half.has_value());
    // 결과 (0,0) 중심 0.5 → 원본 1.0 → floor = 1
    CHECK(v(*half, 0, 0) == 11);
    CHECK(v(*half, 1, 1) == 33);
    auto twice = resize(img, 8, 8, o);
    REQUIRE(twice.has_value());
    CHECK(v(*twice, 0, 0) == 0);
    CHECK(v(*twice, 1, 1) == 0);
    CHECK(v(*twice, 2, 2) == 11);
    CHECK(v(*twice, 7, 7) == 33);
}

TEST_CASE("Resize: bilinear known values with half-pixel centers") {
    auto img = Image::create({2, 1, PixelFormat::R8});
    REQUIRE(img.has_value());
    REQUIRE(writePixel(*img, 0, 0, px({0})).has_value());
    REQUIRE(writePixel(*img, 1, 0, px({100})).has_value());
    auto up = resize(*img, 4, 1);
    REQUIRE(up.has_value());
    // 결과 중심: (0.5, 1.5, 2.5, 3.5) × 0.5 - 0.5 = -0.25, 0.25, 0.75, 1.25 → clamp/보간
    CHECK(v(*up, 0, 0) == 0);
    CHECK(v(*up, 1, 0) == 25);
    CHECK(v(*up, 2, 0) == 75);
    CHECK(v(*up, 3, 0) == 100);
    // 2× 축소: 중심 0.5 → 두 픽셀의 평균
    Image four = coordImage(4, 2);
    auto down = resize(four, 2, 1);
    REQUIRE(down.has_value());
    CHECK(v(*down, 0, 0) == 6);  // (0+1+10+11)/4 = 5.5 → 6
    CHECK(v(*down, 1, 0) == 8);  // (2+3+12+13)/4 = 7.5 → 8
}

TEST_CASE("Resize: constant image stays constant for every format") {
    for (PixelFormat f : {PixelFormat::R8, PixelFormat::RGB8, PixelFormat::RGBA8, PixelFormat::BGRA8, PixelFormat::R16,
                          PixelFormat::RGB16, PixelFormat::RGBA16, PixelFormat::R32F}) {
        CAPTURE(pixelFormatName(f));
        auto img = Image::create({7, 5, f});
        REQUIRE(img.has_value());
        const auto& info = pixelFormatInfo(f);
        Pixel p;
        p.channelCount = info.channelCount;
        for (u32 c = 0; c < info.channelCount; ++c) {
            p.values[c] = info.isFloat ? 0.25 : (c == static_cast<u32>(info.alphaIndex) ? normalizationMax(img->descriptor()) : 77.0);
        }
        REQUIRE(fill(*img, p).has_value());
        for (auto filter : {ResizeFilter::Nearest, ResizeFilter::Bilinear}) {
            ResizeOptions o;
            o.filter = filter;
            auto out = resize(*img, 13, 3, o);
            REQUIRE(out.has_value());
            auto s = computeStatistics(*out);
            REQUIRE(s.has_value());
            for (u32 c = 0; c < info.channelCount; ++c) {
                CHECK(s->channels[c].minimum == doctest::Approx(p.values[c]));
                CHECK(s->channels[c].maximum == doctest::Approx(p.values[c]));
            }
        }
    }
}

TEST_CASE("Resize: premultiplied interpolation prevents color bleeding from transparent pixels") {
    auto img = Image::create({2, 1, PixelFormat::RGBA8});
    REQUIRE(img.has_value());
    img->setAlphaMode(AlphaMode::Straight);
    REQUIRE(writePixel(*img, 0, 0, px({255, 0, 0, 255})).has_value()); // 불투명 빨강
    REQUIRE(writePixel(*img, 1, 0, px({0, 255, 0, 0})).has_value());   // 투명 (초록 색 정보는 의미 없음)
    auto premul = resize(*img, 4, 1);
    REQUIRE(premul.has_value());
    // 가운데 픽셀은 반투명 빨강이어야 한다 (초록이 섞이지 않음)
    Pixel mid = at(*premul, 1, 0);
    CHECK(mid.values[0] == 255);
    CHECK(mid.values[1] == 0);
    CHECK(mid.values[3] == doctest::Approx(191).epsilon(0.01)); // 0.75 × 255
    ResizeOptions sep;
    sep.alpha = ResizeAlpha::Separate;
    auto naive = resize(*img, 4, 1, sep);
    REQUIRE(naive.has_value());
    CHECK(at(*naive, 1, 0).values[1] > 0); // 단순 보간은 초록이 섞인다
}

TEST_CASE("Resize: rejects bad input and works on ROI views with stride") {
    Image img = makePattern(20, 20, PixelFormat::RGB8, 9);
    CHECK(resize(img, 0, 5).error().code == ErrorCode::InvalidArgument);
    auto roi = img.view().subView({3, 4, 9, 7});
    REQUIRE(roi.has_value());
    auto out = resize(*roi, 9, 7);
    REQUIRE(out.has_value());
    CHECK(pixelsEqual(*out, *roi)); // 같은 크기 = 복사
    auto small = Image::create({5, 5, PixelFormat::RGBA8});
    REQUIRE(small.has_value());
    CHECK(resizeInto(img, *small).error().code == ErrorCode::InvalidArgument); // 형식 다름
}
