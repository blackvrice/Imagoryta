# Imagoryta 로드맵

상태 표기: **Implemented** (구현 · 시험됨) · **Partially Implemented** · **Experimental** · **Planned** (계획, 코드 없음) · **Unsupported** · **Unverified** (코드는 있으나 해당 환경에서 실행 검증 안 됨).
계획된 기능의 빈 API 는 공개하지 않는다. 버전 내용은 실제 구현 진행에 따라 바뀔 수 있다.

## 0.1.0 — Image Foundation (현재)

| 항목 | 상태 |
|---|---|
| Image Core · ImageView / ConstImageView · 외부 메모리 · Row Stride · ROI · 할당자 | Implemented |
| R8 · RGB8 · RGBA8 · BGRA8 · R16 · RGB16 · RGBA16 · R32F | Implemented |
| PNG (8/16비트, 16비트 정밀도 유지) · JPEG · BMP, 파일 · 메모리 입출력 | Implemented |
| 기본 형식 변환 · Grayscale | Implemented |
| Crop · Flip · Rotate 90° 단위 · Nearest / Bilinear Resize | Implemented |
| 통계 · 히스토그램 · Threshold · Alpha Blending (Source-Over) | Implemented |
| 고정밀 데이터를 JPEG 등에 저장할 때 명시적 정밀도 정책 | Implemented |
| C ABI 초기 구현 | Implemented |
| 입력 검증 · 사용자 설정 제한 (`ImageLimits`) | Implemented |
| 단위 · C ABI · 퍼즈 시험, 벤치마크, 예제 | Implemented |
| 바이너리 패키지 · 외부 소비자 검증 (Windows x64 MSVC) | Implemented |
| CI/CD (GitHub Actions 정의) | Implemented — 원격 실행 결과 없음 (Unverified) |
| Linux · macOS · ARM64 빌드 | Unverified |

### 0.1.0 알려진 문제

- PNG 인코딩이 느리다 (stb deflate, 실측 약 3.5 MP/s RGBA8). `pngCompressionLevel` 1~5 는 stb 가 같은 수준으로 취급한다.
- JPEG 인코더 (stb) 는 R8 을 3성분 (YCbCr) JPEG 으로 쓴다 — 다시 읽으면 RGB8 이 된다. 픽셀 값은 회색으로 유지된다.
- EXIF Orientation 을 적용하지 않는다 (메타데이터 지원 0.2.0).
- 16비트 JPEG (12비트 JPEG) · 산술 부호화 JPEG · RLE BMP · Interlaced PNG 인코딩은 지원하지 않는다 (Interlaced PNG 디코딩은 지원).
- Axiontela lockfile 에 Windows x64 패키지만 있어 Linux · macOS 는 Axiontela SOURCE 모드로 빌드해야 한다.

## 0.2.0 — Image Processing

TIFF · WebP (외부 라이브러리 검토: libtiff · libwebp), Multi-frame Image, Bicubic · Lanczos Resize, Gaussian Blur · Median · Convolution ·
Sharpen · Sobel · Morphology, 이미지 산술 연산 (Saturation · NaN · 0 나누기 정책 포함), 고급 Histogram, 색상 조정 (Brightness · Contrast ·
Gamma 등), Metadata (EXIF · ICC 바이트 보존, Orientation), C ABI 확장 (`imgt_apply_filter`, `imgt_convert_color` 는 이때 추가 검토).
모두 **Planned**.

## 0.3.0 — Hardware Acceleration

Computoryta 연동 (선택적 빌드 옵션 `IMAGORYTA_ENABLE_COMPUTORYTA`), CPU Parallel · SIMD (SSE2/AVX2/NEON — Computoryta 가 제공하는 범위만) ·
GPU Compute, 비동기 처리 · Buffer Pool · 실행 백엔드 선택 · Fallback 정책, Scalar 기준 결과 비교 시험, 벤치마크 확장. **Planned**.
Computoryta 없이도 Scalar 구현은 그대로 동작해야 한다.

## 0.4.0 — Scientific Imaging

Packed 10/12/14비트 · Bayer 포맷 · Demosaicing, Dark Frame · Flat Field 보정, Frame Accumulation · Averaging, Binning, Line Profile,
Multi-channel, Multi-page TIFF, 과학용 Metadata, 고급 ROI 분석 (`IMAGORYTA_ENABLE_SCIENTIFIC`). **Planned**.
0.1.0 은 `significantBits` · 16비트 PNG · ROI/마스크 통계로 기반만 제공한다.

## 0.5.0 — Advanced Image Processing

ICC Profile (Little CMS 검토) · HDR · OpenEXR · AVIF, 고급 색 공간 변환, 고급 Blend Mode, Image Pipeline (DAG) · Tile · Streaming 처리,
대용량 이미지, 품질 분석 (MSE · PSNR · SSIM). **Planned**.

## 0.6.0 — Texture Processing

Mipmap · Texture Atlas · Normal Map, DDS · KTX2, BC/ETC2/ASTC 압축, Graphoryta Interop (`IMAGORYTA_ENABLE_GRAPHORYTA_INTEROP`), Thesoryta 연동 검증. **Planned**.

## 0.7.0 — Advanced Analysis

Connected Components · Contour · Moments, 고급 필터, 이미지 정합 검토, 고급 과학 포맷 (OME-TIFF · FITS), Computer Vision SDK 연동 기반. **Planned**.

## 0.8.0 — Optimization

메모리 · Pipeline · GPU 전송 최적화, SIMD 최적화, 대용량 이미지 성능, 코덱 성능 (PNG 인코딩 개선 우선). **Planned**.

## 0.9.0 — Release Candidate

공개 API 검토 · 안정화, C ABI 호환성 검증, 전체 플랫폼 실기 검증, 외부 프로젝트 통합 시험, 문서 · 예제 완성, 라이선스 · 배포 검토. **Planned**.

## 1.0.0 — Production Release

안정 공개 API, 장기 C ABI 호환 정책, 크로스 플랫폼 검증, 성능 · 메모리 검증, 바이너리 패키지 정식 배포, 완전한 문서. **Planned**.

## 예약된 CMake 옵션

`IMAGORYTA_ENABLE_TIFF` · `_WEBP` · `_AVIF` · `_OPENEXR` · `_SCIENTIFIC` · `_TEXTURE` · `_COMPUTORYTA` · `_GRAPHORYTA_INTEROP` 는 이름만 예약되어 있고,
`ON` 으로 켜면 구성 단계에서 "아직 구현되지 않음" 오류로 멈춘다 (구현되지 않은 기능을 켠 것처럼 보이지 않게).
