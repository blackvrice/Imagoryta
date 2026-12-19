// 자체 인코더가 만들지 않는 파일 변형의 디코딩 시험 — 시험 안에서 바이트 단위로 손수 만든다.
// PNG: 팔레트 (+tRNS) · 1비트 팔레트 · 그레이+알파 · Adam7 Interlace · 16비트 그레이 (빅엔디언)
// BMP: 8비트 컬러 팔레트 · 4비트 그레이 팔레트 · 1비트 · Top-down 24비트 · 32비트 알파 0 (불투명 처리)
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

#include "TestUtil.hpp"

using namespace imagoryta;
using namespace imgt_test;

namespace {

using Bytes = std::vector<std::byte>;

void put(Bytes& b, std::initializer_list<int> v) {
    for (int x : v) {
        b.push_back(static_cast<std::byte>(x));
    }
}
void putBe32(Bytes& b, u32 v) {
    put(b, {static_cast<int>(v >> 24), static_cast<int>((v >> 16) & 255), static_cast<int>((v >> 8) & 255),
            static_cast<int>(v & 255)});
}
void putLe16(Bytes& b, u32 v) { put(b, {static_cast<int>(v & 255), static_cast<int>((v >> 8) & 255)}); }
void putLe32(Bytes& b, u32 v) {
    put(b, {static_cast<int>(v & 255), static_cast<int>((v >> 8) & 255), static_cast<int>((v >> 16) & 255),
            static_cast<int>(v >> 24)});
}

u32 crc32(const std::byte* p, usize n) {
    u32 c = 0xFFFFFFFFu;
    for (usize i = 0; i < n; ++i) {
        c ^= static_cast<u32>(p[i]);
        for (int k = 0; k < 8; ++k) {
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
        }
    }
    return ~c;
}

void chunk(Bytes& png, const char* type, const Bytes& body) {
    putBe32(png, static_cast<u32>(body.size()));
    const usize start = png.size();
    for (int i = 0; i < 4; ++i) {
        png.push_back(static_cast<std::byte>(type[i]));
    }
    png.insert(png.end(), body.begin(), body.end());
    putBe32(png, crc32(png.data() + start, png.size() - start));
}

// 압축하지 않은 (stored) zlib 스트림
Bytes zlibStored(const Bytes& raw) {
    Bytes z;
    put(z, {0x78, 0x01});
    usize pos = 0;
    do {
        const usize n = std::min<usize>(raw.size() - pos, 65535);
        const bool last = pos + n == raw.size();
        put(z, {last ? 1 : 0});
        putLe16(z, static_cast<u32>(n));
        putLe16(z, static_cast<u32>(~n & 0xFFFF));
        z.insert(z.end(), raw.begin() + static_cast<std::ptrdiff_t>(pos), raw.begin() + static_cast<std::ptrdiff_t>(pos + n));
        pos += n;
    } while (pos < raw.size());
    u32 a = 1, b = 0;
    for (std::byte v : raw) {
        a = (a + static_cast<u32>(v)) % 65521u;
        b = (b + a) % 65521u;
    }
    putBe32(z, (b << 16) | a);
    return z;
}

Bytes makePng(u32 w, u32 h, int depth, int colorType, int interlace, const Bytes& raw,
              const std::vector<std::pair<const char*, Bytes>>& extra = {}) {
    Bytes png;
    put(png, {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A});
    Bytes ihdr;
    putBe32(ihdr, w);
    putBe32(ihdr, h);
    put(ihdr, {depth, colorType, 0, 0, interlace});
    chunk(png, "IHDR", ihdr);
    for (const auto& [type, body] : extra) {
        chunk(png, type, body);
    }
    chunk(png, "IDAT", zlibStored(raw));
    chunk(png, "IEND", {});
    return png;
}

Image decodeOk(const Bytes& bytes) {
    auto d = decodeImage(bytes);
    REQUIRE_MESSAGE(d.has_value(), (d ? std::string() : d.error().describe()));
    return std::move(*d);
}

void checkPixel(ConstImageView v, u32 x, u32 y, std::initializer_list<f64> expected) {
    const Pixel p = at(v, x, y);
    u32 i = 0;
    for (f64 e : expected) {
        CHECK_MESSAGE(p.values[i] == e, "pixel (" << x << "," << y << ") channel " << i << ": " << p.values[i]
                                                  << " != " << e);
        ++i;
    }
}

// BMP 파일 머리 (BITMAPINFOHEADER, 40 바이트)
Bytes makeBmp(i32 w, i32 h, int bpp, u32 compression, const Bytes& palette, const Bytes& pixels, u32 colorsUsed = 0) {
    Bytes b;
    const u32 offset = 14 + 40 + static_cast<u32>(palette.size());
    put(b, {'B', 'M'});
    putLe32(b, offset + static_cast<u32>(pixels.size()));
    putLe32(b, 0);
    putLe32(b, offset);
    putLe32(b, 40);
    putLe32(b, static_cast<u32>(w));
    putLe32(b, static_cast<u32>(h));
    putLe16(b, 1);
    putLe16(b, static_cast<u32>(bpp));
    putLe32(b, compression);
    putLe32(b, static_cast<u32>(pixels.size()));
    putLe32(b, 2835);
    putLe32(b, 2835);
    putLe32(b, colorsUsed);
    putLe32(b, 0);
    b.insert(b.end(), palette.begin(), palette.end());
    b.insert(b.end(), pixels.begin(), pixels.end());
    return b;
}

} // namespace

