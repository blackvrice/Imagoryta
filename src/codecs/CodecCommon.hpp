#pragma once
// 코덱 내부 공용: 헤더 파서 · stb 백엔드 · 인코딩 준비.

#include <memory>
#include <span>
#include <string>
#include <vector>

#include <imagoryta/codec/Codec.hpp>

#include "core/Internal.hpp"

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE::detail {

// --- 바이트 읽기 (범위 확인) --------------------------------------------------------
class ByteReader {
public:
    explicit ByteReader(std::span<const std::byte> data) noexcept : data_(data) {}
    [[nodiscard]] usize size() const noexcept { return data_.size(); }
    [[nodiscard]] bool has(usize offset, usize count) const noexcept {
        return offset <= data_.size() && count <= data_.size() - offset;
    }
    [[nodiscard]] u8 u8At(usize o) const noexcept { return static_cast<u8>(data_[o]); }
    [[nodiscard]] u16 be16(usize o) const noexcept { return static_cast<u16>((u8At(o) << 8) | u8At(o + 1)); }
    [[nodiscard]] u32 be32(usize o) const noexcept {
        return (u32{u8At(o)} << 24) | (u32{u8At(o + 1)} << 16) | (u32{u8At(o + 2)} << 8) | u32{u8At(o + 3)};
    }
    [[nodiscard]] u16 le16(usize o) const noexcept { return static_cast<u16>(u8At(o) | (u8At(o + 1) << 8)); }
    [[nodiscard]] u32 le32(usize o) const noexcept {
        return u32{u8At(o)} | (u32{u8At(o + 1)} << 8) | (u32{u8At(o + 2)} << 16) | (u32{u8At(o + 3)} << 24);
    }

private:
    std::span<const std::byte> data_;
};

// --- 자체 헤더 파서 (전체 디코딩 전 검증) ----------------------------------------------------
struct PngHeaderExtra {
    u32 colorType = 0;
    u32 bitDepth = 0;
    bool interlaced = false;
    bool uniformSignificantBits = false; // 모든 채널의 sBIT 가 같다
};
[[nodiscard]] bool isPngSignature(std::span<const std::byte> data) noexcept;
[[nodiscard]] bool isJpegSignature(std::span<const std::byte> data) noexcept;
[[nodiscard]] bool isBmpSignature(std::span<const std::byte> data) noexcept;
[[nodiscard]] Result<ImageInfo> probePngHeader(std::span<const std::byte> data, PngHeaderExtra* extra = nullptr);
[[nodiscard]] Result<ImageInfo> probeJpegHeader(std::span<const std::byte> data);
[[nodiscard]] Result<ImageInfo> probeBmpHeader(std::span<const std::byte> data);

// 헤더 정보가 제한 안에 있는가 (디코딩 결과 크기 포함)
[[nodiscard]] Result<void> checkInfoLimits(const ImageInfo& info, std::span<const std::byte> data, const ImageLimits& limits);

// --- stb 백엔드 (StbBackend.cpp) -----------------------------------------------------
// 메모리에서 디코딩해 desc 형식 (8 또는 16 비트, channels = 형식 채널 수) 의 Image 로 만든다.
// 디코딩 결과 크기가 desc 와 다르면 ParseError.
[[nodiscard]] Result<Image> stbDecode(std::span<const std::byte> data, const ImageDescriptor& desc,
                                      const DecodeOptions& options, const char* formatName);
// zlib 스트림 압축 (PNG IDAT)
[[nodiscard]] Result<std::vector<std::byte>> stbZlibCompress(std::span<const std::byte> data, int quality);
// 연속 메모리 (stride = width × channels) 의 8비트 1 또는 3 채널을 JPEG 로
[[nodiscard]] Result<std::vector<std::byte>> stbEncodeJpeg(const std::byte* pixels, u32 width, u32 height, u32 channels,
                                                           int quality);

// --- 인코딩 준비 ----------------------------------------------------------------
// 코덱이 그대로 쓸 수 있는 형식이 아니면 정책에 따라 변환본을 만든다.
struct EncodeSource {
    Image converted;      // 변환한 경우의 소유 이미지
    ConstImageView view;  // 인코더가 읽을 뷰 (원본 또는 converted)
};
// lossless 에 있는 형식은 그대로. 손실 없이 바꿀 수 있는 형식 (losslessMap) 은 바꾼다.
// 그 밖은 policy == AllowLossy 일 때만 lossyTarget(format) 으로 바꾼다.
using FormatMapper = PixelFormat (*)(PixelFormat);
[[nodiscard]] Result<EncodeSource> prepareEncodeSource(ConstImageView image, PrecisionPolicy policy,
                                                       FormatMapper losslessTarget, FormatMapper lossyTarget,
                                                       const char* codecName);

// 디코딩 후 공통 처리 (targetFormat 변환)
[[nodiscard]] Result<Image> finishDecode(Result<Image> decoded, const DecodeOptions& options);

// --- 내장 코덱 생성 ------------------------------------------------------------------
[[nodiscard]] std::shared_ptr<const ImageCodec> makePngCodec();
[[nodiscard]] std::shared_ptr<const ImageCodec> makeJpegCodec();
[[nodiscard]] std::shared_ptr<const ImageCodec> makeBmpCodec();

} // namespace imagoryta::detail
