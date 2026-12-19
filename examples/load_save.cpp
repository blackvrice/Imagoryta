// 예제: 이미지 저장 · 불러오기 (PNG · JPEG · BMP) 와 고정밀 데이터의 저장 정책
#include "ExampleUtil.hpp"

using namespace imagoryta;
using example::check;

int main() {
    Image img = example::makeGradient(320, 200, PixelFormat::RGBA8);

    check(saveImage("example_gradient.png", img), "save PNG");
    check(saveImage("example_gradient.bmp", img), "save BMP");

    // JPEG 은 알파를 담을 수 없다 → 기본 정책 (Reject) 은 오류를 돌려준다
    auto rejected = saveImage("example_gradient.jpg", img);
    std::printf("JPEG with alpha (default policy): %s\n", rejected ? "saved" : rejected.error().describe().c_str());
    // 명시적으로 손실을 허용하면 알파를 버리고 저장한다
    EncodeOptions lossy;
    lossy.precision = PrecisionPolicy::AllowLossy;
    lossy.jpegQuality = 92;
    check(saveImage("example_gradient.jpg", img, lossy), "save JPEG");

    for (const char* path : {"example_gradient.png", "example_gradient.bmp", "example_gradient.jpg"}) {
        Image loaded = check(loadImage(path), "loadImage");
        std::printf("%-22s %ux%u %s\n", path, loaded.width(), loaded.height(),
                    std::string(pixelFormatName(loaded.format())).c_str());
    }
    Image png = check(loadImage("example_gradient.png"), "load PNG");
    std::printf("PNG round trip identical: %s\n", pixelsEqual(png, img) ? "yes" : "no");
    return pixelsEqual(png, img) ? 0 : 1;
}
