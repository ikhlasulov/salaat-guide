#include "images.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

int clampi(int value, int low, int high) {
    return std::max(low, std::min(high, value));
}

bool createDib(int width, int height, HBITMAP &bitmap, unsigned char *&bits) {
    bitmap = nullptr;
    bits = nullptr;
    if (width <= 0 || height <= 0) return false;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;  // top-down
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void *raw = nullptr;
    HDC screen = GetDC(nullptr);
    if (!screen) return false;
    bitmap = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &raw, nullptr, 0);
    ReleaseDC(nullptr, screen);
    if (!bitmap || !raw) {
        if (bitmap) DeleteObject(bitmap);
        bitmap = nullptr;
        return false;
    }
    bits = static_cast<unsigned char *>(raw);
    return true;
}

}  // namespace

ScaledImage scaleRgbaFit(const std::vector<unsigned char> &src, int srcW,
                         int srcH, int boxW, int boxH) {
    ScaledImage out;
    if (srcW <= 0 || srcH <= 0 || boxW <= 0 || boxH <= 0
        || src.size() < static_cast<size_t>(srcW) * static_cast<size_t>(srcH) * 4u) {
        return out;
    }
    double scale = std::min(static_cast<double>(boxW) / srcW,
                            static_cast<double>(boxH) / srcH);
    if (scale > 1.0) scale = 1.0;  // never upscale: keep artwork crisp
    if (scale <= 0.0) return out;
    int outW = std::max(1, static_cast<int>(std::lround(srcW * scale)));
    int outH = std::max(1, static_cast<int>(std::lround(srcH * scale)));
    outW = std::min(outW, boxW);
    outH = std::min(outH, boxH);
    out.width = outW;
    out.height = outH;
    out.rgba.assign(static_cast<size_t>(outW) * static_cast<size_t>(outH) * 4u,
                    0);

    for (int y = 0; y < outH; ++y) {
        const double sy = (y + 0.5) / scale - 0.5;
        int y0 = static_cast<int>(std::floor(sy));
        const double fy = sy - y0;
        const int y1 = y0 + 1;
        y0 = clampi(y0, 0, srcH - 1);
        const int y1c = clampi(y1, 0, srcH - 1);
        for (int x = 0; x < outW; ++x) {
            const double sx = (x + 0.5) / scale - 0.5;
            int x0 = static_cast<int>(std::floor(sx));
            const double fx = sx - x0;
            const int x1 = x0 + 1;
            x0 = clampi(x0, 0, srcW - 1);
            const int x1c = clampi(x1, 0, srcW - 1);
            const double weights[4] = {
                (1.0 - fx) * (1.0 - fy), fx * (1.0 - fy),
                (1.0 - fx) * fy, fx * fy,
            };
            const int xs[4] = {x0, x1c, x0, x1c};
            const int ys[4] = {y0, y0, y1c, y1c};
            double sumA = 0.0;
            double sumR = 0.0, sumG = 0.0, sumB = 0.0;
            for (int k = 0; k < 4; ++k) {
                const size_t index =
                    (static_cast<size_t>(ys[k]) * srcW + xs[k]) * 4u;
                const double a = src[index + 3] / 255.0;
                const double w = weights[k] * a;
                sumA += w;
                sumR += w * src[index];
                sumG += w * src[index + 1];
                sumB += w * src[index + 2];
            }
            unsigned char *dst =
                &out.rgba[(static_cast<size_t>(y) * outW + x) * 4u];
            if (sumA > 1e-9) {
                dst[0] = static_cast<unsigned char>(
                    std::clamp(static_cast<int>(std::lround(sumR / sumA)), 0, 255));
                dst[1] = static_cast<unsigned char>(
                    std::clamp(static_cast<int>(std::lround(sumG / sumA)), 0, 255));
                dst[2] = static_cast<unsigned char>(
                    std::clamp(static_cast<int>(std::lround(sumB / sumA)), 0, 255));
                dst[3] = static_cast<unsigned char>(
                    std::clamp(static_cast<int>(std::lround(sumA * 255.0)), 0, 255));
            }
        }
    }
    return out;
}

HBITMAP createCompositeBitmap(const std::vector<unsigned char> &src, int srcW,
                              int srcH, int canvasW, int canvasH,
                              COLORREF background) {
    HBITMAP bitmap = nullptr;
    unsigned char *bits = nullptr;
    if (!createDib(canvasW, canvasH, bitmap, bits)) return nullptr;
    const unsigned char bgR = GetRValue(background);
    const unsigned char bgG = GetGValue(background);
    const unsigned char bgB = GetBValue(background);
    for (size_t i = 0; i < static_cast<size_t>(canvasW) * canvasH; ++i) {
        bits[i * 4 + 0] = bgB;
        bits[i * 4 + 1] = bgG;
        bits[i * 4 + 2] = bgR;
        bits[i * 4 + 3] = 255;
    }
    const ScaledImage scaled = scaleRgbaFit(src, srcW, srcH, canvasW, canvasH);
    if (scaled.width > 0 && scaled.height > 0) {
        const int offX = (canvasW - scaled.width) / 2;
        const int offY = (canvasH - scaled.height) / 2;
        for (int y = 0; y < scaled.height; ++y) {
            for (int x = 0; x < scaled.width; ++x) {
                const unsigned char *s =
                    &scaled.rgba[(static_cast<size_t>(y) * scaled.width + x) * 4u];
                const int a = s[3];
                unsigned char *d =
                    bits + (static_cast<size_t>(offY + y) * canvasW + offX + x) * 4u;
                d[0] = static_cast<unsigned char>((s[2] * a + bgB * (255 - a) + 127) / 255);
                d[1] = static_cast<unsigned char>((s[1] * a + bgG * (255 - a) + 127) / 255);
                d[2] = static_cast<unsigned char>((s[0] * a + bgR * (255 - a) + 127) / 255);
                d[3] = 255;
            }
        }
    }
    return bitmap;
}

HBITMAP createAlphaBitmap(const std::vector<unsigned char> &src, int srcW,
                          int srcH, int canvasW, int canvasH) {
    HBITMAP bitmap = nullptr;
    unsigned char *bits = nullptr;
    if (!createDib(canvasW, canvasH, bitmap, bits)) return nullptr;
    std::memset(bits, 0, static_cast<size_t>(canvasW) * canvasH * 4u);
    const ScaledImage scaled = scaleRgbaFit(src, srcW, srcH, canvasW, canvasH);
    if (scaled.width > 0 && scaled.height > 0) {
        const int offX = (canvasW - scaled.width) / 2;
        const int offY = (canvasH - scaled.height) / 2;
        for (int y = 0; y < scaled.height; ++y) {
            for (int x = 0; x < scaled.width; ++x) {
                const unsigned char *s =
                    &scaled.rgba[(static_cast<size_t>(y) * scaled.width + x) * 4u];
                const int a = s[3];
                unsigned char *d =
                    bits + (static_cast<size_t>(offY + y) * canvasW + offX + x) * 4u;
                // Premultiplied alpha for ILC_COLOR32 image lists.
                d[0] = static_cast<unsigned char>(s[2] * a / 255);
                d[1] = static_cast<unsigned char>(s[1] * a / 255);
                d[2] = static_cast<unsigned char>(s[0] * a / 255);
                d[3] = static_cast<unsigned char>(a);
            }
        }
    }
    return bitmap;
}
