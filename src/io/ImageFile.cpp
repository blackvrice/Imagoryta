#include <imagoryta/io/ImageFile.hpp>

#include <cstring>
#include <fstream>
#include <string>
#include <system_error>

#include <axiontela/io/FileIo.hpp>

#include "core/Internal.hpp"

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

Result<std::vector<std::byte>> readFileBytes(const std::filesystem::path& path, u64 maxBytes) {
    return detail::guarded("readFileBytes", [&]() -> Result<std::vector<std::byte>> {
        std::error_code ec;
        const auto size = std::filesystem::file_size(path, ec);
        if (ec) {
            return axiontela::makeSystemError(ec, "cannot read file size", axiontela::io::displayPath(path));
        }
        if (size > maxBytes) {
            return makeError(ErrorCode::OutOfRange,
                             "file of " + std::to_string(size) + " bytes exceeds the " + std::to_string(maxBytes) +
                                 "-byte limit",
                             axiontela::io::displayPath(path));
        }
        // Axiontela::IO readFile (예외 없는 파일 읽기)
        auto text = axiontela::io::readFile(path);
        if (!text) {
            return std::unexpected(text.error());
        }
        if (text->size() > maxBytes) { // 읽는 사이 커진 경우
            return makeError(ErrorCode::OutOfRange, "file grew beyond the limit while reading",
                             axiontela::io::displayPath(path));
        }
        std::vector<std::byte> bytes(text->size());
        if (!text->empty()) {
            std::memcpy(bytes.data(), text->data(), text->size());
        }
        return bytes;
    });
}

Result<Image> loadImage(const std::filesystem::path& path, const DecodeOptions& options) {
    auto bytes = readFileBytes(path, options.limits.maxEncodedBytes);
    if (!bytes) {
        return std::unexpected(bytes.error());
    }
    auto image = decodeImage(*bytes, options);
    if (!image && image.error().context.empty()) {
        image.error().context = axiontela::io::displayPath(path);
    }
    return image;
}

Result<ImageInfo> probeImageFile(const std::filesystem::path& path, const ImageLimits& limits) {
    auto bytes = readFileBytes(path, limits.maxEncodedBytes);
    if (!bytes) {
        return std::unexpected(bytes.error());
    }
    return probeImage(*bytes, limits);
}

Result<void> saveImage(const std::filesystem::path& path, ConstImageView image, const EncodeOptions& options,
                       ImageFileFormat format) {
    return detail::guarded("saveImage", [&]() -> Result<void> {
        ImageFileFormat f = format;
        if (f == ImageFileFormat::Unknown) {
            const std::u8string ext = path.extension().u8string();
            f = imageFileFormatFromExtension(std::string(ext.begin(), ext.end()));
            if (f == ImageFileFormat::Unknown) {
                return makeError(ErrorCode::Unsupported, "cannot determine the image format from the file extension",
                                 axiontela::io::displayPath(path));
            }
        }
        auto encoded = encodeImage(image, f, options);
        if (!encoded) {
            return std::unexpected(encoded.error());
        }
        const std::string_view bytes(reinterpret_cast<const char*>(encoded->data()), encoded->size());
        return axiontela::io::writeFileAtomic(path, bytes);
    });
}

} // namespace imagoryta
