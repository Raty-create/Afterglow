#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace ag
{
    // 이름이 붙은 OBJ 부위 하나의 정점, 인덱스, 재질 색상
    struct ObjPartData
    {
        std::vector<GLfloat> vertices;
        std::vector<GLuint> indices;
        glm::vec3 color{ 1.0f };
    };

    std::map<std::string, ObjPartData> LoadObjParts(const std::filesystem::path& path);
}
