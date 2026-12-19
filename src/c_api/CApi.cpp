// C ABI 구현. 모든 진입점은 예외를 잡아 오류 코드로 바꾼다 (C++ 예외가 C 경계를 넘지 않는다).

#include <imagoryta/c_api/imagoryta.h>

#include <cstdlib>
#include <cstring>
#include <new>
#include <string>

#include <imagoryta/Imagoryta.hpp>

namespace img = imagoryta;

// 불투명 핸들: 소유 이미지이거나 외부 메모리 뷰
struct imgt_image {
    img::Image owned;
    img::ImageView view; // 소유 이미지면 owned.view()
    bool ownsMemory = false;
    bool readOnly = false;
};

namespace {

using img::usize;

thread_local std::string tlsLastError;

imgt_result codeOf(img::ErrorCode code) noexcept {
    using E = img::ErrorCode;
    switch (code) {
    case E::InvalidArgument: return IMGT_ERROR_INVALID_ARGUMENT;
    case E::NotFound: return IMGT_ERROR_NOT_FOUND;
    case E::ParseError: return IMGT_ERROR_PARSE;
    case E::ValidationFailed: return IMGT_ERROR_VALIDATION;
    case E::IoError: return IMGT_ERROR_IO;
    case E::Unsupported: return IMGT_ERROR_UNSUPPORTED;
    case E::OutOfRange: return IMGT_ERROR_OUT_OF_RANGE;
    case E::OutOfMemory: return IMGT_ERROR_OUT_OF_MEMORY;
    case E::PermissionDenied: return IMGT_ERROR_PERMISSION_DENIED;
    case E::VersionMismatch: return IMGT_ERROR_VERSION_MISMATCH;
    case E::AlreadyExists: return IMGT_ERROR_INVALID_ARGUMENT;
    default: return IMGT_ERROR_UNKNOWN;
    }
}

imgt_result fail(imgt_result code, std::string message) noexcept {
    try {
        tlsLastError = std::move(message);
    } catch (...) {
        tlsLastError.clear();
    }
    return code;
}

imgt_result fail(const img::Error& e) noexcept {
    try {
        return fail(codeOf(e.code), e.describe());
    } catch (...) {
        return fail(codeOf(e.code), std::string());
    }
}

template <class F>
imgt_result guard(F&& f) noexcept {
    try {
        return f();
    } catch (const std::bad_alloc&) {
        return fail(IMGT_ERROR_OUT_OF_MEMORY, "out of memory");
    } catch (const std::exception& e) {
        return fail(IMGT_ERROR_INTERNAL, e.what());
    } catch (...) {
        return fail(IMGT_ERROR_INTERNAL, "unknown exception");
    }
}

img::ConstImageView viewOf(const imgt_image* h) noexcept {
    return h->view;
}

// 새 소유 핸들을 만든다 (실패 시 nullptr 대신 오류)
imgt_result wrapOwned(img::Image&& image, imgt_image** out) {
    auto* h = new (std::nothrow) imgt_image();
    if (h == nullptr) {
        return fail(IMGT_ERROR_OUT_OF_MEMORY, "out of memory");
    }
    h->owned = std::move(image);
    h->view = h->owned.view();
    h->ownsMemory = true;
    *out = h;
    return IMGT_OK;
}

imgt_result fromResult(img::Result<img::Image>&& r, imgt_image** out) {
    if (!r) {
        return fail(r.error());
    }
    return wrapOwned(std::move(*r), out);
}

std::filesystem::path pathFromUtf8(const char* utf8) {
    const auto* begin = reinterpret_cast<const char8_t*>(utf8);
    return std::filesystem::path(std::u8string(begin, begin + std::strlen(utf8)));
}

img::EncodeOptions encodeOptionsFrom(const imgt_encode_options* o) {
    img::EncodeOptions opts;
    if (o == nullptr) {
        return opts;
    }
    // struct_size 로 아는 필드만 읽는다
    const auto has = [o](usize offsetEnd) { return o->struct_size >= offsetEnd; };
    if (has(offsetof(imgt_encode_options, jpeg_quality) + sizeof(int32_t))) {
        opts.jpegQuality = o->jpeg_quality;
    }
    if (has(offsetof(imgt_encode_options, png_compression_level) + sizeof(int32_t))) {
        opts.pngCompressionLevel = o->png_compression_level;
    }
    if (has(offsetof(imgt_encode_options, precision) + sizeof(uint32_t))) {
        opts.precision = static_cast<img::PrecisionPolicy>(o->precision);
    }
    return opts;
}

bool checkOut(void* p) noexcept {
    return p != nullptr;
}

} // namespace

