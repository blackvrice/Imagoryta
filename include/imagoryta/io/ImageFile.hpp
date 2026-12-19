#pragma once
// 이미지 파일 입출력. docs/Codecs.md "파일"
//
// - 읽기: 파일 크기를 먼저 확인 (ImageLimits::maxEncodedBytes) 한 뒤 전체를 읽고 시그니처로 형식을 찾는다 (확장자 무시).
// - 쓰기: 형식은 인자 또는 확장자로 정한다. 임시 파일에 쓴 뒤 rename 으로 바꿔 넣는다 (Axiontela::IO writeFileAtomic) —
//   실패해도 기존 파일이 반쯤 덮이지 않는다.
// - 경로는 std::filesystem::path (Windows 에서 유니코드 경로 지원).

#include <filesystem>

#include <imagoryta/codec/Codec.hpp>

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

[[nodiscard]] Result<Image> loadImage(const std::filesystem::path& path, const DecodeOptions& options = {});
[[nodiscard]] Result<ImageInfo> probeImageFile(const std::filesystem::path& path, const ImageLimits& limits = {});
// format = Unknown 이면 확장자로 정한다 (모르는 확장자는 Unsupported)
[[nodiscard]] Result<void> saveImage(const std::filesystem::path& path, ConstImageView image,
                                     const EncodeOptions& options = {}, ImageFileFormat format = ImageFileFormat::Unknown);

// 파일 전체 읽기 (크기 제한 확인)
[[nodiscard]] Result<std::vector<std::byte>> readFileBytes(const std::filesystem::path& path, u64 maxBytes);

} // namespace imagoryta
