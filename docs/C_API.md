# C API

헤더: `#include <imagoryta/c_api/imagoryta.h>` (C11 / C++ 어디서나). 타깃: `Imagoryta::Imagoryta` (같은 라이브러리에 들어 있다, `IMAGORYTA_ENABLE_C_API=ON`).
C ABI 버전: **1** (`IMGT_ABI_VERSION`, 런타임 `imgt_get_abi_version()`).

## 규칙

| 항목 | 규칙 |
|---|---|
| 객체 | 불투명 핸들 `imgt_image*`. 만든 쪽 (호출자) 이 `imgt_destroy_image` 로 해제. `NULL` 해제는 아무 일도 하지 않는다 |
| 버퍼 | SDK 가 할당한 바이트 (`imgt_buffer`, 인코딩 결과) 는 `imgt_free_buffer` 로만 해제 (`free()` 금지 — 할당기가 다를 수 있다) |
| 외부 메모리 | `imgt_create_image_view` 핸들은 메모리를 소유하지 않는다. 핸들을 해제할 때까지 메모리를 유지해야 한다. `read_only != 0` 이면 쓰기 함수 (`imgt_get_image_data`, `imgt_blend_over` destination 등) 가 `IMGT_ERROR_PERMISSION_DENIED` |
| 반환 | 모든 함수가 `imgt_result` (`IMGT_OK = 0`). 실패 시 출력 인자는 바뀌지 않는다 |
| 오류 메시지 | `imgt_get_last_error()` — **스레드별**, 다음 실패 호출 전까지 유효. 성공은 메시지를 지우지 않는다 |
| 예외 | C++ 예외는 경계를 넘지 않는다 (`std::bad_alloc` → `IMGT_ERROR_OUT_OF_MEMORY`, 그 밖 → `IMGT_ERROR_INTERNAL`) |
| 타입 | 고정 폭 정수 (`uint32_t` · `uint64_t` · `int32_t`) · `double` · `float` · 포인터만. STL · C++ 타입 노출 없음 |
| 버전 구조체 | 첫 필드 `struct_size = sizeof(구조체)`. 입력 구조체 (`imgt_encode_options`) 는 `struct_size` 로 아는 필드만 읽는다 (이전 크기 호환). 출력 구조체 (`imgt_image_info` · `imgt_statistics`) 는 ABI 1 에서 현재 크기 이상을 요구한다 |
| 호출 규약 | Windows `__cdecl` (`IMGT_CALL`), 그 밖 기본 |
| 문자열 | 경로는 UTF-8. 반환 문자열 (`imgt_get_version_string`, `imgt_get_last_error`) 은 SDK 소유 — 해제하지 않는다 |
| 열거 값 | `IMGT_PIXEL_FORMAT_*` · `IMGT_FILE_FORMAT_*` 등은 C++ 열거와 같은 값, 끝에 추가만 한다 |
| 스레드 | 서로 다른 핸들은 동시에 사용 가능. 같은 핸들은 읽기 전용 함수끼리만 동시에 |

## 함수 (ABI 1)

| 분류 | 함수 |
|---|---|
| 버전 · 오류 | `imgt_get_version` (`major<<16 \| minor<<8 \| patch`) · `imgt_get_version_string` · `imgt_get_abi_version` · `imgt_get_last_error` |
| 생성 · 해제 | `imgt_create_image` · `imgt_create_image_view` · `imgt_clone_image` · `imgt_destroy_image` |
| 정보 · 데이터 | `imgt_get_image_info` · `imgt_get_image_data` · `imgt_get_image_data_const` · `imgt_set_color_space` · `imgt_set_significant_bits` |
| 코덱 · 파일 | `imgt_load_image` · `imgt_save_image` · `imgt_decode_image` · `imgt_encode_image` · `imgt_free_buffer` · `imgt_probe_image` |
| 변환 · 처리 | `imgt_resize` · `imgt_crop` · `imgt_rotate` · `imgt_flip` · `imgt_convert_format` · `imgt_grayscale` · `imgt_threshold` · `imgt_blend_over` |
| 분석 | `imgt_get_statistics` · `imgt_get_histogram` (두 번 호출 패턴: `counts = NULL` 로 칸 수 조회 → 버퍼 할당 → 다시 호출) |

요구 사항 목록의 `imgt_convert_color` (색 공간 변환) · `imgt_apply_filter` (필터) 는 해당 기능이 C++ 에 생기는 0.2.0 이후에 추가한다 (빈 함수를 공개하지 않는다).
`imgt_get_histogram` 이 히스토그램, `imgt_get_statistics` 가 통계를 맡는다.

## 예

```c
#include <imagoryta/c_api/imagoryta.h>
#include <stdio.h>

int main(void) {
    if (imgt_get_abi_version() != IMGT_ABI_VERSION) return 1;   /* 헤더와 라이브러리가 맞는가 */
    imgt_image* img = NULL;
    if (imgt_load_image("in.png", &img) != IMGT_OK) { puts(imgt_get_last_error()); return 1; }

    imgt_image* small = NULL;
    imgt_resize(img, 320, 240, IMGT_RESIZE_BILINEAR, &small);

    imgt_encode_options eo = {0};
    eo.struct_size = sizeof eo;
    eo.jpeg_quality = 85;
    eo.png_compression_level = 8;
    eo.precision = IMGT_PRECISION_ALLOW_LOSSY;      /* 알파 · 16비트를 JPEG 로 줄여도 된다 */
    imgt_buffer jpg = {0};
    if (imgt_encode_image(small, IMGT_FILE_FORMAT_JPEG, &eo, &jpg) == IMGT_OK) {
        /* jpg.data, jpg.size 사용 */
        imgt_free_buffer(&jpg);
    }
    imgt_destroy_image(small);
    imgt_destroy_image(img);
    return 0;
}
```

전체 예: [examples/c_api_example.c](../examples/c_api_example.c), 시험: [tests/c_api/test_c_api.c](../tests/c_api/test_c_api.c).

## 링크

- 정적 라이브러리: C 프로그램도 C++ 표준 라이브러리를 링크해야 한다 (CMake 에서는 `LINKER_LANGUAGE CXX` 또는 C++ 컴파일러로 링크).
- 공유 라이브러리 (`windows-msvc-shared` 패키지): `IMAGORYTA_SHARED` 가 타깃에서 전파되어 `__declspec(dllimport)` 가 붙는다. C ABI 는 컴파일러와 무관하게 쓸 수 있다.
- 다른 언어 (C# P/Invoke · Python ctypes/cffi · Rust FFI · Nova): 이 헤더의 함수 · 구조체를 그대로 선언하면 된다. 바인딩 패키지는 아직 없다 (Planned).