extern "C" {

uint32_t IMGT_CALL imgt_get_version(void) {
    return (IMAGORYTA_VERSION_MAJOR << 16) | (IMAGORYTA_VERSION_MINOR << 8) | IMAGORYTA_VERSION_PATCH;
}

const char* IMGT_CALL imgt_get_version_string(void) {
    return IMAGORYTA_VERSION_STRING;
}

uint32_t IMGT_CALL imgt_get_abi_version(void) {
    return IMAGORYTA_C_ABI_VERSION;
}

const char* IMGT_CALL imgt_get_last_error(void) {
    return tlsLastError.c_str();
}

imgt_result IMGT_CALL imgt_create_image(uint32_t width, uint32_t height, imgt_pixel_format format, imgt_image** out_image) {
    return guard([&] {
        if (!checkOut(out_image)) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "out_image is null");
        }
        img::ImageDescriptor d;
        d.width = width;
        d.height = height;
        d.format = static_cast<img::PixelFormat>(format);
        if (img::pixelFormatInfo(d.format).hasAlpha) {
            d.alphaMode = img::AlphaMode::Straight;
        }
        return fromResult(img::Image::create(d), out_image);
    });
}

imgt_result IMGT_CALL imgt_create_image_view(void* data, uint64_t buffer_size, uint32_t width, uint32_t height,
                                             imgt_pixel_format format, uint64_t row_stride, int32_t read_only,
                                             imgt_image** out_image) {
    return guard([&] {
        if (!checkOut(out_image)) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "out_image is null");
        }
        if (buffer_size > SIZE_MAX || row_stride > SIZE_MAX) {
            return fail(IMGT_ERROR_OUT_OF_RANGE, "buffer size does not fit in size_t");
        }
        img::ImageDescriptor d;
        d.width = width;
        d.height = height;
        d.format = static_cast<img::PixelFormat>(format);
        if (img::pixelFormatInfo(d.format).hasAlpha) {
            d.alphaMode = img::AlphaMode::Straight;
        }
        const img::ImageLimits unlimited{UINT32_MAX, UINT32_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX};
        auto view = img::ImageView::wrap(data, static_cast<usize>(buffer_size), d, static_cast<usize>(row_stride), unlimited);
        if (!view) {
            return fail(view.error());
        }
        auto* h = new (std::nothrow) imgt_image();
        if (h == nullptr) {
            return fail(IMGT_ERROR_OUT_OF_MEMORY, "out of memory");
        }
        h->view = *view;
        h->ownsMemory = false;
        h->readOnly = read_only != 0;
        *out_image = h;
        return IMGT_OK;
    });
}

imgt_result IMGT_CALL imgt_clone_image(const imgt_image* image, imgt_image** out_image) {
    return guard([&] {
        if (image == nullptr || !checkOut(out_image)) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "image or out_image is null");
        }
        return fromResult(img::Image::copyFrom(viewOf(image)), out_image);
    });
}

void IMGT_CALL imgt_destroy_image(imgt_image* image) {
    delete image; // noexcept 소멸자
}

imgt_result IMGT_CALL imgt_get_image_info(const imgt_image* image, imgt_image_info* out_info) {
    return guard([&] {
        if (image == nullptr || out_info == nullptr) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "image or out_info is null");
        }
        if (out_info->struct_size < sizeof(imgt_image_info)) {
            return fail(IMGT_ERROR_VERSION_MISMATCH, "imgt_image_info.struct_size is too small");
        }
        const img::ConstImageView v = viewOf(image);
        const auto& fi = v.formatInfo();
        imgt_image_info info{};
        info.struct_size = sizeof(imgt_image_info);
        info.width = v.width();
        info.height = v.height();
        info.format = static_cast<imgt_pixel_format>(v.format());
        info.color_space = static_cast<imgt_color_space>(v.descriptor().colorSpace);
        info.alpha_mode = static_cast<imgt_alpha_mode>(img::effectiveAlphaMode(v.descriptor()));
        info.significant_bits = img::effectiveSignificantBits(v.descriptor());
        info.channel_count = fi.channelCount;
        info.bytes_per_pixel = fi.bytesPerPixel;
        info.owns_memory = image->ownsMemory ? 1u : 0u;
        info.row_stride = v.rowStride();
        info.size_bytes = v.spanBytes();
        *out_info = info;
        return IMGT_OK;
    });
}

