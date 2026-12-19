// 결정적 코덱 퍼징: 유효한 PNG · JPEG · BMP 를 무작위로 변형해 디코더에 넣는다.
// 성공 조건: 크래시 · 예외 · 메모리 오류 없음 (ASan 빌드에서 함께 실행), 성공한 디코딩의 크기가 제한 안.
//   imagoryta_codec_fuzz [iterations] [seed]
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

#include <imagoryta/Imagoryta.hpp>

using namespace imagoryta;

namespace {

Image pattern(u32 w, u32 h, PixelFormat f) {
    auto img = Image::create({w, h, f});
    if (!img) {
        std::fprintf(stderr, "create failed\n");
        std::exit(2);
    }
    ImageView v = img->view();
    for (u32 y = 0; y < h; ++y) {
        std::byte* row = v.row(y);
        for (usize i = 0; i < v.rowBytes(); ++i) {
            row[i] = static_cast<std::byte>((i * 7 + y * 13) & 0xFF);
        }
    }
    return std::move(*img);
}

} // namespace

int main(int argc, char** argv) {
    const long iterations = argc > 1 ? std::strtol(argv[1], nullptr, 10) : 5000;
    const auto seed = static_cast<unsigned>(argc > 2 ? std::strtoul(argv[2], nullptr, 10) : 12345);
    std::mt19937 rng(seed);

    std::vector<std::vector<std::byte>> corpus;
    EncodeOptions lossy;
    lossy.precision = PrecisionPolicy::AllowLossy;
    for (PixelFormat f : {PixelFormat::R8, PixelFormat::RGB8, PixelFormat::RGBA8, PixelFormat::RGBA16, PixelFormat::R16}) {
        Image img = pattern(23, 17, f);
        for (ImageFileFormat ff : {ImageFileFormat::PNG, ImageFileFormat::JPEG, ImageFileFormat::BMP}) {
            auto bytes = encodeImage(img, ff, lossy);
            if (!bytes) {
                std::fprintf(stderr, "seed encode failed: %s\n", bytes.error().describe().c_str());
                return 2;
            }
            corpus.push_back(std::move(*bytes));
        }
    }

    DecodeOptions options;
    options.limits.maxWidth = 4096;
    options.limits.maxHeight = 4096;
    options.limits.maxPixels = 1u << 22;
    options.limits.maxImageBytes = 64u << 20;
    long decoded = 0;
    long rejected = 0;
    for (long i = 0; i < iterations; ++i) {
        std::vector<std::byte> data = corpus[rng() % corpus.size()];
        const int mutations = 1 + static_cast<int>(rng() % 8);
        for (int m = 0; m < mutations && !data.empty(); ++m) {
            switch (rng() % 4) {
            case 0: data[rng() % data.size()] = static_cast<std::byte>(rng() & 0xFF); break; // 바이트 교체
            case 1: data[rng() % data.size()] ^= static_cast<std::byte>(1u << (rng() % 8)); break; // 비트 반전
            case 2: data.resize(rng() % data.size()); break; // 잘라내기
            case 3: { // 헤더 영역 집중 변형
                const usize at = rng() % std::min<usize>(data.size(), 64);
                data[at] = static_cast<std::byte>(rng() & 0xFF);
                break;
            }
            }
        }
        auto info = probeImage(data, options.limits);
        auto img = decodeImage(data, options);
        if (img) {
            ++decoded;
            if (img->width() > options.limits.maxWidth || img->height() > options.limits.maxHeight) {
                std::fprintf(stderr, "iteration %ld: decoded image exceeds limits\n", i);
                return 1;
            }
            if (info && (info->width != img->width() || info->height != img->height())) {
                // 헤더 조회와 디코딩 결과 크기가 다르면 안 된다 (targetFormat 없음)
                std::fprintf(stderr, "iteration %ld: probe/decode size mismatch\n", i);
                return 1;
            }
        } else {
            ++rejected;
        }
    }
    std::printf("codec fuzz: %ld iterations (seed %u) — decoded %ld, rejected %ld, no crashes\n", iterations, seed,
                decoded, rejected);
    return 0;
}
