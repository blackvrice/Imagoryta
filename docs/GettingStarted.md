# Getting Started

## 1. 패키지 연결

```cmake
cmake_minimum_required(VERSION 3.28)
project(MyApp LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
find_package(Imagoryta 0.1 CONFIG REQUIRED)
add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE Imagoryta::Imagoryta)
```

구성할 때 `-DCMAKE_PREFIX_PATH=<압축을 푼 Imagoryta 패키지>` 를 준다. Axiontela 는 패키지 안의 lockfile 로 자동으로 받는다 ([Installation.md](Installation.md)).

## 2. 불러오기 · 처리 · 저장

```cpp
#include <imagoryta/Imagoryta.hpp>
#include <cstdio>
using namespace imagoryta;

int main() {
    auto image = loadImage("input.jpg");                 // Result<Image>
    if (!image) {
        std::fprintf(stderr, "%s\n", image.error().describe().c_str());
        return 1;
    }
    std::printf("%u x %u %s\n", image->width(), image->height(), pixelFormatName(image->format()).data());

    auto thumb = resize(*image, 256, 256 * image->height() / image->width());   // 기본 Bilinear
    if (!thumb) return 1;
    if (auto ok = saveImage("thumb.png", *thumb); !ok) {                       // 형식은 확장자로
        std::fprintf(stderr, "%s\n", ok.error().describe().c_str());
        return 1;
    }
}
```

모든 실패 가능 함수는 `Result<T>` (= `std::expected<T, axiontela::Error>`) 를 돌려준다. 예외를 던지지 않는다.

## 3. 헤더만 읽기 (전체 디코딩 없이)

```cpp
auto info = probeImageFile("huge.png");
if (info && info->width * u64{info->height} > 100'000'000) { /* 거절 */ }
```

## 4. 직접 만든 픽셀 · 외부 메모리

```cpp
auto img = Image::create({640, 480, PixelFormat::RGBA8, ColorSpace::SRGB, AlphaMode::Straight});
ImageView v = img->view();
std::byte* row = v.row(10);                               // 10번째 행 시작
(void)writePixel(v, 3, 10, Pixel{{255, 0, 0, 255}, 4});   // 저장 단위 값

// 다른 라이브러리 / 카메라의 버퍼를 복사 없이
auto view = ConstImageView::wrap(ptr, bufferBytes, {w, h, PixelFormat::BGRA8}, strideBytes);
auto stats = computeStatistics(*view);
```

## 5. 고정밀 데이터

```cpp
auto raw = loadImage("frame16.png");                       // R16 그대로 (16비트 정밀도 유지)
auto r = saveImage("preview.jpg", *raw);                    // 실패: JPEG 은 16비트를 담을 수 없다
EncodeOptions lossy; lossy.precision = PrecisionPolicy::AllowLossy;
auto ok = saveImage("preview.jpg", *raw, lossy);   // 명시적으로 8비트 변환 후 저장
```

## 다음

- 예제: 패키지의 `share/imagoryta/examples` (독립 CMake 프로젝트로 빌드 가능), 저장소의 [examples/](../examples)
- 개념: [ImageCore.md](ImageCore.md) · [MemoryOwnership.md](MemoryOwnership.md) · [PixelFormats.md](PixelFormats.md)
- C 에서 쓰기: [C_API.md](C_API.md)
