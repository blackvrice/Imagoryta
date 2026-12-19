/* 패키지 소비자 (순수 C): C ABI 만 사용한다. */
#include <stdio.h>
#include <string.h>

#include <imagoryta/c_api/imagoryta.h>

int main(void) {
    imgt_image* img = NULL;
    imgt_image* gray = NULL;
    imgt_image* decoded = NULL;
    imgt_buffer png;
    imgt_encode_options eo;
    imgt_statistics st;
    int rc = 1;

    printf("Imagoryta %s, C ABI %u\n", imgt_get_version_string(), (unsigned)imgt_get_abi_version());
    if (imgt_get_abi_version() != IMGT_ABI_VERSION) {
        printf("ABI mismatch\n");
        return 1;
    }
    if (imgt_create_image(16, 8, IMGT_PIXEL_FORMAT_RGB8, &img) != IMGT_OK) {
        printf("create failed: %s\n", imgt_get_last_error());
        return 1;
    }
    {
        void* data = NULL;
        uint64_t stride = 0;
        if (imgt_get_image_data(img, &data, &stride) != IMGT_OK) {
            goto done;
        }
        memset(data, 200, (size_t)(stride * 8));
    }
    if (imgt_grayscale(img, &gray) != IMGT_OK) {
        printf("grayscale failed: %s\n", imgt_get_last_error());
        goto done;
    }
    memset(&st, 0, sizeof st);
    st.struct_size = sizeof st;
    if (imgt_get_statistics(gray, &st) != IMGT_OK || st.channels[0].mean != 200.0) {
        printf("statistics failed\n");
        goto done;
    }
    memset(&eo, 0, sizeof eo);
    eo.struct_size = sizeof eo;
    eo.jpeg_quality = 90;
    eo.png_compression_level = 6;
    memset(&png, 0, sizeof png);
    if (imgt_encode_image(gray, IMGT_FILE_FORMAT_PNG, &eo, &png) != IMGT_OK) {
        printf("encode failed: %s\n", imgt_get_last_error());
        goto done;
    }
    if (imgt_decode_image(png.data, png.size, &decoded) != IMGT_OK) {
        printf("decode failed: %s\n", imgt_get_last_error());
        imgt_free_buffer(&png);
        goto done;
    }
    imgt_free_buffer(&png);
    printf("C consumer ok\n");
    rc = 0;
done:
    imgt_destroy_image(decoded);
    imgt_destroy_image(gray);
    imgt_destroy_image(img);
    return rc;
}
