# Acceleration

## 0.1.0 상태

| 백엔드 | 상태 |
|---|---|
| **Scalar (단일 스레드 CPU)** | **Implemented** — 모든 연산의 기준 구현 |
| CPU Parallel | Planned (0.3.0) |
| SIMD (SSE2 · SSE4.1 · AVX2 · AVX-512 · NEON) | Planned (0.3.0) — 컴파일러 자동 벡터화 외에 명시적 SIMD 코드 없음 |
| Parallel SIMD | Planned (0.3.0) |
| GPU Compute (D3D12 · Vulkan · Metal, 향후 CUDA · HIP) | Planned (0.3.0, Computoryta 경유) |
| Auto 선택 · Fallback | Planned (0.3.0) |

0.1.0 에는 백엔드 선택 API 가 없다 (선택할 것이 Scalar 하나뿐이므로 빈 API 를 공개하지 않는다). GPU 가 없는 서버에서 그대로 동작한다.

## 0.3.0 설계 방향

- **Computoryta 를 실행 계층으로** 쓴다 (CPU Parallel · SIMD · GPU Compute · Compute Buffer · Kernel · Graph). Imagoryta 는 SIMD · GPU 실행 인프라를 중복 구현하지 않고,
  이미지 연산의 의미 · 데이터 형식 · 경계 규칙만 담당한다. 연동은 `IMAGORYTA_ENABLE_COMPUTORYTA` (기본 OFF) — 없으면 Scalar 만으로 빌드 · 동작해야 한다.
- 확인된 Computoryta 버전은 0.1.0 이며, 실제 제공 API 를 0.3.0 착수 시 다시 확인한 뒤 그 범위만 연동한다.
- **자동 실행 정책** 입력: 이미지 크기 · 형식 · 채널 수 · 연산 비용 · 데이터 위치 (CPU/GPU) · 전송 비용 · Dispatch 비용 · 사용 가능 메모리.
- **Fallback**: 요청한 백엔드를 쓸 수 없으면 정책 (오류 / Scalar 로 대체) 을 명시적으로 고른다. 대체가 일어났는지 결과로 알 수 있게 한다.
- **검증**: 모든 백엔드 결과를 Scalar 와 비교하는 시험 (정수는 비트 단위 동일, Float 는 허용 오차). Scalar 커널은 그 기준으로 유지된다.
- 메모리: `Image` 시작 주소는 이미 64바이트 정렬, `rowAlignment` 로 행 정렬 가능 — SIMD 경로가 정렬을 활용할 수 있다.

성능 수치는 [Performance.md](Performance.md) (0.1.0 Scalar 실측만).
