#pragma once

#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

struct ScaledImage {
    int width = 0;
    int height = 0;
    std::vector<unsigned char> rgba;
};

// Scales an RGBA image with bilinear filtering so that it fits inside the
// box while preserving its aspect ratio.  Pixels are never upscaled.
ScaledImage scaleRgbaFit(const std::vector<unsigned char> &src, int srcW,
                         int srcH, int boxW, int boxH);

// Creates a 32-bit DIB section of canvasW x canvasH filled with the system
// background colour, with the illustration centred and alpha-composited.
// Suitable for a standard SS_BITMAP static control.
HBITMAP createCompositeBitmap(const std::vector<unsigned char> &src, int srcW,
                              int srcH, int canvasW, int canvasH,
                              COLORREF background);

// Creates a 32-bit DIB section with transparent background and premultiplied
// alpha, suitable for an ILC_COLOR32 ImageList of standard SysListView32.
HBITMAP createAlphaBitmap(const std::vector<unsigned char> &src, int srcW,
                          int srcH, int canvasW, int canvasH);
