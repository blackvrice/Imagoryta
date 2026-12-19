// 자체 헤더 파서. 서드파티 디코더에 넘기기 전에 크기 · 형식 · 지원 여부를 확인한다.
// 모든 읽기는 ByteReader::has 로 범위를 먼저 확인한다.

#include <algorithm>
#include <limits>
#include <string>

#include "codecs/CodecCommon.hpp"

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE::detail {
namespace {

constexpr u8 kPngSig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};

std::unexpected<Error> parseError(const char* format, std::string message) {
    return makeError(ErrorCode::ParseError, std::move(message), format);
}

bool validPngDepth(u32 colorType, u32 depth) noexcept {
    switch (colorType) {
    case 0: return depth == 1 || depth == 2 || depth == 4 || depth == 8 || depth == 16;
    case 3: return depth == 1 || depth == 2 || depth == 4 || depth == 8;
    case 2:
    case 4:
    case 6: return depth == 8 || depth == 16;
    default: return false;
    }
}

} // namespace

bool isPngSignature(std::span<const std::byte> data) noexcept {
    if (data.size() < 8) {
        return false;
    }
    for (usize i = 0; i < 8; ++i) {
        if (static_cast<u8>(data[i]) != kPngSig[i]) {
            return false;
        }
    }
    return true;
}

bool isJpegSignature(std::span<const std::byte> data) noexcept {
    return data.size() >= 3 && static_cast<u8>(data[0]) == 0xFF && static_cast<u8>(data[1]) == 0xD8 &&
           static_cast<u8>(data[2]) == 0xFF;
}

bool isBmpSignature(std::span<const std::byte> data) noexcept {
    return data.size() >= 18 && static_cast<u8>(data[0]) == 'B' && static_cast<u8>(data[1]) == 'M';
}

Result<ImageInfo> probePngHeader(std::span<const std::byte> data, PngHeaderExtra* extra) {
    const ByteReader r(data);
    if (!isPngSignature(data)) {
        return parseError("PNG", "missing PNG signature");
    }
    // IHDR: 8 (시그니처) + 4 (길이) + 4 (형식) + 13 (데이터) + 4 (CRC)
    if (!r.has(8, 8 + 13 + 4)) {
        return parseError("PNG", "truncated IHDR");
    }
    if (r.be32(8) != 13 || r.be32(12) != 0x49484452u /* IHDR */) {
        return parseError("PNG", "first chunk is not a valid IHDR");
    }
    const u32 width = r.be32(16);
    const u32 height = r.be32(20);
    const u32 depth = r.u8At(24);
    const u32 colorType = r.u8At(25);
    const u32 compression = r.u8At(26);
    const u32 filter = r.u8At(27);
    const u32 interlace = r.u8At(28);
    if (width == 0 || height == 0 || width > 0x7FFFFFFFu || height > 0x7FFFFFFFu) {
        return parseError("PNG", "invalid image size " + std::to_string(width) + "x" + std::to_string(height));
    }
    if (!validPngDepth(colorType, depth)) {
        return parseError("PNG", "invalid color type " + std::to_string(colorType) + " / bit depth " + std::to_string(depth));
    }
    if (compression != 0 || filter != 0 || interlace > 1) {
        return parseError("PNG", "invalid compression, filter or interlace method");
    }

    // IDAT 전까지 청크를 훑어 tRNS · sBIT · sRGB · PLTE 를 찾는다
    bool hasTrns = false;
    bool hasSrgb = false;
    bool hasPlte = false;
    bool sawIdat = false;
    u32 sbitMax = 0;
    u32 sbitMin = 255;
    usize pos = 8 + 25;
    while (r.has(pos, 8)) {
        const u32 length = r.be32(pos);
        const u32 type = r.be32(pos + 4);
        if (length > 0x7FFFFFFFu) {
            return parseError("PNG", "chunk length out of range");
        }
        if (!r.has(pos + 8, static_cast<usize>(length) + 4)) {
            // 잘린 청크: IDAT 를 이미 봤다면 디코더가 판단하게 둔다
            if (type == 0x49444154u) {
                sawIdat = true;
            }
            break;
        }
        const usize body = pos + 8;
        if (type == 0x49444154u /* IDAT */) {
            sawIdat = true;
            break;
        }
        if (type == 0x504C5445u /* PLTE */) {
            hasPlte = true;
        } else if (type == 0x74524E53u /* tRNS */) {
            hasTrns = true;
        } else if (type == 0x73524742u /* sRGB */) {
            hasSrgb = true;
        } else if (type == 0x73424954u /* sBIT */) {
            for (u32 i = 0; i < length && i < 4; ++i) {
                const u32 b = r.u8At(body + i);
                sbitMax = std::max(sbitMax, b);
                sbitMin = std::min(sbitMin, b);
            }
        } else if (type == 0x49454E44u /* IEND */) {
            break;
        }
        pos = body + length + 4;
    }
    if (!sawIdat) {
        return parseError("PNG", "no image data (IDAT) chunk");
    }
    if (colorType == 3 && !hasPlte) {
        return parseError("PNG", "palette image without PLTE chunk");
    }

    ImageInfo info;
    info.fileFormat = ImageFileFormat::PNG;
    info.width = width;
    info.height = height;
    info.fileBitDepth = depth;
    info.colorSpace = hasSrgb ? ColorSpace::SRGB : ColorSpace::Unspecified;
    const bool alpha = colorType == 4 || colorType == 6 || hasTrns;
    info.hasAlpha = alpha;
    switch (colorType) {
    case 0: info.fileChannels = 1; break;
    case 2: info.fileChannels = 3; break;
    case 3: info.fileChannels = hasTrns ? 4 : 3; break;
    case 4: info.fileChannels = 2; break;
    case 6: info.fileChannels = 4; break;
    default: break;
    }
    const bool wide = depth == 16;
    if (alpha) {
        info.decodedFormat = wide ? PixelFormat::RGBA16 : PixelFormat::RGBA8;
    } else if (colorType == 0) {
        info.decodedFormat = wide ? PixelFormat::R16 : PixelFormat::R8;
    } else {
        info.decodedFormat = wide ? PixelFormat::RGB16 : PixelFormat::RGB8;
    }
    const u32 container = colorType == 3 ? 8 : depth;
    if (sbitMax > 0 && sbitMax <= container && sbitMax < container) {
        info.significantBits = sbitMax;
    }
    if (extra != nullptr) {
        extra->colorType = colorType;
        extra->bitDepth = depth;
        extra->interlaced = interlace == 1;
        extra->uniformSignificantBits = sbitMax > 0 && sbitMax == sbitMin && colorType != 3 && depth >= 8;
    }
    return info;
}

