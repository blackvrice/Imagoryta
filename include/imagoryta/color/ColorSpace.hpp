#pragma once
// 색 공간 · 알파 의미 태그. docs/ColorManagement.md
//
// 0.1.0 은 색 공간 "태그" 만 관리한다. 색 공간 변환 · 감마 보정 · ICC 처리는 구현되지 않았다 (0.2.0 / 0.5.0 계획).
// SDK 의 어떤 연산도 태그를 보고 감마 · 색 변환을 자동으로 적용하지 않는다 — 모든 연산은 저장된 값 그대로 계산한다.
//
// ★ 열거 값은 C ABI 와 공유한다 — 끝에 추가만 한다.

#include <string_view>

#include <imagoryta/core/Base.hpp>

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

enum class ColorSpace : u32 {
    Unspecified = 0, // 정보 없음 — 값을 그대로 다룬다 (과학 · 측정 데이터의 기본)
    SRGB = 1,        // IEC 61966-2-1 전달 함수가 적용된 sRGB
    LinearSRGB = 2,  // sRGB 원색 · 선형 전달 함수
};

enum class AlphaMode : u32 {
    None = 0,          // 알파 채널 없음 (또는 무시)
    Straight = 1,      // 색 값이 알파와 독립 (PNG · 대부분의 파일 형식)
    Premultiplied = 2, // 색 값에 알파가 이미 곱해져 있음
};

[[nodiscard]] std::string_view colorSpaceName(ColorSpace space) noexcept;
[[nodiscard]] std::string_view alphaModeName(AlphaMode mode) noexcept;

} // namespace imagoryta
