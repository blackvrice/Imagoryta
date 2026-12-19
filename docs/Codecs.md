# Codecs

## 구조

- `ImageCodec` 인터페이스: 이름 · 확장자 · 시그니처 판별 · `probe` (헤더만) · `decode` · `encode` · 무손실 인코딩 가능 여부.
- `CodecRegistry`: 등록 · 해제 · 이름/형식/확장자/시그니처로 조회. 내부 `shared_mutex` 로 스레드 안전. 조회 결과 (`shared_ptr`) 는 해제 뒤에도 마지막 사용자가 놓을 때까지 유효.
  `CodecRegistry::global()` 이 자유 함수 (`decodeImage` 등) 가 쓰는 전역 레지스트리, `createWithBuiltinCodecs()` 는 독립 인스턴스.
- 자유 함수: `detectImageFileFormat` · `imageFileFormatFromExtension` · `probeImage` · `decodeImage` · `encodeImage`, 파일: `loadImage` · `probeImageFile` · `saveImage`.
- 형식 감지: **시그니처 우선** (확장자가 틀려도 내용으로 판별). 저장은 `ImageFileFormat::Unknown` 이면 확장자로 정한다 (모르는 확장자 → `Unsupported`).
- 파일 쓰기는 Axiontela `writeFileAtomic` (임시 파일 → 교체) — 실패해도 기존 파일이 반쯤 덮이지 않는다. 경로는 `std::filesystem::path` (유니코드 경로 시험됨).

## 0.1.0 지원 표

| 형식 | 디코딩 | 인코딩 | 상태 |
|---|---|---|---|
| **PNG** | 그레이 · 그레이+알파 · RGB · RGBA · 팔레트 (+tRNS), 1/2/4/8/16비트, Interlace (Adam7), `sRGB` · `sBIT` 인식 | R8 · RGB8 · RGBA8 · R16 · RGB16 · RGBA16 (BGRA8 → RGBA 로 무손실), 필터 0~4 행별 선택, `sRGB` · `sBIT` 기록 | Implemented |
| **JPEG** | 8비트 baseline (SOF0/SOF1), progressive (SOF2), 그레이 · YCbCr | 8비트 baseline, R8 · RGB8, 품질 1~100 (≤ 90 은 4:2:0, 그 위는 4:4:4) | Implemented (progressive 디코딩은 시험 데이터 없음 — Unverified) |
| **BMP** | 1/4/8비트 팔레트, 16/24/32비트 BI_RGB · BI_BITFIELDS, bottom-up · top-down, OS/2 v1 · v3~v5 헤더 | R8 (8비트 회색 팔레트) · RGB8 (24비트) · RGBA8/BGRA8 (32비트 BITMAPV4 알파 마스크) | Implemented |
| TIFF · WebP | — | — | Planned (0.2.0) |
| AVIF · HEIF · OpenEXR · Radiance HDR · JPEG XL | — | — | Planned (0.5.0) |
| DDS · KTX · KTX2 | — | — | Planned (0.6.0) |
| GIF · TGA · ICO · QOI · PPM · PGM · RAW · FITS · OME-TIFF · BigTIFF | — | — | Planned (0.4.0~0.7.0, 우선순위 미정) |

디코딩 결과 형식:

| 원본 | 결과 |
|---|---|
| PNG 그레이 8 / 16 (1·2·4비트는 8비트로 펼침) | R8 / R16 |
| PNG RGB · 팔레트 | RGB8 / RGB16 |
| PNG 알파 있음 (그레이+알파 · RGBA · tRNS) | RGBA8 / RGBA16 (그레이는 R=G=B 로 복제) |
| JPEG | R8 (그레이) · RGB8 |
| BMP 회색 팔레트 | R8 |
| BMP 컬러 팔레트 · 16/24비트 · 알파 없는 32비트 | RGB8 |
| BMP 32비트 (알파 바이트가 모두 0 이면 불투명 255 로) | RGBA8 |

`DecodeOptions::targetFormat` 을 주면 디코딩 후 변환한다 ([PixelFormats.md](PixelFormats.md) 규칙).

## 정밀도 정책

고정밀 데이터를 담을 수 없는 형식으로 저장할 때 `EncodeOptions::precision`:

- `PrecisionPolicy::Reject` (**기본**) — 손실이 생기면 `Unsupported` 오류. 데이터를 몰래 버리지 않는다.
- `PrecisionPolicy::AllowLossy` — 명시적으로 허용하면 아래처럼 변환 후 저장한다.

