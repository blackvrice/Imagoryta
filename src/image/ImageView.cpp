#include <imagoryta/image/ImageView.hpp>

#include <string>

#include "core/Internal.hpp"

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

template <class Byte>
Result<BasicImageView<Byte>> BasicImageView<Byte>::wrap(void_type* data, usize bufferBytes, const ImageDescriptor& desc,
                                                        usize rowStride, const ImageLimits& limits) {
    if (data == nullptr) {
        return makeError(ErrorCode::InvalidArgument, "image data pointer is null");
    }
    if (auto ok = validateDescriptor(desc, limits); !ok) {
        return std::unexpected(ok.error());
    }
    auto row = minRowBytes(desc);
    if (!row) {
        return std::unexpected(row.error());
    }
    const usize stride = rowStride == 0 ? *row : rowStride;
    auto required = requiredBufferBytes(desc, stride);
    if (!required) {
        return std::unexpected(required.error());
    }
    if (*required > bufferBytes) {
        return makeError(ErrorCode::OutOfRange, "buffer of " + std::to_string(bufferBytes) + " bytes is smaller than the " +
                                                    std::to_string(*required) + " bytes the image needs");
    }
    // 주소 공간 끝을 넘지 않는가 (잘못된 외부 포인터 방어)
    const auto begin = reinterpret_cast<std::uintptr_t>(data);
    if (begin > std::numeric_limits<std::uintptr_t>::max() - *required) {
        return makeError(ErrorCode::InvalidArgument, "image buffer wraps the address space");
    }
    return BasicImageView(static_cast<Byte*>(data), desc, stride);
}

template <class Byte>
Result<BasicImageView<Byte>> BasicImageView<Byte>::subView(const ImageRegion& region) const {
    if (empty()) {
        return makeError(ErrorCode::InvalidArgument, "subView of an empty view");
    }
    if (!regionFits(region, desc_.width, desc_.height)) {
        return makeError(ErrorCode::OutOfRange, "region (" + std::to_string(region.x) + "," + std::to_string(region.y) +
                                                    " " + std::to_string(region.width) + "x" +
                                                    std::to_string(region.height) + ") is outside the " +
                                                    std::to_string(desc_.width) + "x" + std::to_string(desc_.height) +
                                                    " image");
    }
    ImageDescriptor d = desc_;
    d.width = region.width;
    d.height = region.height;
    Byte* start = data_ + static_cast<usize>(region.y) * rowStride_ +
                  static_cast<usize>(region.x) * pixelFormatInfo(desc_.format).bytesPerPixel;
    return BasicImageView(start, d, rowStride_);
}

template <class Byte>
Result<BasicImageView<Byte>> BasicImageView<Byte>::withSignificantBits(u32 bits) const {
    ImageDescriptor d = desc_;
    d.significantBits = bits;
    if (auto ok = validateDescriptor(d, ImageLimits{u32(-1), u32(-1), u64(-1), u64(-1), u64(-1)}); !ok) {
        return std::unexpected(ok.error());
    }
    BasicImageView v = *this;
    v.desc_ = d;
    return v;
}

template class BasicImageView<std::byte>;
template class BasicImageView<const std::byte>;

Result<void> validateView(ConstImageView view) {
    if (view.data() == nullptr) {
        return makeError(ErrorCode::InvalidArgument, "image view is empty");
    }
    const ImageLimits unlimited{u32(-1), u32(-1), u64(-1), u64(-1), u64(-1)};
    if (auto ok = validateDescriptor(view.descriptor(), unlimited); !ok) {
        return ok;
    }
    if (view.rowStride() < view.rowBytes()) {
        return makeError(ErrorCode::InvalidArgument, "row stride is smaller than the row size");
    }
    return {};
}

} // namespace imagoryta
