#include <imagoryta/color/ColorSpace.hpp>
#include <imagoryta/core/Base.hpp>
#include <imagoryta/core/VersionInfo.hpp>

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

SdkVersion libraryVersion() noexcept {
    return {IMAGORYTA_VERSION_MAJOR, IMAGORYTA_VERSION_MINOR, IMAGORYTA_VERSION_PATCH};
}
std::string_view libraryVersionString() noexcept {
    return IMAGORYTA_VERSION_STRING;
}
std::string_view libraryGitCommit() noexcept {
    return IMAGORYTA_GIT_COMMIT;
}
u32 cAbiVersion() noexcept {
    return IMAGORYTA_C_ABI_VERSION;
}

ImageAllocator* defaultImageAllocator() noexcept {
    return std::pmr::new_delete_resource();
}

std::string_view colorSpaceName(ColorSpace space) noexcept {
    switch (space) {
    case ColorSpace::Unspecified: return "Unspecified";
    case ColorSpace::SRGB: return "sRGB";
    case ColorSpace::LinearSRGB: return "LinearSRGB";
    }
    return "Invalid";
}

std::string_view alphaModeName(AlphaMode mode) noexcept {
    switch (mode) {
    case AlphaMode::None: return "None";
    case AlphaMode::Straight: return "Straight";
    case AlphaMode::Premultiplied: return "Premultiplied";
    }
    return "Invalid";
}

} // namespace imagoryta
