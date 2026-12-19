#pragma once
// 비소유 이미지 뷰 (ImageView · ConstImageView). docs/ImageCore.md · docs/MemoryOwnership.md
//
// 소유권 · 수명 규칙:
// - 뷰는 픽셀 메모리를 소유하지 않는다. 포인터 · 기술자 · 행 간격만 담은 값 타입이며 복사 비용이 작다.
// - 뷰가 가리키는 메모리 (Image · 외부 카메라 버퍼 · 애플리케이션 버퍼) 는 뷰를 쓰는 동안 살아 있어야 하고,
//   그 사이 재할당되면 안 된다. Image 를 이동 · reset 하면 그 Image 에서 얻은 뷰는 무효가 된다.
// - ImageView 는 쓰기 가능, ConstImageView 는 읽기 전용이다. ImageView → ConstImageView 는 암시적으로 바뀐다.
// - wrap() 은 버퍼 크기 · 행 간격 · 기술자를 검사한다. 검사 뒤 뷰의 모든 행 접근은 버퍼 안에 있음이 보장된다.
// - 정렬 요구 없음: 16 / 32 비트 샘플이 정렬되지 않은 주소에 있어도 된다 (SDK 내부는 memcpy 로 읽는다).
//
// 스레드 안전: 뷰 자체는 값 타입. 같은 메모리를 여러 스레드가 동시에 읽는 것은 안전하고,
// 한 스레드라도 쓰는 동안 다른 접근이 겹치면 호출자가 동기화해야 한다 (docs/ThreadSafety.md).

#include <cassert>
#include <cstddef>
#include <span>
#include <type_traits>

#include <imagoryta/image/ImageDescriptor.hpp>

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

class Image;

namespace detail {
struct ViewFactory;
} // namespace detail

template <class Byte>
class BasicImageView {
    static_assert(std::is_same_v<std::remove_const_t<Byte>, std::byte>);

public:
    using byte_type = Byte;
    using void_type = std::conditional_t<std::is_const_v<Byte>, const void, void>;

    BasicImageView() noexcept = default;

    // 쓰기 뷰 → 읽기 뷰
    template <class Other>
        requires(std::is_const_v<Byte> && std::is_same_v<Other, std::byte>)
    BasicImageView(const BasicImageView<Other>& other) noexcept // NOLINT(google-explicit-constructor)
        : data_(other.data()), desc_(other.descriptor()), rowStride_(other.rowStride()) {}

    // 외부 메모리를 감싼다. rowStride 0 = 빈틈 없는 행 (width × bytesPerPixel).
    // 검사: 기술자 유효성 · rowStride ≥ 한 행 바이트 · (height-1)·rowStride + 행 바이트 ≤ bufferBytes · data != nullptr.
    [[nodiscard]] static Result<BasicImageView> wrap(void_type* data, usize bufferBytes, const ImageDescriptor& desc,
                                                     usize rowStride = 0, const ImageLimits& limits = {});

    [[nodiscard]] Byte* data() const noexcept { return data_; }
    [[nodiscard]] const ImageDescriptor& descriptor() const noexcept { return desc_; }
    [[nodiscard]] u32 width() const noexcept { return desc_.width; }
    [[nodiscard]] u32 height() const noexcept { return desc_.height; }
    [[nodiscard]] PixelFormat format() const noexcept { return desc_.format; }
    [[nodiscard]] const PixelFormatInfo& formatInfo() const noexcept { return pixelFormatInfo(desc_.format); }
    [[nodiscard]] usize rowStride() const noexcept { return rowStride_; }
    [[nodiscard]] usize rowBytes() const noexcept {
        return static_cast<usize>(desc_.width) * pixelFormatInfo(desc_.format).bytesPerPixel;
    }
    // 첫 행 시작부터 마지막 행 끝까지의 바이트 수 (빈 뷰는 0)
    [[nodiscard]] usize spanBytes() const noexcept {
        return empty() ? 0 : static_cast<usize>(desc_.height - 1) * rowStride_ + rowBytes();
    }
    [[nodiscard]] bool empty() const noexcept { return data_ == nullptr || desc_.width == 0 || desc_.height == 0; }
    [[nodiscard]] bool isContiguous() const noexcept { return rowStride_ == rowBytes(); }

    // y 번째 행의 시작 (디버그 빌드에서 범위를 확인한다)
    [[nodiscard]] Byte* row(u32 y) const noexcept {
        assert(y < desc_.height);
        return data_ + static_cast<usize>(y) * rowStride_;
    }
    [[nodiscard]] std::span<Byte> rowSpan(u32 y) const noexcept { return {row(y), rowBytes()}; }
    // (x, y) 픽셀의 첫 바이트
    [[nodiscard]] Byte* pixelAddress(u32 x, u32 y) const noexcept {
        assert(x < desc_.width);
        return row(y) + static_cast<usize>(x) * pixelFormatInfo(desc_.format).bytesPerPixel;
    }

    // 부분 이미지 뷰 (ROI) — 복사하지 않는다. 같은 메모리를 가리키며 행 간격은 원본과 같다.
    [[nodiscard]] Result<BasicImageView> subView(const ImageRegion& region) const;

    // 색 공간 · 알파 태그만 바꾼 뷰 (픽셀 값은 바꾸지 않는다)
    [[nodiscard]] BasicImageView withColorSpace(ColorSpace space) const noexcept {
        BasicImageView v = *this;
        v.desc_.colorSpace = space;
        return v;
    }
    [[nodiscard]] BasicImageView withAlphaMode(AlphaMode mode) const noexcept {
        BasicImageView v = *this;
        v.desc_.alphaMode = mode;
        return v;
    }
    // 유효 비트 수만 바꾼 뷰 (형식에 맞지 않으면 오류)
    [[nodiscard]] Result<BasicImageView> withSignificantBits(u32 bits) const;

private:
    friend class Image;
    friend struct detail::ViewFactory;
    BasicImageView(Byte* data, const ImageDescriptor& desc, usize rowStride) noexcept
        : data_(data), desc_(desc), rowStride_(rowStride) {}

    Byte* data_ = nullptr;
    ImageDescriptor desc_{};
    usize rowStride_ = 0;
};

using ImageView = BasicImageView<std::byte>;
using ConstImageView = BasicImageView<const std::byte>;

extern template class BasicImageView<std::byte>;
extern template class BasicImageView<const std::byte>;

// 뷰 검사 (기본 생성된 빈 뷰는 InvalidArgument)
[[nodiscard]] Result<void> validateView(ConstImageView view);

} // namespace imagoryta
