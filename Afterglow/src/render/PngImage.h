#pragma once

#include <vector>

namespace ag
{
    struct PngImage
    {
        int width = 0;
        int height = 0;
        std::vector<unsigned char> pixels;
    };

    PngImage DecodePng(const wchar_t* path, int maxDimension, int resizeWidth = 0, int resizeHeight = 0);
}
