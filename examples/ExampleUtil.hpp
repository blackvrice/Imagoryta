#pragma once
// 예제 공용: 결과 확인 · 그라디언트 이미지 만들기

#include <cstdio>
#include <cstdlib>
#include <string>

#include <imagoryta/Imagoryta.hpp>

namespace example {

// Result 가 실패면 메시지를 찍고 끝낸다 (예제를 짧게 유지하려는 것 — 라이브러리 코드는 오류를 돌려준다)
template <class T>
T check(imagoryta::Result<T> r, const char* what) {
    if (!r) {
        std::fprintf(stderr, "%s failed: %s\n", what, r.error().describe().c_str());
        std::exit(1);
    }
    if constexpr (!std::is_void_v<T>) {
        return std::move(*r);
    }
}

// RGB8 / RGBA8 그라디언트
inline imagoryta::Image makeGradient(imagoryta::u32 w, imagoryta::u32 h, imagoryta::PixelFormat format) {
    using namespace imagoryta;
    ImageDescriptor d{w, h, format, ColorSpace::SRGB};
    if (pixelFormatInfo(format).hasAlpha) {
        d.alphaMode = AlphaMode::Straight;
    }
    Image img = check(Image::create(d), "Image::create");
    const auto& info = pixelFormatInfo(format);
    for (u32 y = 0; y < h; ++y) {
        for (u32 x = 0; x < w; ++x) {
            Pixel p;
            p.channelCount = info.channelCount;
            p.values = {255.0 * x / (w - 1), 255.0 * y / (h - 1), 128.0, 255.0 * (x + y) / (w + h - 2)};
            if (info.channelCount == 1) {
                p.values[0] = 255.0 * x / (w - 1);
            }
            check(writePixel(img, x, y, p), "writePixel");
        }
    }
    return img;
}

} // namespace example