imgt_result IMGT_CALL imgt_get_image_data(imgt_image* image, void** out_data, uint64_t* out_row_stride) {
    return guard([&] {
        if (image == nullptr || out_data == nullptr) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "image or out_data is null");
        }
        if (image->readOnly) {
            return fail(IMGT_ERROR_PERMISSION_DENIED, "image view is read-only");
        }
        *out_data = image->view.data();
        if (out_row_stride != nullptr) {
            *out_row_stride = image->view.rowStride();
        }
        return IMGT_OK;
    });
}

imgt_result IMGT_CALL imgt_get_image_data_const(const imgt_image* image, const void** out_data, uint64_t* out_row_stride) {
    return guard([&] {
        if (image == nullptr || out_data == nullptr) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "image or out_data is null");
        }
        *out_data = image->view.data();
        if (out_row_stride != nullptr) {
            *out_row_stride = image->view.rowStride();
        }
        return IMGT_OK;
    });
}

imgt_result IMGT_CALL imgt_set_color_space(imgt_image* image, imgt_color_space color_space) {
    return guard([&] {
        if (image == nullptr) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "image is null");
        }
        if (color_space > IMGT_COLOR_SPACE_LINEAR_SRGB) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "invalid color space");
        }
        const auto cs = static_cast<img::ColorSpace>(color_space);
        image->view = image->view.withColorSpace(cs);
        if (image->ownsMemory) {
            image->owned.setColorSpace(cs);
        }
        return IMGT_OK;
    });
}

imgt_result IMGT_CALL imgt_set_significant_bits(imgt_image* image, uint32_t bits) {
    return guard([&] {
        if (image == nullptr) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "image is null");
        }
        auto v = image->view.withSignificantBits(bits);
        if (!v) {
            return fail(v.error());
        }
        image->view = *v;
        if (image->ownsMemory) {
            (void)image->owned.setSignificantBits(bits);
        }
        return IMGT_OK;
    });
}

imgt_result IMGT_CALL imgt_load_image(const char* utf8_path, imgt_image** out_image) {
    return guard([&] {
        if (utf8_path == nullptr || !checkOut(out_image)) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "path or out_image is null");
        }
        return fromResult(img::loadImage(pathFromUtf8(utf8_path)), out_image);
    });
}

imgt_result IMGT_CALL imgt_save_image(const imgt_image* image, const char* utf8_path, imgt_file_format format,
                                      const imgt_encode_options* options) {
    return guard([&] {
        if (image == nullptr || utf8_path == nullptr) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "image or path is null");
        }
        auto r = img::saveImage(pathFromUtf8(utf8_path), viewOf(image), encodeOptionsFrom(options),
                                static_cast<img::ImageFileFormat>(format));
        return r ? IMGT_OK : fail(r.error());
    });
}

imgt_result IMGT_CALL imgt_decode_image(const void* data, uint64_t size, imgt_image** out_image) {
    return guard([&] {
        if (data == nullptr || !checkOut(out_image)) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "data or out_image is null");
        }
        if (size > SIZE_MAX) {
            return fail(IMGT_ERROR_OUT_OF_RANGE, "size does not fit in size_t");
        }
        std::span<const std::byte> bytes(static_cast<const std::byte*>(data), static_cast<usize>(size));
        return fromResult(img::decodeImage(bytes), out_image);
    });
}

