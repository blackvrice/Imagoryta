// 예제: 카메라 버퍼 연결 — 외부 메모리 (행 끝 패딩이 있는 12비트 모노 데이터) 를 복사 없이 감싸 처리한다
#include <cstring>
#include <vector>

#include "ExampleUtil.hpp"

using namespace imagoryta;
using example::check;

int main() {
    // 카메라 드라이버가 준 버퍼라고 가정: 1280×1024, 16비트 컨테이너에 12비트 값, 행 간격 2624 바이트 (64 바이트 패딩)
    const u32 width = 1280;
    const u32 height = 1024;
    const usize stride = 2624;
    std::vector<std::byte> driverBuffer(stride * height);
    for (u32 y = 0; y < height; ++y) {
        for (u32 x = 0; x < width; ++x) {
            const u16 v = static_cast<u16>((x * 3 + y) % 4096);
            std::memcpy(driverBuffer.data() + y * stride + x * 2, &v, 2);
        }
    }

    ImageDescriptor d{width, height, PixelFormat::R16};
    d.significantBits = 12;
    // 읽기 전용 뷰 — 드라이버 버퍼를 복사하지 않는다. 버퍼는 뷰를 쓰는 동안 살아 있어야 한다.
    ConstImageView frame =
        check(ConstImageView::wrap(driverBuffer.data(), driverBuffer.size(), d, stride), "wrap camera buffer");
    check(validatePixelValues(frame), "12-bit range check");

    ImageStatistics s = check(computeStatistics(frame), "stats");
    std::printf("frame %ux%u (12-bit in R16, stride %zu): min %.0f max %.0f mean %.1f\n", frame.width(),
                frame.height(), frame.rowStride(), s.channels[0].minimum, s.channels[0].maximum, s.channels[0].mean);

    // 화면 표시용 8비트 사본 (원본 측정 데이터는 그대로)
    Image display = check(convertFormat(frame, PixelFormat::R8), "display copy");
    Image preview = check(resize(display, 320, 256), "preview");
    std::printf("display copy %s, preview %ux%u; raw value at (100,100) still %u\n",
                std::string(pixelFormatName(display.format())).c_str(), preview.width(), preview.height(),
                static_cast<unsigned>(check(readPixel(frame, 100, 100), "read").values[0]));
    return 0;
}
