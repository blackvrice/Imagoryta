// 스레드 안전 시험: 같은 입력을 여러 스레드가 동시에 디코딩 · 인코딩 · 처리하고, 레지스트리를 동시에 조회 · 변경한다.
// (ThreadSanitizer 빌드에서 경쟁을 잡는 용도도 겸한다)
#include <atomic>
#include <thread>
#include <vector>

#include "TestUtil.hpp"

using namespace imagoryta;

#if !defined(IMAGORYTA_TESTS_NO_CODECS)
using namespace imgt_test;

TEST_CASE("Threads: concurrent decode, encode and processing give identical results") {
    Image img = makePattern(96, 64, PixelFormat::RGBA8, 21);
    auto png = encodeImage(img, ImageFileFormat::PNG);
    REQUIRE(png.has_value());
    EncodeOptions lossy;
    lossy.precision = PrecisionPolicy::AllowLossy;
    auto jpg = encodeImage(img, ImageFileFormat::JPEG, lossy);
    REQUIRE(jpg.has_value());
    auto jpgRef = decodeImage(*jpg);
    REQUIRE(jpgRef.has_value());

    constexpr int kThreads = 8;
    constexpr int kIterations = 20;
    std::atomic<int> failures{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&] {
            for (int i = 0; i < kIterations; ++i) {
                auto a = decodeImage(*png);
                if (!a || !pixelsEqual(*a, img)) {
                    ++failures;
                }
                auto b = decodeImage(*jpg);
                if (!b || !pixelsEqual(*b, *jpgRef)) {
                    ++failures;
                }
                auto e = encodeImage(img, ImageFileFormat::PNG);
                if (!e || *e != *png) {
                    ++failures;
                }
                auto r = resize(img, 31, 17);
                auto h = computeHistogram(img);
                if (!r || !h) {
                    ++failures;
                }
            }
        });
    }
    for (auto& th : threads) {
        th.join();
    }
    CHECK(failures.load() == 0);
}

TEST_CASE("Threads: registry lookups while another thread registers and unregisters") {
    auto reg = CodecRegistry::createWithBuiltinCodecs();
    auto png = reg->findByName("PNG");
    std::atomic<bool> stop{false};
    std::atomic<int> failures{0};
    std::thread writer([&] {
        for (int i = 0; i < 500; ++i) {
            (void)reg->unregisterCodec("PNG");
            (void)reg->registerCodec(png);
        }
        stop = true;
    });
    std::vector<std::thread> readers;
    for (int t = 0; t < 4; ++t) {
        readers.emplace_back([&] {
            while (!stop) {
                auto c = reg->findByFormat(ImageFileFormat::BMP);
                if (!c) {
                    ++failures;
                }
                auto p = reg->findByExtension("png"); // 있을 수도 없을 수도 있다 — 크래시만 없으면 된다
                if (p && p->name() != "PNG") {
                    ++failures;
                }
            }
        });
    }
    writer.join();
    for (auto& r : readers) {
        r.join();
    }
    CHECK(failures.load() == 0);
    CHECK(reg->findByName("PNG") != nullptr);
}
#endif // IMAGORYTA_TESTS_NO_CODECS
