// 예제: 이미지 정보 · 전체 디코딩 없이 헤더 조회 · 픽셀 형식 정보
//   example_image_information [file]
#include "ExampleUtil.hpp"

using namespace imagoryta;
using example::check;

int main(int argc, char** argv) {
    std::printf("Imagoryta %s (C ABI %u)\n", std::string(libraryVersionString()).c_str(), cAbiVersion());
    std::printf("codecs in this build:");
    for (const auto& codec : CodecRegistry::global().codecs()) {
        std::printf(" %s", std::string(codec->name()).c_str());
    }
    std::printf("\n\n");

    if (argc > 1) {
        ImageInfo info = check(probeImageFile(argv[1]), "probeImageFile");
        std::printf("%s: %s %ux%u, %u channel(s) x %u bit, alpha=%s, decodes to %s\n", argv[1],
                    std::string(imageFileFormatName(info.fileFormat)).c_str(), info.width, info.height,
                    info.fileChannels, info.fileBitDepth, info.hasAlpha ? "yes" : "no",
                    std::string(pixelFormatName(info.decodedFormat)).c_str());
        return 0;
    }

    std::printf("%-8s %8s %6s %6s %6s %6s\n", "format", "channels", "bits", "bytes", "alpha", "float");
    for (u32 f = 1; f <= static_cast<u32>(kLastPixelFormat); ++f) {
        const auto& i = pixelFormatInfo(static_cast<PixelFormat>(f));
        std::printf("%-8s %8u %6u %6u %6s %6s\n", std::string(i.name).c_str(), i.channelCount, i.bitsPerChannel,
                    i.bytesPerPixel, i.hasAlpha ? "yes" : "no", i.isFloat ? "yes" : "no");
    }

    Image img = example::makeGradient(64, 32, PixelFormat::RGB8);
    std::printf("\nimage %ux%u %s, row stride %zu, memory %zu bytes\n", img.width(), img.height(),
                std::string(pixelFormatName(img.format())).c_str(), img.rowStride(), img.sizeBytes());
    return 0;
}
