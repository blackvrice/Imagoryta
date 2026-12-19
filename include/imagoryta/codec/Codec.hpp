#pragma once
// 이미지 코덱 · 코덱 레지스트리. docs/Codecs.md
//
// 0.1.0 내장 코덱 (빌드 옵션으로 각각 끌 수 있다):
//   PNG  — 디코딩: stb_image (1·2·4·8·16 비트, 팔레트 · tRNS, sBIT 인식), 인코딩: Imagoryta (8·16 비트, sBIT 기록)
//   JPEG — 디코딩: stb_image (baseline · progressive, 8비트), 인코딩: stb_image_write (baseline, 4:2:0 / 4:4:4)
//   BMP  — 디코딩: stb_image (1·4·8·16·24·32 비트 비압축 · BITFIELDS), 인코딩: Imagoryta (8비트 회색 팔레트 · 24 · 32 비트)
//
// 안전: 모든 디코딩은 전체 디코딩 전에 Imagoryta 자체 헤더 파서로 크기 · 형식을 읽고 ImageLimits 를 확인한다.
//
// 스레드 안전: 코덱 객체는 상태가 없고 동시에 써도 된다. CodecRegistry 는 내부 잠금으로 등록 · 해제 · 조회를 동시에 해도 된다.
// 조회 결과 (shared_ptr) 는 해제된 뒤에도 마지막 사용자가 놓을 때까지 살아 있다.

#include <memory>
#include <mutex>
#include <shared_mutex>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <imagoryta/image/Image.hpp>

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

// ★ 값은 C ABI (imgt_file_format) 와 공유한다 — 끝에 추가만 한다.
enum class ImageFileFormat : u32 {
    Unknown = 0,
    PNG = 1,
    JPEG = 2,
    BMP = 3,
};

[[nodiscard]] std::string_view imageFileFormatName(ImageFileFormat format) noexcept;

// 헤더에서 읽은 정보 (전체 디코딩 없이)
struct ImageInfo {
    ImageFileFormat fileFormat = ImageFileFormat::Unknown;
    u32 width = 0;
    u32 height = 0;
    u32 fileChannels = 0;       // 파일의 채널 수 (팔레트는 펼친 뒤 기준: 3 또는 4)
    u32 fileBitDepth = 0;       // 파일의 채널당 비트 (PNG 1·2·4·8·16, JPEG 8, BMP 픽셀당 비트를 채널 기준으로 환산하지 않고 원래 bpp)
    u32 significantBits = 0;    // 파일이 밝힌 유효 비트 (PNG sBIT). 없으면 0
    bool hasAlpha = false;
    PixelFormat decodedFormat = PixelFormat::Unknown; // decode() 가 기본으로 만들 형식
    ColorSpace colorSpace = ColorSpace::Unspecified;   // 파일이 밝힌 경우만 (PNG sRGB 청크)
    u32 frameCount = 1;
};

// 고정밀 데이터를 담을 수 없는 형식으로 저장할 때의 정책
enum class PrecisionPolicy : u32 {
    Reject = 0,     // 손실이 생기면 Unsupported 오류 (기본 — 데이터를 몰래 버리지 않는다)
    AllowLossy = 1, // 명시적 허용: 16비트 → 8비트, Float → 8비트 (clamp [0,1]), 알파 버림 등 변환 후 저장
};

struct DecodeOptions {
    ImageLimits limits{};
    ImageAllocator* allocator = nullptr;
    // 지정하면 디코딩 후 이 형식으로 변환한다 (Convert.hpp 규칙)
    PixelFormat targetFormat = PixelFormat::Unknown;
    // PNG sBIT 가 컨테이너보다 작으면 (예: 16비트 파일에 12비트 데이터) 값을 LSB 정렬로 되돌리고
    // significantBits 를 설정한다. false (기본) 면 파일에 저장된 전체 범위 값을 그대로 돌려준다.
    bool restoreSignificantBits = false;
};

