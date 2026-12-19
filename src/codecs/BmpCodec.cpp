// BMP 코덱: 디코딩 stb_image, 인코딩 Imagoryta 자체.
//   R8          → 8비트 회색 팔레트 (BITMAPINFOHEADER)
//   RGB8        → 24비트 BI_RGB
//   RGBA8/BGRA8 → 32비트 BI_BITFIELDS + BITMAPV4HEADER (알파 마스크)
// 행은 아래에서 위로 (양수 높이), 4 바이트 정렬.

#include <cstring>
#include <limits>
#include <string>
#include <vector>

#include <imagoryta/transform/Transform.hpp>

#include "codecs/CodecCommon.hpp"

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE::detail {
namespace {

PixelFormat bmpLossless(PixelFormat) {
    return PixelFormat::Unknown;
}
PixelFormat bmpLossy(PixelFormat f) {
    switch (f) {
    case PixelFormat::R16:
    case PixelFormat::R32F: return PixelFormat::R8;
    case PixelFormat::RGB16: return PixelFormat::RGB8;
    case PixelFormat::RGBA16: return PixelFormat::RGBA8;
    default: return PixelFormat::Unknown;
    }
}

void putLe16(std::vector<std::byte>& o, u32 v) {
    o.push_back(static_cast<std::byte>(v));
    o.push_back(static_cast<std::byte>(v >> 8));
}
void putLe32(std::vector<std::byte>& o, u32 v) {
    putLe16(o, v & 0xFFFFu);
    putLe16(o, v >> 16);
}

class BmpCodec final : public ImageCodec {
public:
    ImageFileFormat fileFormat() const noexcept override { return ImageFileFormat::BMP; }
    std::string_view name() const noexcept override { return "BMP"; }
    std::span<const std::string_view> extensions() const noexcept override {
        static constexpr std::string_view kExt[] = {"bmp", "dib"};
        return kExt;
    }
    bool canDecode() const noexcept override { return true; }
    bool canEncode() const noexcept override { return true; }
    bool matches(std::span<const std::byte> header) const noexcept override { return isBmpSignature(header); }
    bool canEncodeLosslessly(PixelFormat f) const noexcept override {
        return f == PixelFormat::R8 || f == PixelFormat::RGB8 || f == PixelFormat::RGBA8 || f == PixelFormat::BGRA8;
    }

    Result<ImageInfo> probe(std::span<const std::byte> data, const ImageLimits& limits) const override {
        auto info = probeBmpHeader(data);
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
        desc.alphaMode = info->hasAlpha ? AlphaMode::Straight : AlphaMode::None;

        // Top-down BMP (음수 높이): stb_image 2.34 는 높이를 부호 없는 값으로 비교해 모든 top-down 파일을 "bad size" 로 거부한다.
        // 높이 부호만 바꾼 사본을 bottom-up 으로 디코딩한 뒤 세로로 뒤집는다 (헤더 검사는 위 probe 가 이미 했다).
        const ByteReader r(data);
        const u32 headerSize = r.le32(14);
        if (headerSize >= 40 && static_cast<i32>(r.le32(22)) < 0) {
            std::vector<std::byte> patched(data.begin(), data.end());
            const u32 positive = info->height;
            for (int i = 0; i < 4; ++i) {
                patched[22 + static_cast<usize>(i)] = static_cast<std::byte>((positive >> (8 * i)) & 0xFFu);
            }
            auto decoded = stbDecode(patched, desc, options, "BMP");
            if (decoded) {
                if (auto f = flipInPlace(decoded->view(), FlipAxis::Vertical); !f) {
                    return std::unexpected(f.error());
                }
            }
            return finishDecode(std::move(decoded), options);
        }
        return finishDecode(stbDecode(data, desc, options, "BMP"), options);
    }

    Result<std::vector<std::byte>> encode(ConstImageView image, const EncodeOptions& options) const override {
        return guarded("BMP encode", [&]() -> Result<std::vector<std::byte>> {
            auto source = prepareEncodeSource(image, options.precision, &bmpLossless, &bmpLossy, "BMP");
            if (!source) {
                return std::unexpected(source.error());
            }
            const ConstImageView v = source->view;
            if (v.width() > static_cast<u32>(std::numeric_limits<i32>::max()) ||
                v.height() > static_cast<u32>(std::numeric_limits<i32>::max())) {
                return makeError(ErrorCode::Unsupported, "image too large for BMP", "BMP");
            }
            const PixelFormat f = v.format();
            const bool gray = f == PixelFormat::R8;
            const bool alpha = f == PixelFormat::RGBA8 || f == PixelFormat::BGRA8;
            const u32 bpp = gray ? 8 : (alpha ? 32 : 24);
            const u32 headerSize = alpha ? 108 : 40;
            const u32 paletteBytes = gray ? 256 * 4 : 0;
            const u64 rowBytes = ((u64{v.width()} * bpp + 31) / 32) * 4;
            const u64 pixelBytes = rowBytes * v.height();
            const u64 offset = 14 + headerSize + paletteBytes;
            const u64 fileSize = offset + pixelBytes;
            if (fileSize > std::numeric_limits<u32>::max()) {
                return makeError(ErrorCode::Unsupported, "image too large for BMP (file exceeds 4 GiB)", "BMP");
            }
            std::vector<std::byte> out;
            out.reserve(static_cast<usize>(fileSize));
            // BITMAPFILEHEADER
            out.push_back(std::byte{'B'});
            out.push_back(std::byte{'M'});
            putLe32(out, static_cast<u32>(fileSize));
            putLe32(out, 0);
            putLe32(out, static_cast<u32>(offset));
            // BITMAPINFOHEADER / BITMAPV4HEADER
            putLe32(out, headerSize);
            putLe32(out, v.width());
            putLe32(out, v.height()); // 양수 = 아래에서 위로
            putLe16(out, 1);
            putLe16(out, bpp);
            putLe32(out, alpha ? 3u : 0u); // BI_BITFIELDS / BI_RGB
            putLe32(out, static_cast<u32>(pixelBytes));
            putLe32(out, 2835); // 72 DPI
            putLe32(out, 2835);
            putLe32(out, gray ? 256u : 0u);
            putLe32(out, 0);
            if (alpha) {
                putLe32(out, 0x00FF0000u); // R
                putLe32(out, 0x0000FF00u); // G
                putLe32(out, 0x000000FFu); // B
                putLe32(out, 0xFF000000u); // A
                putLe32(out, 0x73524742u); // LCS_sRGB
                for (int i = 0; i < 9 + 3; ++i) {
                    putLe32(out, 0); // CIEXYZTRIPLE endpoints + gamma
                }
            }
            if (gray) {
                for (u32 i = 0; i < 256; ++i) {
                    const auto g = static_cast<std::byte>(i);
                    out.push_back(g);
                    out.push_back(g);
                    out.push_back(g);
                    out.push_back(std::byte{0});
                }
            }
            const usize padding = static_cast<usize>(rowBytes) - static_cast<usize>(v.width()) * (bpp / 8);
            for (u32 i = 0; i < v.height(); ++i) {
                const std::byte* row = v.row(v.height() - 1 - i);
                if (gray) {
                    out.insert(out.end(), row, row + v.width());
                } else if (!alpha) {
                    for (u32 x = 0; x < v.width(); ++x) { // RGB → BGR
                        const std::byte* p = row + static_cast<usize>(x) * 3;
                        out.push_back(p[2]);
                        out.push_back(p[1]);
                        out.push_back(p[0]);
                    }
                } else if (f == PixelFormat::BGRA8) {
                    out.insert(out.end(), row, row + static_cast<usize>(v.width()) * 4);
                } else {
                    for (u32 x = 0; x < v.width(); ++x) { // RGBA → BGRA
                        const std::byte* p = row + static_cast<usize>(x) * 4;
                        out.push_back(p[2]);
                        out.push_back(p[1]);
                        out.push_back(p[0]);
                        out.push_back(p[3]);
                    }
                }
                out.insert(out.end(), padding, std::byte{0});
            }
            return out;
        });
    }
};

} // namespace

std::shared_ptr<const ImageCodec> makeBmpCodec() {
    return std::make_shared<BmpCodec>();
}

} // namespace imagoryta::detail
