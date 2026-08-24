#ifndef QOI_FORMAT_CODEC_QOI_H_
#define QOI_FORMAT_CODEC_QOI_H_

#include "utils.h"

constexpr uint8_t QOI_OP_INDEX_TAG = 0x00;
constexpr uint8_t QOI_OP_DIFF_TAG  = 0x40;
constexpr uint8_t QOI_OP_LUMA_TAG  = 0x80;
constexpr uint8_t QOI_OP_RUN_TAG   = 0xc0;
constexpr uint8_t QOI_OP_RGB_TAG   = 0xfe;
constexpr uint8_t QOI_OP_RGBA_TAG  = 0xff;
constexpr uint8_t QOI_PADDING[8] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u};
constexpr uint8_t QOI_MASK_2 = 0xc0;

/**
 * @brief encode the raw pixel data of an image to qoi format.
 *
 * @param[in] width image width in pixels
 * @param[in] height image height in pixels
 * @param[in] channels number of color channels, 3 = RGB, 4 = RGBA
 * @param[in] colorspace image color space, 0 = sRGB with linear alpha, 1 = all channels linear
 *
 * @return bool true if it is a valid qoi format image, false otherwise
 */
bool QoiEncode(uint32_t width, uint32_t height, uint8_t channels, uint8_t colorspace = 0);

/**
 * @brief decode the qoi format of an image to raw pixel data
 *
 * @param[out] width image width in pixels
 * @param[out] height image height in pixels
 * @param[out] channels number of color channels, 3 = RGB, 4 = RGBA
 * @param[out] colorspace image color space, 0 = sRGB with linear alpha, 1 = all channels linear
 *
 * @return bool true if it is a valid qoi format image, false otherwise
 */
bool QoiDecode(uint32_t &width, uint32_t &height, uint8_t &channels, uint8_t &colorspace);


bool QoiEncode(uint32_t width, uint32_t height, uint8_t channels, uint8_t colorspace) {

    // qoi-header part

    // write magic bytes "qoif"
    QoiWriteChar('q');
    QoiWriteChar('o');
    QoiWriteChar('i');
    QoiWriteChar('f');
    // write image width
    QoiWriteU32(width);
    // write image height
    QoiWriteU32(height);
    // write channel number
    QoiWriteU8(channels);
    // write color space specifier
    QoiWriteU8(colorspace);

    /* qoi-data part */
    long long px_num = static_cast<long long>(width) * static_cast<long long>(height);

    int run = 0;

    uint8_t history[64][4];
    memset(history, 0, sizeof(history));

    uint8_t r, g, b, a;
    a = 255u;
    uint8_t pre_r, pre_g, pre_b, pre_a;
    pre_r = 0u;
    pre_g = 0u;
    pre_b = 0u;
    pre_a = 255u;

    for (long long i = 0; i < px_num; ++i) {
        r = QoiReadU8();
        g = QoiReadU8();
        b = QoiReadU8();
        if (channels == 4) a = QoiReadU8();

        if (r == pre_r && g == pre_g && b == pre_b && a == pre_a) {
            // QOI_OP_RUN
            ++run;
            if (run == 62 || i == px_num - 1) {
                QoiWriteU8(QOI_OP_RUN_TAG | static_cast<uint8_t>(run - 1));
                run = 0;
            }
        } else {
            if (run > 0) {
                QoiWriteU8(QOI_OP_RUN_TAG | static_cast<uint8_t>(run - 1));
                run = 0;
            }

            int idx = QoiColorHash(r, g, b, a);
            if (history[idx][0] == r && history[idx][1] == g &&
                history[idx][2] == b && history[idx][3] == a) {
                // QOI_OP_INDEX
                QoiWriteU8(QOI_OP_INDEX_TAG | static_cast<uint8_t>(idx));
            } else {
                history[idx][0] = r;
                history[idx][1] = g;
                history[idx][2] = b;
                history[idx][3] = a;

                if (a == pre_a) {
                    signed char vr = static_cast<signed char>(static_cast<int>(r) - static_cast<int>(pre_r));
                    signed char vg = static_cast<signed char>(static_cast<int>(g) - static_cast<int>(pre_g));
                    signed char vb = static_cast<signed char>(static_cast<int>(b) - static_cast<int>(pre_b));
                    signed char vg_r = static_cast<signed char>(vr - vg);
                    signed char vg_b = static_cast<signed char>(vb - vg);

                    if (vr > -3 && vr < 2 && vg > -3 && vg < 2 && vb > -3 && vb < 2) {
                        // QOI_OP_DIFF
                        QoiWriteU8(QOI_OP_DIFF_TAG |
                                   static_cast<uint8_t>((static_cast<int>(vr) + 2) << 4) |
                                   static_cast<uint8_t>((static_cast<int>(vg) + 2) << 2) |
                                   static_cast<uint8_t>(static_cast<int>(vb) + 2));
                    } else if (vg_r > -9 && vg_r < 8 && vg > -33 && vg < 32 && vg_b > -9 && vg_b < 8) {
                        // QOI_OP_LUMA
                        QoiWriteU8(QOI_OP_LUMA_TAG | static_cast<uint8_t>(static_cast<int>(vg) + 32));
                        QoiWriteU8(static_cast<uint8_t>((static_cast<int>(vg_r) + 8) << 4) |
                                   static_cast<uint8_t>(static_cast<int>(vg_b) + 8));
                    } else {
                        // QOI_OP_RGB
                        QoiWriteU8(QOI_OP_RGB_TAG);
                        QoiWriteU8(r);
                        QoiWriteU8(g);
                        QoiWriteU8(b);
                    }
                } else {
                    // QOI_OP_RGBA
                    QoiWriteU8(QOI_OP_RGBA_TAG);
                    QoiWriteU8(r);
                    QoiWriteU8(g);
                    QoiWriteU8(b);
                    QoiWriteU8(a);
                }
            }
        }

        pre_r = r;
        pre_g = g;
        pre_b = b;
        pre_a = a;
    }

    // qoi-padding part
    for (size_t i = 0; i < sizeof(QOI_PADDING) / sizeof(QOI_PADDING[0]); ++i) {
        QoiWriteU8(QOI_PADDING[i]);
    }

    return true;
}

