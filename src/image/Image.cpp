#include <imagoryta/image/Image.hpp>

#include <bit>
#include <cstring>
#include <string>

#include "core/Internal.hpp"

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

Image::~Image() {
    reset();
}

Image::Image(Image&& other) noexcept
    : data_(std::exchange(other.data_, nullptr)), sizeBytes_(std::exchange(other.sizeBytes_, 0)),
      rowStride_(std::exchange(other.rowStride_, 0)), desc_(std::exchange(other.desc_, ImageDescriptor{})),
      allocator_(std::exchange(other.allocator_, nullptr)) {}

Image& Image::operator=(Image&& other) noexcept {
    if (this != &other) {
        reset();
        data_ = std::exchange(other.data_, nullptr);
        sizeBytes_ = std::exchange(other.sizeBytes_, 0);
        rowStride_ = std::exchange(other.rowStride_, 0);
        desc_ = std::exchange(other.desc_, ImageDescriptor{});
        allocator_ = std::exchange(other.allocator_, nullptr);
    }
    return *this;
}

void Image::reset() noexcept {
    if (data_ != nullptr && allocator_ != nullptr) {
        allocator_->deallocate(data_, sizeBytes_, kBaseAlignment);
    }
    data_ = nullptr;
    sizeBytes_ = 0;
    rowStride_ = 0;
    desc_ = {};
    allocator_ = nullptr;
}

Result<Image> Image::create(const ImageDescriptor& desc, const ImageCreateOptions& options) {
    if (auto ok = validateDescriptor(desc, options.limits); !ok) {
        return std::unexpected(ok.error());
    }
    const usize align = options.rowAlignment == 0 ? 1 : options.rowAlignment;
    if (!std::has_single_bit(align) || align > 4096) {
        return makeError(ErrorCode::InvalidArgument, "rowAlignment must be a power of two up to 4096");
    }
    auto row = minRowBytes(desc);
    if (!row) {
        return std::unexpected(row.error());
    }
    usize stride = 0;
    if (detail::addOverflow(*row, align - 1, stride)) {
        return makeError(ErrorCode::OutOfRange, "row stride overflows");
    }
    stride &= ~(align - 1);
    usize total = 0;
    if (detail::mulOverflow(stride, desc.height, total)) { // 마지막 행도 패딩까지 잡는다 (행 단위 SIMD 안전)
        return makeError(ErrorCode::OutOfRange, "image size overflows");
    }
    if (total > options.limits.maxImageBytes) {
        return makeError(ErrorCode::OutOfRange, "image byte size " + std::to_string(total) + " exceeds limit");
    }
    ImageAllocator* alloc = options.allocator != nullptr ? options.allocator : defaultImageAllocator();
    void* memory = nullptr;
    try {
        memory = alloc->allocate(total, kBaseAlignment);
    } catch (...) {
        memory = nullptr;
    }
    if (memory == nullptr) {
        return makeError(ErrorCode::OutOfMemory, "failed to allocate " + std::to_string(total) + " bytes for a " +
                                                     std::to_string(desc.width) + "x" + std::to_string(desc.height) +
                                                     " image");
    }
    if (options.zeroInitialize) {
        std::memset(memory, 0, total);
    }
    Image image;
    image.data_ = static_cast<std::byte*>(memory);
    image.sizeBytes_ = total;
    image.rowStride_ = stride;
    image.desc_ = desc;
    image.allocator_ = alloc;
    return image;
}

Result<Image> Image::copyFrom(ConstImageView source, const ImageCreateOptions& options) {
    if (auto ok = validateView(source); !ok) {
        return std::unexpected(ok.error());
    }
    ImageCreateOptions opts = options;
    opts.zeroInitialize = opts.rowAlignment > 1; // 패딩만 0 으로 두려면 초기화 (빈틈 없으면 곧 모두 덮어쓴다)
    auto image = create(source.descriptor(), opts);
    if (!image) {
        return image;
    }
    const usize rowBytes = source.rowBytes();
    for (u32 y = 0; y < source.height(); ++y) {
        std::memcpy(image->data_ + static_cast<usize>(y) * image->rowStride_, source.row(y), rowBytes);
    }
    return image;
}

Result<Image> Image::clone() const {
    if (empty()) {
        return makeError(ErrorCode::InvalidArgument, "clone of an empty image");
    }
    ImageCreateOptions opts;
    opts.allocator = allocator_;
    opts.limits = ImageLimits{u32(-1), u32(-1), u64(-1), u64(-1), u64(-1)};
    // 같은 행 간격을 유지한다 (행 간격이 2 의 거듭제곱 정렬로 만들어졌으면 그대로 재현된다)
    const usize row = view().rowBytes();
    opts.rowAlignment = 1;
    for (usize align = 4096; align > 1; align /= 2) {
        if (((row + align - 1) & ~(align - 1)) == rowStride_) {
            opts.rowAlignment = align;
            break;
        }
    }
    return copyFrom(view(), opts);
}

Result<void> Image::setSignificantBits(u32 bits) {
    if (empty()) {
        return makeError(ErrorCode::InvalidArgument, "setSignificantBits on an empty image");
    }
    auto v = view().withSignificantBits(bits);
    if (!v) {
        return std::unexpected(v.error());
    }
    desc_.significantBits = bits;
    return {};
}

} // namespace imagoryta
