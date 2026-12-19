# Changelog

형식: [Keep a Changelog](https://keepachangelog.com/ko/1.1.0/), 버전: [Semantic Versioning](https://semver.org/lang/ko/) (0.x 는 MINOR 마다 API/ABI 가 바뀔 수 있다 — [docs/Versioning.md](docs/Versioning.md)).

## [0.1.0] — Image Foundation

첫 공개 버전.

### Added
- **Image Core**: `Image` (소유, 이동 전용, 64바이트 정렬, 행 정렬 옵션, `std::pmr` 할당자), `ImageView` / `ConstImageView`
  (비소유, 외부 메모리 `wrap`, Row Stride, `subView` ROI, 메타 태그 변경), `ImageDescriptor` · `ImageRegion` · `ImageLimits`,
  픽셀 읽기/쓰기 · 채우기 · 복사 · 비교 (`compareImages`), 크기 계산 overflow 검사.
- **Pixel Format**: R8 · RGB8 · RGBA8 · BGRA8 · R16 · RGB16 · RGBA16 · R32F. 포맷 정보 표 (채널 · 비트 · 바이트 · 알파 · 순서 · 정규화),
  이름 변환, `significantBits` (16비트 컨테이너 안의 10/12/14비트 데이터).
- **색 태그**: `ColorSpace` (Unspecified · SRGB · LinearSRGB), `AlphaMode` (None · Straight · Premultiplied). 자동 감마 변환 없음.
- **코덱**: 코덱 레지스트리 (등록 · 해제 · 이름/형식/확장자/시그니처 조회, 스레드 안전), PNG (8/16비트 그레이 · 그레이+알파 · RGB ·
  RGBA · 팔레트 디코드, 8/16비트 인코드, sBIT · sRGB 청크), JPEG (8비트 baseline · progressive 디코드, baseline 인코드),
  BMP (1/4/8/16/24/32비트 비압축 · BITFIELDS 디코드, 8비트 그레이 팔레트 · 24 · 32비트 인코드). 파일 · 메모리 입출력, 헤더만 읽는 `probeImage`,
  `PrecisionPolicy` (정밀도를 잃는 저장은 기본 거부).
- **변환 · 처리**: 형식 변환 (정확한 정수 반올림), Grayscale (Rec.709 · Rec.601 · 평균), Crop · Flip (제자리 포함) · Rotate 90/180/270,
  Nearest · Bilinear Resize (반 픽셀 중심, Clamp 경계, 알파 Premultiply 보간), Threshold 5종, Alpha Premultiply/Unpremultiply.
- **분석**: 채널별 min · max · sum · mean · variance · 표준편차 (ROI · 마스크, NaN 집계), 히스토그램 (정수 값마다 한 칸 또는 사용자 구간), 백분위.
- **합성**: Porter-Duff Source-Over (Straight · Premultiplied, 불투명도, 위치 · 잘림).
- **C ABI** (`imagoryta.h`, ABI 버전 1): 불투명 핸들, 외부 메모리 뷰, 불러오기/저장/인코드/디코드/probe, 크기 조정 · 자르기 · 회전 · 뒤집기 ·
  형식 변환 · 그레이 · 임계값 · 합성 · 통계 · 히스토그램, 스레드별 마지막 오류, `imgt_free_buffer`.
- 시험 (doctest 단위 시험, 순수 C ABI 시험, 코덱 퍼즈 시험), 벤치마크, 예제 11개, 바이너리 패키지 스크립트 · 외부 소비자 시험, GitHub Actions 정의, 문서.

### Known limitations
- [docs/PlatformSupport.md](docs/PlatformSupport.md) 와 [ROADMAP.md](ROADMAP.md) 의 "0.1.0 알려진 문제" 참조.
