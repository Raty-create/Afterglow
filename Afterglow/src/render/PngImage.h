#pragma once

#include <vector>

namespace ag
{
    // 디코딩한 이미지의 크기와 RGBA 픽셀 데이터
    struct PngImage
    {
        int width = 0;
        int height = 0;
        std::vector<unsigned char> pixels;
    };

    PngImage DecodePng(const wchar_t* path, int maxDimension, int resizeWidth = 0, int resizeHeight = 0);
}