imgt_result IMGT_CALL imgt_encode_image(const imgt_image* image, imgt_file_format format,
                                        const imgt_encode_options* options, imgt_buffer* out_buffer) {
    return guard([&] {
        if (image == nullptr || out_buffer == nullptr) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "image or out_buffer is null");
        }
        auto encoded = img::encodeImage(viewOf(image), static_cast<img::ImageFileFormat>(format), encodeOptionsFrom(options));
        if (!encoded) {
            return fail(encoded.error());
        }
        void* mem = std::malloc(encoded->empty() ? 1 : encoded->size());
        if (mem == nullptr) {
            return fail(IMGT_ERROR_OUT_OF_MEMORY, "out of memory");
        }
        if (!encoded->empty()) {
            std::memcpy(mem, encoded->data(), encoded->size());
        }
        out_buffer->data = mem;
        out_buffer->size = encoded->size();
        return IMGT_OK;
    });
}

void IMGT_CALL imgt_free_buffer(imgt_buffer* buffer) {
    if (buffer == nullptr) {
        return;
    }
    std::free(buffer->data); // SDK 안의 C 런타임으로 해제한다 (DLL 경계에서도 같은 런타임)
    buffer->data = nullptr;
    buffer->size = 0;
}

imgt_result IMGT_CALL imgt_probe_image(const void* data, uint64_t size, imgt_file_format* out_format,
                                       imgt_image_info* out_info) {
    return guard([&] {
        if (data == nullptr) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "data is null");
        }
        if (out_info != nullptr && out_info->struct_size < sizeof(imgt_image_info)) {
            return fail(IMGT_ERROR_VERSION_MISMATCH, "imgt_image_info.struct_size is too small");
        }
        if (size > SIZE_MAX) {
            return fail(IMGT_ERROR_OUT_OF_RANGE, "size does not fit in size_t");
        }
        std::span<const std::byte> bytes(static_cast<const std::byte*>(data), static_cast<usize>(size));
        auto info = img::probeImage(bytes);
        if (!info) {
            return fail(info.error());
        }
        if (out_format != nullptr) {
            *out_format = static_cast<imgt_file_format>(info->fileFormat);
        }
        if (out_info != nullptr) {
            const auto& fi = img::pixelFormatInfo(info->decodedFormat);
            imgt_image_info o{};
            o.struct_size = sizeof(imgt_image_info);
            o.width = info->width;
            o.height = info->height;
            o.format = static_cast<imgt_pixel_format>(info->decodedFormat);
            o.color_space = static_cast<imgt_color_space>(info->colorSpace);
            o.alpha_mode = info->hasAlpha ? IMGT_ALPHA_MODE_STRAIGHT : IMGT_ALPHA_MODE_NONE;
            o.significant_bits = info->significantBits;
            o.channel_count = fi.channelCount;
            o.bytes_per_pixel = fi.bytesPerPixel;
            *out_info = o;
        }
        return IMGT_OK;
    });
}

imgt_result IMGT_CALL imgt_resize(const imgt_image* image, uint32_t width, uint32_t height, imgt_resize_filter filter,
                                  imgt_image** out_image) {
    return guard([&] {
        if (image == nullptr || !checkOut(out_image)) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "image or out_image is null");
        }
        img::ResizeOptions o;
        o.filter = static_cast<img::ResizeFilter>(filter);
        return fromResult(img::resize(viewOf(image), width, height, o), out_image);
    });
}

imgt_result IMGT_CALL imgt_crop(const imgt_image* image, uint32_t x, uint32_t y, uint32_t width, uint32_t height,
                                imgt_image** out_image) {
    return guard([&] {
        if (image == nullptr || !checkOut(out_image)) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "image or out_image is null");
        }
        return fromResult(img::crop(viewOf(image), img::ImageRegion{x, y, width, height}), out_image);
    });
}

imgt_result IMGT_CALL imgt_rotate(const imgt_image* image, uint32_t degrees_clockwise, imgt_image** out_image) {
    return guard([&] {
        if (image == nullptr || !checkOut(out_image)) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "image or out_image is null");
        }
        return fromResult(img::rotate(viewOf(image), static_cast<img::Rotation>(degrees_clockwise)), out_image);
    });
}

