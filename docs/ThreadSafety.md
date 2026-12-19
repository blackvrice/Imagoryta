# Thread Safety

| 대상 | 보장 |
|---|---|
| 자유 함수 (`resize`, `convertFormat`, `computeStatistics`, `decodeImage`, `encodeImage` …) | **재진입 가능.** 전역 가변 상태가 없다. 서로 다른 데이터에 대해 동시에 호출해도 된다 |
| 같은 원본을 여러 스레드가 읽기 | 안전 (`ConstImageView` 를 넘기는 연산끼리) |
| 같은 destination 에 동시 쓰기 · 한 스레드가 쓰는 동안 다른 스레드가 읽기 | **안전하지 않음** — 호출자가 동기화 |
| `Image` 객체 | 서로 다른 객체는 독립. 한 객체의 const 메서드 동시 호출은 안전, 수정 (`reset`, 이동, `set*`) 은 배타적이어야 한다 |
| `ImageView` | 값 타입. 뷰 자체는 공유해도 되지만 가리키는 메모리에 대한 규칙은 위와 같다 |
| 코덱 객체 | 상태 없음, 동시 사용 가능 |
| `CodecRegistry` (전역 포함) | 내부 `shared_mutex`. 등록 · 해제 · 조회를 동시에 해도 된다. 조회 결과 `shared_ptr` 은 해제된 뒤에도 사용 중이면 살아 있다 |
| `defaultImageAllocator()` | `std::pmr::new_delete_resource()` — 스레드 안전 |
| 사용자 할당자 | 여러 스레드에서 쓰는 `Image` 를 만든다면 할당자도 스레드 안전해야 한다 (`std::pmr::unsynchronized_pool_resource` 는 아님) |
| stb 내부 오류 문자열 | stb 의 thread-local 저장소 (C++11 이상에서 기본) — 디코딩 동시 호출 안전 |
| C ABI | 서로 다른 핸들 동시 사용 가능, 같은 핸들은 읽기 전용 함수끼리만. 마지막 오류는 스레드별 |

## 검증

`tests/unit/test_threads.cpp`:

- 여러 스레드가 동시에 디코딩 · 인코딩 · 크기 조정 · 통계를 수행 → 단일 스레드 결과와 비트 단위로 같은지 확인
- 한 스레드가 코덱을 반복 등록 · 해제하는 동안 다른 스레드들이 조회 · 디코딩

ThreadSanitizer 빌드는 0.1.0 에서 실행하지 않았다 (MSVC 미지원, Linux 미검증). 내부 병렬 처리는 없다 (CPU Parallel 백엔드는 0.3.0).
