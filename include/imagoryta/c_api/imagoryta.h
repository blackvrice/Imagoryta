/* Imagoryta C ABI. docs/C_API.md
 *
 * 규칙:
 * - 모든 객체는 불투명 핸들 (imgt_image*) 로 다룬다. imgt_create_* / imgt_load_* / imgt_decode_* / 변환 함수가 만든 핸들은
 *   호출자가 소유하며 imgt_destroy_image 로 해제한다. NULL 을 넘기면 아무 일도 하지 않는다.
 * - SDK 가 할당한 바이트 버퍼 (imgt_buffer) 는 imgt_free_buffer 로 해제한다 (free() 로 해제하지 않는다).
 * - imgt_create_image_view 로 만든 핸들은 외부 메모리를 소유하지 않는다. 핸들을 해제하기 전까지 메모리를 유지해야 한다.
 * - 모든 함수는 imgt_result 를 돌려준다 (IMGT_OK = 0). 실패 시 출력 인자는 바뀌지 않으며, 같은 스레드에서
 *   imgt_get_last_error() 로 메시지를 얻는다 (다음 실패 호출 전까지 유효, 스레드마다 따로).
 * - C++ 예외는 밖으로 나가지 않는다. STL 타입은 노출하지 않는다. 정수는 고정 폭 정수만 쓴다.
 * - 버전이 붙은 구조체는 첫 필드 struct_size 에 sizeof 를 넣어 넘긴다 (뒤에 필드가 늘어도 호환).
 * - 문자열 경로는 UTF-8.
 * - 스레드 안전: 서로 다른 핸들은 동시에 써도 된다. 같은 핸들은 읽기 전용 함수끼리만 동시에 써도 된다.
 */
#ifndef IMAGORYTA_C_API_IMAGORYTA_H
#define IMAGORYTA_C_API_IMAGORYTA_H

#include <stddef.h>
#include <stdint.h>

#include <imagoryta/core/Version.hpp>

#if defined(_WIN32)
#define IMGT_CALL __cdecl
#else
#define IMGT_CALL
#endif

#if defined(IMAGORYTA_SHARED)
#if defined(_WIN32)
#if defined(IMAGORYTA_BUILDING)
#define IMGT_API __declspec(dllexport)
#else
#define IMGT_API __declspec(dllimport)
#endif
#else
#define IMGT_API __attribute__((visibility("default")))
#endif
#else
#define IMGT_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define IMGT_ABI_VERSION IMAGORYTA_C_ABI_VERSION

typedef int32_t imgt_result;
/* 오류 코드 — 값은 바꾸지 않고 끝에 추가만 한다 */
#define IMGT_OK 0
#define IMGT_ERROR_UNKNOWN 1
#define IMGT_ERROR_INVALID_ARGUMENT 2
#define IMGT_ERROR_NOT_FOUND 3
#define IMGT_ERROR_PARSE 4
#define IMGT_ERROR_VALIDATION 5
#define IMGT_ERROR_IO 6
#define IMGT_ERROR_UNSUPPORTED 7
#define IMGT_ERROR_OUT_OF_RANGE 8
#define IMGT_ERROR_OUT_OF_MEMORY 9
#define IMGT_ERROR_PERMISSION_DENIED 10
#define IMGT_ERROR_VERSION_MISMATCH 11
#define IMGT_ERROR_INTERNAL 12

/* 픽셀 형식 — C++ imagoryta::PixelFormat 과 같은 값 */
typedef uint32_t imgt_pixel_format;
#define IMGT_PIXEL_FORMAT_UNKNOWN 0u
#define IMGT_PIXEL_FORMAT_R8 1u
#define IMGT_PIXEL_FORMAT_RGB8 2u
#define IMGT_PIXEL_FORMAT_RGBA8 3u
#define IMGT_PIXEL_FORMAT_BGRA8 4u
#define IMGT_PIXEL_FORMAT_R16 5u
#define IMGT_PIXEL_FORMAT_RGB16 6u
#define IMGT_PIXEL_FORMAT_RGBA16 7u
#define IMGT_PIXEL_FORMAT_R32F 8u

/* 파일 형식 — C++ imagoryta::ImageFileFormat 과 같은 값 */
typedef uint32_t imgt_file_format;
#define IMGT_FILE_FORMAT_UNKNOWN 0u
#define IMGT_FILE_FORMAT_PNG 1u
#define IMGT_FILE_FORMAT_JPEG 2u
#define IMGT_FILE_FORMAT_BMP 3u

