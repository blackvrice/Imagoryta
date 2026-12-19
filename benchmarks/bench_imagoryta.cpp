// Imagoryta 기본 벤치마크 (Scalar CPU 단일 스레드 — 0.1.0 에 구현된 유일한 백엔드).
//
//   imagoryta_bench [--quick] [--filter <substring>] [--json <file>] [--markdown <file>]
//
// 측정: 워밍업 1회 뒤 최소 3회 · 최소 0.3초 (최대 50회) 반복, 중앙값 시간을 쓴다.
// 처리량은 원본 이미지 기준 메가픽셀/초. 메모리는 Image 버퍼 할당 (추적 할당자) 만 센다 — 코덱 내부 임시 버퍼는 포함하지 않는다.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory_resource>
#include <string>
#include <thread>
#include <vector>

#include <imagoryta/Imagoryta.hpp>

using namespace imagoryta;
using Clock = std::chrono::steady_clock;

namespace {

// Image 할당 추적
class TrackingResource final : public std::pmr::memory_resource {
public:
    usize allocations = 0;
    usize current = 0;
    usize peak = 0;
    void resetStats() {
        allocations = 0;
        peak = current;
    }

private:
    void* do_allocate(std::size_t bytes, std::size_t align) override {
        ++allocations;
        current += bytes;
        peak = std::max(peak, current);
        return std::pmr::new_delete_resource()->allocate(bytes, align);
    }
    void do_deallocate(void* p, std::size_t bytes, std::size_t align) override {
        current -= bytes;
        std::pmr::new_delete_resource()->deallocate(p, bytes, align);
    }
    bool do_is_equal(const std::pmr::memory_resource& o) const noexcept override { return this == &o; }
};

TrackingResource gTracker;

template <class T>
T must(Result<T> r, const char* what) {
    if (!r) {
        std::fprintf(stderr, "%s failed: %s\n", what, r.error().describe().c_str());
        std::exit(1);
    }
    if constexpr (!std::is_void_v<T>) {
        return std::move(*r);
    }
}

ImageCreateOptions tracked() {
    ImageCreateOptions o;
    o.allocator = &gTracker;
    return o;
}

// 자연 이미지에 가까운 내용: 부드러운 그라디언트 + 약한 잡음 (완전 잡음은 PNG 최악의 경우가 된다)
Image makeContent(u32 w, u32 h, PixelFormat f) {
    ImageDescriptor d{w, h, f};
    if (pixelFormatInfo(f).hasAlpha) {
        d.alphaMode = AlphaMode::Straight;
    }
    Image img = must(Image::create(d, tracked()), "create");
    const auto& info = pixelFormatInfo(f);
    ImageView v = img.view();
    u32 noise = 12345;
    for (u32 y = 0; y < h; ++y) {
        std::byte* row = v.row(y);
        for (u32 x = 0; x < w; ++x) {
            for (u32 c = 0; c < info.channelCount; ++c) {
                noise = noise * 1664525u + 1013904223u;
                const f64 base = (c == 0 ? x * 255.0 / w : c == 1 ? y * 255.0 / h : (x + y) * 127.0 / (w + h)) +
                                 static_cast<f64>((noise >> 24) & 7);
                std::byte* p = row + (static_cast<usize>(x) * info.channelCount + c) * info.bytesPerChannel;
                if (static_cast<i32>(c) == info.alphaIndex) {
                    const u8 a = static_cast<u8>(128 + (x & 127));
                    if (info.bytesPerChannel == 1) {
                        *p = static_cast<std::byte>(a);
                    } else {
                        const u16 a16 = static_cast<u16>(a * 257);
                        std::memcpy(p, &a16, 2);
                    }
                    continue;
                }
                if (info.bytesPerChannel == 1) {
                    *p = static_cast<std::byte>(std::min(255.0, base));
                } else if (info.bytesPerChannel == 2) {
                    const u16 s = static_cast<u16>(std::min(65535.0, base * 257));
                    std::memcpy(p, &s, 2);
                } else {
                    const f32 s = static_cast<f32>(base / 255.0);
                    std::memcpy(p, &s, 4);
                }
            }
        }
    }
    return img;
}

struct Resolution {
    u32 w;
    u32 h;
};

struct Row {
    std::string op;
    u32 w = 0;
    u32 h = 0;
    int iterations = 0;
    f64 medianMs = 0;
    f64 minMs = 0;
    f64 mpPerSec = 0;
    f64 fps = 0;
    usize allocationsPerRun = 0;
    usize peakImageBytes = 0;
    usize outputBytes = 0;
};

std::vector<Row> gRows;
std::string gFilter;

void bench(const std::string& op, Resolution r, const std::function<usize()>& fn) {
    if (!gFilter.empty() && op.find(gFilter) == std::string::npos) {
        return;
    }
    fn(); // 워밍업
    std::vector<f64> times;
    const auto start = Clock::now();
    gTracker.resetStats();
    const usize baseCurrent = gTracker.current;
    usize out = 0;
    while (times.size() < 3 || (times.size() < 50 && Clock::now() - start < std::chrono::milliseconds(300))) {
        const auto t0 = Clock::now();
        out = fn();
        const auto t1 = Clock::now();
        times.push_back(std::chrono::duration<f64, std::milli>(t1 - t0).count());
    }
    std::sort(times.begin(), times.end());
    Row row;
    row.op = op;
    row.w = r.w;
    row.h = r.h;
    row.iterations = static_cast<int>(times.size());
    row.medianMs = times[times.size() / 2];
    row.minMs = times.front();
    const f64 mp = static_cast<f64>(r.w) * r.h / 1e6;
    row.mpPerSec = mp / (row.medianMs / 1000.0);
    row.fps = 1000.0 / row.medianMs;
    row.allocationsPerRun = gTracker.allocations / times.size();
    row.peakImageBytes = gTracker.peak - baseCurrent;
    row.outputBytes = out;
    gRows.push_back(row);
    std::printf("%-26s %5ux%-5u %4d it  median %10.3f ms  min %10.3f ms  %9.1f MP/s  %8.1f FPS  allocs %zu  peak %.1f MiB\n",
                op.c_str(), r.w, r.h, row.iterations, row.medianMs, row.minMs, row.mpPerSec, row.fps,
                row.allocationsPerRun, static_cast<f64>(row.peakImageBytes) / (1024.0 * 1024.0));
    std::fflush(stdout);
}

void runResolution(Resolution r) {
    Image rgba = makeContent(r.w, r.h, PixelFormat::RGBA8);
    Image rgb = makeContent(r.w, r.h, PixelFormat::RGB8);
    Image gray = must(toGrayscale(rgb, LumaWeights::Rec709, tracked()), "gray");
    Image rgba16 = makeContent(r.w, r.h, PixelFormat::RGBA16);
    auto opts = tracked();

    auto png = must(encodeImage(rgba, ImageFileFormat::PNG), "png");
    auto jpg = must(encodeImage(rgb, ImageFileFormat::JPEG), "jpg");
    auto bmp = must(encodeImage(rgba, ImageFileFormat::BMP), "bmp");
    DecodeOptions dopt;
    dopt.allocator = &gTracker;

    bench("png_decode_rgba8", r, [&] { return must(decodeImage(png, dopt), "decode").sizeBytes(); });
    bench("png_encode_rgba8", r, [&] { return must(encodeImage(rgba, ImageFileFormat::PNG), "encode").size(); });
    bench("jpeg_decode_rgb8", r, [&] { return must(decodeImage(jpg, dopt), "decode").sizeBytes(); });
    bench("jpeg_encode_rgb8_q90", r, [&] { return must(encodeImage(rgb, ImageFileFormat::JPEG), "encode").size(); });
    bench("bmp_decode_rgba8", r, [&] { return must(decodeImage(bmp, dopt), "decode").sizeBytes(); });
    bench("bmp_encode_rgba8", r, [&] { return must(encodeImage(rgba, ImageFileFormat::BMP), "encode").size(); });
    bench("convert_rgba8_to_bgra8", r, [&] { return must(convertFormat(rgba, PixelFormat::BGRA8, {}, opts), "c").sizeBytes(); });
    bench("convert_rgb8_to_rgba16", r, [&] { return must(convertFormat(rgb, PixelFormat::RGBA16, {}, opts), "c").sizeBytes(); });
    bench("convert_rgba16_to_rgba8", r, [&] { return must(convertFormat(rgba16, PixelFormat::RGBA8, {}, opts), "c").sizeBytes(); });
    bench("grayscale_rgb8", r, [&] { return must(toGrayscale(rgb, LumaWeights::Rec709, opts), "g").sizeBytes(); });
    ResizeOptions nearest;
    nearest.filter = ResizeFilter::Nearest;
    bench("resize_nearest_half_rgba8", r, [&] { return must(resize(rgba, r.w / 2, r.h / 2, nearest, opts), "r").sizeBytes(); });
    bench("resize_bilinear_half_rgba8", r, [&] { return must(resize(rgba, r.w / 2, r.h / 2, {}, opts), "r").sizeBytes(); });
    bench("resize_bilinear_2x_rgb8", r, [&] { return must(resize(rgb, r.w * 2, r.h * 2, {}, opts), "r").sizeBytes(); });
    bench("rotate90_rgba8", r, [&] { return must(rotate(rgba, Rotation::Rotate90, opts), "rot").sizeBytes(); });
    bench("histogram_rgba8", r, [&] { return must(computeHistogram(rgba), "h").counts.size(); });
    bench("statistics_rgba8", r, [&] { return static_cast<usize>(must(computeStatistics(rgba), "s").channelCount); });
    ThresholdOptions t;
    t.threshold = 128;
    bench("threshold_r8", r, [&] { return must(threshold(gray, t, opts), "t").sizeBytes(); });
    Image dst = must(Image::copyFrom(rgba, opts), "copy");
    bench("blend_over_rgba8", r, [&] {
        must(blendOver(rgba, dst), "blend");
        return dst.sizeBytes();
    });
    Image copyDst = must(Image::create(rgba.descriptor(), opts), "create");
    bench("memory_copy_rgba8", r, [&] {
        must(copyPixels(rgba, copyDst), "copy");
        return copyDst.sizeBytes();
    });
}

void writeJson(const char* path) {
    FILE* f = std::fopen(path, "wb");
    if (f == nullptr) {
        std::fprintf(stderr, "cannot write %s\n", path);
        return;
    }
    std::fprintf(f, "{\n  \"sdk\": \"Imagoryta %s\",\n  \"backend\": \"scalar (single thread)\",\n", IMAGORYTA_VERSION_STRING);
    std::fprintf(f, "  \"hardwareThreads\": %u,\n  \"results\": [\n", std::thread::hardware_concurrency());
    for (usize i = 0; i < gRows.size(); ++i) {
        const Row& r = gRows[i];
        std::fprintf(f,
                     "    {\"op\": \"%s\", \"width\": %u, \"height\": %u, \"iterations\": %d, \"medianMs\": %.4f, "
                     "\"minMs\": %.4f, \"megapixelsPerSecond\": %.2f, \"fps\": %.2f, \"imageAllocationsPerRun\": %zu, "
                     "\"peakImageBytes\": %zu, \"outputBytes\": %zu}%s\n",
                     r.op.c_str(), r.w, r.h, r.iterations, r.medianMs, r.minMs, r.mpPerSec, r.fps, r.allocationsPerRun,
                     r.peakImageBytes, r.outputBytes, i + 1 < gRows.size() ? "," : "");
    }
    std::fprintf(f, "  ]\n}\n");
    std::fclose(f);
}

void writeMarkdown(const char* path) {
    FILE* f = std::fopen(path, "wb");
    if (f == nullptr) {
        std::fprintf(stderr, "cannot write %s\n", path);
        return;
    }
    std::fprintf(f, "| 연산 | 해상도 | 반복 | 중앙값 (ms) | MP/s | FPS | Image 할당/회 | 최대 Image 메모리 (MiB) |\n");
    std::fprintf(f, "|---|---|---:|---:|---:|---:|---:|---:|\n");
    for (const Row& r : gRows) {
        std::fprintf(f, "| %s | %ux%u | %d | %.3f | %.1f | %.1f | %zu | %.1f |\n", r.op.c_str(), r.w, r.h, r.iterations,
                     r.medianMs, r.mpPerSec, r.fps, r.allocationsPerRun,
                     static_cast<f64>(r.peakImageBytes) / (1024.0 * 1024.0));
    }
    std::fclose(f);
}

} // namespace

