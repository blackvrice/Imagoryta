// 코덱 왕복 · 헤더 조회 · 잘못된 입력 · 제한 · 정밀도 정책 · 레지스트리 · 파일 시험
#include <cstring>
#include <fstream>
#include <vector>

#include "TestUtil.hpp"

using namespace imagoryta;
using namespace imgt_test;

namespace {

std::vector<std::byte> encodeOk(ConstImageView v, ImageFileFormat f, const EncodeOptions& o = {}) {
    auto e = encodeImage(v, f, o);
    REQUIRE_MESSAGE(e.has_value(), (e ? std::string() : e.error().describe()));
    return std::move(*e);
}

Image decodeOk(std::span<const std::byte> bytes, const DecodeOptions& o = {}) {
    auto d = decodeImage(bytes, o);
    REQUIRE_MESSAGE(d.has_value(), (d ? std::string() : d.error().describe()));
    return std::move(*d);
}

} // namespace

TEST_CASE("PNG: lossless round trip for every 8/16-bit format") {
    for (PixelFormat f : {PixelFormat::R8, PixelFormat::RGB8, PixelFormat::RGBA8, PixelFormat::R16, PixelFormat::RGB16,
                          PixelFormat::RGBA16}) {
        CAPTURE(pixelFormatName(f));
        Image img = makePattern(37, 23, f, 11);
        auto bytes = encodeOk(img, ImageFileFormat::PNG);
        CHECK(detectImageFileFormat(bytes) == ImageFileFormat::PNG);
        auto info = probeImage(bytes);
        REQUIRE(info.has_value());
        CHECK(info->width == 37);
        CHECK(info->height == 23);
        CHECK(info->decodedFormat == f);
        Image back = decodeOk(bytes);
        CHECK(back.format() == f);
        CHECK(pixelsEqual(img, back));
    }
}

TEST_CASE("PNG: BGRA8 is stored losslessly as RGBA") {
    Image img = makePattern(9, 4, PixelFormat::BGRA8);
    auto back = decodeOk(encodeOk(img, ImageFileFormat::PNG));
    CHECK(back.format() == PixelFormat::RGBA8);
    auto asBgra = convertFormat(back, PixelFormat::BGRA8);
    REQUIRE(asBgra.has_value());
    CHECK(pixelsEqual(img, *asBgra));
}

TEST_CASE("PNG: 16-bit precision is kept exactly (all 65536 values)") {
    auto img = Image::create({256, 256, PixelFormat::R16});
    REQUIRE(img.has_value());
    for (u32 y = 0; y < 256; ++y) {
        for (u32 x = 0; x < 256; ++x) {
            REQUIRE(writePixel(*img, x, y, px({static_cast<f64>(y * 256 + x)})).has_value());
        }
    }
    Image back = decodeOk(encodeOk(*img, ImageFileFormat::PNG));
    CHECK(pixelsEqual(*img, back));
}

TEST_CASE("PNG: 12-bit camera data round trips through sBIT") {
    auto img = Image::create({64, 3, PixelFormat::R16});
    REQUIRE(img.has_value());
    REQUIRE(img->setSignificantBits(12).has_value());
    for (u32 y = 0; y < 3; ++y) {
        for (u32 x = 0; x < 64; ++x) {
            REQUIRE(writePixel(*img, x, y, px({static_cast<f64>((x * 64 + y * 1365) % 4096)})).has_value());
        }
    }
    auto bytes = encodeOk(*img, ImageFileFormat::PNG);
    auto info = probeImage(bytes);
    REQUIRE(info.has_value());
    CHECK(info->significantBits == 12);
    // 기본: 파일 값 (전체 범위로 늘린 값)
    Image full = decodeOk(bytes);
    CHECK(full.descriptor().significantBits == 0);
    CHECK(at(full, 63, 0).values[0] == std::round(((63 * 64) % 4096) * 65535.0 / 4095.0));
    // 복원: 원래 12비트 값 그대로
    DecodeOptions o;
    o.restoreSignificantBits = true;
    Image restored = decodeOk(bytes, o);
    CHECK(restored.descriptor().significantBits == 12);
    CHECK(pixelsEqual(*img, restored));
}

