#pragma once
// 내부 공용 도구 (공개하지 않는다): 넘침 검사 곱셈 · 표본 읽기/쓰기 · 예외 경계.

#include <cmath>
#include <cstring>
#include <limits>
#include <new>
#include <string>
#include <type_traits>
#include <utility>

#include <imagoryta/image/Image.hpp>

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE::detail {

struct ViewFactory {
    template <class Byte>
    static BasicImageView<Byte> make(Byte* data, const ImageDescriptor& desc, usize rowStride) noexcept {
        return BasicImageView<Byte>(data, desc, rowStride);
    }
};

[[nodiscard]] inline bool mulOverflow(usize a, usize b, usize& out) noexcept {
    if (a != 0 && b > std::numeric_limits<usize>::max() / a) {
        return true;
    }
    out = a * b;
    return false;
}
[[nodiscard]] inline bool addOverflow(usize a, usize b, usize& out) noexcept {
    if (b > std::numeric_limits<usize>::max() - a) {
        return true;
    }
    out = a + b;
    return false;
}

// 정렬되지 않은 주소에서 안전하게 읽고 쓴다 (컴파일러가 단일 load/store 로 바꾼다)
template <class T>
[[nodiscard]] inline T loadSample(const std::byte* p) noexcept {
    T v;
    std::memcpy(&v, p, sizeof(T));
    return v;
}
template <class T>
inline void storeSample(std::byte* p, T v) noexcept {
    std::memcpy(p, &v, sizeof(T));
}

// 실수 → 정수 표본: 반올림 · [0, maxValue] 자르기 · NaN → 0
template <class T>
[[nodiscard]] inline T roundClampTo(f64 v, f64 maxValue) noexcept {
    if (!(v > 0.0)) { // NaN 과 음수
        return T{0};
    }
    if (v >= maxValue) {
        return static_cast<T>(maxValue);
    }
    return static_cast<T>(v + 0.5);
}
template <class T>
[[nodiscard]] inline T roundClampTo(f32 v, f32 maxValue) noexcept {
    if (!(v > 0.0f)) {
        return T{0};
    }
    if (v >= maxValue) {
        return static_cast<T>(maxValue);
    }
    return static_cast<T>(v + 0.5f);
}

// 메모리 범위 겹침 확인
[[nodiscard]] inline bool viewsOverlap(ConstImageView a, ConstImageView b) noexcept {
    if (a.empty() || b.empty()) {
        return false;
    }
    auto a0 = reinterpret_cast<std::uintptr_t>(a.data());
    auto a1 = a0 + a.spanBytes();
    auto b0 = reinterpret_cast<std::uintptr_t>(b.data());
    auto b1 = b0 + b.spanBytes();
    return a0 < b1 && b0 < a1;
}

[[nodiscard]] inline std::unexpected<Error> invalidArgument(std::string message) {
    return makeError(ErrorCode::InvalidArgument, std::move(message));
}
[[nodiscard]] inline std::unexpected<Error> unsupported(std::string message) {
    return makeError(ErrorCode::Unsupported, std::move(message));
}
[[nodiscard]] inline std::unexpected<Error> outOfMemory(std::string message) {
    return makeError(ErrorCode::OutOfMemory, std::move(message));
}

// 공개 함수 경계: 표준 라이브러리 예외를 Error 로 바꾼다
template <class F>
auto guarded(const char* what, F&& f) noexcept -> decltype(f()) {
    try {
        return std::forward<F>(f)();
    } catch (const std::bad_alloc&) {
        return makeError(ErrorCode::OutOfMemory, std::string(what) + ": out of memory");
    } catch (const std::exception& e) {
        return makeError(ErrorCode::Unknown, std::string(what) + ": " + e.what());
    } catch (...) {
        return makeError(ErrorCode::Unknown, std::string(what) + ": unknown exception");
    }
}

// 같은 크기 확인
[[nodiscard]] inline bool sameSize(ConstImageView a, ConstImageView b) noexcept {
    return a.width() == b.width() && a.height() == b.height();
}

} // namespace imagoryta::detail
