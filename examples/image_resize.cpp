// 예제: 크기 조정 (Nearest · Bilinear) 과 투명 이미지의 알파 처리
#include "ExampleUtil.hpp"

using namespace imagoryta;
using example::check;

int main() {
    Image src = example::makeGradient(640, 480, PixelFormat::RGBA8);

    ResizeOptions nearest;
    nearest.filter = ResizeFilter::Nearest;
    Image thumbN = check(resize(src, 160, 120, nearest), "resize nearest");
    Image thumbB = check(resize(src, 160, 120), "resize bilinear"); // 기본: Bilinear + 알파 고려 (Premultiply)
    Image up = check(resize(src, 1280, 960), "upscale");

    std::printf("source %ux%u -> nearest %ux%u, bilinear %ux%u, upscale %ux%u\n", src.width(), src.height(),
                thumbN.width(), thumbN.height(), thumbB.width(), thumbB.height(), up.width(), up.height());

    // 기존 버퍼에 직접 (할당 없이) 쓰기
    Image dst = check(Image::create({200, 100, PixelFormat::RGBA8}), "create");
    check(resizeInto(src, dst), "resizeInto");
    ImageStatistics s = check(computeStatistics(dst), "stats");
    std::printf("resizeInto 200x100: mean R = %.2f\n", s.channels[0].mean);
    return 0;
}