TEST_CASE("PNG: sRGB tag round trips; R32F needs explicit lossy policy") {
    Image img = makePattern(4, 4, PixelFormat::RGB8);
    img.setColorSpace(ColorSpace::SRGB);
    Image back = decodeOk(encodeOk(img, ImageFileFormat::PNG));
    CHECK(back.descriptor().colorSpace == ColorSpace::SRGB);

    Image f = makePattern(4, 4, PixelFormat::R32F);
    auto rejected = encodeImage(f, ImageFileFormat::PNG);
    REQUIRE_FALSE(rejected.has_value());
    CHECK(rejected.error().code == ErrorCode::Unsupported);
    EncodeOptions lossy;
    lossy.precision = PrecisionPolicy::AllowLossy;
    Image as16 = decodeOk(encodeOk(f, ImageFileFormat::PNG, lossy));
    CHECK(as16.format() == PixelFormat::R16);
    auto f2 = convertFormat(as16, PixelFormat::R32F);
    REQUIRE(f2.has_value());
    auto diff = compareImages(f, *f2);
    REQUIRE(diff.has_value());
    CHECK(diff->maxAbsDifference <= 0.5 / 65535.0 + 1e-7);
}

TEST_CASE("PNG: decodes images with row padding / ROI views") {
    Image big = makePattern(40, 30, PixelFormat::RGBA8, 5, 64);
    auto roi = big.view().subView({7, 5, 13, 11});
    REQUIRE(roi.has_value());
    Image back = decodeOk(encodeOk(*roi, ImageFileFormat::PNG));
    CHECK(pixelsEqual(*roi, back));
}

TEST_CASE("BMP: lossless round trip for R8, RGB8, RGBA8, BGRA8") {
    for (PixelFormat f : {PixelFormat::R8, PixelFormat::RGB8, PixelFormat::RGBA8, PixelFormat::BGRA8}) {
        CAPTURE(pixelFormatName(f));
        Image img = makePattern(13, 7, f, 3); // 홀수 너비 → 행 패딩
        auto bytes = encodeOk(img, ImageFileFormat::BMP);
        CHECK(detectImageFileFormat(bytes) == ImageFileFormat::BMP);
        Image back = decodeOk(bytes);
        const PixelFormat expected = f == PixelFormat::BGRA8 ? PixelFormat::RGBA8 : f;
        REQUIRE(back.format() == expected);
        auto cmp = convertFormat(back, f);
        REQUIRE(cmp.has_value());
        CHECK(pixelsEqual(img, *cmp));
    }
}

TEST_CASE("BMP: 16-bit input needs explicit lossy policy") {
    Image img = makePattern(4, 4, PixelFormat::RGB16);
    CHECK(encodeImage(img, ImageFileFormat::BMP).error().code == ErrorCode::Unsupported);
    EncodeOptions lossy;
    lossy.precision = PrecisionPolicy::AllowLossy;
    Image back = decodeOk(encodeOk(img, ImageFileFormat::BMP, lossy));
    auto expected = convertFormat(img, PixelFormat::RGB8);
    REQUIRE(expected.has_value());
    CHECK(pixelsEqual(*expected, back));
}

