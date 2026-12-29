#include <doctest/doctest.h>

#include <imagoryta/Imagoryta.hpp>

using namespace imagoryta;

TEST_CASE("Imagoryta v0.2: boxBlur, sobelEdge, and adjustBrightnessContrast") {
    auto img = Image::create(ImageDescriptor{8, 8, PixelFormat::RGBA8});
    REQUIRE(img.has_value());

    // 왼쪽 절반 검정(0), 오른쪽 절반 흰색(200) -> 중앙(x=3,4)에 강한 수직 엣지
    auto* p = reinterpret_cast<u8*>(img->data());
    for (u32 y = 0; y < 8; ++y) {
        for (u32 x = 0; x < 8; ++x) {
            u8* px = p + y * img->rowStride() + x * 4u;
            const u8 v = (x < 4) ? 0u : 200u;
            px[0] = v; px[1] = v; px[2] = v; px[3] = 255u;
        }
    }

    auto blurred = boxBlur(*img, 1);
    REQUIRE(blurred.has_value());
    const auto* bp = reinterpret_cast<const u8*>(blurred->data());
    const u8 midVal = bp[4 * blurred->rowStride() + 4 * 4u];
    CHECK(midVal > 50u);
    CHECK(midVal < 180u);

    auto edges = sobelEdge(*img);
    REQUIRE(edges.has_value());
    const auto* ep = reinterpret_cast<const u8*>(edges->data());
    const u8 edgeCenter = ep[4 * edges->rowStride() + 4 * 4u];
    const u8 edgeCorner = ep[0];
    CHECK(edgeCenter > 150u);
    CHECK(edgeCorner == 0u);

    auto bright = adjustBrightnessContrast(*img, 20.0f, 1.0f);
    REQUIRE(bright.has_value());
    const auto* brp = reinterpret_cast<const u8*>(bright->data());
    CHECK(brp[0] == 20u);
    CHECK(brp[4 * 4u] == 220u);
}