typedef uint32_t imgt_color_space;
#define IMGT_COLOR_SPACE_UNSPECIFIED 0u
#define IMGT_COLOR_SPACE_SRGB 1u
#define IMGT_COLOR_SPACE_LINEAR_SRGB 2u

typedef uint32_t imgt_alpha_mode;
#define IMGT_ALPHA_MODE_NONE 0u
#define IMGT_ALPHA_MODE_STRAIGHT 1u
#define IMGT_ALPHA_MODE_PREMULTIPLIED 2u

typedef uint32_t imgt_resize_filter;
#define IMGT_RESIZE_NEAREST 0u
#define IMGT_RESIZE_BILINEAR 1u

typedef uint32_t imgt_flip_axis;
#define IMGT_FLIP_HORIZONTAL 0u
#define IMGT_FLIP_VERTICAL 1u
#define IMGT_FLIP_BOTH 2u

typedef uint32_t imgt_threshold_type;
#define IMGT_THRESHOLD_BINARY 0u
#define IMGT_THRESHOLD_BINARY_INVERTED 1u
#define IMGT_THRESHOLD_TRUNCATE 2u
#define IMGT_THRESHOLD_TO_ZERO 3u
#define IMGT_THRESHOLD_TO_ZERO_INVERTED 4u

typedef uint32_t imgt_precision_policy;
#define IMGT_PRECISION_REJECT 0u
#define IMGT_PRECISION_ALLOW_LOSSY 1u

typedef struct imgt_image imgt_image;

typedef struct imgt_image_info {
    uint32_t struct_size; /* = sizeof(imgt_image_info) */
    uint32_t width;
    uint32_t height;
    imgt_pixel_format format;
    imgt_color_space color_space;
    imgt_alpha_mode alpha_mode;
    uint32_t significant_bits;
    uint32_t channel_count;
    uint32_t bytes_per_pixel;
    uint32_t owns_memory; /* 1 = SDK 가 할당한 이미지, 0 = 외부 메모리 뷰 */
    uint64_t row_stride;
    uint64_t size_bytes; /* 첫 행 시작부터 마지막 행 끝까지 */
} imgt_image_info;

typedef struct imgt_encode_options {
    uint32_t struct_size; /* = sizeof(imgt_encode_options) */
    int32_t jpeg_quality; /* 1..100 (기본 90) */
    int32_t png_compression_level; /* 1..9 (기본 8) */
    imgt_precision_policy precision; /* 기본 IMGT_PRECISION_REJECT */
} imgt_encode_options;

typedef struct imgt_buffer {
    void* data;
    uint64_t size;
} imgt_buffer;

typedef struct imgt_channel_statistics {
    uint64_t count;
    uint64_t nan_count;
    double minimum;
    double maximum;
    double sum;
    double mean;
    double variance;
    double standard_deviation;
} imgt_channel_statistics;

typedef struct imgt_statistics {
    uint32_t struct_size; /* = sizeof(imgt_statistics) */
    uint32_t channel_count;
    imgt_channel_statistics channels[4];
} imgt_statistics;

/* --- 버전 --------------------------------------------------------------- */
/* (major << 16) | (minor << 8) | patch */
IMGT_API uint32_t IMGT_CALL imgt_get_version(void);
IMGT_API const char* IMGT_CALL imgt_get_version_string(void);
IMGT_API uint32_t IMGT_CALL imgt_get_abi_version(void);

/* 마지막 실패의 메시지 (이 스레드). 실패가 없었으면 빈 문자열. 다음 실패 호출 전까지 유효. */
IMGT_API const char* IMGT_CALL imgt_get_last_error(void);

/* --- 이미지 생성 · 해제 --------------------------------------------------------- */
/* 0 으로 초기화된 이미지 */
IMGT_API imgt_result IMGT_CALL imgt_create_image(uint32_t width, uint32_t height, imgt_pixel_format format,
                                                 imgt_image** out_image);
/* 외부 메모리를 감싼다 (복사 없음, 소유하지 않음). row_stride 0 = 빈틈 없음. read_only != 0 이면 쓰기 함수가 거부한다. */
IMGT_API imgt_result IMGT_CALL imgt_create_image_view(void* data, uint64_t buffer_size, uint32_t width, uint32_t height,
                                                      imgt_pixel_format format, uint64_t row_stride, int32_t read_only,
                                                      imgt_image** out_image);
/* 깊은 복사 (뷰도 SDK 소유 이미지로 복사된다) */
IMGT_API imgt_result IMGT_CALL imgt_clone_image(const imgt_image* image, imgt_image** out_image);
IMGT_API void IMGT_CALL imgt_destroy_image(imgt_image* image);