TEST_CASE("PNG variants: 8-bit palette decodes to RGB8, with tRNS to RGBA8") {
    Bytes plte;
    put(plte, {255, 0, 0, 0, 255, 0, 0, 0, 255});
    // 2x2, 각 행: 필터 0 + 인덱스 2 개
    Bytes raw;
    put(raw, {0, 0, 1, 0, 2, 1});
    {
        const Image img = decodeOk(makePng(2, 2, 8, 3, 0, raw, {{"PLTE", plte}}));
        CHECK(img.format() == PixelFormat::RGB8);
        checkPixel(img, 0, 0, {255, 0, 0});
        checkPixel(img, 1, 0, {0, 255, 0});
        checkPixel(img, 0, 1, {0, 0, 255});
        checkPixel(img, 1, 1, {0, 255, 0});
    }
    {
        Bytes trns;
        put(trns, {0, 128}); // 인덱스 2 는 tRNS 에 없으므로 불투명
        const Image img = decodeOk(makePng(2, 2, 8, 3, 0, raw, {{"PLTE", plte}, {"tRNS", trns}}));
        CHECK(img.format() == PixelFormat::RGBA8);
        CHECK(img.descriptor().alphaMode == AlphaMode::Straight);
        checkPixel(img, 0, 0, {255, 0, 0, 0});
        checkPixel(img, 1, 0, {0, 255, 0, 128});
        checkPixel(img, 0, 1, {0, 0, 255, 255});
    }
}

TEST_CASE("PNG variants: 1-bit palette") {
    Bytes plte;
    put(plte, {10, 20, 30, 200, 210, 220});
    Bytes raw;
    put(raw, {0, 0x60}); // 인덱스 0 1 1 0
    const Image img = decodeOk(makePng(4, 1, 1, 3, 0, raw, {{"PLTE", plte}}));
    REQUIRE(img.format() == PixelFormat::RGB8);
    checkPixel(img, 0, 0, {10, 20, 30});
    checkPixel(img, 1, 0, {200, 210, 220});
    checkPixel(img, 2, 0, {200, 210, 220});
    checkPixel(img, 3, 0, {10, 20, 30});
}

TEST_CASE("PNG variants: gray + alpha decodes to RGBA8 with replicated gray") {
    Bytes raw;
    put(raw, {0, 50, 255, 200, 7});
    const Image img = decodeOk(makePng(2, 1, 8, 4, 0, raw));
    REQUIRE(img.format() == PixelFormat::RGBA8);
    checkPixel(img, 0, 0, {50, 50, 50, 255});
    checkPixel(img, 1, 0, {200, 200, 200, 7});
}

TEST_CASE("PNG variants: 16-bit gray is read big-endian with full precision") {
    Bytes raw;
    put(raw, {0, 0x12, 0x34, 0xFF, 0xFE});
    const Image img = decodeOk(makePng(2, 1, 16, 0, 0, raw));
    REQUIRE(img.format() == PixelFormat::R16);
    checkPixel(img, 0, 0, {0x1234});
    checkPixel(img, 1, 0, {0xFFFE});
}

TEST_CASE("PNG variants: Adam7 interlaced RGB8 3x3") {
    auto value = [](u32 x, u32 y) {
        return std::array<int, 3>{static_cast<int>(x * 50 + y * 10), static_cast<int>(100 + x), static_cast<int>(200 + y)};
    };
    Bytes raw;
    auto row = [&](std::initializer_list<std::pair<u32, u32>> pixels) {
        put(raw, {0});
        for (auto [x, y] : pixels) {
            const auto v = value(x, y);
            put(raw, {v[0], v[1], v[2]});
        }
    };
    row({{0, 0}});                 // pass 1
    row({{2, 0}});                 // pass 4
    row({{0, 2}, {2, 2}});         // pass 5
    row({{1, 0}});                 // pass 6, 행 y=0
    row({{1, 2}});                 // pass 6, 행 y=2
    row({{0, 1}, {1, 1}, {2, 1}}); // pass 7
    const Image img = decodeOk(makePng(3, 3, 8, 2, 1, raw));
    REQUIRE(img.format() == PixelFormat::RGB8);
    for (u32 y = 0; y < 3; ++y) {
        for (u32 x = 0; x < 3; ++x) {
            const auto v = value(x, y);
            checkPixel(img, x, y, {static_cast<f64>(v[0]), static_cast<f64>(v[1]), static_cast<f64>(v[2])});
        }
    }
}

