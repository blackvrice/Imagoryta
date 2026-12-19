// 예제: 픽셀 형식 변환 · 회색조
#include "ExampleUtil.hpp"

using namespace imagoryta;
using example::check;

static void printPixel(const char* label, ConstImageView v, u32 x, u32 y) {
    Pixel p = check(readPixel(v, x, y), "readPixel");
    std::printf("%-10s (%s):", label, std::string(pixelFormatName(v.format())).c_str());
    for (u32 c = 0; c < p.channelCount; ++c) {
        std::printf(" %.4f", p.values[c]);
    }
    std::printf("\n");
}

int main() {
    Image rgb = example::makeGradient(16, 16, PixelFormat::RGB8);
    printPixel("source", rgb, 15, 8);

    Image bgra = check(convertFormat(rgb, PixelFormat::BGRA8), "to BGRA8");
    printPixel("BGRA8", bgra, 15, 8);
    Image wide = check(convertFormat(rgb, PixelFormat::RGBA16), "to RGBA16");
    printPixel("RGBA16", wide, 15, 8);
    Image gray = check(toGrayscale(rgb), "grayscale");
    printPixel("gray709", gray, 15, 8);
    Image gray601 = check(toGrayscale(rgb, LumaWeights::Rec601), "grayscale 601");
    printPixel("gray601", gray601, 15, 8);
    Image f = check(convertFormat(gray, PixelFormat::R32F), "to R32F");
    printPixel("R32F", f, 15, 8);

    // 왕복: 8 → 16 → 8 비트는 정확하다
    Image back = check(convertFormat(wide, PixelFormat::RGB8), "back to RGB8");
    std::printf("RGB8 -> RGBA16 -> RGB8 identical: %s\n", pixelsEqual(rgb, back) ? "yes" : "no");
    return pixelsEqual(rgb, back) ? 0 : 1;
}
