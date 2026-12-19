#pragma once
// 시험 공용 도구: 결정적 시험 이미지 생성 · 할당 실패 리소스 · 임시 폴더.

#include <atomic>
#include <filesystem>
#include <memory_resource>
#include <random>
#include <string>

#include <doctest/doctest.h>
#include <imagoryta/Imagoryta.hpp>

namespace imgt_test {

using namespace imagoryta;

// 결정적 패턴 (값이 모든 위치 · 채널에서 다르게)
inline Image makePattern(u32 w, u32 h, PixelFormat f, u32 seed = 1, usize rowAlignment = 1) {
    ImageDescriptor d{w, h, f};
    if (pixelFormatInfo(f).hasAlpha) {
        d.alphaMode = AlphaMode::Straight;
    }
    ImageCreateOptions o;
    o.rowAlignment = rowAlignment;
    auto img = Image::create(d, o);
    REQUIRE(img.has_value());
    const auto& info = pixelFormatInfo(f);
    std::mt19937 rng(seed);
    for (u32 y = 0; y < h; ++y) {
        for (u32 x = 0; x < w; ++x) {
            Pixel p;
            p.channelCount = info.channelCount;
            for (u32 c = 0; c < info.channelCount; ++c) {
                if (info.isFloat) {
                    p.values[c] = static_cast<f64>(rng() % 10001) / 10000.0;
                } else {
                    p.values[c] = static_cast<f64>(rng() % (info.bytesPerChannel == 1 ? 256u : 65536u));
                }
            }
            REQUIRE(writePixel(img->view(), x, y, p).has_value());
        }
    }
    return std::move(*img);
}

inline Pixel px(std::initializer_list<f64> v) {
    Pixel p;
    u32 i = 0;
    for (f64 x : v) {
        p.values[i++] = x;
    }
    p.channelCount = i;
    return p;
}

inline Pixel at(ConstImageView v, u32 x, u32 y) {
    auto p = readPixel(v, x, y);
    REQUIRE(p.has_value());
    return *p;
}

// N 번째 할당부터 실패하는 리소스
class FailingResource : public std::pmr::memory_resource {
public:
    explicit FailingResource(int succeedCount) : remaining_(succeedCount) {}
    int allocations = 0;
    int deallocations = 0;

private:
    void* do_allocate(std::size_t bytes, std::size_t align) override {
        if (remaining_-- <= 0) {
            throw std::bad_alloc();
        }
        ++allocations;
        return std::pmr::new_delete_resource()->allocate(bytes, align);
    }
    void do_deallocate(void* p, std::size_t bytes, std::size_t align) override {
        ++deallocations;
        std::pmr::new_delete_resource()->deallocate(p, bytes, align);
    }
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override { return this == &other; }
    int remaining_;
};

inline std::filesystem::path tempDir() {
    auto dir = std::filesystem::temp_directory_path() / "imagoryta_tests";
    std::filesystem::create_directories(dir);
    return dir;
}

} // namespace imgt_test