TEST_CASE("JPEG: lossy round trip within tolerance") {
    // 부드러운 그라디언트 (JPEG 에 적합)
    auto img = Image::create({64, 48, PixelFormat::RGB8});
    REQUIRE(img.has_value());
    for (u32 y = 0; y < 48; ++y) {
        for (u32 x = 0; x < 64; ++x) {
            REQUIRE(writePixel(*img, x, y, px({x * 4.0, y * 5.0, 128.0})).has_value());
        }
    }
    EncodeOptions o;
    o.jpegQuality = 95;
    auto bytes = encodeOk(*img, ImageFileFormat::JPEG, o);
    CHECK(detectImageFileFormat(bytes) == ImageFileFormat::JPEG);
    auto info = probeImage(bytes);
    REQUIRE(info.has_value());
    CHECK(info->width == 64);
    CHECK(info->decodedFormat == PixelFormat::RGB8);
    Image back = decodeOk(bytes);
    auto diff = compareImages(*img, back);
    REQUIRE(diff.has_value());
    CHECK(diff->meanAbsDifference < 2.0);
    CHECK(diff->maxAbsDifference < 24.0);
    o.jpegQuality = 0;
    CHECK(encodeImage(*img, ImageFileFormat::JPEG, o).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("JPEG: alpha and 16-bit require explicit lossy policy") {
    Image rgba = makePattern(8, 8, PixelFormat::RGBA8);
    auto rejected = encodeImage(rgba, ImageFileFormat::JPEG);
    REQUIRE_FALSE(rejected.has_value());
    CHECK(rejected.error().code == ErrorCode::Unsupported);
    Image wide = makePattern(8, 8, PixelFormat::RGB16);
    CHECK(encodeImage(wide, ImageFileFormat::JPEG).error().code == ErrorCode::Unsupported);
    EncodeOptions lossy;
    lossy.precision = PrecisionPolicy::AllowLossy;
    Image back = decodeOk(encodeOk(rgba, ImageFileFormat::JPEG, lossy));
    CHECK(back.format() == PixelFormat::RGB8);
}

TEST_CASE("Decode: targetFormat converts after decoding") {
    Image img = makePattern(5, 5, PixelFormat::RGB8);
    DecodeOptions o;
    o.targetFormat = PixelFormat::RGBA16;
    Image back = decodeOk(encodeOk(img, ImageFileFormat::PNG), o);
    CHECK(back.format() == PixelFormat::RGBA16);
}

TEST_CASE("Decode: rejects empty, unknown, truncated and corrupt data") {
    CHECK(decodeImage({}).error().code == ErrorCode::InvalidArgument);
    const std::byte junk[16] = {};
    CHECK(decodeImage(junk).error().code == ErrorCode::Unsupported);
    Image img = makePattern(16, 16, PixelFormat::RGB8);
    for (ImageFileFormat f : {ImageFileFormat::PNG, ImageFileFormat::BMP, ImageFileFormat::JPEG}) {
        CAPTURE(imageFileFormatName(f));
        auto bytes = encodeOk(img, f);
        // 잘린 데이터
        for (usize cut : {usize{4}, usize{20}, bytes.size() / 2, bytes.size() - 1}) {
            auto r = decodeImage(std::span(bytes).first(cut));
            if (cut <= 20) {
                CHECK_FALSE(r.has_value());
            }
            // 뒤쪽이 잘린 경우 디코더가 부분 결과를 낼 수 있다 (JPEG · PNG IEND) — 결과가 있으면 크기는 헤더와 같아야 한다
            if (r) {
                CHECK(r->width() == 16);
            }
        }
    }
}

TEST_CASE("Decode: header limits are enforced before decoding") {
    Image img = makePattern(64, 32, PixelFormat::RGBA8);
    for (ImageFileFormat f : {ImageFileFormat::PNG, ImageFileFormat::BMP, ImageFileFormat::JPEG}) {
        CAPTURE(imageFileFormatName(f));
        EncodeOptions eo;
        eo.precision = PrecisionPolicy::AllowLossy;
        auto bytes = encodeOk(img, f, eo);
        DecodeOptions o;
        o.limits.maxWidth = 63;
        CHECK(decodeImage(bytes, o).error().code == ErrorCode::OutOfRange);
        o.limits = {};
        o.limits.maxPixels = 64 * 32 - 1;
        CHECK(decodeImage(bytes, o).error().code == ErrorCode::OutOfRange);
        o.limits = {};
        o.limits.maxImageBytes = 100;
        CHECK(decodeImage(bytes, o).error().code == ErrorCode::OutOfRange);
        o.limits = {};
        o.limits.maxEncodedBytes = bytes.size() - 1;
        CHECK(decodeImage(bytes, o).error().code == ErrorCode::OutOfRange);
    }
}

TEST_CASE("Decode: forged PNG header with huge dimensions is rejected without allocation") {
    Image img = makePattern(4, 4, PixelFormat::R8);
    auto bytes = encodeOk(img, ImageFileFormat::PNG);
    // IHDR 의 너비 · 높이를 0x7FFFFFFF 로 바꾼다 (CRC 는 검사하지 않으므로 헤더 검사만으로 막아야 한다)
    for (int i = 0; i < 4; ++i) {
        bytes[16 + i] = std::byte{static_cast<unsigned char>(i == 0 ? 0x7F : 0xFF)};
        bytes[20 + i] = std::byte{static_cast<unsigned char>(i == 0 ? 0x7F : 0xFF)};
    }
    FailingResource noAlloc(0);
    DecodeOptions o;
    o.allocator = &noAlloc;
    auto r = decodeImage(bytes, o);
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().code == ErrorCode::OutOfRange);
    CHECK(noAlloc.allocations == 0);
}

TEST_CASE("Decode: unsupported JPEG and BMP variants report Unsupported") {
    // SOF3 (lossless JPEG)
    const unsigned char sof3[] = {0xFF, 0xD8, 0xFF, 0xC3, 0x00, 0x0B, 0x08, 0x00, 0x10, 0x00, 0x10, 0x01, 0x01, 0x11, 0x00};
    auto r = probeImage(std::as_bytes(std::span(sof3)));
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().code == ErrorCode::Unsupported);
    // 12-bit JPEG
    unsigned char p12[sizeof(sof3)];
    std::memcpy(p12, sof3, sizeof(sof3));
    p12[3] = 0xC1;
    p12[6] = 12;
    CHECK(probeImage(std::as_bytes(std::span(p12))).error().code == ErrorCode::Unsupported);
    // RLE8 BMP
    Image img = makePattern(4, 4, PixelFormat::R8);
    auto bmp = encodeOk(img, ImageFileFormat::BMP);
    bmp[30] = std::byte{1};
    CHECK(probeImage(bmp).error().code == ErrorCode::Unsupported);
}

