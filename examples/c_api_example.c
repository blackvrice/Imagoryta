/* 예제: C ABI — 이미지 생성, 처리, PNG 인코딩, 통계. C 컴파일러만으로 빌드한다. */
#include <imagoryta/c_api/imagoryta.h>

#include <stdio.h>
#include <string.h>

#define CHECK(call)                                                                   \
    do {                                                                              \
        imgt_result r_ = (call);                                                      \
        if (r_ != IMGT_OK) {                                                          \
            fprintf(stderr, "%s failed (%d): %s\n", #call, (int)r_, imgt_get_last_error()); \
            return 1;                                                                 \
        }                                                                             \
    } while (0)

int main(void) {
    printf("Imagoryta %s, C ABI %u\n", imgt_get_version_string(), imgt_get_abi_version());
    if (imgt_get_abi_version() != IMGT_ABI_VERSION) {
        fprintf(stderr, "ABI mismatch\n");
        return 1;
    }

    imgt_image* img = NULL;
    CHECK(imgt_create_image(128, 64, IMGT_PIXEL_FORMAT_RGB8, &img));
    void* data = NULL;
    uint64_t stride = 0;
    CHECK(imgt_get_image_data(img, &data, &stride));
    for (uint32_t y = 0; y < 64; ++y) {
        unsigned char* row = (unsigned char*)data + y * stride;
        for (uint32_t x = 0; x < 128; ++x) {
            row[x * 3 + 0] = (unsigned char)(x * 2);
            row[x * 3 + 1] = (unsigned char)(y * 4);
            row[x * 3 + 2] = 64;
        }
    }

    imgt_image* small = NULL;
    CHECK(imgt_resize(img, 64, 32, IMGT_RESIZE_BILINEAR, &small));
    imgt_image* gray = NULL;
    CHECK(imgt_grayscale(small, &gray));

    imgt_statistics stats;
    memset(&stats, 0, sizeof stats);
    stats.struct_size = sizeof stats;
    CHECK(imgt_get_statistics(gray, &stats));
    printf("gray 64x32: min %.0f max %.0f mean %.2f\n", stats.channels[0].minimum, stats.channels[0].maximum,
           stats.channels[0].mean);

    imgt_buffer png = {NULL, 0};
    CHECK(imgt_encode_image(gray, IMGT_FILE_FORMAT_PNG, NULL, &png));
    printf("PNG encoded: %llu bytes\n", (unsigned long long)png.size);
    imgt_image* decoded = NULL;
    CHECK(imgt_decode_image(png.data, png.size, &decoded));
    imgt_free_buffer(&png); /* SDK 가 할당한 버퍼는 SDK 로 해제 */

    imgt_image_info info;
    memset(&info, 0, sizeof info);
    info.struct_size = sizeof info;
    CHECK(imgt_get_image_info(decoded, &info));
    printf("decoded %ux%u format %u\n", info.width, info.height, info.format);

    imgt_destroy_image(decoded);
    imgt_destroy_image(gray);
    imgt_destroy_image(small);
    imgt_destroy_image(img);
    return 0;
}
