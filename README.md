# Imagoryta

크로스 플랫폼 C++23 범용 이미지 처리 SDK. 네임스페이스 `imagoryta`, CMake 타깃 `Imagoryta::Imagoryta`, C ABI 접두사 `imgt_`.
게임 엔진 · 그래픽 API · 운영체제 · 애플리케이션에 종속되지 않으며 GPU 없는 서버에서도 동작한다 (CPU 스칼라 구현).
기반 라이브러리 [Axiontela](../Axiontela) (Base · IO) 는 필수 의존성이다 (버전 · SHA-256 고정 패키지).

> 상태: **v0.1.0 — Image Foundation.** Windows x64 (MSVC 19.44) 에서 Debug · Release · Shared · ASan 빌드, 단위 · C ABI · 퍼즈 시험,
> 예제, 벤치마크, 바이너리 패키지, 패키지만으로 빌드한 외부 소비자 검증을 마쳤다.
> Linux · macOS · ARM64 는 CMake 프리셋과 CI 정의만 있고 **아직 실행해 보지 않았다 (Unverified)**. 자세한 상태는 [docs/PlatformSupport.md](docs/PlatformSupport.md).

## 0.1.0 에 있는 것

| 영역 | 내용 | 상태 |
|---|---|---|
| Image Core | `Image` (소유) · `ImageView` / `ConstImageView` (비소유) · 외부 메모리 연결 · Row Stride · 행 정렬 · ROI (`subView`) · `std::pmr` 할당자 · 크기 제한 (`ImageLimits`) | Implemented |
| Pixel Format | R8 · RGB8 · RGBA8 · BGRA8 · R16 · RGB16 · RGBA16 · R32F, 저장 비트와 유효 비트 (`significantBits`) 구분 | Implemented |
| 코덱 | PNG (8/16비트 · 디코드/인코드) · JPEG (8비트 baseline/progressive 디코드, baseline 인코드) · BMP (비압축 디코드/인코드), 파일 · 메모리, 형식 자동 감지, 헤더만 읽는 크기 조회, 코덱 레지스트리 | Implemented |
| 변환 | 형식 변환 (깊이 · 채널 · 순서), Grayscale (Rec.709 · Rec.601 · 평균), Crop · Flip · Rotate 90/180/270, Nearest · Bilinear Resize (알파 Premultiply 보간) | Implemented |
| 처리 · 분석 | Threshold 5종 · Alpha Premultiply/Unpremultiply · 통계 (min · max · sum · mean · variance · 표준편차, ROI · 마스크) · 히스토그램 · 백분위 | Implemented |
| 합성 | Porter-Duff Source-Over (Straight · Premultiplied 알파, 불투명도, 위치 · 잘림) | Implemented |
| C ABI | 불투명 핸들 · 고정 폭 정수 · `struct_size` 버전 · 스레드별 마지막 오류 · 예외 차단 · SDK 할당 버퍼 해제 API | Implemented (초기) |

그 밖의 기능 (TIFF · WebP · 필터 · SIMD · GPU · 과학 영상 · 텍스처 등) 은 **아직 없다** — [ROADMAP.md](ROADMAP.md) 참조. 빈 API 를 미리 공개하지 않는다.

## 빠른 시작

```cpp
#include <imagoryta/Imagoryta.hpp>
using namespace imagoryta;

auto img = loadImage("photo.png");                     // Result<Image> (= std::expected)
if (!img) { std::puts(img.error().describe().c_str()); return; }
auto small = resize(*img, img->width() / 2, img->height() / 2);   // Bilinear
auto gray  = toGrayscale(*small);
auto stats = computeStatistics(*gray);
(void)saveImage("gray.png", *gray);
```

카메라 버퍼를 복사 없이 감싸기 (12비트 데이터, 패딩된 행):

```cpp
auto view = ConstImageView::wrap(frame, frameBytes,
    ImageDescriptor{1280, 1024, PixelFormat::R16, ColorSpace::Unspecified, AlphaMode::None, /*significantBits*/ 12},
    /*rowStride*/ 2624);
auto hist = computeHistogram(*view);   // 원본 값 그대로 (0..4095)
```

C ABI:

```c
imgt_image* img = NULL;
if (imgt_load_image("in.png", &img) != IMGT_OK) puts(imgt_get_last_error());
imgt_image* out = NULL;
imgt_resize(img, 320, 240, IMGT_RESIZE_BILINEAR, &out);
imgt_save_image(out, "out.png", IMGT_FILE_FORMAT_UNKNOWN, NULL);
imgt_destroy_image(out); imgt_destroy_image(img);
```

예제: [examples/](examples) — 정보 조회 · 불러오기/저장 · 형식 변환 · 크기 조정 · 자르기/회전 · 히스토그램 · 합성 · 16비트 과학 영상 · ROI 통계 · 카메라 버퍼 · C ABI.

## 빌드

요구: CMake 3.28+, Ninja, C++23 컴파일러 (MSVC 2022 17.10+ 에서 확인). Axiontela 패키지는 처음 구성할 때 `axiontela.lock.json` 의 URL 에서 받아 SHA-256 을 확인하고 캐시한다.

```powershell
.\build.cmd --preset windows-msvc
```
```powershell
.\build.cmd --build --preset windows-msvc-release
```
```powershell
.\build.cmd ctest --preset windows-msvc-release
```

`build.cmd` 는 MSVC 개발자 환경 (vcvars64) 안에서 `cmake` / `ctest` 를 부른다. 옵션 · 프리셋 · 패키지 만들기는 [docs/Build.md](docs/Build.md).

## 사용 (설치된 패키지)

```cmake
find_package(Imagoryta 0.1 CONFIG REQUIRED)
target_link_libraries(MyApplication PRIVATE Imagoryta::Imagoryta)
```

[docs/Installation.md](docs/Installation.md) · [docs/GettingStarted.md](docs/GettingStarted.md)

## 문서

| 문서 | 내용 |
|---|---|
| [Architecture](docs/Architecture.md) | 모듈 구조 · 의존성 · 기존 SDK 와의 역할 분담 |
| [ImageCore](docs/ImageCore.md) · [MemoryOwnership](docs/MemoryOwnership.md) | Image / View / 외부 메모리 / 수명 규칙 |
| [PixelFormats](docs/PixelFormats.md) · [ColorManagement](docs/ColorManagement.md) | 포맷 표 · 유효 비트 · 색 공간 기본 정책 |
| [Codecs](docs/Codecs.md) | 형식별 지원 범위 · 정밀도 정책 · 입력 검증 |
| [ImageProcessing](docs/ImageProcessing.md) · [ScientificImaging](docs/ScientificImaging.md) | 변환 · 처리 · 통계 규칙, 과학 영상 사용법 |
| [Acceleration](docs/Acceleration.md) · [Performance](docs/Performance.md) | 실행 백엔드 상태 · 실측 벤치마크 |
| [ThreadSafety](docs/ThreadSafety.md) · [C_API](docs/C_API.md) | 스레드 정책 · C ABI 규칙 |
| [Dependencies](docs/Dependencies.md) · [PlatformSupport](docs/PlatformSupport.md) · [Versioning](docs/Versioning.md) | 의존성 · 라이선스 · 플랫폼 · 버전 정책 |

## 라이선스

MIT ([LICENSE](LICENSE)). 내장 서드파티: stb_image / stb_image_write (Public Domain 또는 MIT). [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)