int main(int argc, char** argv) {
    bool quick = false;
    const char* json = nullptr;
    const char* markdown = nullptr;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--quick") {
            quick = true;
        } else if (a == "--json" && i + 1 < argc) {
            json = argv[++i];
        } else if (a == "--markdown" && i + 1 < argc) {
            markdown = argv[++i];
        } else if (a == "--filter" && i + 1 < argc) {
            gFilter = argv[++i];
        } else {
            std::fprintf(stderr, "usage: imagoryta_bench [--quick] [--filter <substring>] [--json <file>] [--markdown <file>]\n");
            return 2;
        }
    }
    std::printf("Imagoryta %s benchmark — backend: scalar CPU (single thread), hardware threads: %u%s\n",
                IMAGORYTA_VERSION_STRING, std::thread::hardware_concurrency(),
#if defined(NDEBUG)
                ""
#else
                "  [WARNING: debug build — numbers are not representative]"
#endif
    );
    std::vector<Resolution> resolutions = {{256, 256},   {512, 512},   {1024, 1024}, {1920, 1080},
                                           {2560, 1440}, {3840, 2160}, {7680, 4320}};
    if (quick) {
        resolutions = {{256, 256}, {1024, 1024}};
    }
    for (Resolution r : resolutions) {
        runResolution(r);
    }
    if (json != nullptr) {
        writeJson(json);
    }
    if (markdown != nullptr) {
        writeMarkdown(markdown);
    }
    return 0;
}
