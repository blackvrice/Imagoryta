# Memory Ownership

## 원칙

| 타입 | 소유 | 수명 규칙 |
|---|---|---|
| `Image` | **소유** (RAII) | 소멸 · `reset()` · 이동 대입 시 할당자로 돌려준다. 복사 불가 (실패할 수 있는 할당을 숨기지 않기 위해) — `clone()` / `copyFrom()` 으로 명시적 복사. 이동은 `noexcept`, 이동된 쪽은 빈 상태 |
| `ImageView` · `ConstImageView` | 비소유 (포인터 + 기술자 + 행 간격, 값 타입) | 가리키는 메모리 (Image 또는 외부 버퍼) 보다 오래 쓰면 안 된다. 뷰를 복사해도 픽셀은 복사되지 않는다 |
| `ImageAllocator` (`std::pmr::memory_resource`) | 호출자 | 그 할당자로 만든 모든 `Image` 보다 오래 살아야 한다 |
| 코덱 결과 `std::vector<std::byte>` | 호출자 | 일반 값 |
| C ABI `imgt_image*` | 호출자 | `imgt_destroy_image`. 뷰 핸들은 외부 메모리를 소유하지 않는다 |
| C ABI `imgt_buffer` | 호출자 | `imgt_free_buffer` |

## 무효화

다음 경우 `Image` 에서 얻은 뷰 · 포인터는 무효가 된다:

- `Image` 소멸, `reset()`, 다른 `Image` 를 이동 대입받음
- `Image` 를 다른 변수로 이동 (메모리는 새 소유자에게 넘어가므로 그 메모리를 가리키는 뷰는 새 소유자가 살아 있는 동안 유효하다 — 그러나 이동된 원래 `Image` 의 `view()` 는 빈 뷰)

`setColorSpace` · `setAlphaMode` · `setSignificantBits` 는 메모리를 바꾸지 않지만, 이미 만든 뷰의 태그는 갱신되지 않는다 (뷰는 값).

## 외부 메모리 (카메라 · 다른 라이브러리)

```cpp
// 카메라 SDK 가 소유한 프레임 — 복사 없이 처리
auto view = ConstImageView::wrap(frame.data, frame.bytes, {frame.w, frame.h, PixelFormat::R16, ColorSpace::Unspecified,
                                                          AlphaMode::None, 12}, frame.stride);
auto hist = computeHistogram(*view);       // view 를 쓰는 동안 frame 을 돌려주면 안 된다
auto keep = Image::copyFrom(*view);        // 보관이 필요하면 명시적으로 복사
```

- `wrap` 은 크기 · 행 간격 · 버퍼 길이를 검증하지만 **메모리 수명은 확인할 수 없다** (호출자 책임).
- 쓰기 가능한 `ImageView::wrap` 으로 외부 버퍼에 결과를 바로 쓸 수 있다 (`resizeInto`, `convertPixels`, `copyPixels`, `thresholdInto` …).
- 정렬을 요구하지 않는다 (비정렬 주소 시험됨).

## 비동기 · 다중 스레드

0.1.0 에는 비동기 API 가 없다. 사용자가 다른 스레드에 뷰를 넘길 때는 그 작업이 끝날 때까지 원본 메모리를 유지해야 한다 ([ThreadSafety.md](ThreadSafety.md)).

## 실패와 부분 상태

- 결과를 새 `Image` 로 돌려주는 함수는 실패 시 오류만 돌려준다 (부분 초기화 객체 없음, 누수 없음 — 할당 실패 주입 시험).
- `...Into` 함수가 실패하면 destination 내용은 정의되지 않을 수 있다 (검증 단계 실패면 손대지 않음). 원본은 절대 바뀌지 않는다.
- 디코딩 실패 시 할당한 중간 버퍼는 모두 해제된다 (ASan + 퍼즈 시험).