bool QoiDecode(uint32_t &width, uint32_t &height, uint8_t &channels, uint8_t &colorspace) {

    char c1 = QoiReadChar();
    char c2 = QoiReadChar();
    char c3 = QoiReadChar();
    char c4 = QoiReadChar();
    if (c1 != 'q' || c2 != 'o' || c3 != 'i' || c4 != 'f') {
        return false;
    }

    // read image width
    width = QoiReadU32();
    // read image height
    height = QoiReadU32();
    // read channel number
    channels = QoiReadU8();
    // read color space specifier
    colorspace = QoiReadU8();

    if (width == 0 || height == 0) {
        return false;
    }

    long long px_num = static_cast<long long>(width) * static_cast<long long>(height);

    int run = 0;

    uint8_t history[64][4];
    memset(history, 0, sizeof(history));

    uint8_t r, g, b, a;
    r = 0u;
    g = 0u;
    b = 0u;
    a = 255u;

    long long px_count = 0;
    while (px_count < px_num) {

        if (run > 0) {
            --run;
        } else {
            uint8_t b1 = QoiReadU8();

            if (b1 == QOI_OP_RGB_TAG) {
                r = QoiReadU8();
                g = QoiReadU8();
                b = QoiReadU8();
            } else if (b1 == QOI_OP_RGBA_TAG) {
                r = QoiReadU8();
                g = QoiReadU8();
                b = QoiReadU8();
                a = QoiReadU8();
            } else {
                uint8_t tag = static_cast<uint8_t>(b1 & QOI_MASK_2);
                if (tag == QOI_OP_INDEX_TAG) {
                    int idx = b1 & 0x3f;
                    r = history[idx][0];
                    g = history[idx][1];
                    b = history[idx][2];
                    a = history[idx][3];
                } else if (tag == QOI_OP_DIFF_TAG) {
                    r = static_cast<uint8_t>(r + (((b1 >> 4) & 0x03) - 2));
                    g = static_cast<uint8_t>(g + (((b1 >> 2) & 0x03) - 2));
                    b = static_cast<uint8_t>(b + (( b1       & 0x03) - 2));
                } else if (tag == QOI_OP_LUMA_TAG) {
                    uint8_t b2 = QoiReadU8();
                    int vg = (b1 & 0x3f) - 32;
                    r = static_cast<uint8_t>(r + (((b2 >> 4) & 0x0f) - 8 + vg));
                    g = static_cast<uint8_t>(g + vg);
                    b = static_cast<uint8_t>(b + (( b2       & 0x0f) - 8 + vg));
                } else if (tag == QOI_OP_RUN_TAG) {
                    run = b1 & 0x3f;
                }
            }

            int h = QoiColorHash(r, g, b, a);
            history[h][0] = r;
            history[h][1] = g;
            history[h][2] = b;
            history[h][3] = a;
        }

        QoiWriteU8(r);
        QoiWriteU8(g);
        QoiWriteU8(b);
        if (channels == 4) QoiWriteU8(a);

        ++px_count;
    }

    bool valid = true;
    for (size_t i = 0; i < sizeof(QOI_PADDING) / sizeof(QOI_PADDING[0]); ++i) {
        if (QoiReadU8() != QOI_PADDING[i]) valid = false;
    }

    return valid;
}

#endif // QOI_FORMAT_CODEC_QOI_H_