struct EncodeOptions {
    int jpegQuality = 90;          // 1..100
    int pngCompressionLevel = 8;   // 1..9 (zlib 수준에 해당하는 stb 압축 품질)
    PrecisionPolicy precision = PrecisionPolicy::Reject;
};

class ImageCodec {
public:
    virtual ~ImageCodec() = default;

    [[nodiscard]] virtual ImageFileFormat fileFormat() const noexcept = 0;
    [[nodiscard]] virtual std::string_view name() const noexcept = 0;
    // 소문자, 점 없음 ("png")
    [[nodiscard]] virtual std::span<const std::string_view> extensions() const noexcept = 0;
    [[nodiscard]] virtual bool canDecode() const noexcept = 0;
    [[nodiscard]] virtual bool canEncode() const noexcept = 0;
    // 시그니처 확인 (앞부분 몇 바이트로 충분)
    [[nodiscard]] virtual bool matches(std::span<const std::byte> header) const noexcept = 0;
    // 이 형식을 손실 없이 그대로 인코딩할 수 있는가
    [[nodiscard]] virtual bool canEncodeLosslessly(PixelFormat format) const noexcept = 0;

    [[nodiscard]] virtual Result<ImageInfo> probe(std::span<const std::byte> data, const ImageLimits& limits) const = 0;
    [[nodiscard]] virtual Result<Image> decode(std::span<const std::byte> data, const DecodeOptions& options) const = 0;
    [[nodiscard]] virtual Result<std::vector<std::byte>> encode(ConstImageView image, const EncodeOptions& options) const = 0;
};

class CodecRegistry {
public:
    CodecRegistry() = default;
    CodecRegistry(const CodecRegistry&) = delete;
    CodecRegistry& operator=(const CodecRegistry&) = delete;

    // 빌드에 포함된 내장 코덱을 모두 등록한 레지스트리
    [[nodiscard]] static std::shared_ptr<CodecRegistry> createWithBuiltinCodecs();
    // 자유 함수 (decodeImage 등) 가 쓰는 프로세스 전역 레지스트리 (처음 쓸 때 내장 코덱으로 만든다)
    [[nodiscard]] static CodecRegistry& global();

    // 같은 이름이 있으면 AlreadyExists. 나중에 등록한 코덱이 같은 형식 · 확장자에 대해 먼저 선택된다.
    [[nodiscard]] Result<void> registerCodec(std::shared_ptr<const ImageCodec> codec);
    // 없으면 NotFound
    [[nodiscard]] Result<void> unregisterCodec(std::string_view name);

    [[nodiscard]] std::shared_ptr<const ImageCodec> findByName(std::string_view name) const;
    [[nodiscard]] std::shared_ptr<const ImageCodec> findByFormat(ImageFileFormat format) const;
    // "png", ".PNG", "photo.jpeg" 모두 받는다 (마지막 점 뒤를 대소문자 무시로 비교)
    [[nodiscard]] std::shared_ptr<const ImageCodec> findByExtension(std::string_view extensionOrPath) const;
    // 시그니처로 형식을 찾는다
    [[nodiscard]] std::shared_ptr<const ImageCodec> detect(std::span<const std::byte> data) const;
    [[nodiscard]] std::vector<std::shared_ptr<const ImageCodec>> codecs() const;

private:
    mutable std::shared_mutex mutex_;
    std::vector<std::shared_ptr<const ImageCodec>> codecs_;
};

// --- 전역 레지스트리를 쓰는 편의 함수 ---------------------------------------------------
[[nodiscard]] ImageFileFormat detectImageFileFormat(std::span<const std::byte> data);
[[nodiscard]] ImageFileFormat imageFileFormatFromExtension(std::string_view extensionOrPath);
[[nodiscard]] Result<ImageInfo> probeImage(std::span<const std::byte> data, const ImageLimits& limits = {});
[[nodiscard]] Result<Image> decodeImage(std::span<const std::byte> data, const DecodeOptions& options = {});
[[nodiscard]] Result<std::vector<std::byte>> encodeImage(ConstImageView image, ImageFileFormat format,
                                                         const EncodeOptions& options = {});

} // namespace imagoryta
