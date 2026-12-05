#include "render/ObjModel.h"

#include "render/Mesh.h"

#include <charconv>
#include <compare>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string_view>
#include <utility>

namespace ag
{
    namespace
    {
        constexpr std::ptrdiff_t MissingUv = -1;

        struct VertexKey
        {
            std::ptrdiff_t position = 0;
            std::ptrdiff_t uv = MissingUv;
            std::ptrdiff_t normal = 0;

            auto operator<=>(const VertexKey&) const = default;
        };

        struct PartBuilder
        {
            ObjPartData data;
            std::string material;
            std::map<VertexKey, GLuint> vertexIds;
        };

        void StripComment(std::string& line)
        {
            const auto comment = line.find('#');
            if (comment != std::string::npos)
                line.erase(comment);
        }

        bool ReadDiffuseColors(const std::filesystem::path& path, std::map<std::string, glm::vec3>& colors)
        {
            std::ifstream file(path);
            if (!file)
                return false;

            std::string line, material;
            while (std::getline(file, line))
            {
                StripComment(line);
                std::istringstream row(line);
                std::string tag;
                row >> tag;
                if (tag == "newmtl" && !(row >> material))
                    return false;
                if (tag == "Kd")
                {
                    glm::vec3 color;
                    if (material.empty() || !(row >> color.r >> color.g >> color.b))
                        return false;
                    colors[material] = color;
                }
            }
            return !file.bad();
        }

        bool ResolveIndex(std::string_view token, std::size_t count, std::ptrdiff_t& resolved)
        {
            std::ptrdiff_t index;
            const auto end = token.data() + token.size();
            const auto [next, error] = std::from_chars(token.data(), end, index);
            if (error != std::errc{} || next != end || index == 0)
                return false;

            const auto size = static_cast<std::ptrdiff_t>(count);
            resolved = index > 0 ? index - 1 : size + index;
            return resolved >= 0 && resolved < size;
        }

        bool ParseFaceToken(std::string_view token, std::size_t positions, std::size_t uvs,
                            std::size_t normals, VertexKey& key)
        {
            const auto firstSlash = token.find('/');
            if (firstSlash == std::string_view::npos)
                return false;
            const auto secondSlash = token.find('/', firstSlash + 1);
            if (secondSlash == std::string_view::npos)
                return false;

            const auto uv = token.substr(firstSlash + 1, secondSlash - firstSlash - 1);
            return ResolveIndex(token.substr(0, firstSlash), positions, key.position)
                && (uv.empty() || ResolveIndex(uv, uvs, key.uv))
                && ResolveIndex(token.substr(secondSlash + 1), normals, key.normal);
        }
    }

    std::map<std::string, ObjPartData> LoadObjParts(const std::filesystem::path& path)
    {
        std::size_t lineNumber = 0;
        const auto fail = [&](const char* message) -> std::map<std::string, ObjPartData>
        {
            std::cerr << path << ':' << lineNumber << ": " << message << '\n';
            return {};
        };

        std::ifstream file(path);
        if (!file)
            return fail("Could not open OBJ file");

        std::vector<glm::vec3> positions, normals;
        std::vector<glm::vec2> uvs;
        std::map<std::string, glm::vec3> colors;
        std::map<std::string, PartBuilder> builders;
        std::string line, group = "default", material;
        while (std::getline(file, line))
        {
            ++lineNumber;
            StripComment(line);
            std::istringstream row(line);
            std::string tag;
            row >> tag;

            if (tag == "v" || tag == "vn")
            {
                glm::vec3 value;
                if (!(row >> value.x >> value.y >> value.z))
                    return fail("Invalid position or normal");
                (tag == "v" ? positions : normals).push_back(value);
            }
            else if (tag == "vt")
            {
                glm::vec2 uv;
                if (!(row >> uv.x >> uv.y))
                    return fail("Invalid texture coordinate");
                uvs.push_back(uv);
            }
            else if (tag == "mtllib")
            {
                std::string name;
                if (!(row >> name) || !ReadDiffuseColors(path.parent_path() / name, colors))
                    return fail("Could not read MTL diffuse colors");
            }
            else if (tag == "g")
            {
                if (!(row >> group))
                    group = "default";
            }
            else if (tag == "usemtl")
            {
                if (!(row >> material) || !colors.contains(material))
                    return fail("Unknown diffuse material");
            }
            else if (tag == "f")
            {
                auto& builder = builders[group];
                auto& part = builder.data;
                if (part.indices.empty())
                {
                    builder.material = material;
                    if (!material.empty())
                        part.color = colors.at(material);
                }
                else if (builder.material != material)
                    return fail("A group must use a single diffuse material");

                std::vector<GLuint> face;
                std::string token;
                while (row >> token)
                {
                    VertexKey key;
                    if (!ParseFaceToken(token, positions.size(), uvs.size(), normals.size(), key))
                        return fail("Invalid face vertex (expected v//vn or v/vt/vn)");

                    const auto vertexCount = part.vertices.size() / Mesh::VertexFloatCount;
                    const auto [entry, inserted] = builder.vertexIds.try_emplace(key, static_cast<GLuint>(vertexCount));
                    if (inserted)
                    {
                        const auto& p = positions[key.position];
                        const auto& n = normals[key.normal];
                        const auto uv = key.uv == MissingUv ? glm::vec2(-1.0f) : uvs[key.uv];
                        part.vertices.insert(part.vertices.end(), {
                            p.x, p.y, p.z, 1.0f, 1.0f, 1.0f, n.x, n.y, n.z, 0.0f, uv.x, uv.y
                        });
                    }
                    face.push_back(entry->second);
                }

                if (face.size() < 3)
                    return fail("Face needs at least three vertices");
                for (std::size_t i = 1; i + 1 < face.size(); ++i)
                    part.indices.insert(part.indices.end(), { face[0], face[i], face[i + 1] });
            }
        }

        if (file.bad() || builders.empty())
            return fail("Could not read OBJ geometry");

        std::map<std::string, ObjPartData> parts;
        for (auto& [name, builder] : builders)
            parts.emplace(name, std::move(builder.data));
        return parts;
    }
}