TEST_CASE("Registry: register, find, unregister and custom codecs") {
    auto reg = CodecRegistry::createWithBuiltinCodecs();
    CHECK(reg->codecs().size() == 3);
    CHECK(reg->findByExtension("photo.JPEG")->fileFormat() == ImageFileFormat::JPEG);
    CHECK(reg->findByExtension(".png")->name() == "PNG");
    CHECK(reg->findByExtension("bmp")->canEncode());
    CHECK(reg->findByExtension("tiff") == nullptr);
    CHECK(reg->findByFormat(ImageFileFormat::BMP)->name() == "BMP");
    CHECK(reg->registerCodec(reg->findByName("PNG")).error().code == ErrorCode::AlreadyExists);
    CHECK(reg->registerCodec(nullptr).error().code == ErrorCode::InvalidArgument);
    REQUIRE(reg->unregisterCodec("PNG").has_value());
    CHECK(reg->findByFormat(ImageFileFormat::PNG) == nullptr);
    CHECK(reg->unregisterCodec("PNG").error().code == ErrorCode::NotFound);

    // 사용자 코덱: 같은 형식을 덮어 먼저 선택된다
    struct FakeCodec final : ImageCodec {
        ImageFileFormat fileFormat() const noexcept override { return ImageFileFormat::BMP; }
        std::string_view name() const noexcept override { return "FakeBMP"; }
        std::span<const std::string_view> extensions() const noexcept override {
            static constexpr std::string_view e[] = {"bmp"};
            return e;
        }
        bool canDecode() const noexcept override { return false; }
        bool canEncode() const noexcept override { return false; }
        bool matches(std::span<const std::byte>) const noexcept override { return false; }
        bool canEncodeLosslessly(PixelFormat) const noexcept override { return false; }
        Result<ImageInfo> probe(std::span<const std::byte>, const ImageLimits&) const override {
            return makeError(ErrorCode::Unsupported, "fake");
        }
        Result<Image> decode(std::span<const std::byte>, const DecodeOptions&) const override {
            return makeError(ErrorCode::Unsupported, "fake");
        }
        Result<std::vector<std::byte>> encode(ConstImageView, const EncodeOptions&) const override {
            return makeError(ErrorCode::Unsupported, "fake");
        }
    };
    REQUIRE(reg->registerCodec(std::make_shared<FakeCodec>()).has_value());
    CHECK(reg->findByExtension("x.bmp")->name() == "FakeBMP");
    CHECK(reg->findByName("BMP") != nullptr);
}

TEST_CASE("File IO: save and load by extension, atomic replace, errors") {
    const auto dir = tempDir();
    Image img = makePattern(10, 6, PixelFormat::RGBA8);
    for (const char* name : {"t.png", "t.bmp"}) {
        const auto path = dir / name;
        REQUIRE(saveImage(path, img).has_value());
        auto loaded = loadImage(path);
        REQUIRE(loaded.has_value());
        CHECK(pixelsEqual(img, *loaded));
        auto info = probeImageFile(path);
        REQUIRE(info.has_value());
        CHECK(info->width == 10);
    }
    // 덮어쓰기
    Image other = makePattern(3, 3, PixelFormat::R8);
    REQUIRE(saveImage(dir / "t.png", other).has_value());
    auto reloaded = loadImage(dir / "t.png");
    REQUIRE(reloaded.has_value());
    CHECK(reloaded->width() == 3);
    // 확장자로 형식을 정할 수 없음
    CHECK(saveImage(dir / "t.xyz", img).error().code == ErrorCode::Unsupported);
    // 명시적 형식은 확장자보다 우선
    REQUIRE(saveImage(dir / "t.xyz", img, {}, ImageFileFormat::PNG).has_value());
    auto byContent = loadImage(dir / "t.xyz"); // 읽기는 내용으로 판별
    REQUIRE(byContent.has_value());
    // 없는 파일
    auto missing = loadImage(dir / "does_not_exist.png");
    REQUIRE_FALSE(missing.has_value());
    CHECK(missing.error().code == ErrorCode::NotFound);
    // 파일 크기 제한
    DecodeOptions o;
    o.limits.maxEncodedBytes = 10;
    CHECK(loadImage(dir / "t.bmp", o).error().code == ErrorCode::OutOfRange);
}

TEST_CASE("File IO: unicode path") {
    const auto path = tempDir() / std::filesystem::path(u8"이미지_테스트.png");
    Image img = makePattern(3, 2, PixelFormat::RGB8);
    REQUIRE(saveImage(path, img).has_value());
    auto loaded = loadImage(path);
    REQUIRE(loaded.has_value());
    CHECK(pixelsEqual(img, *loaded));
}
