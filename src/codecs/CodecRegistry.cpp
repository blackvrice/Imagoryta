#include <imagoryta/codec/Codec.hpp>

#include <algorithm>
#include <cctype>
#include <string>

#include "codecs/CodecCommon.hpp"
#include "processing/ConvertKernels.hpp"

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {
namespace detail {

Result<EncodeSource> prepareEncodeSource(ConstImageView image, PrecisionPolicy policy, FormatMapper losslessTarget,
                                         FormatMapper lossyTarget, const char* codecName) {
    if (auto ok = validateView(image); !ok) {
        return std::unexpected(ok.error());
    }
    if (static_cast<u32>(policy) > static_cast<u32>(PrecisionPolicy::AllowLossy)) {
        return makeError(ErrorCode::InvalidArgument, "invalid precision policy", codecName);
    }
    EncodeSource source;
    source.view = image;
    const PixelFormat f = image.format();
    PixelFormat target = losslessTarget(f);
    if (target == PixelFormat::Unknown) {
        // 코덱이 그대로 담을 수 있는가: lossyTarget 이 Unknown 을 돌려주고 손실 없이 바꿀 형식도 없으면 그대로 쓴다
        const PixelFormat lossy = lossyTarget(f);
        if (lossy == PixelFormat::Unknown) {
            return source;
        }
        if (policy != PrecisionPolicy::AllowLossy) {
            return makeError(ErrorCode::Unsupported,
                             std::string(codecName) + " cannot store " + std::string(pixelFormatName(f)) +
                                 " without losing precision or channels; convert explicitly or set "
                                 "EncodeOptions::precision = PrecisionPolicy::AllowLossy (would convert to " +
                                 std::string(pixelFormatName(lossy)) + ")",
                             codecName);
        }
        target = lossy;
    }
    auto converted = convertFormat(image, target);
    if (!converted) {
        return std::unexpected(converted.error());
    }
    source.converted = std::move(*converted);
    source.view = source.converted.view();
    return source;
}

Result<Image> finishDecode(Result<Image> decoded, const DecodeOptions& options) {
    if (!decoded || options.targetFormat == PixelFormat::Unknown || decoded->format() == options.targetFormat) {
        return decoded;
    }
    ImageCreateOptions create;
    create.allocator = options.allocator;
    create.limits = options.limits;
    return convertFormat(decoded->view(), options.targetFormat, {}, create);
}

} // namespace detail

namespace {

std::string lowerExtension(std::string_view extensionOrPath) {
    const auto dot = extensionOrPath.find_last_of('.');
    std::string_view ext = dot == std::string_view::npos ? extensionOrPath : extensionOrPath.substr(dot + 1);
    std::string out(ext);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

} // namespace

std::string_view imageFileFormatName(ImageFileFormat format) noexcept {
    switch (format) {
    case ImageFileFormat::Unknown: return "Unknown";
    case ImageFileFormat::PNG: return "PNG";
    case ImageFileFormat::JPEG: return "JPEG";
    case ImageFileFormat::BMP: return "BMP";
    }
    return "Invalid";
}

std::shared_ptr<CodecRegistry> CodecRegistry::createWithBuiltinCodecs() {
    auto registry = std::make_shared<CodecRegistry>();
#if defined(IMAGORYTA_HAS_BMP)
    (void)registry->registerCodec(detail::makeBmpCodec());
#endif
#if defined(IMAGORYTA_HAS_JPEG)
    (void)registry->registerCodec(detail::makeJpegCodec());
#endif
#if defined(IMAGORYTA_HAS_PNG)
    (void)registry->registerCodec(detail::makePngCodec());
#endif
    return registry;
}

CodecRegistry& CodecRegistry::global() {
    // 처음 쓸 때 만들고 프로세스 끝까지 둔다 (정적 소멸 순서 문제를 피하려고 해제하지 않는다)
    static CodecRegistry* instance = [] {
        auto* r = new CodecRegistry();
        auto builtin = createWithBuiltinCodecs();
        for (auto& c : builtin->codecs()) {
            (void)r->registerCodec(c);
        }
        return r;
    }();
    return *instance;
}

Result<void> CodecRegistry::registerCodec(std::shared_ptr<const ImageCodec> codec) {
    if (!codec) {
        return makeError(ErrorCode::InvalidArgument, "codec is null");
    }
    if (codec->name().empty()) {
        return makeError(ErrorCode::InvalidArgument, "codec name is empty");
    }
    return detail::guarded("registerCodec", [&]() -> Result<void> {
        std::unique_lock lock(mutex_);
        for (const auto& c : codecs_) {
            if (c->name() == codec->name()) {
                return makeError(ErrorCode::AlreadyExists, "codec '" + std::string(codec->name()) + "' is already registered");
            }
        }
        codecs_.push_back(std::move(codec));
        return {};
    });
}

Result<void> CodecRegistry::unregisterCodec(std::string_view name) {
    std::unique_lock lock(mutex_);
    auto it = std::find_if(codecs_.begin(), codecs_.end(), [&](const auto& c) { return c->name() == name; });
    if (it == codecs_.end()) {
        return makeError(ErrorCode::NotFound, "codec '" + std::string(name) + "' is not registered");
    }
    codecs_.erase(it);
    return {};
}

std::shared_ptr<const ImageCodec> CodecRegistry::findByName(std::string_view name) const {
    std::shared_lock lock(mutex_);
    for (const auto& c : codecs_) {
        if (c->name() == name) {
            return c;
        }
    }
    return nullptr;
}

std::shared_ptr<const ImageCodec> CodecRegistry::findByFormat(ImageFileFormat format) const {
    std::shared_lock lock(mutex_);
    for (auto it = codecs_.rbegin(); it != codecs_.rend(); ++it) { // 나중에 등록한 것이 먼저
        if ((*it)->fileFormat() == format) {
            return *it;
        }
    }
    return nullptr;
}

std::shared_ptr<const ImageCodec> CodecRegistry::findByExtension(std::string_view extensionOrPath) const {
    const std::string ext = lowerExtension(extensionOrPath);
    if (ext.empty()) {
        return nullptr;
    }
    std::shared_lock lock(mutex_);
    for (auto it = codecs_.rbegin(); it != codecs_.rend(); ++it) {
        for (std::string_view e : (*it)->extensions()) {
            if (e == ext) {
                return *it;
            }
        }
    }
    return nullptr;
}

std::shared_ptr<const ImageCodec> CodecRegistry::detect(std::span<const std::byte> data) const {
    std::shared_lock lock(mutex_);
    for (auto it = codecs_.rbegin(); it != codecs_.rend(); ++it) {
        if ((*it)->matches(data)) {
            return *it;
        }
    }
    return nullptr;
}

std::vector<std::shared_ptr<const ImageCodec>> CodecRegistry::codecs() const {
    std::shared_lock lock(mutex_);
    return codecs_;
}

ImageFileFormat detectImageFileFormat(std::span<const std::byte> data) {
    auto codec = CodecRegistry::global().detect(data);
    return codec ? codec->fileFormat() : ImageFileFormat::Unknown;
}

ImageFileFormat imageFileFormatFromExtension(std::string_view extensionOrPath) {
    auto codec = CodecRegistry::global().findByExtension(extensionOrPath);
    return codec ? codec->fileFormat() : ImageFileFormat::Unknown;
}

Result<ImageInfo> probeImage(std::span<const std::byte> data, const ImageLimits& limits) {
    return detail::guarded("probeImage", [&]() -> Result<ImageInfo> {
        auto codec = CodecRegistry::global().detect(data);
        if (!codec) {
            return makeError(ErrorCode::Unsupported, "unknown or unsupported image format");
        }
        return codec->probe(data, limits);
    });
}

Result<Image> decodeImage(std::span<const std::byte> data, const DecodeOptions& options) {
    return detail::guarded("decodeImage", [&]() -> Result<Image> {
        if (data.empty()) {
            return makeError(ErrorCode::InvalidArgument, "no image data");
        }
        if (data.size() > options.limits.maxEncodedBytes) {
            return makeError(ErrorCode::OutOfRange, "encoded data exceeds limit");
        }
        auto codec = CodecRegistry::global().detect(data);
        if (!codec || !codec->canDecode()) {
            return makeError(ErrorCode::Unsupported, "unknown or unsupported image format");
        }
        return codec->decode(data, options);
    });
}

Result<std::vector<std::byte>> encodeImage(ConstImageView image, ImageFileFormat format, const EncodeOptions& options) {
    return detail::guarded("encodeImage", [&]() -> Result<std::vector<std::byte>> {
        auto codec = CodecRegistry::global().findByFormat(format);
        if (!codec || !codec->canEncode()) {
            return makeError(ErrorCode::Unsupported,
                             "no encoder for format " + std::string(imageFileFormatName(format)) + " in this build");
        }
        return codec->encode(image, options);
    });
}

} // namespace imagoryta
