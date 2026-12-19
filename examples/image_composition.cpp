// 예제: 알파 합성 (Source-Over) — 배경 위에 반투명 레이어 올리기
#include "ExampleUtil.hpp"

using namespace imagoryta;
using example::check;

int main() {
    Image background = check(Image::create({200, 100, PixelFormat::RGB8}), "background");
    check(fill(background, Pixel{{30, 60, 120, 0}, 3}), "fill background");

    Image layer = check(Image::create({80, 80, PixelFormat::RGBA8}), "layer");
    layer.setAlphaMode(AlphaMode::Straight);
    check(fill(layer, Pixel{{255, 200, 0, 160}, 4}), "fill layer");

    BlendOptions o;
    o.x = 150; // 오른쪽이 잘린다
    o.y = 10;
    o.opacity = 0.75f;
    check(blendOver(layer, background, o), "blendOver");

    Pixel inside = check(readPixel(background, 160, 50), "read");
    Pixel outside = check(readPixel(background, 10, 50), "read");
    std::printf("inside layer:  %.0f %.0f %.0f\n", inside.values[0], inside.values[1], inside.values[2]);
    std::printf("outside layer: %.0f %.0f %.0f\n", outside.values[0], outside.values[1], outside.values[2]);
    return 0;
}
