// Image Core · Pixel Format · ImageView · 외부 메모리 · 할당자 시험
#include <cstring>
#include <vector>

#include "TestUtil.hpp"

using namespace imagoryta;
using namespace imgt_test;

TEST_CASE("PixelFormat: info table matches the 0.1.0 formats") {
    const auto& rgba8 = pixelFormatInfo(PixelFormat::RGBA8);
    CHECK(rgba8.channelCount == 4);
    CHECK(rgba8.bytesPerPixel == 4);
    CHECK(rgba8.bitsPerPixel == 32);
    CHECK(rgba8.hasAlpha);
    CHECK(rgba8.alphaIndex == 3);
    CHECK(rgba8.normalized);
    const auto& bgra = pixelFormatInfo(PixelFormat::BGRA8);
    CHECK(bgra.channels[0] == Channel::B);
    CHECK(bgra.channels[2] == Channel::R);
    const auto& rgb16 = pixelFormatInfo(PixelFormat::RGB16);
    CHECK(rgb16.bytesPerPixel == 6);
    CHECK(rgb16.bitsPerChannel == 16);
    CHECK(rgb16.componentType == ComponentType::UNorm16);
    const auto& r32f = pixelFormatInfo(PixelFormat::R32F);
    CHECK(r32f.isFloat);
    CHECK_FALSE(r32f.normalized);
    CHECK(r32f.bytesPerPixel == 4);
    CHECK(pixelFormatInfo(static_cast<PixelFormat>(999)).format == PixelFormat::Unknown);
    CHECK(parsePixelFormat("rgba16") == PixelFormat::RGBA16);
    CHECK_FALSE(parsePixelFormat("YUV420").has_value());
    CHECK(findPixelFormat(3, ComponentType::UNorm16) == PixelFormat::RGB16);
    CHECK(findPixelFormat(4, ComponentType::UNorm8) == PixelFormat::RGBA8);
    CHECK_FALSE(findPixelFormat(2, ComponentType::UNorm8).has_value());
}

TEST_CASE("ImageDescriptor: validation rejects bad input") {
    CHECK_FALSE(validateDescriptor({0, 10, PixelFormat::R8}).has_value());
    CHECK_FALSE(validateDescriptor({10, 10, PixelFormat::Unknown}).has_value());
    CHECK_FALSE(validateDescriptor({10, 10, static_cast<PixelFormat>(77)}).has_value());
    ImageDescriptor sig{10, 10, PixelFormat::R16};
    sig.significantBits = 17;
    CHECK_FALSE(validateDescriptor(sig).has_value());
    sig.significantBits = 12;
    CHECK(validateDescriptor(sig).has_value());
    ImageDescriptor fsig{10, 10, PixelFormat::R32F};
    fsig.significantBits = 12;
    CHECK_FALSE(validateDescriptor(fsig).has_value());
    // 제한
    ImageLimits small;
    small.maxWidth = 100;
    CHECK(validateDescriptor({101, 1, PixelFormat::R8}, small).error().code == ErrorCode::OutOfRange);
    small = {};
    small.maxPixels = 99;
    CHECK(validateDescriptor({10, 10, PixelFormat::R8}, small).error().code == ErrorCode::OutOfRange);
}

TEST_CASE("ImageDescriptor: size computation detects overflow for very large images") {
    ImageDescriptor huge{0xFFFFFFFFu, 0xFFFFFFFFu, PixelFormat::RGBA16};
    const ImageLimits unlimited{u32(-1), u32(-1), u64(-1), u64(-1), u64(-1)};
    auto r = validateDescriptor(huge, unlimited);
    if constexpr (sizeof(usize) == 8) {
        // 4G × 4G × 8 바이트는 64비트에서도 넘친다
        REQUIRE_FALSE(r.has_value());
        CHECK(r.error().code == ErrorCode::OutOfRange);
    }
    auto rb = requiredBufferBytes({4, 3, PixelFormat::RGB8}, 16);
    REQUIRE(rb.has_value());
    CHECK(*rb == 2 * 16 + 12);
    CHECK_FALSE(requiredBufferBytes({4, 3, PixelFormat::RGB8}, 11).has_value()); // stride < row
    CHECK(Image::create(huge).error().code == ErrorCode::OutOfRange);
}

