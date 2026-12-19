// PNG 코덱: 디코딩 stb_image, 인코딩 Imagoryta 자체 (8 · 16 비트, sBIT · sRGB 청크).

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>

#include "codecs/CodecCommon.hpp"
#include "processing/ConvertKernels.hpp"

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE::detail {
namespace {

// --- CRC-32 (PNG 청크) ---------------------------------------------------------
constexpr std::array<u32, 256> makeCrcTable() {
    std::array<u32, 256> t{};
    for (u32 n = 0; n < 256; ++n) {
        u32 c = n;
        for (int k = 0; k < 8; ++k) {
            c = (c & 1u) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        }
        t[n] = c;
    }
    return t;
}
constexpr auto kCrcTable = makeCrcTable();

u32 crcUpdate(u32 crc, const std::byte* p, usize n) noexcept {
    for (usize i = 0; i < n; ++i) {
        crc = kCrcTable[(crc ^ static_cast<u8>(p[i])) & 0xFFu] ^ (crc >> 8);
    }
    return crc;
}

void putBe32(std::vector<std::byte>& out, u32 v) {
    out.push_back(static_cast<std::byte>(v >> 24));
    out.push_back(static_cast<std::byte>(v >> 16));
    out.push_back(static_cast<std::byte>(v >> 8));
    out.push_back(static_cast<std::byte>(v));
}

void writeChunk(std::vector<std::byte>& out, const char type[4], std::span<const std::byte> body) {
    putBe32(out, static_cast<u32>(body.size()));
    const usize typeAt = out.size();
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<std::byte>(type[i]));
    }
    out.insert(out.end(), body.begin(), body.end());
    const u32 crc = crcUpdate(0xFFFFFFFFu, out.data() + typeAt, 4 + body.size()) ^ 0xFFFFFFFFu;
    putBe32(out, crc);
}

u8 paeth(int a, int b, int c) noexcept {
    const int p = a + b - c;
    const int pa = std::abs(p - a);
    const int pb = std::abs(p - b);
    const int pc = std::abs(p - c);
    if (pa <= pb && pa <= pc) {
        return static_cast<u8>(a);
    }
    return static_cast<u8>(pb <= pc ? b : c);
}

// 한 행을 필터 type 으로 걸러 out 에 쓴다 (out[0] = 필터 번호)
void filterRow(int type, const u8* cur, const u8* prev, usize n, usize bpp, u8* out) noexcept {
    out[0] = static_cast<u8>(type);
    u8* o = out + 1;
    for (usize i = 0; i < n; ++i) {
        const int a = i >= bpp ? cur[i - bpp] : 0;
        const int b = prev != nullptr ? prev[i] : 0;
        const int c = (i >= bpp && prev != nullptr) ? prev[i - bpp] : 0;
        int pred = 0;
        switch (type) {
        case 0: pred = 0; break;
        case 1: pred = a; break;
        case 2: pred = b; break;
        case 3: pred = (a + b) >> 1; break;
        case 4: pred = paeth(a, b, c); break;
        default: break;
        }
        o[i] = static_cast<u8>(cur[i] - pred);
    }
}

u64 filterCost(const u8* filtered, usize n) noexcept {
    u64 cost = 0;
    for (usize i = 0; i < n; ++i) {
        cost += static_cast<u64>(std::abs(static_cast<int>(static_cast<i8>(filtered[i + 1]))));
    }
    return cost;
}

PixelFormat pngLossless(PixelFormat f) {
    return f == PixelFormat::BGRA8 ? PixelFormat::RGBA8 : PixelFormat::Unknown;
}
PixelFormat pngLossy(PixelFormat f) {
    return f == PixelFormat::R32F ? PixelFormat::R16 : PixelFormat::Unknown;
}

class PngCodec final : public ImageCodec {
public:
    ImageFileFormat fileFormat() const noexcept override { return ImageFileFormat::PNG; }
    std::string_view name() const noexcept override { return "PNG"; }
    std::span<const std::string_view> extensions() const noexcept override {
        static constexpr std::string_view kExt[] = {"png"};
        return kExt;
    }
    bool canDecode() const noexcept override { return true; }
    bool canEncode() const noexcept override { return true; }
    bool matches(std::span<const std::byte> header) const noexcept override { return isPngSignature(header); }
    bool canEncodeLosslessly(PixelFormat f) const noexcept override {
        return isValidPixelFormat(f) && f != PixelFormat::R32F;
    }

