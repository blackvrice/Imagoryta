// 예제: Crop (복사 / 복사 없는 ROI) · Rotate 90° 단위 · Flip
#include "ExampleUtil.hpp"

using namespace imagoryta;
using example::check;

int main() {
    Image img = example::makeGradient(300, 200, PixelFormat::RGB8);

    // 복사 없는 ROI — 원본 메모리를 가리킨다
    ImageView roi = check(img.view().subView({50, 40, 100, 80}), "subView");
    std::printf("ROI %ux%u, shares memory: %s, contiguous: %s\n", roi.width(), roi.height(),
                roi.data() == img.data() + 40 * img.rowStride() + 50 * 3 ? "yes" : "no",
                roi.isContiguous() ? "yes" : "no");

    Image cropped = check(crop(img, {50, 40, 100, 80}), "crop"); // 새 이미지로 복사
    Image r90 = check(rotate(cropped, Rotation::Rotate90), "rotate 90");
    Image r180 = check(rotate(cropped, Rotation::Rotate180), "rotate 180");
    Image mirrored = check(flip(cropped, FlipAxis::Horizontal), "flip");
    check(flipInPlace(mirrored, FlipAxis::Horizontal), "flip in place");

    std::printf("cropped %ux%u, rotated 90: %ux%u, rotated 180: %ux%u\n", cropped.width(), cropped.height(), r90.width(),
                r90.height(), r180.width(), r180.height());
    std::printf("double flip restores the image: %s\n", pixelsEqual(mirrored, cropped) ? "yes" : "no");
    return pixelsEqual(mirrored, cropped) ? 0 : 1;
}
