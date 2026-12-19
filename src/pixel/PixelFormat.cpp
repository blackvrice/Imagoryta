#include <imagoryta/pixel/PixelFormat.hpp>

#include <cctype>

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {
namespace {

using enum Channel;

constexpr PixelFormatInfo makeInfo(PixelFormat f, std::string_view name, u32 channels, ComponentType type,
                                   std::array<Channel, 4> order, i32 alphaIndex) {
    PixelFormatInfo info{};
    info.format = f;
    info.name = name;
    info.channelCount = channels;
    info.componentType = type;
    info.bytesPerChannel = type == ComponentType::UNorm8 ? 1u : type == ComponentType::UNorm16 ? 2u : 4u;
    info.bitsPerChannel = info.bytesPerChannel * 8u;
    info.bytesPerPixel = info.bytesPerChannel * channels;
    info.bitsPerPixel = info.bytesPerPixel * 8u;
    info.planeCount = 1;
    info.normalized = type != ComponentType::Float32;
    info.isFloat = type == ComponentType::Float32;
    info.hasAlpha = alphaIndex >= 0;
    info.alphaIndex = alphaIndex;
    info.channels = order;
    return info;
}

constexpr PixelFormatInfo kUnknown{};

constexpr std::array<PixelFormatInfo, 9> kInfos = {
    kUnknown,
    makeInfo(PixelFormat::R8, "R8", 1, ComponentType::UNorm8, {R, None, None, None}, -1),
    makeInfo(PixelFormat::RGB8, "RGB8", 3, ComponentType::UNorm8, {R, G, B, None}, -1),
    makeInfo(PixelFormat::RGBA8, "RGBA8", 4, ComponentType::UNorm8, {R, G, B, A}, 3),
    makeInfo(PixelFormat::BGRA8, "BGRA8", 4, ComponentType::UNorm8, {B, G, R, A}, 3),
    makeInfo(PixelFormat::R16, "R16", 1, ComponentType::UNorm16, {R, None, None, None}, -1),
    makeInfo(PixelFormat::RGB16, "RGB16", 3, ComponentType::UNorm16, {R, G, B, None}, -1),
    makeInfo(PixelFormat::RGBA16, "RGBA16", 4, ComponentType::UNorm16, {R, G, B, A}, 3),
    makeInfo(PixelFormat::R32F, "R32F", 1, ComponentType::Float32, {R, None, None, None}, -1),
};
static_assert(kInfos.size() == static_cast<usize>(kLastPixelFormat) + 1);

bool equalsIgnoreCase(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) {
        return false;
    }
    for (usize i = 0; i < a.size(); ++i) {
        if (std::toupper(static_cast<unsigned char>(a[i])) != std::toupper(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

} // namespace

const PixelFormatInfo& pixelFormatInfo(PixelFormat format) noexcept {
    const auto index = static_cast<u32>(format);
    if (index >= kInfos.size()) {
        return kUnknown;
    }
    return kInfos[index];
}

std::string_view pixelFormatName(PixelFormat format) noexcept {
    return isValidPixelFormat(format) ? pixelFormatInfo(format).name : std::string_view("Unknown");
}

std::optional<PixelFormat> parsePixelFormat(std::string_view name) noexcept {
    for (const auto& info : kInfos) {
        if (info.format != PixelFormat::Unknown && equalsIgnoreCase(info.name, name)) {
            return info.format;
        }
    }
    return std::nullopt;
}

std::optional<PixelFormat> findPixelFormat(u32 channelCount, ComponentType type) noexcept {
    for (const auto& info : kInfos) {
        if (info.format == PixelFormat::Unknown || info.format == PixelFormat::BGRA8) {
            continue;
        }
        if (info.channelCount == channelCount && info.componentType == type) {
            return info.format;
        }
    }
    return std::nullopt;
}

f64 componentMaxValue(ComponentType type) noexcept {
    switch (type) {
    case ComponentType::UNorm8: return 255.0;
    case ComponentType::UNorm16: return 65535.0;
    case ComponentType::Float32: return 1.0;
    case ComponentType::Unknown: break;
    }
    return 0.0;
}

} // namespace imagoryta