TEST_CASE("Image: create zero-initializes and reports memory usage") {
    auto img = Image::create({5, 3, PixelFormat::RGB8});
    REQUIRE(img.has_value());
    CHECK(img->width() == 5);
    CHECK(img->height() == 3);
    CHECK(img->rowStride() == 15);
    CHECK(img->sizeBytes() == 45);
    CHECK(reinterpret_cast<std::uintptr_t>(img->data()) % Image::kBaseAlignment == 0);
    for (usize i = 0; i < img->sizeBytes(); ++i) {
        CHECK(img->data()[i] == std::byte{0});
    }
}

TEST_CASE("Image: row alignment pads rows") {
    ImageCreateOptions o;
    o.rowAlignment = 64;
    auto img = Image::create({5, 3, PixelFormat::RGB8}, o);
    REQUIRE(img.has_value());
    CHECK(img->rowStride() == 64);
    CHECK(img->view().rowBytes() == 15);
    CHECK_FALSE(img->view().isContiguous());
    o.rowAlignment = 3;
    CHECK(Image::create({5, 3, PixelFormat::RGB8}, o).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("Image: move transfers ownership and copy is explicit") {
    Image a = makePattern(7, 5, PixelFormat::RGBA8);
    const std::byte* data = a.data();
    Image b = std::move(a);
    CHECK(a.empty()); // NOLINT(bugprone-use-after-move)
    CHECK(b.data() == data);
    Image c;
    c = std::move(b);
    CHECK(c.data() == data);
    auto d = c.clone();
    REQUIRE(d.has_value());
    CHECK(d->data() != c.data());
    CHECK(pixelsEqual(*d, c));
    CHECK(d->rowStride() == c.rowStride());
    c.reset();
    CHECK(c.empty());
    CHECK(c.clone().error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("Image: clone keeps padded row stride") {
    Image a = makePattern(5, 4, PixelFormat::RGB8, 3, 32);
    auto b = a.clone();
    REQUIRE(b.has_value());
    CHECK(b->rowStride() == 32);
    CHECK(pixelsEqual(a, *b));
}

TEST_CASE("Image: custom allocator is used and allocation failure is reported") {
    FailingResource ok(1);
    {
        ImageCreateOptions o;
        o.allocator = &ok;
        auto img = Image::create({8, 8, PixelFormat::R8}, o);
        REQUIRE(img.has_value());
        CHECK(img->allocator() == &ok);
        CHECK(ok.allocations == 1);
    }
    CHECK(ok.deallocations == 1);

    FailingResource failing(0);
    ImageCreateOptions o;
    o.allocator = &failing;
    auto img = Image::create({8, 8, PixelFormat::R8}, o);
    REQUIRE_FALSE(img.has_value());
    CHECK(img.error().code == ErrorCode::OutOfMemory);
    CHECK(failing.deallocations == 0);
    // 변환 함수도 할당 실패를 오류로 돌려준다
    Image src = makePattern(4, 4, PixelFormat::RGB8);
    auto conv = convertFormat(src, PixelFormat::RGBA8, {}, o);
    REQUIRE_FALSE(conv.has_value());
    CHECK(conv.error().code == ErrorCode::OutOfMemory);
}

TEST_CASE("ImageView: wraps external memory without copying") {
    // 카메라 버퍼처럼 행 끝에 패딩이 있는 16비트 데이터
    const u32 w = 3;
    const u32 h = 2;
    const usize stride = 10; // 3 × 2 바이트 + 4 패딩
    std::vector<std::byte> buffer(stride * h, std::byte{0xEE});
    auto view = ImageView::wrap(buffer.data(), buffer.size(), {w, h, PixelFormat::R16}, stride);
    REQUIRE(view.has_value());
    CHECK(view->data() == buffer.data());
    CHECK(view->rowStride() == stride);
    REQUIRE(writePixel(*view, 2, 1, px({4095})).has_value());
    u16 v = 0;
    std::memcpy(&v, buffer.data() + stride + 4, 2);
    CHECK(v == 4095);
    CHECK(buffer[stride + 6] == std::byte{0xEE}); // 패딩은 건드리지 않는다
    CHECK(clear(*view).has_value());
    CHECK(buffer[6] == std::byte{0xEE});
}

TEST_CASE("ImageView: wrap validates buffer size, stride and pointer") {
    std::vector<std::byte> buffer(100);
    // 마지막 행은 패딩이 없어도 된다: (h-1)·stride + row
    CHECK(ImageView::wrap(buffer.data(), 2 * 40 + 30, {10, 3, PixelFormat::RGB8}, 40).has_value());
    CHECK(ImageView::wrap(buffer.data(), 2 * 40 + 29, {10, 3, PixelFormat::RGB8}, 40).error().code == ErrorCode::OutOfRange);
    CHECK(ImageView::wrap(buffer.data(), 100, {10, 3, PixelFormat::RGB8}, 20).error().code == ErrorCode::InvalidArgument);
    CHECK(ImageView::wrap(nullptr, 100, {1, 1, PixelFormat::R8}).error().code == ErrorCode::InvalidArgument);
    CHECK_FALSE(ConstImageView::wrap(buffer.data(), 100, {0, 1, PixelFormat::R8}).has_value());
}

TEST_CASE("ImageView: unaligned external memory works") {
    std::vector<std::byte> buffer(1 + 4 * 4 * 2);
    auto view = ImageView::wrap(buffer.data() + 1, buffer.size() - 1, {4, 4, PixelFormat::R16});
    REQUIRE(view.has_value());
    REQUIRE(fill(*view, px({1234})).has_value());
    auto stats = computeStatistics(*view);
    REQUIRE(stats.has_value());
    CHECK(stats->channels[0].mean == doctest::Approx(1234));
    auto copy = Image::copyFrom(*view);
    REQUIRE(copy.has_value());
    CHECK(pixelsEqual(*copy, *view));
}

TEST_CASE("ImageView: subView is a non-contiguous ROI on the same memory") {
    Image img = makePattern(10, 8, PixelFormat::RGBA8);
    auto roi = img.view().subView({2, 3, 4, 2});
    REQUIRE(roi.has_value());
    CHECK(roi->width() == 4);
    CHECK(roi->height() == 2);
    CHECK(roi->rowStride() == img.rowStride());
    CHECK_FALSE(roi->isContiguous());
    CHECK(roi->data() == img.data() + 3 * img.rowStride() + 2 * 4);
    Pixel p = at(img, 3, 4);
    Pixel q = at(*roi, 1, 1);
    CHECK(p.values == q.values);
    // 쓰기는 원본에 반영되고 ROI 밖은 그대로다
    const Pixel outside = at(img, 6, 4);
    REQUIRE(fill(*roi, px({1, 2, 3, 4})).has_value());
    CHECK(at(img, 5, 4).values[3] == 4);
    CHECK(at(img, 2, 3).values[0] == 1);
    CHECK(at(img, 6, 4).values == outside.values);
    // 범위 밖 · 넓이 0
    CHECK(img.view().subView({8, 0, 3, 1}).error().code == ErrorCode::OutOfRange);
    CHECK_FALSE(img.view().subView({0, 0, 0, 1}).has_value());
    // 중첩 subView
    auto inner = roi->subView({1, 1, 2, 1});
    REQUIRE(inner.has_value());
    CHECK(inner->data() == img.data() + 4 * img.rowStride() + 3 * 4);
}

TEST_CASE("ImageView: const view converts from mutable and keeps tags") {
    Image img = makePattern(3, 3, PixelFormat::RGB8);
    ConstImageView cv = img.view();
    CHECK(cv.data() == img.data());
    ConstImageView tagged = cv.withColorSpace(ColorSpace::SRGB);
    CHECK(tagged.descriptor().colorSpace == ColorSpace::SRGB);
    CHECK(cv.descriptor().colorSpace == ColorSpace::Unspecified);
    CHECK_FALSE(cv.withSignificantBits(9).has_value());
    CHECK(cv.withSignificantBits(6).has_value());
}

TEST_CASE("Pixel access: read/write round trip, clamping and bounds") {
    auto img = Image::create({2, 2, PixelFormat::RGBA16});
    REQUIRE(img.has_value());
    REQUIRE(writePixel(*img, 1, 1, px({-5, 70000, 1000.4, 1000.6})).has_value());
    Pixel p = at(*img, 1, 1);
    CHECK(p.values[0] == 0);
    CHECK(p.values[1] == 65535);
    CHECK(p.values[2] == 1000);
    CHECK(p.values[3] == 1001);
    CHECK(writePixel(*img, 2, 0, px({0, 0, 0, 0})).error().code == ErrorCode::OutOfRange);
    CHECK(writePixel(*img, 0, 0, px({0, 0, 0})).error().code == ErrorCode::InvalidArgument);
    CHECK(readPixel(ConstImageView{}, 0, 0).error().code == ErrorCode::InvalidArgument);
    auto f = Image::create({1, 1, PixelFormat::R32F});
    REQUIRE(f.has_value());
    REQUIRE(writePixel(*f, 0, 0, px({-2.5})).has_value());
    CHECK(at(*f, 0, 0).values[0] == -2.5);
}

TEST_CASE("Pixel access: 1x1 and odd-sized images") {
    for (PixelFormat fmt : {PixelFormat::R8, PixelFormat::RGB8, PixelFormat::RGBA8, PixelFormat::BGRA8, PixelFormat::R16,
                            PixelFormat::RGB16, PixelFormat::RGBA16, PixelFormat::R32F}) {
        CAPTURE(pixelFormatName(fmt));
        Image one = makePattern(1, 1, fmt);
        auto c = Image::copyFrom(one);
        REQUIRE(c.has_value());
        CHECK(pixelsEqual(one, *c));
        Image odd = makePattern(13, 7, fmt, 5);
        auto c2 = Image::copyFrom(odd);
        REQUIRE(c2.has_value());
        CHECK(pixelsEqual(odd, *c2));
    }
}

TEST_CASE("Pixel access: fill, copy, compare") {
    Image a = makePattern(6, 4, PixelFormat::RGB8);
    auto b = Image::create(a.descriptor());
    REQUIRE(b.has_value());
    REQUIRE(copyPixels(a, *b).has_value());
    CHECK(pixelsEqual(a, *b));
    REQUIRE(writePixel(*b, 5, 3, px({0, 0, 0})).has_value());
    REQUIRE(writePixel(a, 5, 3, px({10, 0, 3})).has_value());
    CHECK_FALSE(pixelsEqual(a, *b));
    auto diff = compareImages(a, *b);
    REQUIRE(diff.has_value());
    CHECK(diff->differingSamples == 2);
    CHECK(diff->maxAbsDifference == 10);
    CHECK(diff->sampleCount == 72);
    auto other = Image::create({6, 4, PixelFormat::RGBA8});
    REQUIRE(other.has_value());
    CHECK_FALSE(pixelsEqual(a, *other));
    CHECK(copyPixels(a, *other).error().code == ErrorCode::InvalidArgument);
    REQUIRE(fill(*b, px({9, 8, 7})).has_value());
    CHECK(at(*b, 3, 2).values[1] == 8);
}

TEST_CASE("Pixel access: validatePixelValues checks significant bits and finiteness") {
    auto img = Image::create({4, 1, PixelFormat::R16});
    REQUIRE(img.has_value());
    REQUIRE(img->setSignificantBits(12).has_value());
    REQUIRE(writePixel(*img, 0, 0, px({4095})).has_value());
    CHECK(validatePixelValues(*img).has_value());
    REQUIRE(writePixel(*img, 3, 0, px({4096})).has_value());
    CHECK(validatePixelValues(*img).error().code == ErrorCode::ValidationFailed);
    auto f = Image::create({2, 1, PixelFormat::R32F});
    REQUIRE(f.has_value());
    CHECK(validatePixelValues(*f).has_value());
    REQUIRE(writePixel(*f, 1, 0, px({std::numeric_limits<f64>::infinity()})).has_value());
    CHECK(validatePixelValues(*f).error().code == ErrorCode::ValidationFailed);
}

TEST_CASE("Version: library and header versions agree") {
    CHECK(libraryVersionString() == IMAGORYTA_VERSION_STRING);
    CHECK(libraryVersion().major == IMAGORYTA_VERSION_MAJOR);
    CHECK(libraryVersion().minor == IMAGORYTA_VERSION_MINOR);
    CHECK(cAbiVersion() == IMAGORYTA_C_ABI_VERSION);
}