TEST_CASE("BMP variants: 8-bit color palette, bottom-up") {
    Bytes pal; // B G R 0
    put(pal, {0, 0, 255, 0, 0, 255, 0, 0, 255, 0, 0, 0});
    Bytes pix; // 3x2, 행 4 바이트 정렬, 아래 행부터
    put(pix, {2, 2, 2, 0, 0, 1, 2, 0});
    const Image img = decodeOk(makeBmp(3, 2, 8, 0, pal, pix, 3));
    REQUIRE(img.format() == PixelFormat::RGB8);
    checkPixel(img, 0, 0, {255, 0, 0});
    checkPixel(img, 1, 0, {0, 255, 0});
    checkPixel(img, 2, 0, {0, 0, 255});
    checkPixel(img, 0, 1, {0, 0, 255});
}

TEST_CASE("BMP variants: 4-bit gray palette decodes to R8") {
    Bytes pal;
    for (int i = 0; i < 16; ++i) {
        put(pal, {i * 17, i * 17, i * 17, 0});
    }
    Bytes pix;
    put(pix, {0x0F, 0x80, 0, 0}); // 인덱스 0 15 8 0, 1 행
    const Image img = decodeOk(makeBmp(3, 1, 4, 0, pal, pix));
    REQUIRE(img.format() == PixelFormat::R8);
    checkPixel(img, 0, 0, {0});
    checkPixel(img, 1, 0, {255});
    checkPixel(img, 2, 0, {136});
}

TEST_CASE("BMP variants: 1-bit monochrome") {
    Bytes pal;
    put(pal, {0, 0, 0, 0, 255, 255, 255, 0});
    Bytes pix;
    put(pix, {0xA0, 0, 0, 0}); // 1 0 1
    const Image img = decodeOk(makeBmp(3, 1, 1, 0, pal, pix));
    REQUIRE(img.format() == PixelFormat::R8);
    checkPixel(img, 0, 0, {255});
    checkPixel(img, 1, 0, {0});
    checkPixel(img, 2, 0, {255});
}

TEST_CASE("BMP variants: top-down 24-bit (negative height)") {
    Bytes pix; // 1x2, 행 4 바이트 (BGR + 1 패딩), 위 행부터
    put(pix, {1, 2, 3, 0, 4, 5, 6, 0});
    const Image img = decodeOk(makeBmp(1, -2, 24, 0, {}, pix));
    REQUIRE(img.format() == PixelFormat::RGB8);
    REQUIRE(img.height() == 2);
    checkPixel(img, 0, 0, {3, 2, 1});
    checkPixel(img, 0, 1, {6, 5, 4});
}

TEST_CASE("BMP variants: 32-bit BI_RGB with all-zero alpha byte is opaque") {
    Bytes pix;
    put(pix, {10, 20, 30, 0, 40, 50, 60, 0});
    const Image img = decodeOk(makeBmp(2, 1, 32, 0, {}, pix));
    REQUIRE(img.format() == PixelFormat::RGBA8);
    checkPixel(img, 0, 0, {30, 20, 10, 255});
    checkPixel(img, 1, 0, {60, 50, 40, 255});
}

TEST_CASE("JPEG: R8 is written as a 3-component file and decodes to gray RGB8") {
    auto src = Image::create({16, 16, PixelFormat::R8});
    REQUIRE(src.has_value());
    REQUIRE(fill(src->view(), px({120})).has_value());
    auto enc = encodeImage(*src, ImageFileFormat::JPEG);
    REQUIRE(enc.has_value());
    auto info = probeImage(*enc);
    REQUIRE(info.has_value());
    const Image back = decodeOk(*enc);
    // 현재 동작을 고정한다 (알려진 제한 — docs/Codecs.md)
    CHECK(info->fileChannels == 3);
    CHECK(back.format() == PixelFormat::RGB8);
    const Pixel p = at(back, 8, 8);
    CHECK(std::abs(p.values[0] - 120) <= 2);
    CHECK(p.values[0] == p.values[1]);
    CHECK(p.values[1] == p.values[2]);
}
