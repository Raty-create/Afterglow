#pragma once

#include <string>

namespace ag
{
    // 맵에 놓인 메모. 레버 순서 등 진행 힌트를 담는다.
    struct Note
    {
        static constexpr glm::vec3 PaperColor{ 0.94f, 0.93f, 0.90f };

        glm::vec3 position{ 0.0f };
        std::wstring text;
    };
}
