#pragma once
// 픽셀 저장 형식 (Pixel Format). docs/PixelFormats.md
//
// - PixelFormat 은 "메모리에 샘플이 어떻게 놓이는가" 만 나타낸다. 색 공간 (sRGB · Linear) 과 알파 의미 (Straight ·
//   Premultiplied) 는 ImageDescriptor 의 ColorSpace · AlphaMode 로 따로 관리한다.
// - 모든 다중 바이트 샘플은 호스트 바이트 순서 (네이티브 엔디언) 로 저장한다. 파일 형식 (PNG 의 빅 엔디언 등) 변환은 코덱이 맡는다.
// - 0.1.0 에서 구현된 형식만 열거한다. 나머지 (YUV · Bayer · Packed 등) 는 ROADMAP.md 에서 버전별로 관리한다.
//
// ★ 열거 값은 C ABI (imgt_pixel_format) 와 공유한다 — 바꾸거나 재사용하지 않고 끝에 추가만 한다.

#include <array>
#include <optional>
#include <string_view>

#include <imagoryta/core/Base.hpp>

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

enum class PixelFormat : u32 {
    Unknown = 0,
    R8 = 1,     // 1 × u8 (UNORM)
    RGB8 = 2,   // 3 × u8 (UNORM) — 메모리 순서 R, G, B
    RGBA8 = 3,  // 4 × u8 (UNORM) — R, G, B, A
    BGRA8 = 4,  // 4 × u8 (UNORM) — B, G, R, A (Windows DIB · 일부 카메라 · GPU 스왑체인)
    R16 = 5,    // 1 × u16 (UNORM)
    RGB16 = 6,  // 3 × u16 (UNORM)
    RGBA16 = 7, // 4 × u16 (UNORM)
    R32F = 8,   // 1 × f32 (IEEE 754 binary32)
};
inline constexpr PixelFormat kLastPixelFormat = PixelFormat::R32F;

enum class ComponentType : u8 {
    Unknown = 0,
    UNorm8,  // 부호 없는 8비트 정규화 정수 (0 → 0.0, 255 → 1.0)
    UNorm16, // 부호 없는 16비트 정규화 정수 (0 → 0.0, 65535 → 1.0)
    Float32, // IEEE 754 binary32 (정규화 없음 — 값 그대로)
};

// 채널의 의미
enum class Channel : u8 { None = 0, R, G, B, A };

struct PixelFormatInfo {
    PixelFormat format = PixelFormat::Unknown;
    std::string_view name;           // "RGBA8"
    u32 channelCount = 0;            // 1 · 3 · 4
    u32 bitsPerChannel = 0;          // 저장 비트 수 (컨테이너). 실제 유효 비트는 ImageDescriptor::significantBits
    u32 bitsPerPixel = 0;
    u32 bytesPerChannel = 0;
    u32 bytesPerPixel = 0;
    u32 planeCount = 1;              // 0.1.0 형식은 모두 단일 평면 (interleaved)
    ComponentType componentType = ComponentType::Unknown;
    bool normalized = false;         // UNORM (정수 → [0, 1]) 여부
    bool isFloat = false;
    bool hasAlpha = false;
    i32 alphaIndex = -1;             // 알파 채널의 메모리 위치 (없으면 -1)
    std::array<Channel, 4> channels{}; // 메모리 순서의 채널 의미 (channelCount 개만 유효)
};

// 알 수 없는 값은 format = Unknown, 나머지 0 인 정보를 돌려준다.
[[nodiscard]] const PixelFormatInfo& pixelFormatInfo(PixelFormat format) noexcept;

[[nodiscard]] inline bool isValidPixelFormat(PixelFormat format) noexcept {
    return format != PixelFormat::Unknown && static_cast<u32>(format) <= static_cast<u32>(kLastPixelFormat);
}
[[nodiscard]] std::string_view pixelFormatName(PixelFormat format) noexcept;
// "RGBA8" 등 (대소문자 구분 없음). 모르는 이름은 nullopt
[[nodiscard]] std::optional<PixelFormat> parsePixelFormat(std::string_view name) noexcept;

// 채널 수와 성분 형식으로 0.1.0 형식을 찾는다 (예: 3 × UNorm16 → RGB16). 없으면 nullopt.
// channelCount 4 는 RGBA 순서를 돌려준다.
[[nodiscard]] std::optional<PixelFormat> findPixelFormat(u32 channelCount, ComponentType type) noexcept;

// 성분의 최대 정규화 값 (UNorm8: 255, UNorm16: 65535, Float32: 1.0)
[[nodiscard]] f64 componentMaxValue(ComponentType type) noexcept;

} // namespace imagoryta