    Result<ImageInfo> probe(std::span<const std::byte> data, const ImageLimits& limits) const override {
        auto info = probePngHeader(data);
        if (!info) {
            return info;
        }
        if (auto ok = checkInfoLimits(*info, data, limits); !ok) {
            return std::unexpected(ok.error());
        }
        return info;
    }

    Result<Image> decode(std::span<const std::byte> data, const DecodeOptions& options) const override {
        PngHeaderExtra extra;
        auto info = probePngHeader(data, &extra);
        if (!info) {
            return std::unexpected(info.error());
        }
        if (auto ok = checkInfoLimits(*info, data, options.limits); !ok) {
            return std::unexpected(ok.error());
        }
        ImageDescriptor desc;
        desc.width = info->width;
        desc.height = info->height;
        desc.format = info->decodedFormat;
        desc.colorSpace = info->colorSpace;
        desc.alphaMode = info->hasAlpha ? AlphaMode::Straight : AlphaMode::None;
        auto image = stbDecode(data, desc, options, "PNG");
        if (image && options.restoreSignificantBits && extra.uniformSignificantBits && info->significantBits != 0) {
            // 파일 값은 전체 범위로 늘려 저장되어 있다 (PNG 규격) → 오른쪽으로 밀어 원래 값으로
            const u32 container = pixelFormatInfo(desc.format).bitsPerChannel;
            const u32 shift = container - info->significantBits;
            ImageView v = image->view();
            const usize samples = static_cast<usize>(v.width()) * v.formatInfo().channelCount;
            for (u32 y = 0; y < v.height(); ++y) {
                std::byte* row = v.row(y);
                if (container == 16) {
                    for (usize i = 0; i < samples; ++i) {
                        storeSample<u16>(row + i * 2, static_cast<u16>(loadSample<u16>(row + i * 2) >> shift));
                    }
                } else {
                    for (usize i = 0; i < samples; ++i) {
                        row[i] = static_cast<std::byte>(static_cast<u8>(row[i]) >> shift);
                    }
                }
            }
            if (auto ok = image->setSignificantBits(info->significantBits); !ok) {
                return std::unexpected(ok.error());
            }
        }
        return finishDecode(std::move(image), options);
    }

