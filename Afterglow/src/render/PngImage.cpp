#include "render/PngImage.h"

#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#include "../../third_party/stb_image.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <limits>
#include <memory>

namespace ag
{
    namespace
    {
        bool IsValidSize(int width, int height, int maxDimension)
        {
            return width > 0 && height > 0 && width <= maxDimension && height <= maxDimension
                && static_cast<std::uint64_t>(width) * height * STBI_rgb_alpha <= std::numeric_limits<int>::max();
        }

        void ResizeRgba(const unsigned char* pixels, int width, int height, PngImage& output)
        {
            const double scaleX = static_cast<double>(width) / output.width;
            const double scaleY = static_cast<double>(height) / output.height;
            const double pixelArea = scaleX * scaleY;

            // 원본 픽셀이 차지하는 면적에 비례해 색상과 알파를 평균한다.
            for (int y = 0; y < output.height; ++y)
            {
                const double top = y * scaleY;
                const double bottom = (y + 1) * scaleY;
                const int lastY = std::min(height, static_cast<int>(std::ceil(bottom)));
                for (int x = 0; x < output.width; ++x)
                {
                    const double left = x * scaleX;
                    const double right = (x + 1) * scaleX;
                    const int lastX = std::min(width, static_cast<int>(std::ceil(right)));
                    std::array<double, STBI_rgb_alpha> total{};
                    for (int sourceY = static_cast<int>(top); sourceY < lastY; ++sourceY)
                    {
                        const double rowWeight = std::min(bottom, sourceY + 1.0)
                            - std::max(top, static_cast<double>(sourceY));
                        for (int sourceX = static_cast<int>(left); sourceX < lastX; ++sourceX)
                        {
                            const double columnWeight = std::min(right, sourceX + 1.0)
                                - std::max(left, static_cast<double>(sourceX));
                            const auto* pixel = pixels + (sourceY * width + sourceX) * STBI_rgb_alpha;
                            for (int channel = 0; channel < STBI_rgb_alpha; ++channel)
                                total[channel] += pixel[channel] * rowWeight * columnWeight;
                        }
                    }
                    auto* pixel = output.pixels.data() + (y * output.width + x) * STBI_rgb_alpha;
                    for (int channel = 0; channel < STBI_rgb_alpha; ++channel)
                        pixel[channel] = static_cast<unsigned char>(std::lround(total[channel] / pixelArea));
                }
            }
        }
    }

    PngImage DecodePng(const wchar_t* path, int maxDimension, int resizeWidth, int resizeHeight)
    {
        const bool resize = resizeWidth > 0 && resizeHeight > 0;
        if (!path || maxDimension <= 0 || (resize && !IsValidSize(resizeWidth, resizeHeight, maxDimension)))
            return {};

        FILE* handle = nullptr;
        if (_wfopen_s(&handle, path, L"rb") != 0)
            return {};
        const std::unique_ptr<FILE, decltype(&std::fclose)> file(handle, &std::fclose);

        int width = 0, height = 0;
        if (!stbi_info_from_file(file.get(), &width, &height, nullptr) || !IsValidSize(width, height, maxDimension))
            return {};

        // PNG의 첫 행을 그대로 유지해야 텍스처 배열과 기존 UV가 일치한다.
        const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
            stbi_load_from_file(file.get(), &width, &height, nullptr, STBI_rgb_alpha), &stbi_image_free);
        if (!pixels || !IsValidSize(width, height, maxDimension))
            return {};

        if (!resize || (width == resizeWidth && height == resizeHeight))
        {
            const auto size = static_cast<std::size_t>(width) * height * STBI_rgb_alpha;
            return { width, height, std::vector<unsigned char>(pixels.get(), pixels.get() + size) };
        }

        PngImage output{ resizeWidth, resizeHeight,
            std::vector<unsigned char>(static_cast<std::size_t>(resizeWidth) * resizeHeight * STBI_rgb_alpha) };
        ResizeRgba(pixels.get(), width, height, output);
        return output;
    }
}
