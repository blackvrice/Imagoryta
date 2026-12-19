#pragma once
// 기하 변환: Crop · Flip · Rotate (90° 단위) · Resize (Nearest · Bilinear). docs/ImageProcessing.md "변환"
//
// 좌표 규칙: 픽셀 (x, y) 의 중심은 (x + 0.5, y + 0.5). 크기 조정은 중심을 맞춘다 (half-pixel):
//   srcX = (dstX + 0.5) × (srcWidth / dstWidth) - 0.5
// Nearest: floor(srcX + 0.5) 를 [0, w-1] 로 자른다 (= floor((dstX + 0.5) × scale)).
// Bilinear: 경계 밖 표본은 가장자리 값으로 (Clamp). 정수 형식은 반올림 후 자른다.
//   축소 비율이 2 보다 크면 Bilinear 는 앨리어싱이 생긴다 (Area · Lanczos 는 0.2.0 계획).
// 회전 방향: Rotate90 은 시계 방향 90° (결과 너비 = 원본 높이).

#include <imagoryta/image/Image.hpp>

namespace imagoryta::inline IMAGORYTA_ABI_NAMESPACE {

// 영역을 새 Image 로 복사한다. 복사 없이 쓰려면 view.subView(region) 을 쓴다.
[[nodiscard]] Result<Image> crop(ConstImageView source, const ImageRegion& region,
                                 const ImageCreateOptions& createOptions = {});

enum class FlipAxis : u32 { Horizontal = 0, Vertical = 1, Both = 2 };
[[nodiscard]] Result<Image> flip(ConstImageView source, FlipAxis axis, const ImageCreateOptions& createOptions = {});
[[nodiscard]] Result<void> flipInPlace(ImageView image, FlipAxis axis);

enum class Rotation : u32 { Rotate90 = 90, Rotate180 = 180, Rotate270 = 270 }; // 시계 방향
[[nodiscard]] Result<Image> rotate(ConstImageView source, Rotation rotation, const ImageCreateOptions& createOptions = {});

enum class ResizeFilter : u32 { Nearest = 0, Bilinear = 1 };

enum class ResizeAlpha : u32 {
    Auto = 0,       // Straight 알파면 Premultiplied 로 보간 (가장자리 색 번짐 방지), 그 밖은 Separate
    Premultiply = 1,// 색을 알파로 가중해 보간한 뒤 되돌린다
    Separate = 2,   // 모든 채널을 독립적으로 보간 (단순, 투명 가장자리에 색 번짐 가능)
};

struct ResizeOptions {
    ResizeFilter filter = ResizeFilter::Bilinear;
    ResizeAlpha alpha = ResizeAlpha::Auto;
};

[[nodiscard]] Result<Image> resize(ConstImageView source, u32 width, u32 height, const ResizeOptions& options = {},
                                   const ImageCreateOptions& createOptions = {});
// destination 의 크기로. source 와 같은 형식이어야 하고 메모리가 겹치면 안 된다.
[[nodiscard]] Result<void> resizeInto(ConstImageView source, ImageView destination, const ResizeOptions& options = {});

} // namespace imagoryta