    Result<std::vector<std::byte>> encode(ConstImageView image, const EncodeOptions& options) const override {
        return guarded("PNG encode", [&]() -> Result<std::vector<std::byte>> {
            if (options.pngCompressionLevel < 1 || options.pngCompressionLevel > 9) {
                return makeError(ErrorCode::InvalidArgument, "pngCompressionLevel must be 1..9", "PNG");
            }
            auto source = prepareEncodeSource(image, options.precision, &pngLossless, &pngLossy, "PNG");
            if (!source) {
                return std::unexpected(source.error());
            }
            const ConstImageView v = source->view;
            const auto& info = v.formatInfo();
            if (v.width() > 0x7FFFFFFFu || v.height() > 0x7FFFFFFFu) {
                return makeError(ErrorCode::Unsupported, "image too large for PNG", "PNG");
            }
            const u32 depth = info.bitsPerChannel;
            u8 colorType = 0;
            switch (info.channelCount) {
            case 1: colorType = 0; break;
            case 3: colorType = 2; break;
            case 4: colorType = 6; break;
            default: return makeError(ErrorCode::Unsupported, "unsupported channel count for PNG", "PNG");
            }
            const u32 sig = v.descriptor().significantBits;
            const bool scale = sig != 0 && sig < depth;
            const u64 maxIn = scale ? (u64{1} << sig) - 1 : 0;
            const u64 maxOut = (u64{1} << depth) - 1;

            const usize rowBytes = v.rowBytes();
            const usize bpp = info.bytesPerPixel;
            usize filteredSize = 0;
            if (mulOverflow(rowBytes + 1, v.height(), filteredSize)) {
                return makeError(ErrorCode::Unsupported, "image too large for PNG", "PNG");
            }
            std::vector<u8> filtered(filteredSize);
            std::vector<u8> prevRow(rowBytes);
            std::vector<u8> curRow(rowBytes);
            std::vector<u8> candidate(rowBytes + 1);
            std::vector<u8> best(rowBytes + 1);
            const usize samples = rowBytes / info.bytesPerChannel;
            for (u32 y = 0; y < v.height(); ++y) {
                const std::byte* src = v.row(y);
                // 저장 형식으로: 16비트는 빅 엔디언, 유효 비트가 작으면 전체 범위로 늘린다 (sBIT 로 원래 비트를 밝힌다)
                if (depth == 16) {
                    for (usize i = 0; i < samples; ++i) {
                        u64 s = loadSample<u16>(src + i * 2);
                        if (scale) {
                            s = std::min(s, maxIn);
                            s = (s * maxOut + maxIn / 2) / maxIn;
                        }
                        curRow[i * 2] = static_cast<u8>(s >> 8);
                        curRow[i * 2 + 1] = static_cast<u8>(s);
                    }
                } else {
                    for (usize i = 0; i < samples; ++i) {
                        u64 s = static_cast<u8>(src[i]);
                        if (scale) {
                            s = std::min(s, maxIn);
                            s = (s * maxOut + maxIn / 2) / maxIn;
                        }
                        curRow[i] = static_cast<u8>(s);
                    }
                }
                // 다섯 필터 중 절댓값 합이 가장 작은 것 (PNG 권장 휴리스틱)
                u64 bestCost = std::numeric_limits<u64>::max();
                const u8* prev = y == 0 ? nullptr : prevRow.data();
                for (int type = 0; type < 5; ++type) {
                    filterRow(type, curRow.data(), prev, rowBytes, bpp, candidate.data());
                    const u64 cost = filterCost(candidate.data(), rowBytes);
                    if (cost < bestCost) {
                        bestCost = cost;
                        best.swap(candidate);
                    }
                }
                std::memcpy(filtered.data() + static_cast<usize>(y) * (rowBytes + 1), best.data(), rowBytes + 1);
                prevRow.swap(curRow);
            }
            auto zlib = stbZlibCompress(std::as_bytes(std::span(filtered)), options.pngCompressionLevel);
            if (!zlib) {
                return std::unexpected(zlib.error());
            }

            std::vector<std::byte> out;
            out.reserve(zlib->size() + 128);
            static constexpr u8 kSig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
            for (u8 b : kSig) {
                out.push_back(static_cast<std::byte>(b));
            }
            std::byte ihdr[13];
            const auto be = [](std::byte* p, u32 x) {
                p[0] = static_cast<std::byte>(x >> 24);
                p[1] = static_cast<std::byte>(x >> 16);
                p[2] = static_cast<std::byte>(x >> 8);
                p[3] = static_cast<std::byte>(x);
            };
            be(ihdr, v.width());
            be(ihdr + 4, v.height());
            ihdr[8] = static_cast<std::byte>(depth);
            ihdr[9] = static_cast<std::byte>(colorType);
            ihdr[10] = std::byte{0};
            ihdr[11] = std::byte{0};
            ihdr[12] = std::byte{0};
            writeChunk(out, "IHDR", ihdr);
            if (scale) {
                std::byte sbit[4];
                for (auto& b : sbit) {
                    b = static_cast<std::byte>(sig);
                }
                writeChunk(out, "sBIT", std::span<const std::byte>(sbit, info.channelCount));
            }
            if (v.descriptor().colorSpace == ColorSpace::SRGB) {
                const std::byte intent[1] = {std::byte{0}}; // perceptual
                writeChunk(out, "sRGB", intent);
            }
            writeChunk(out, "IDAT", *zlib);
            writeChunk(out, "IEND", {});
            return out;
        });
    }
};

} // namespace

std::shared_ptr<const ImageCodec> makePngCodec() {
    return std::make_shared<PngCodec>();
}

} // namespace imagoryta::detail
