// JPEG 코덱: 디코딩 stb_image (baseline · progressive 8비트), 인코딩 stb_image_write (baseline).
// EXIF Orientation 은 적용하지 않는다 (메타데이터 처리 0.2.0 계획 — docs/Codecs.md).

#include <cstring>
#include <string>
#include <vector>

#include "codecs/CodecCommon.hpp"

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE::detail {
namespace {

PixelFormat jpegLossless(PixelFormat) {
    return PixelFormat::Unknown;
}
// 정밀도 · 알파를 버리는 변환 (명시적 AllowLossy 일 때만)
PixelFormat jpegLossy(PixelFormat f) {
    switch (f) {
    case PixelFormat::R16:
    case PixelFormat::R32F: return PixelFormat::R8;
    case PixelFormat::RGB16:
    case PixelFormat::RGBA8:
    case PixelFormat::BGRA8:
    case PixelFormat::RGBA16: return PixelFormat::RGB8;
    default: return PixelFormat::Unknown;
    }
}

class JpegCodec final : public ImageCodec {
public:
    ImageFileFormat fileFormat() const noexcept override { return ImageFileFormat::JPEG; }
    std::string_view name() const noexcept override { return "JPEG"; }
    std::span<const std::string_view> extensions() const noexcept override {
        static constexpr std::string_view kExt[] = {"jpg", "jpeg", "jpe", "jfif"};
        return kExt;
    }
    bool canDecode() const noexcept override { return true; }
    bool canEncode() const noexcept override { return true; }
    bool matches(std::span<const std::byte> header) const noexcept override { return isJpegSignature(header); }
    // JPEG 은 손실 압축이지만, 채널 · 비트 깊이를 줄이지 않고 담을 수 있는 형식은 R8 · RGB8 뿐이다
    bool canEncodeLosslessly(PixelFormat f) const noexcept override {
        return f == PixelFormat::R8 || f == PixelFormat::RGB8;
    }

    Result<ImageInfo> probe(std::span<const std::byte> data, const ImageLimits& limits) const override {
        auto info = probeJpegHeader(data);
        if (!info) {
            return info;
        }
        if (auto ok = checkInfoLimits(*info, data, limits); !ok) {
            return std::unexpected(ok.error());
        }
        return info;
    }

    Result<Image> decode(std::span<const std::byte> data, const DecodeOptions& options) const override {
        auto info = probe(data, options.limits);
        if (!info) {
            return std::unexpected(info.error());
        }
        ImageDescriptor desc;
        desc.width = info->width;
        desc.height = info->height;
        desc.format = info->decodedFormat;
        return finishDecode(stbDecode(data, desc, options, "JPEG"), options);
    }

    Result<std::vector<std::byte>> encode(ConstImageView image, const EncodeOptions& options) const override {
        return guarded("JPEG encode", [&]() -> Result<std::vector<std::byte>> {
            if (options.jpegQuality < 1 || options.jpegQuality > 100) {
                return makeError(ErrorCode::InvalidArgument, "jpegQuality must be 1..100", "JPEG");
            }
            auto source = prepareEncodeSource(image, options.precision, &jpegLossless, &jpegLossy, "JPEG");
            if (!source) {
                return std::unexpected(source.error());
            }
            const ConstImageView v = source->view;
            if (v.width() > 65535 || v.height() > 65535) {
                return makeError(ErrorCode::Unsupported, "JPEG dimensions are limited to 65535", "JPEG");
            }
            const u32 channels = v.formatInfo().channelCount;
            if (v.isContiguous()) {
                return stbEncodeJpeg(v.data(), v.width(), v.height(), channels, options.jpegQuality);
            }
            // stb 는 빈틈 없는 행만 받는다 → 연속 버퍼로 복사
            std::vector<std::byte> packed(v.rowBytes() * v.height());
            for (u32 y = 0; y < v.height(); ++y) {
                std::memcpy(packed.data() + static_cast<usize>(y) * v.rowBytes(), v.row(y), v.rowBytes());
            }
            return stbEncodeJpeg(packed.data(), v.width(), v.height(), channels, options.jpegQuality);
        });
    }
};

} // namespace

std::shared_ptr<const ImageCodec> makeJpegCodec() {
    return std::make_shared<JpegCodec>();
}

} // namespace imagoryta::detail