imgt_result IMGT_CALL imgt_flip(const imgt_image* image, imgt_flip_axis axis, imgt_image** out_image) {
    return guard([&] {
        if (image == nullptr || !checkOut(out_image)) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "image or out_image is null");
        }
        return fromResult(img::flip(viewOf(image), static_cast<img::FlipAxis>(axis)), out_image);
    });
}

imgt_result IMGT_CALL imgt_convert_format(const imgt_image* image, imgt_pixel_format format, imgt_image** out_image) {
    return guard([&] {
        if (image == nullptr || !checkOut(out_image)) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "image or out_image is null");
        }
        return fromResult(img::convertFormat(viewOf(image), static_cast<img::PixelFormat>(format)), out_image);
    });
}

imgt_result IMGT_CALL imgt_grayscale(const imgt_image* image, imgt_image** out_image) {
    return guard([&] {
        if (image == nullptr || !checkOut(out_image)) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "image or out_image is null");
        }
        return fromResult(img::toGrayscale(viewOf(image)), out_image);
    });
}

imgt_result IMGT_CALL imgt_threshold(const imgt_image* image, double threshold, double max_value,
                                     imgt_threshold_type type, imgt_image** out_image) {
    return guard([&] {
        if (image == nullptr || !checkOut(out_image)) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "image or out_image is null");
        }
        img::ThresholdOptions o;
        o.threshold = threshold;
        o.maxValue = max_value;
        o.type = static_cast<img::ThresholdType>(type);
        return fromResult(img::threshold(viewOf(image), o), out_image);
    });
}

imgt_result IMGT_CALL imgt_blend_over(const imgt_image* source, imgt_image* destination, int32_t x, int32_t y,
                                      float opacity) {
    return guard([&] {
        if (source == nullptr || destination == nullptr) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "source or destination is null");
        }
        if (destination->readOnly) {
            return fail(IMGT_ERROR_PERMISSION_DENIED, "destination is read-only");
        }
        img::BlendOptions o;
        o.x = x;
        o.y = y;
        o.opacity = opacity;
        auto r = img::blendOver(viewOf(source), destination->view, o);
        return r ? IMGT_OK : fail(r.error());
    });
}

imgt_result IMGT_CALL imgt_get_statistics(const imgt_image* image, imgt_statistics* out_statistics) {
    return guard([&] {
        if (image == nullptr || out_statistics == nullptr) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "image or out_statistics is null");
        }
        if (out_statistics->struct_size < sizeof(imgt_statistics)) {
            return fail(IMGT_ERROR_VERSION_MISMATCH, "imgt_statistics.struct_size is too small");
        }
        auto stats = img::computeStatistics(viewOf(image));
        if (!stats) {
            return fail(stats.error());
        }
        imgt_statistics out{};
        out.struct_size = sizeof(imgt_statistics);
        out.channel_count = stats->channelCount;
        for (uint32_t c = 0; c < stats->channelCount; ++c) {
            const auto& s = stats->channels[c];
            out.channels[c] = {s.count, s.nanCount, s.minimum, s.maximum, s.sum, s.mean, s.variance, s.standardDeviation};
        }
        *out_statistics = out;
        return IMGT_OK;
    });
}

imgt_result IMGT_CALL imgt_get_histogram(const imgt_image* image, uint32_t channel, uint32_t bin_count, uint64_t* counts,
                                         uint64_t capacity, uint32_t* out_bin_count) {
    return guard([&] {
        if (image == nullptr || out_bin_count == nullptr) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "image or out_bin_count is null");
        }
        const img::ConstImageView v = viewOf(image);
        if (channel >= v.formatInfo().channelCount) {
            return fail(IMGT_ERROR_INVALID_ARGUMENT, "channel out of range");
        }
        img::HistogramOptions o;
        o.binCount = bin_count;
        auto h = img::computeHistogram(v, o);
        if (!h) {
            return fail(h.error());
        }
        *out_bin_count = h->binCount;
        if (counts == nullptr) {
            return IMGT_OK;
        }
        if (capacity < h->binCount) {
            return fail(IMGT_ERROR_OUT_OF_RANGE, "counts capacity is smaller than the bin count");
        }
        for (uint32_t b = 0; b < h->binCount; ++b) {
            counts[b] = h->at(channel, b);
        }
        return IMGT_OK;
    });
}

} // extern "C"