Result<ImageInfo> probeJpegHeader(std::span<const std::byte> data) {
    const ByteReader r(data);
    if (!isJpegSignature(data)) {
        return parseError("JPEG", "missing JPEG SOI marker");
    }
    usize pos = 2;
    while (true) {
        // 마커 앞의 채움 0xFF 를 건너뛴다
        if (!r.has(pos, 2)) {
            return parseError("JPEG", "no frame header (SOF) before end of data");
        }
        if (r.u8At(pos) != 0xFF) {
            return parseError("JPEG", "expected marker at offset " + std::to_string(pos));
        }
        while (r.has(pos, 2) && r.u8At(pos + 1) == 0xFF) {
            ++pos;
        }
        if (!r.has(pos, 2)) {
            return parseError("JPEG", "truncated marker");
        }
        const u32 marker = r.u8At(pos + 1);
        pos += 2;
        if (marker == 0xD8 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7)) {
            continue; // 길이 없는 마커
        }
        if (marker == 0xD9 || marker == 0xDA) {
            return parseError("JPEG", "scan data or EOI before frame header (SOF)");
        }
        if (!r.has(pos, 2)) {
            return parseError("JPEG", "truncated segment length");
        }
        const u32 length = r.be16(pos);
        if (length < 2 || !r.has(pos, length)) {
            return parseError("JPEG", "invalid segment length");
        }
        const bool isSof = marker >= 0xC0 && marker <= 0xCF && marker != 0xC4 && marker != 0xC8 && marker != 0xCC;
        if (isSof) {
            if (marker != 0xC0 && marker != 0xC1 && marker != 0xC2) {
                return makeError(ErrorCode::Unsupported,
                                 "JPEG frame type SOF" + std::to_string(marker - 0xC0) +
                                     " (lossless, arithmetic or hierarchical) is not supported",
                                 "JPEG");
            }
            if (length < 8) {
                return parseError("JPEG", "truncated frame header");
            }
            const u32 precision = r.u8At(pos + 2);
            const u32 height = r.be16(pos + 3);
            const u32 width = r.be16(pos + 5);
            const u32 components = r.u8At(pos + 7);
            if (precision != 8) {
                return makeError(ErrorCode::Unsupported,
                                 std::to_string(precision) + "-bit JPEG is not supported (8-bit only)", "JPEG");
            }
            if (height == 0) {
                return makeError(ErrorCode::Unsupported, "JPEG with height defined by DNL marker is not supported", "JPEG");
            }
            if (width == 0) {
                return parseError("JPEG", "zero image width");
            }
            if (components != 1 && components != 3 && components != 4) {
                return makeError(ErrorCode::Unsupported,
                                 "JPEG with " + std::to_string(components) + " components is not supported", "JPEG");
            }
            if (length < 8 + 3 * components) {
                return parseError("JPEG", "truncated frame component table");
            }
            ImageInfo info;
            info.fileFormat = ImageFileFormat::JPEG;
            info.width = width;
            info.height = height;
            info.fileChannels = components;
            info.fileBitDepth = 8;
            info.hasAlpha = false;
            info.decodedFormat = components == 1 ? PixelFormat::R8 : PixelFormat::RGB8;
            return info;
        }
        pos += length;
    }
}

