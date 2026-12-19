# Performance

모든 수치는 **실측**이다. 측정하지 않은 환경 · 백엔드의 수치는 적지 않는다.

## 측정 방법

- 도구: `benchmarks/bench_imagoryta.cpp` → `imagoryta_bench [--quick] [--filter <이름>] [--json <파일>] [--markdown <파일>]`
- 반복: 워밍업 1회 뒤 최소 3회 · 최소 0.3초 (최대 50회), **중앙값**을 보고한다 (최솟값도 기록).
- 처리량: 원본 이미지 기준 메가픽셀/초 (`resize_bilinear_2x` 는 원본 픽셀 기준 — 출력은 4배).
- 메모리: 추적 할당자로 잰 **Image 버퍼** 할당 횟수 · 최대 바이트. 코덱 내부 임시 버퍼 (stb · zlib) 는 포함하지 않는다.
- 내용: 부드러운 그라디언트 + 약한 잡음 (완전 무작위 잡음보다 실제 사진에 가까운 압축 특성).
- 백엔드: 0.1.0 에는 **Scalar (단일 스레드)** 만 있다. CPU Parallel · SIMD · GPU 비교는 해당 백엔드가 생기는 0.3.0 에서 측정한다.
- CPU 사용률 · GPU 시간 · CPU/GPU 전송 시간: 해당 없음 (단일 스레드 CPU 전용).

## 환경 (2026-12-19)

| 항목 | 값 |
|---|---|
| CPU | Intel Core i7-14700K (28 하드웨어 스레드, 측정은 단일 스레드) |
| 메모리 | 64 GB |
| OS | Windows 11 Pro (빌드 26300) |
| 컴파일러 | MSVC 19.44 (VS 2022 17.14), Release (`/O2`), 정적 라이브러리, `/MD` |
| 빌드 | `windows-msvc` 프리셋 |

## 결과 요약 (중앙값, Scalar 단일 스레드)

| 연산 | 1920×1080 (ms) | MP/s | 3840×2160 (ms) | MP/s | 7680×4320 (ms) | MP/s |
|---|---:|---:|---:|---:|---:|---:|
| PNG 디코드 RGBA8 | 47.6 | 43.5 | 199.1 | 41.7 | 770.4 | 43.1 |
| PNG 인코드 RGBA8 | 588.2 | 3.5 | 2345.5 | 3.5 | 9368.6 | 3.5 |
| JPEG 디코드 RGB8 | 12.5 | 165.5 | 52.2 | 158.9 | 223.7 | 148.3 |
| JPEG 인코드 RGB8 (q90) | 34.7 | 59.8 | 136.9 | 60.6 | 541.0 | 61.3 |
| BMP 디코드 RGBA8 | 9.6 | 216.0 | 45.7 | 181.6 | 185.7 | 178.7 |
| BMP 인코드 RGBA8 | 7.1 | 294.1 | 27.7 | 299.6 | 112.0 | 296.3 |
| 변환 RGBA8 → BGRA8 | 2.7 | 763.5 | 15.2 | 545.0 | 60.1 | 552.4 |
| 변환 RGB8 → RGBA16 | 16.0 | 129.6 | 63.6 | 130.4 | 254.4 | 130.4 |
| 변환 RGBA16 → RGBA8 | 16.4 | 126.3 | 65.6 | 126.5 | 261.2 | 127.0 |
| Grayscale RGB8 | 6.4 | 326.3 | 25.3 | 327.5 | 99.7 | 332.7 |
| Resize Nearest ½ RGBA8 | 2.0 | 1031.2 | 8.4 | 988.6 | 33.6 | 986.6 |
| Resize Bilinear ½ RGBA8 | 13.8 | 150.5 | 55.3 | 150.1 | 221.8 | 149.6 |
| Resize Bilinear 2× RGB8 | 100.4 | 20.7 | 398.0 | 20.8 | 1608.5 | 20.6 |
| Rotate 90 RGBA8 | 10.9 | 190.5 | 46.4 | 178.7 | 199.1 | 166.7 |
| Histogram RGBA8 | 9.2 | 225.3 | 36.8 | 225.3 | 147.0 | 225.7 |
| Statistics RGBA8 | 15.0 | 138.4 | 59.6 | 139.1 | 239.6 | 138.5 |
| Threshold R8 | 2.7 | 769.9 | 10.8 | 771.3 | 43.0 | 772.0 |
| Alpha Blend (Source-Over) RGBA8 | 23.9 | 86.7 | 98.1 | 84.6 | 388.7 | 85.4 |
| 메모리 복사 RGBA8 (`copyPixels`) | 0.47 | 4400.7 | 9.2 | 906.3 | 35.9 | 924.2 |

256×256 · 512×512 · 1024×1024 · 2560×1440 을 포함한 전체 결과 (반복 횟수 · 최솟값 · FPS · 할당 횟수 · 최대 Image 메모리):
[performance/bench-0.1.0-windows-x64-msvc.md](performance/bench-0.1.0-windows-x64-msvc.md) · [JSON](performance/bench-0.1.0-windows-x64-msvc.json)

## 해석

- **PNG 인코딩이 병목이다** (3.5 MP/s). 시간 대부분이 stb 의 deflate (`stbi_zlib_compress`) 에 쓰인다. stb 는 압축 수준 5 미만을 5 로 올리므로
  `pngCompressionLevel` 1~5 는 같은 속도다. 개선 (zlib/libdeflate 검토 · 필터 선택 비용 축소) 은 0.8.0 의 우선 항목이다.
- **Bilinear 2× 확대**는 원본 기준 20.6 MP/s (출력 기준 약 82 MP/s). 알파 없는 RGB8 경로다. Bilinear ½ (150 MP/s, 출력 기준 약 37 MP/s) 와 함께 SIMD (0.3.0) 대상이다.
- **메모리 복사**는 작은 이미지 (캐시 안) 에서 4~8 GP/s, 2560×1440 이상 (≥ 14 MiB) 에서 메모리 대역폭에 묶여 약 0.9 GP/s 로 떨어진다.
- 결과를 새 이미지로 돌려주는 연산은 실행마다 Image 할당 1회다. `resizeInto` · `thresholdInto` · `convertPixels` · `blendOver` 는 할당이 없다 (반복 처리에는 이쪽을 권장).

## 재현

```powershell
.\build.cmd --preset windows-msvc -DIMAGORYTA_BUILD_BENCHMARKS=ON
```
```powershell
.\build.cmd --build --preset windows-msvc-release
```
```powershell
.\build\windows-msvc\benchmarks\Release\imagoryta_bench.exe --json bench.json --markdown bench.md
```

Debug 빌드로 실행하면 첫 줄에 경고를 출력한다 (수치가 대표성이 없다). CI 는 `--quick` (256² · 1024²) 으로 실행 가능 여부만 확인한다.
