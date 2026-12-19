// stb_image / stb_image_write 를 감싼다. stb 구현은 이 번역 단위 안에 static 으로만 들어간다 —
// 소비자 프로젝트가 자기 stb 를 링크해도 심볼이 충돌하지 않는다.
//
// 스레드 안전: 아래 래퍼는 stb 의 전역 설정 (flip · unpremultiply · png 압축 수준 등) 을 바꾸지 않는다.
// stbi_failure_reason 은 C++11 이상에서 thread_local 이다 (STBI_THREAD_LOCAL).

#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>

#include "codecs/CodecCommon.hpp"

#if defined(_MSC_VER)
#pragma warning(push, 0)
#pragma warning(disable : 4244 4245 4456 4457 4701 4703 4996 6001 6011 6262 6308 6385 6386 26451)
#elif defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wold-style-cast"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#pragma GCC diagnostic ignored "-Wunused-function"
#endif

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_MAX_DIMENSIONS (1 << 24)
#define STBI_ASSERT(x) ((void)0) // 손상 입력에서 assert 로 프로세스를 끝내지 않는다 (stb 는 오류 경로로 돌아온다)
#include "stb_image.h"

#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "stb_image_write.h"

#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE::detail {
namespace {

struct StbFree {
    void operator()(void* p) const noexcept { stbi_image_free(p); }
};

void appendBytes(void* context, void* data, int size) {
    auto* out = static_cast<std::vector<std::byte>*>(context);
    if (size <= 0) {
        return;
    }
    const auto* p = static_cast<const std::byte*>(data);
    out->insert(out->end(), p, p + size); // bad_alloc 는 호출자 (guarded) 가 잡는다
}

} // namespace

Result<Image> stbDecode(std::span<const std::byte> data, const ImageDescriptor& desc, const DecodeOptions& options,
                        const char* formatName) {
    if (data.size() > static_cast<usize>(std::numeric_limits<int>::max())) {
        return makeError(ErrorCode::OutOfRange, "encoded data larger than 2 GiB is not supported", formatName);
    }
    const auto& info = pixelFormatInfo(desc.format);
    const int wanted = static_cast<int>(info.channelCount);
    int w = 0;
    int h = 0;
    int fileChannels = 0;
    const auto* buffer = reinterpret_cast<const stbi_uc*>(data.data());
    const int length = static_cast<int>(data.size());
    std::unique_ptr<void, StbFree> pixels;
    if (info.componentType == ComponentType::UNorm16) {
        pixels.reset(stbi_load_16_from_memory(buffer, length, &w, &h, &fileChannels, wanted));
    } else {
        pixels.reset(stbi_load_from_memory(buffer, length, &w, &h, &fileChannels, wanted));
    }
    if (!pixels) {
        const char* reason = stbi_failure_reason();
        return makeError(ErrorCode::ParseError,
                         std::string("decoding failed: ") + (reason != nullptr ? reason : "unknown error"), formatName);
    }
    if (w <= 0 || h <= 0 || static_cast<u32>(w) != desc.width || static_cast<u32>(h) != desc.height) {
        return makeError(ErrorCode::ParseError, "decoded size does not match the header", formatName);
    }
    ImageCreateOptions create;
    create.allocator = options.allocator;
    create.limits = options.limits;
    create.zeroInitialize = false;
    auto image = Image::create(desc, create);
    if (!image) {
        return image;
    }
    const usize rowBytes = image->view().rowBytes();
    const auto* src = static_cast<const std::byte*>(pixels.get());
    for (u32 y = 0; y < desc.height; ++y) {
        std::memcpy(image->view().row(y), src + static_cast<usize>(y) * rowBytes, rowBytes);
    }
    return image;
}

Result<std::vector<std::byte>> stbZlibCompress(std::span<const std::byte> data, int quality) {
    if (data.size() > static_cast<usize>(std::numeric_limits<int>::max())) {
        return makeError(ErrorCode::Unsupported, "image too large for the built-in PNG encoder (> 2 GiB filtered data)");
    }
    int outLength = 0;
    // stb 는 const 를 받지 않지만 입력을 바꾸지 않는다
    unsigned char* out = stbi_zlib_compress(const_cast<unsigned char*>(reinterpret_cast<const unsigned char*>(data.data())),
                                            static_cast<int>(data.size()), &outLength, quality);
    if (out == nullptr || outLength <= 0) {
        if (out != nullptr) {
            STBIW_FREE(out);
        }
        return makeError(ErrorCode::OutOfMemory, "zlib compression failed");
    }
    std::vector<std::byte> result;
    try {
        result.assign(reinterpret_cast<std::byte*>(out), reinterpret_cast<std::byte*>(out) + outLength);
    } catch (...) {
        STBIW_FREE(out);
        throw;
    }
    STBIW_FREE(out);
    return result;
}

Result<std::vector<std::byte>> stbEncodeJpeg(const std::byte* pixels, u32 width, u32 height, u32 channels, int quality) {
    std::vector<std::byte> out;
    out.reserve(static_cast<usize>(width) * height * channels / 4 + 1024);
    const int ok = stbi_write_jpg_to_func(&appendBytes, &out, static_cast<int>(width), static_cast<int>(height),
                                          static_cast<int>(channels), pixels, quality);
    if (ok == 0) {
        return makeError(ErrorCode::Unknown, "JPEG encoding failed", "JPEG");
    }
    return out;
}

} // namespace imagoryta::detail