Result<ImageInfo> probeBmpHeader(std::span<const std::byte> data) {
    const ByteReader r(data);
    if (!isBmpSignature(data)) {
        return parseError("BMP", "missing BMP signature");
    }
    const u32 pixelOffset = r.le32(10);
    const u32 headerSize = r.le32(14);
    if (headerSize != 12 && headerSize != 40 && headerSize != 52 && headerSize != 56 && headerSize != 108 &&
        headerSize != 124) {
        return makeError(ErrorCode::Unsupported, "BMP header size " + std::to_string(headerSize) + " is not supported", "BMP");
    }
    if (!r.has(14, headerSize)) {
        return parseError("BMP", "truncated DIB header");
    }
    i64 width = 0;
    i64 height = 0;
    u32 bpp = 0;
    u32 compression = 0;
    u32 planes = 0;
    u32 colorsUsed = 0;
    if (headerSize == 12) {
        width = r.le16(18);
        height = r.le16(20); // BITMAPCOREHEADER: 부호 없는 WORD (top-down 없음)
        planes = r.le16(22);
        bpp = r.le16(24);
    } else {
        width = static_cast<i32>(r.le32(18));
        height = static_cast<i32>(r.le32(22));
        planes = r.le16(26);
        bpp = r.le16(28);
        compression = r.le32(30);
        colorsUsed = r.le32(46);
    }
    if (planes != 1) {
        return parseError("BMP", "invalid plane count");
    }
    if (width <= 0 || height == 0 || height == std::numeric_limits<i32>::min()) {
        return parseError("BMP", "invalid image size");
    }
    const u64 absHeight = static_cast<u64>(height < 0 ? -height : height);
    if (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 16 && bpp != 24 && bpp != 32) {
        return makeError(ErrorCode::Unsupported, "BMP with " + std::to_string(bpp) + " bits per pixel is not supported", "BMP");
    }
    if (compression == 1 || compression == 2) {
        return makeError(ErrorCode::Unsupported, "RLE-compressed BMP is not supported", "BMP");
    }
    if (compression != 0 && compression != 3) {
        return makeError(ErrorCode::Unsupported, "BMP compression " + std::to_string(compression) + " is not supported", "BMP");
    }
    if (compression == 3 && bpp != 16 && bpp != 32) {
        return parseError("BMP", "BITFIELDS requires 16 or 32 bits per pixel");
    }
    if (pixelOffset < 14 + headerSize || pixelOffset > data.size()) {
        return parseError("BMP", "pixel data offset out of range");
    }
    // 픽셀 데이터가 파일 안에 다 있는가 (행은 4 바이트 정렬)
    const u64 rowBytes = ((static_cast<u64>(width) * bpp + 31) / 32) * 4;
    if (rowBytes * absHeight > data.size() - pixelOffset) {
        return parseError("BMP", "pixel data is truncated");
    }

    bool alpha = false;
    if (bpp == 32) {
        if (compression == 0) {
            alpha = true; // 32비트 BI_RGB 의 네 번째 바이트를 알파로 본다 (모두 0 이면 불투명으로 디코딩)
        } else if (headerSize >= 56) {
            alpha = r.le32(14 + 52) != 0; // 알파 마스크
        }
    } else if (bpp == 16 && compression == 3 && headerSize >= 56) {
        alpha = r.le32(14 + 52) != 0;
    }

    // 팔레트가 회색이면 R8 로 디코딩한다
    bool grayPalette = false;
    if (bpp <= 8) {
        const u32 entrySize = headerSize == 12 ? 3 : 4;
        u32 entries = colorsUsed != 0 ? colorsUsed : (1u << bpp);
        if (entries > (1u << bpp)) {
            entries = 1u << bpp;
        }
        const usize paletteStart = 14 + headerSize;
        if (!r.has(paletteStart, static_cast<usize>(entries) * entrySize) ||
            paletteStart + static_cast<usize>(entries) * entrySize > pixelOffset) {
            return parseError("BMP", "truncated palette");
        }
        grayPalette = true;
        for (u32 i = 0; i < entries; ++i) {
            const usize e = paletteStart + static_cast<usize>(i) * entrySize;
            if (r.u8At(e) != r.u8At(e + 1) || r.u8At(e + 1) != r.u8At(e + 2)) {
                grayPalette = false;
                break;
            }
        }
    }

    ImageInfo info;
    info.fileFormat = ImageFileFormat::BMP;
    info.width = static_cast<u32>(width);
    info.height = static_cast<u32>(absHeight);
    info.fileBitDepth = bpp;
    info.hasAlpha = alpha;
    info.fileChannels = alpha ? 4 : (grayPalette ? 1 : 3);
    info.decodedFormat = alpha ? PixelFormat::RGBA8 : (grayPalette ? PixelFormat::R8 : PixelFormat::RGB8);
    return info;
}

Result<void> checkInfoLimits(const ImageInfo& info, std::span<const std::byte> data, const ImageLimits& limits) {
    if (data.size() > limits.maxEncodedBytes) {
        return makeError(ErrorCode::OutOfRange, "encoded data of " + std::to_string(data.size()) + " bytes exceeds limit");
    }
    ImageDescriptor d;
    d.width = info.width;
    d.height = info.height;
    d.format = info.decodedFormat;
    return validateDescriptor(d, limits);
}

} // namespace imagoryta::detail
