#pragma once
// 실행 중인 라이브러리의 버전 조회. 헤더의 IMAGORYTA_VERSION_* 매크로는 컴파일 시점 값이고,
// 이 함수들은 링크된 라이브러리가 빌드될 때의 값을 돌려준다 (공유 라이브러리 교체 확인용).

#include <string_view>

#include <imagoryta/core/Base.hpp>

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

struct SdkVersion {
    u32 major = 0;
    u32 minor = 0;
    u32 patch = 0;
};

[[nodiscard]] SdkVersion libraryVersion() noexcept;
[[nodiscard]] std::string_view libraryVersionString() noexcept;
[[nodiscard]] std::string_view libraryGitCommit() noexcept;
// C ABI 버전 (imagoryta/c_api/imagoryta.h 의 IMGT_ABI_VERSION 과 비교)
[[nodiscard]] u32 cAbiVersion() noexcept;

} // namespace imagoryta
