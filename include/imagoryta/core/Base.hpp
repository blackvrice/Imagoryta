#pragma once
// Imagoryta 공통 기반: 정수 별칭 · Result/Error · ABI 이름공간 · 할당자 · 안전 제한.
//
// 오류 처리 규칙 (docs/Architecture.md "오류 처리"):
// - 외부 입력 (파일 · 메모리 버퍼 · 사용자 인자) 의 실패는 Result<T> 로 돌려준다.
// - SDK 는 예외를 밖으로 던지지 않는다. 표준 라이브러리 · 서드파티 예외 (std::bad_alloc 등) 는 경계에서 잡아 Error 로 바꾼다.
// - 지원하지 않는 기능 · 형식 조합은 ErrorCode::Unsupported 로 돌려준다 (성공처럼 처리하지 않는다).
//
// Result / Error 는 Axiontela::Base 의 타입을 그대로 쓴다 (기존 SDK 와 같은 오류 모델).

#include <cstddef>
#include <cstdint>
#include <memory_resource>

#include <axiontela/base/Error.hpp>
#include <imagoryta/core/Version.hpp>

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

using i8 = std::int8_t;
using i16 = std::int16_t;
using i32 = std::int32_t;
using i64 = std::int64_t;
using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using usize = std::size_t;
using f32 = float;
using f64 = double;

using ErrorCode = axiontela::ErrorCode;
using Error = axiontela::Error;
template <class T>
using Result = axiontela::Result<T>;

// 명세 이름 (ImageResult · ImageError) — Result · Error 와 같은 타입이다.
using ImageError = Error;
template <class T>
using ImageResult = Result<T>;

using axiontela::makeError;

// 이미지 픽셀 메모리 할당자. std::pmr::memory_resource 를 그대로 쓴다 —
// Axiontela Memory 모듈의 Tracking · Budget · Arena 리소스나 사용자 리소스를 바로 연결할 수 있다.
// 할당자는 그것으로 만든 Image 보다 오래 살아야 한다 (Image 는 할당자를 소유하지 않는다).
// allocate 가 예외 (std::bad_alloc 등) 를 던지면 SDK 가 잡아 ErrorCode::OutOfMemory 로 돌려준다.
using ImageAllocator = std::pmr::memory_resource;

// 기본 할당자 (std::pmr::new_delete_resource — 정렬 지원 operator new).
[[nodiscard]] ImageAllocator* defaultImageAllocator() noexcept;

// 신뢰할 수 없는 입력에 대한 제한. 디코더 · Image 생성 · 파일 읽기가 확인한다.
// 기본값은 일반적인 데스크톱 · 서버 사용을 위한 값이며, 서버에서 외부 업로드를 처리할 때는 더 작게 잡는다.
struct ImageLimits {
    u32 maxWidth = 1u << 16;                 // 65536
    u32 maxHeight = 1u << 16;                // 65536
    u64 maxPixels = u64{1} << 28;            // 268,435,456 (약 268 MP)
    u64 maxImageBytes = u64{1} << 32;        // 디코딩 결과 · 새 Image 한 장의 최대 바이트 (4 GiB)
    u64 maxEncodedBytes = u64{1} << 31;      // 디코딩할 입력 (파일 · 메모리) 의 최대 바이트 (2 GiB — 내장 디코더 한계)
};

} // namespace imagoryta