| 원본 → | PNG | JPEG | BMP |
|---|---|---|---|
| R8 · RGB8 | 무손실 | 손실 압축 (채널 · 깊이 유지) | 무손실 |
| RGBA8 | 무손실 | RGB8 (알파 버림) | 무손실 |
| BGRA8 | 무손실 (RGBA 로 저장) | RGB8 | 무손실 |
| R16 | 무손실 (16비트) | R8 | R8 |
| RGB16 | 무손실 | RGB8 | RGB8 |
| RGBA16 | 무손실 | RGB8 | RGBA8 |
| R32F | R16 (`clamp [0,1]`, 반올림) | R8 | R8 |

**PNG 16비트 정밀도는 그대로 유지된다** (전 65536 값 왕복 시험).

### 유효 비트 (sBIT)

`significantBits` 가 있는 16비트 이미지 (예: 12비트) 를 PNG 로 저장하면 PNG 규격대로 값을 전체 범위로 늘려 (`round(v × 65535 / 4095)`) 쓰고 `sBIT` 를 기록한다.
다른 프로그램은 올바른 밝기로 보고, Imagoryta 는 `DecodeOptions::restoreSignificantBits = true` 로 원래 12비트 값을 비트 단위로 그대로 되돌린다 (시험됨).
기본 (`false`) 은 파일에 저장된 전체 범위 값을 돌려준다.

## 입력 검증 (신뢰하지 않는 데이터)

모든 디코딩은 stb 에 넘기기 **전에** 자체 헤더 파서로:

- 시그니처 · 헤더 길이 · 청크/세그먼트 경계, IHDR 필드 (비트 깊이 × 색 형식 조합 · 압축 · 필터 · interlace 방법), PLTE 존재
- 크기 0 · 음수 · `ImageLimits` (너비 · 높이 · 픽셀 수 · 결과 바이트 · 입력 바이트) — 거대한 크기를 주장하는 위조 헤더는 **할당 없이** 거부 (시험됨)
- BMP: 픽셀 데이터 오프셋 · 행 정렬 기준 데이터 길이 · 팔레트 길이 · 지원하지 않는 압축 (RLE → `Unsupported`)
- JPEG: SOF 종류 (lossless · 산술 부호화 · 12비트 → `Unsupported`), 성분 수

를 검사한다. stb 는 `STBI_MAX_DIMENSIONS (2^24)` · 표준 입력/출력 없음 (`STBI_NO_STDIO`) · PNG/JPEG/BMP 만 (`STBI_ONLY_*`) 으로 빌드되며,
stb 가 디코딩한 크기가 헤더 정보와 다르면 오류로 처리한다 (채널 수는 헤더에서 정한 결과 형식으로 stb 가 맞춘다). 퍼즈 시험 (`imagoryta_codec_fuzz`, 변이 20000회) 에서 충돌 · 누수 없음 (ASan 빌드 포함).

## 알려진 제한 (0.1.0)

- PNG 인코딩 속도 약 3.5 MP/s (stb deflate). `pngCompressionLevel` 1~5 는 stb 가 같은 수준으로 처리한다. [Performance.md](Performance.md)
- JPEG 인코더 (stb) 는 R8 을 **3성분** JPEG 으로 쓴다 — 다시 읽으면 R=G=B 인 RGB8 이 된다 (시험으로 고정된 동작).
- EXIF · XMP · ICC 등 메타데이터는 읽거나 보존하지 않는다. **EXIF Orientation 을 적용하지 않는다** (픽셀은 파일에 저장된 방향 그대로).
- Interlaced PNG 를 쓰지 않는다 (읽기만). APNG · 다중 프레임은 첫 프레임 (기본 이미지) 만.
- stb_image 2.34 는 top-down BMP 를 거부하는 버그가 있어 Imagoryta 가 높이 부호를 바꾼 사본으로 디코딩한 뒤 뒤집는다 (해당 파일만 입력 크기만큼 추가 메모리).
- 스트림 · 부분 (Region) · 스캔라인 디코딩 없음 — 파일 전체를 메모리에 읽는다 (Planned 0.5.0).

## 외부 라이브러리 검토

| 라이브러리 | 라이선스 | 0.1.0 판단 |
|---|---|---|
| stb_image / stb_image_write | Public Domain / MIT | **채택** — 헤더 전용, 의존성 없음, 정적 포함 쉬움 |
| libpng (+ zlib) | libpng / zlib | 미채택 — PNG 인코딩 속도 개선 (0.8.0) 시 zlib 또는 libdeflate (MIT) 와 함께 재검토 |
| libjpeg-turbo | IJG + BSD-3 + zlib | 미채택 — 빌드 (NASM) 부담. 12비트 · 고속 JPEG 이 필요할 때 선택 옵션으로 검토 |
| libtiff · libwebp · libavif · OpenEXR · libjxl · Little CMS | BSD 계열 / MIT | 해당 버전에서 선택 옵션으로 (특허 · 라이선스 검토 포함) |

라이선스 · 배포 조건: [Dependencies.md](Dependencies.md) · [../THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md)