IMGT_API imgt_result IMGT_CALL imgt_get_image_info(const imgt_image* image, imgt_image_info* out_info);
/* 픽셀 메모리 (쓰기 가능). 읽기 전용 뷰는 IMGT_ERROR_PERMISSION_DENIED. */
IMGT_API imgt_result IMGT_CALL imgt_get_image_data(imgt_image* image, void** out_data, uint64_t* out_row_stride);
IMGT_API imgt_result IMGT_CALL imgt_get_image_data_const(const imgt_image* image, const void** out_data,
                                                         uint64_t* out_row_stride);
IMGT_API imgt_result IMGT_CALL imgt_set_color_space(imgt_image* image, imgt_color_space color_space);
IMGT_API imgt_result IMGT_CALL imgt_set_significant_bits(imgt_image* image, uint32_t bits);

/* --- 코덱 · 파일 ---------------------------------------------------------- */
IMGT_API imgt_result IMGT_CALL imgt_load_image(const char* utf8_path, imgt_image** out_image);
/* format = IMGT_FILE_FORMAT_UNKNOWN 이면 확장자로. options 는 NULL 가능 */
IMGT_API imgt_result IMGT_CALL imgt_save_image(const imgt_image* image, const char* utf8_path, imgt_file_format format,
                                               const imgt_encode_options* options);
IMGT_API imgt_result IMGT_CALL imgt_decode_image(const void* data, uint64_t size, imgt_image** out_image);
IMGT_API imgt_result IMGT_CALL imgt_encode_image(const imgt_image* image, imgt_file_format format,
                                                 const imgt_encode_options* options, imgt_buffer* out_buffer);
IMGT_API void IMGT_CALL imgt_free_buffer(imgt_buffer* buffer);
/* 헤더만 읽는다 (전체 디코딩 없음). out_info 의 row_stride · size_bytes 는 0 */
IMGT_API imgt_result IMGT_CALL imgt_probe_image(const void* data, uint64_t size, imgt_file_format* out_format,
                                                imgt_image_info* out_info);

/* --- 변환 · 처리 (결과는 새 이미지) ---------------------------------------------------- */
IMGT_API imgt_result IMGT_CALL imgt_resize(const imgt_image* image, uint32_t width, uint32_t height,
                                           imgt_resize_filter filter, imgt_image** out_image);
IMGT_API imgt_result IMGT_CALL imgt_crop(const imgt_image* image, uint32_t x, uint32_t y, uint32_t width,
                                         uint32_t height, imgt_image** out_image);
/* degrees_clockwise: 90 · 180 · 270 */
IMGT_API imgt_result IMGT_CALL imgt_rotate(const imgt_image* image, uint32_t degrees_clockwise, imgt_image** out_image);
IMGT_API imgt_result IMGT_CALL imgt_flip(const imgt_image* image, imgt_flip_axis axis, imgt_image** out_image);
IMGT_API imgt_result IMGT_CALL imgt_convert_format(const imgt_image* image, imgt_pixel_format format,
                                                   imgt_image** out_image);
IMGT_API imgt_result IMGT_CALL imgt_grayscale(const imgt_image* image, imgt_image** out_image);
/* max_value < 0 이면 형식의 최댓값 */
IMGT_API imgt_result IMGT_CALL imgt_threshold(const imgt_image* image, double threshold, double max_value,
                                              imgt_threshold_type type, imgt_image** out_image);
/* source 를 destination 위에 (x, y) 에서 Source-Over 로 합성 */
IMGT_API imgt_result IMGT_CALL imgt_blend_over(const imgt_image* source, imgt_image* destination, int32_t x, int32_t y,
                                               float opacity);

/* --- 분석 ------------------------------------------------------------------ */
IMGT_API imgt_result IMGT_CALL imgt_get_statistics(const imgt_image* image, imgt_statistics* out_statistics);
/* 채널 하나의 히스토그램. bin_count 0 = 자동 (정수: 값마다 한 칸, Float: 256).
 * counts 가 NULL 이면 *out_bin_count 에 필요한 칸 수만 쓴다. capacity 가 모자라면 IMGT_ERROR_OUT_OF_RANGE. */
IMGT_API imgt_result IMGT_CALL imgt_get_histogram(const imgt_image* image, uint32_t channel, uint32_t bin_count,
                                                  uint64_t* counts, uint64_t capacity, uint32_t* out_bin_count);

#ifdef __cplusplus
}
#endif

#endif /* IMAGORYTA_C_API_IMAGORYTA_H */
