// 패키지 소비자: 공개 C++ API 를 두루 호출해 링크 · 동작을 확인한다.
#include <cstdio>
#include <cstring>
#include <vector>

#include <imagoryta/Imagoryta.hpp>

using namespace imagoryta;

namespace {
int failures = 0;
void expect(bool ok, const char* what) {
    std::printf("%-40s %s\n", what, ok ? "ok" : "FAILED");
    if (!ok) {
        ++failures;
    }
}
} // namespace

int main() {
    std::printf("Imagoryta %.*s (header %s), C ABI %u\n", static_cast<int>(libraryVersionString().size()),
                libraryVersionString().data(), IMAGORYTA_VERSION_STRING,
                static_cast<unsigned>(cAbiVersion()));
    expect(libraryVersionString() == IMAGORYTA_VERSION_STRING, "header/library version match");

    auto img = Image::create({64, 48, PixelFormat::RGBA16});
    expect(img.has_value(), "Image::create RGBA16");
    if (!img) {
        return 1;
    }
    for (u32 y = 0; y < 48; ++y) {
        for (u32 x = 0; x < 64; ++x) {
            Pixel p;
            p.channelCount = 4;
            p.values = {x * 1000.0, y * 1300.0, 777.0, 65535.0};
            (void)writePixel(*img, x, y, p);
        }
    }
    auto png = encodeImage(*img, ImageFileFormat::PNG);
    expect(png.has_value(), "encode PNG 16-bit");
    if (png) {
        auto back = decodeImage(*png);
        expect(back && pixelsEqual(*back, *img), "PNG 16-bit round trip exact");
    }
    auto jpegRejected = encodeImage(*img, ImageFileFormat::JPEG);
    expect(!jpegRejected.has_value(), "JPEG rejects 16-bit by default");

    auto small = resize(*img, 32, 24);
    expect(small && small->width() == 32, "resize bilinear");
    auto rotated = rotate(*img, Rotation::Rotate90);
    expect(rotated && rotated->width() == 48 && rotated->height() == 64, "rotate 90");
    auto gray = toGrayscale(*img);
    expect(gray && gray->format() == PixelFormat::R16, "grayscale RGBA16 -> R16");
    auto stats = computeStatistics(*img);
    expect(stats && stats->channels[2].minimum == 777.0 && stats->channels[2].maximum == 777.0, "statistics");
    auto hist = computeHistogram(*gray);
    expect(hist.has_value(), "histogram");

    // 외부 메모리 (패딩된 행) 를 복사 없이 감싼다
    std::vector<std::byte> external(100 * 10, std::byte{7});
    auto view = ConstImageView::wrap(external.data(), external.size(), {90, 10, PixelFormat::R8}, 100);
    expect(view.has_value() && view->rowStride() == 100, "wrap external memory with stride");
    return failures == 0 ? 0 : 1;
}
