/* C ABI 스모크 · 기능 시험 — 순수 C (C11) 로 컴파일한다. C++ 헤더 · 예외 · STL 없이 쓸 수 있음을 확인한다. */
#include <imagoryta/c_api/imagoryta.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures = 0;

#define EXPECT(cond)                                                                           \
    do {                                                                                       \
        if (!(cond)) {                                                                         \
            fprintf(stderr, "%s:%d: EXPECT(%s) failed (last error: %s)\n", __FILE__, __LINE__, \
                    #cond, imgt_get_last_error());                                             \
            ++g_failures;                                                                      \
        }                                                                                      \
    } while (0)

static void test_version(void) {
    EXPECT(imgt_get_abi_version() == IMGT_ABI_VERSION);
    EXPECT(imgt_get_version() == ((IMAGORYTA_VERSION_MAJOR << 16) | (IMAGORYTA_VERSION_MINOR << 8) | IMAGORYTA_VERSION_PATCH));
    EXPECT(strcmp(imgt_get_version_string(), IMAGORYTA_VERSION_STRING) == 0);
}

static void test_create_and_info(void) {
    imgt_image* img = NULL;
    EXPECT(imgt_create_image(5, 3, IMGT_PIXEL_FORMAT_RGBA8, &img) == IMGT_OK);
    imgt_image_info info;
    memset(&info, 0, sizeof info);
    info.struct_size = sizeof info;
    EXPECT(imgt_get_image_info(img, &info) == IMGT_OK);
    EXPECT(info.width == 5 && info.height == 3);
    EXPECT(info.format == IMGT_PIXEL_FORMAT_RGBA8);
    EXPECT(info.channel_count == 4 && info.bytes_per_pixel == 4);
    EXPECT(info.row_stride == 20);
    EXPECT(info.owns_memory == 1);
    EXPECT(info.alpha_mode == IMGT_ALPHA_MODE_STRAIGHT);
    imgt_image_info small;
    small.struct_size = 4;
    EXPECT(imgt_get_image_info(img, &small) == IMGT_ERROR_VERSION_MISMATCH);
    imgt_destroy_image(img);
    imgt_destroy_image(NULL); /* NULL 은 무시 */

    EXPECT(imgt_create_image(0, 3, IMGT_PIXEL_FORMAT_R8, &img) == IMGT_ERROR_INVALID_ARGUMENT);
    EXPECT(strlen(imgt_get_last_error()) > 0);
    EXPECT(imgt_create_image(3, 3, 999u, &img) == IMGT_ERROR_INVALID_ARGUMENT);
    EXPECT(imgt_create_image(3, 3, IMGT_PIXEL_FORMAT_R8, NULL) == IMGT_ERROR_INVALID_ARGUMENT);
}

static void test_external_view(void) {
    /* 카메라 버퍼: 4×2 R16, 행 간격 12 바이트 (패딩 4) */
    unsigned char buffer[24];
    memset(buffer, 0, sizeof buffer);
    unsigned short v = 1000;
    memcpy(buffer + 12 + 6, &v, 2); /* (3, 1) */
    imgt_image* view = NULL;
    EXPECT(imgt_create_image_view(buffer, sizeof buffer, 4, 2, IMGT_PIXEL_FORMAT_R16, 12, 1, &view) == IMGT_OK);
    imgt_image_info info;
    info.struct_size = sizeof info;
    EXPECT(imgt_get_image_info(view, &info) == IMGT_OK);
    EXPECT(info.owns_memory == 0);
    EXPECT(info.size_bytes == 20);
    void* data = NULL;
    EXPECT(imgt_get_image_data(view, &data, NULL) == IMGT_ERROR_PERMISSION_DENIED); /* 읽기 전용 */
    const void* cdata = NULL;
    EXPECT(imgt_get_image_data_const(view, &cdata, NULL) == IMGT_OK && cdata == buffer);
    imgt_statistics stats;
    stats.struct_size = sizeof stats;
    EXPECT(imgt_get_statistics(view, &stats) == IMGT_OK);
    EXPECT(stats.channel_count == 1);
    EXPECT(stats.channels[0].maximum == 1000.0);
    EXPECT(stats.channels[0].count == 8);
    EXPECT(imgt_set_significant_bits(view, 12) == IMGT_OK);
    uint32_t bins = 0;
    EXPECT(imgt_get_histogram(view, 0, 0, NULL, 0, &bins) == IMGT_OK);
    EXPECT(bins == 4096);
    uint64_t* counts = (uint64_t*)calloc(bins, sizeof(uint64_t));
    EXPECT(imgt_get_histogram(view, 0, 0, counts, bins, &bins) == IMGT_OK);
    EXPECT(counts[0] == 7 && counts[1000] == 1);
    EXPECT(imgt_get_histogram(view, 0, 0, counts, 10, &bins) == IMGT_ERROR_OUT_OF_RANGE);
    free(counts);
    /* 버퍼가 작으면 거부 */
    imgt_image* bad = NULL;
    EXPECT(imgt_create_image_view(buffer, 19, 4, 2, IMGT_PIXEL_FORMAT_R16, 12, 0, &bad) == IMGT_ERROR_OUT_OF_RANGE);
    EXPECT(bad == NULL);
    imgt_destroy_image(view);
}

static void test_processing_chain(void) {
    imgt_image* img = NULL;
    EXPECT(imgt_create_image(8, 4, IMGT_PIXEL_FORMAT_RGB8, &img) == IMGT_OK);
    void* data = NULL;
    uint64_t stride = 0;
    EXPECT(imgt_get_image_data(img, &data, &stride) == IMGT_OK);
    for (uint32_t y = 0; y < 4; ++y) {
        unsigned char* row = (unsigned char*)data + y * stride;
        for (uint32_t x = 0; x < 8; ++x) {
            row[x * 3 + 0] = (unsigned char)(x * 30);
            row[x * 3 + 1] = (unsigned char)(y * 60);
            row[x * 3 + 2] = 100;
        }
    }
    imgt_image* resized = NULL;
    EXPECT(imgt_resize(img, 4, 2, IMGT_RESIZE_BILINEAR, &resized) == IMGT_OK);
    imgt_image* cropped = NULL;
    EXPECT(imgt_crop(img, 2, 1, 3, 2, &cropped) == IMGT_OK);
    EXPECT(imgt_crop(img, 7, 0, 3, 2, &cropped) == IMGT_ERROR_OUT_OF_RANGE);
    imgt_image* rotated = NULL;
    EXPECT(imgt_rotate(img, 90, &rotated) == IMGT_OK);
    imgt_image_info info;
    info.struct_size = sizeof info;
    EXPECT(imgt_get_image_info(rotated, &info) == IMGT_OK);
    EXPECT(info.width == 4 && info.height == 8);
    EXPECT(imgt_rotate(img, 45, &rotated) == IMGT_ERROR_INVALID_ARGUMENT);
    imgt_image* flipped = NULL;
    EXPECT(imgt_flip(img, IMGT_FLIP_VERTICAL, &flipped) == IMGT_OK);
    imgt_image* gray = NULL;
    EXPECT(imgt_grayscale(img, &gray) == IMGT_OK);
    EXPECT(imgt_get_image_info(gray, &info) == IMGT_OK && info.format == IMGT_PIXEL_FORMAT_R8);
    imgt_image* bin = NULL;
    EXPECT(imgt_threshold(gray, 100.0, -1.0, IMGT_THRESHOLD_BINARY, &bin) == IMGT_OK);
    imgt_image* wide = NULL;
    EXPECT(imgt_convert_format(img, IMGT_PIXEL_FORMAT_RGBA16, &wide) == IMGT_OK);
    imgt_image* clone = NULL;
    EXPECT(imgt_clone_image(wide, &clone) == IMGT_OK);

    /* 합성 */
    imgt_image* overlay = NULL;
    EXPECT(imgt_create_image(2, 2, IMGT_PIXEL_FORMAT_RGBA8, &overlay) == IMGT_OK);
    void* od = NULL;
    EXPECT(imgt_get_image_data(overlay, &od, NULL) == IMGT_OK);
    memset(od, 255, 16);
    EXPECT(imgt_blend_over(overlay, img, 1, 1, 1.0f) == IMGT_OK);
    const unsigned char* pix = (const unsigned char*)data + 1 * stride + 1 * 3;
    EXPECT(pix[0] == 255 && pix[1] == 255 && pix[2] == 255);

    imgt_destroy_image(overlay);
    imgt_destroy_image(clone);
    imgt_destroy_image(wide);
    imgt_destroy_image(bin);
    imgt_destroy_image(gray);
    imgt_destroy_image(flipped);
    imgt_destroy_image(rotated);
    imgt_destroy_image(cropped);
    imgt_destroy_image(resized);
    imgt_destroy_image(img);
}

static void test_codecs(void) {
    imgt_image* img = NULL;
    EXPECT(imgt_create_image(16, 8, IMGT_PIXEL_FORMAT_RGBA16, &img) == IMGT_OK);
    void* data = NULL;
    EXPECT(imgt_get_image_data(img, &data, NULL) == IMGT_OK);
    for (int i = 0; i < 16 * 8 * 4; ++i) {
        ((unsigned short*)data)[i] = (unsigned short)(i * 509);
    }
    imgt_buffer png = {NULL, 0};
    EXPECT(imgt_encode_image(img, IMGT_FILE_FORMAT_PNG, NULL, &png) == IMGT_OK);
    EXPECT(png.size > 8);
    imgt_file_format fmt = 0;
    imgt_image_info info;
    info.struct_size = sizeof info;
    EXPECT(imgt_probe_image(png.data, png.size, &fmt, &info) == IMGT_OK);
    EXPECT(fmt == IMGT_FILE_FORMAT_PNG && info.width == 16 && info.format == IMGT_PIXEL_FORMAT_RGBA16);
    imgt_image* decoded = NULL;
    EXPECT(imgt_decode_image(png.data, png.size, &decoded) == IMGT_OK);
    const void* dd = NULL;
    EXPECT(imgt_get_image_data_const(decoded, &dd, NULL) == IMGT_OK);
    EXPECT(memcmp(dd, data, 16 * 8 * 8) == 0); /* 16비트 무손실 */
    imgt_free_buffer(&png);
    EXPECT(png.data == NULL);

    /* JPEG 은 16비트를 담을 수 없다 → 명시적 정책 필요 */
    imgt_buffer jpg = {NULL, 0};
    EXPECT(imgt_encode_image(img, IMGT_FILE_FORMAT_JPEG, NULL, &jpg) == IMGT_ERROR_UNSUPPORTED);
    imgt_encode_options opts;
    opts.struct_size = sizeof opts;
    opts.jpeg_quality = 80;
    opts.png_compression_level = 8;
    opts.precision = IMGT_PRECISION_ALLOW_LOSSY;
    EXPECT(imgt_encode_image(img, IMGT_FILE_FORMAT_JPEG, &opts, &jpg) == IMGT_OK);
    imgt_free_buffer(&jpg);

    /* 손상 입력 */
    const unsigned char junk[8] = {0x89, 'P', 'N', 'G', 0, 0, 0, 0};
    imgt_image* bad = NULL;
    EXPECT(imgt_decode_image(junk, sizeof junk, &bad) != IMGT_OK);
    EXPECT(bad == NULL);

    /* 파일 */
    const char* path = "imgt_c_api_test.png";
    EXPECT(imgt_save_image(img, path, IMGT_FILE_FORMAT_UNKNOWN, NULL) == IMGT_OK);
    imgt_image* loaded = NULL;
    EXPECT(imgt_load_image(path, &loaded) == IMGT_OK);
    EXPECT(imgt_load_image("no_such_file.png", &bad) == IMGT_ERROR_NOT_FOUND);
    remove(path);

    imgt_destroy_image(loaded);
    imgt_destroy_image(decoded);
    imgt_destroy_image(img);
}

int main(void) {
    test_version();
    test_create_and_info();
    test_external_view();
    test_processing_chain();
    test_codecs();
    if (g_failures != 0) {
        fprintf(stderr, "%d C ABI check(s) failed\n", g_failures);
        return 1;
    }
    printf("C ABI tests passed\n");
    return 0;
}
