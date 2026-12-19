#pragma once
// 소유 이미지 (Image). docs/ImageCore.md · docs/MemoryOwnership.md
//
// - Image 는 픽셀 메모리를 소유한다 (RAII). 소멸 · reset · 이동 대입 시 할당자로 돌려준다.
// - 복사 생성 · 복사 대입은 없다 (할당이 실패할 수 있으므로) — 명시적으로 clone() / copyFrom() 을 쓴다.
// - 이동은 noexcept. 이동된 Image 는 비어 있다 (empty() == true).
// - 할당자 (ImageAllocator = std::pmr::memory_resource) 는 Image 보다 오래 살아야 한다.
// - 실패 시 부분 초기화된 Image 는 밖으로 나가지 않는다 (Result 오류만 돌려준다).
//
// 스레드 안전: 서로 다른 Image 는 동시에 써도 된다. 같은 Image 를 여러 스레드가 const 로 읽는 것은 안전하다.

#include <imagoryta/image/ImageView.hpp>

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

struct ImageCreateOptions {
    ImageAllocator* allocator = nullptr; // nullptr = defaultImageAllocator()
    usize rowAlignment = 1;              // 행 간격을 이 배수로 올린다 (2 의 거듭제곱, 1 = 빈틈 없음, 최대 4096)
    bool zeroInitialize = true;          // false 면 픽셀 메모리를 초기화하지 않는다 (곧 모두 덮어쓸 때)
    ImageLimits limits{};
};

class Image {
public:
    // 시작 주소 정렬 (SIMD · 캐시 줄)
    static constexpr usize kBaseAlignment = 64;

    Image() noexcept = default;
    ~Image();
    Image(Image&& other) noexcept;
    Image& operator=(Image&& other) noexcept;
    Image(const Image&) = delete;
    Image& operator=(const Image&) = delete;

    [[nodiscard]] static Result<Image> create(const ImageDescriptor& desc, const ImageCreateOptions& options = {});
    // 뷰의 픽셀을 새 Image 로 깊은 복사한다 (행 간격 · 패딩은 options 대로 새로 잡는다)
    [[nodiscard]] static Result<Image> copyFrom(ConstImageView source, const ImageCreateOptions& options = {});
    // 같은 할당자로 깊은 복사
    [[nodiscard]] Result<Image> clone() const;

    [[nodiscard]] ImageView view() noexcept { return {data_, desc_, rowStride_}; }
    [[nodiscard]] ConstImageView view() const noexcept { return {data_, desc_, rowStride_}; }
    [[nodiscard]] ConstImageView constView() const noexcept { return {data_, desc_, rowStride_}; }
    operator ImageView() noexcept { return view(); }             // NOLINT(google-explicit-constructor)
    operator ConstImageView() const noexcept { return view(); }  // NOLINT(google-explicit-constructor)

    [[nodiscard]] const ImageDescriptor& descriptor() const noexcept { return desc_; }
    [[nodiscard]] u32 width() const noexcept { return desc_.width; }
    [[nodiscard]] u32 height() const noexcept { return desc_.height; }
    [[nodiscard]] PixelFormat format() const noexcept { return desc_.format; }
    [[nodiscard]] usize rowStride() const noexcept { return rowStride_; }
    [[nodiscard]] std::byte* data() noexcept { return data_; }
    [[nodiscard]] const std::byte* data() const noexcept { return data_; }
    // 할당한 픽셀 메모리 바이트 수 (메모리 사용량)
    [[nodiscard]] usize sizeBytes() const noexcept { return sizeBytes_; }
    [[nodiscard]] bool empty() const noexcept { return data_ == nullptr; }
    [[nodiscard]] ImageAllocator* allocator() const noexcept { return allocator_; }

    void setColorSpace(ColorSpace space) noexcept { desc_.colorSpace = space; }
    void setAlphaMode(AlphaMode mode) noexcept { desc_.alphaMode = mode; }
    [[nodiscard]] Result<void> setSignificantBits(u32 bits);

    // 메모리를 돌려주고 빈 상태로
    void reset() noexcept;

private:
    std::byte* data_ = nullptr;
    usize sizeBytes_ = 0;
    usize rowStride_ = 0;
    ImageDescriptor desc_{};
    ImageAllocator* allocator_ = nullptr;
};

} // namespace imagoryta
