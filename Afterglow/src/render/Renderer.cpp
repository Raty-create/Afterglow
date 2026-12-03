#include "render/Renderer.h"

#include "game/BatteryPickup.h"
#include "render/BoxSurface.h"
#include "render/Camera.h"
#include "render/Mesh.h"
#include "render/PngImage.h"
#include "game/Level.h"
#include "game/Lantern.h"
#include "game/Lever.h"
#include "game/Note.h"
#include "game/Monster.h"
#include "game/Player.h"
#if defined(_DEBUG)
#include "game/Game.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string>
#include <utility>

namespace ag
{
    namespace
    {
        const glm::vec3 JacketColor{ 0.48f, 0.54f, 0.50f };
        const glm::vec3 SkinColor{ 0.57f, 0.38f, 0.28f };
        constexpr glm::vec3 NoteSize{ 0.22f, 0.008f, 0.29f };
        constexpr const char* FlickerLightPower[] = {
            "uCeilingLightPower[0]", "uCeilingLightPower[1]", "uCeilingLightPower[2]", "uCeilingLightPower[3]",
            "uCeilingLightPower[4]", "uCeilingLightPower[5]", "uCeilingLightPower[6]"
        };
        static_assert(std::size(FlickerLightPower) == Level::StartRoomLightIndex);
        constexpr float StartRoomLightPower = 0.52f;

        float FlickerRandom(std::uint32_t value)
        {
            value ^= value >> 16;
            value *= 0x7feb352du;
            value ^= value >> 15;
            value *= 0x846ca68bu;
            value ^= value >> 16;
            return static_cast<float>(value >> 8) / 16777216.0f;
        }

        float FlickerPower(float seconds, std::uint32_t lightIndex)
        {
            const float cycleLength = 8.5f + 0.9f * lightIndex;
            const float clock = seconds + 1.9f * lightIndex;
            const auto cycle = static_cast<std::uint32_t>(clock / cycleLength);
            const float time = std::fmod(clock, cycleLength);
            const std::uint32_t seed = cycle * 128u + lightIndex * 47u + 1u;
            const auto random = [&](std::uint32_t key) { return FlickerRandom(seed + key); };
            const auto pulse = [&](float start, float duration)
            {
                return glm::smoothstep(start, start + 0.025f, time)
                    * (1.0f - glm::smoothstep(start + duration - 0.055f, start + duration, time));
            };

            const float first = 0.35f + 2.0f * random(0);
            const float firstLength = 0.14f + 0.12f * random(1);
            const float second = first + firstLength + 0.36f + 0.62f * random(2);
            const float secondLength = 0.20f + 0.36f * random(3);
            const float third = second + secondLength + 0.7f + 1.3f * random(4);
            const float thirdLength = 0.48f + 1.08f * random(5);
            return pulse(first, firstLength) * (0.42f + 0.45f * random(6))
                + pulse(second, secondLength) * (0.55f + 0.42f * random(7))
                + pulse(third, thirdLength) * (0.63f + 0.34f * random(8));
        }

        constexpr GLsizei CorridorDecalLayers = static_cast<GLsizei>(Level::DecalMaterial::Count);
        struct MaterialSource
        {
            constexpr MaterialSource(const wchar_t* stem, int fallbackRoughness = -1)
                : stem(stem), fallbackRoughness(fallbackRoughness) {}

            const wchar_t* stem;
            int fallbackRoughness;
        };
        struct LevelTextureDesc
        {
            const wchar_t* path;
            const char* uniform;
            GLint wrapMode;
            GLsizei layers;
            std::span<const wchar_t* const> sourceSuffixes;
            std::span<const MaterialSource> sourceMaterials;
            bool premultiplyOpacity = false;
        };
        // 집합 PNG 뒤에 SurfaceKind 재질을 추가하고, 신규 방의 바닥·벽·천장을 이어서 저장한다.
        constexpr MaterialSource AdditionalMaterialSources[] = {
            L"dining-room-table-body", L"dining-room-table-worktop",
            L"exhibition-room-display-pedestal", L"exhibition-room-display-glass",
            L"main-lobby-exit-door-leaf", L"main-lobby-exit-door-frame",
            L"main-lobby-reception-desk-body", L"main-lobby-reception-desk-worktop",
            L"main-lobby-sofa-upholstery", L"main-lobby-low-table", L"main-lobby-column-stone",
            L"main-lobby-ceiling-beam", L"main-lobby-stair-stone", L"main-lobby-railing", L"main-lobby-balcony-floor",
            L"instrumentation-workbench-worktop", L"instrumentation-workbench-frame",
            L"instrumentation-instrument-case", L"instrumentation-instrument-screen", L"instrumentation-instrument-dial",
            L"workshop-workbench-worktop", L"workshop-workbench-frame",
            L"connector-floor", L"connector-wall", L"connector-ceiling",
            { L"ceiling-light-housing", 150 }, { L"ceiling-light-diffuser", 178 },
            L"lever-housing", L"lever-faceplate", L"lever-shaft", L"lever-grip",
            L"lever-hint-note",
            L"exhibition-room-floor", L"exhibition-room-wall", L"exhibition-room-ceiling",
            L"kitchen-floor", L"kitchen-wall", L"kitchen-ceiling",
            L"main-lobby-floor", L"main-lobby-wall", L"main-lobby-ceiling"
        };
        constexpr const wchar_t* ColorSource[] = { L"-color.png" };
        constexpr const wchar_t* NormalSource[] = { L"-normal.png" };
        constexpr const wchar_t* SurfaceSources[] = { L"-ao.png", L"-roughness.png", L"-displacement.png" };
        constexpr MaterialSource AdditionalDecalSources[] = { { L"decal-dried-blood-large", 205 } };
        constexpr const wchar_t* DecalColorSources[] = { L"-color.png", L"-opacity.png" };
        // 새 핏자국은 AO와 거칠기 맵 없이 제공된다.
        constexpr const wchar_t* DecalSurfaceSources[] = { nullptr, nullptr, L"-displacement.png" };
        constexpr GLsizei PackedDecalLayers = CorridorDecalLayers - static_cast<GLsizei>(std::size(AdditionalDecalSources));
        constexpr std::size_t PackedRoomCount = 12;
        constexpr GLsizei DeskWorktopLayer = 4 + 3 * PackedRoomCount;
        constexpr GLsizei AdditionalRoomFirstLayer = DeskWorktopLayer + 2 + Level::FurnitureMaterialCount;
        constexpr GLsizei MaterialLayers = AdditionalRoomFirstLayer + 3 * (Level::TexturedRoomCount - PackedRoomCount);
        constexpr GLsizei PackedMaterialLayers = MaterialLayers - static_cast<GLsizei>(std::size(AdditionalMaterialSources));

        constexpr LevelTextureDesc LevelTextures[] = {
            { L"assets/textures/level-materials-color.png", "uMaterialColor", GL_REPEAT, PackedMaterialLayers, ColorSource, AdditionalMaterialSources },
            { L"assets/textures/level-materials-normal.png", "uMaterialNormal", GL_REPEAT, PackedMaterialLayers, NormalSource, AdditionalMaterialSources },
            { L"assets/textures/level-materials-surface.png", "uMaterialSurface", GL_REPEAT, PackedMaterialLayers, SurfaceSources, AdditionalMaterialSources },
            { L"assets/textures/corridor-decals-color-opacity.png", "uDecalColorOpacity", GL_CLAMP_TO_EDGE, PackedDecalLayers, DecalColorSources, AdditionalDecalSources, true },
            { L"assets/textures/corridor-decals-normal.png", "uDecalNormal", GL_CLAMP_TO_EDGE, PackedDecalLayers, NormalSource, AdditionalDecalSources },
            { L"assets/textures/corridor-decals-surface.png", "uDecalSurface", GL_CLAMP_TO_EDGE, PackedDecalLayers, DecalSurfaceSources, AdditionalDecalSources },
        };

        constexpr GLuint RoomDecalBinding = 0;
        constexpr std::size_t RoomDecalCapacity = 128; // scene.frag의 RoomDecalBlock과 일치한다.
        constexpr std::size_t WallSeamCapacity = 256;
        struct GpuRoomDecal
        {
            glm::vec4 center;
            glm::vec4 shape;
            glm::vec4 settings;
        };
        struct GpuRoomWeather
        {
            glm::ivec4 range;
            glm::vec4 heights;
        };
        struct RoomDecalBlock
        {
            std::array<glm::ivec4, Level::TexturedRoomCount + 1> ranges{};
            std::array<GpuRoomDecal, RoomDecalCapacity> decals{};
            std::array<GpuRoomWeather, Level::LobbyBalconyIndex + 1> weather{};
            std::array<glm::vec4, WallSeamCapacity> wallSeams{};
        };
        static_assert(sizeof(glm::ivec4) == 16 && sizeof(GpuRoomDecal) == 48 && sizeof(GpuRoomWeather) == 32);
        static_assert(sizeof(RoomDecalBlock) <= 16 * 1024); // OpenGL 3.3의 최소 보장 크기

        const Wall ExitDoorRenderParts[] = {
            { .center = glm::vec3(0.0f), .size = glm::vec3(1.0f),
              .kind = SurfaceKind::LobbyExitDoorFrame, .frontKind = SurfaceKind::LobbyExitDoorLeaf,
              .frontNormal = { 0.0f, 0.0f, 1.0f }, .useFrontMaterialOnBack = true }
        };

        // 부품이 겹치는 손잡이와 양극 표시도 레벨 구조물과 같은 방식으로 합친다.
        const Wall BatteryParts[] = {
            { { 0.0f, -0.025f, 0.0f }, { 0.14f, 0.25f, 0.14f }, { 0.12f, 0.55f, 0.47f } },
            { { 0.0f, 0.1125f, 0.0f }, { 0.14f, 0.025f, 0.14f }, { 0.95f, 0.60f, 0.18f } },
            { { 0.0f, 0.1375f, 0.0f }, { 0.06f, 0.025f, 0.06f }, { 0.85f, 0.86f, 0.88f } },
            { { 0.0f, 0.025f, -0.071f }, { 0.066f, 0.014f, 0.004f }, { 0.94f, 0.95f, 0.88f } },
            { { 0.0f, 0.025f, -0.071f }, { 0.014f, 0.066f, 0.004f }, { 0.94f, 0.95f, 0.88f } }
        };
        const Wall HeldLanternParts[] = {
            { { 0.25f, -0.12f, -0.31f }, { 0.08f, 0.06f, 0.22f }, JacketColor },
            { { 0.25f, -0.12f, -0.455f }, { 0.07f, 0.05f, 0.09f }, SkinColor },
            { { 0.25f, -0.12f, -0.48f }, { 0.10f, 0.01f, 0.01f }, { 0.25f, 0.23f, 0.24f } },
            { { 0.20f, -0.15f, -0.48f }, { 0.01f, 0.07f, 0.01f }, { 0.25f, 0.23f, 0.24f } },
            { { 0.30f, -0.15f, -0.48f }, { 0.01f, 0.07f, 0.01f }, { 0.25f, 0.23f, 0.24f } },
            { { 0.25f, -0.18f, -0.48f }, { 0.12f, 0.03f, 0.12f }, { 0.21f, 0.23f, 0.24f } },
            { { 0.25f, -0.33f, -0.48f }, { 0.12f, 0.03f, 0.12f }, { 0.21f, 0.23f, 0.24f } },
            { { 0.25f, -0.255f, -0.48f }, { 0.09f, 0.12f, 0.09f }, { 1.00f, 0.75f, 0.35f } }
        };
        const Wall LeverHousingParts[] = {
            { { 0.0f, 0.0f, 0.08f }, { 0.44f, 0.64f, 0.09f }, { 0.36f, 0.39f, 0.39f }, SurfaceKind::LeverHousing },
            { { 0.0f, 0.0f, 0.03f }, { 0.36f, 0.53f, 0.055f }, { 0.55f, 0.56f, 0.48f },
                SurfaceKind::LeverHousing, SurfaceKind::LeverFaceplate, { 0.0f, 0.0f, -1.0f } },
            { { 0.0f, 0.0f, 0.0f }, { 0.16f, 0.16f, 0.08f }, { 0.23f, 0.26f, 0.26f }, SurfaceKind::LeverHousing }
        };
        const Wall LeverHandleParts[] = {
            { { 0.0f, 0.13f, 0.0f }, { 0.05f, 0.30f, 0.05f }, { 0.59f, 0.60f, 0.58f }, SurfaceKind::LeverShaft },
            { { 0.0f, 0.28f, 0.0f }, { 0.20f, 0.08f, 0.08f }, { 0.76f, 0.32f, 0.17f }, SurfaceKind::LeverGrip }
        };
        const Wall HintNoteParts[] = {
            { .center = glm::vec3(0.0f), .size = NoteSize, .color = Note::PaperColor,
              .frontKind = SurfaceKind::HintNotePaper, .frontNormal = { 0.0f, 1.0f, 0.0f } }
        };

        glm::mat4 LeverHandleTransform(const glm::mat4& base, bool raised)
        {
            // 손잡이의 두 자세 모두 방 안쪽(-Z)을 향한다.
            const float angle = glm::radians(raised ? -30.0f : -145.0f);
            const glm::mat4 pivot = glm::translate(base, { 0.0f, 0.0f, -0.035f });
            return glm::rotate(pivot, angle, { 1.0f, 0.0f, 0.0f });
        }

#if defined(_DEBUG)
        constexpr glm::vec3 DebugCollisionColor{ 0.24f, 0.94f, 0.49f };
        constexpr glm::vec3 DebugSurfaceColor{ 0.43f, 0.63f, 0.86f };
        constexpr glm::vec3 DebugHiddenColliderColor{ 1.0f, 0.49f, 0.16f };
        constexpr glm::vec3 DebugPlayerColor{ 0.18f, 0.95f, 1.0f };
        constexpr glm::vec3 DebugMonsterColor{ 1.0f, 0.28f, 0.25f };
        constexpr glm::vec3 DebugPropColor{ 1.0f, 0.86f, 0.25f };

        void AppendDebugBox(const glm::vec3& center, const glm::vec3& size, const glm::vec3& color,
            std::vector<GLfloat>& vertices, std::vector<GLuint>& indices)
        {
            constexpr GLuint edges[] = { 0, 1, 1, 3, 3, 2, 2, 0, 4, 5, 5, 7, 7, 6, 6, 4, 0, 4, 1, 5, 2, 6, 3, 7 };
            const auto base = static_cast<GLuint>(vertices.size() / Mesh::VertexFloatCount);
            for (unsigned i = 0; i < 8; ++i)
            {
                const glm::vec3 corner{
                    (i & 1) ? 0.5f : -0.5f,
                    (i & 2) ? 0.5f : -0.5f,
                    (i & 4) ? 0.5f : -0.5f
                };
                const glm::vec3 point = center + corner * size;
                vertices.insert(vertices.end(), { point.x, point.y, point.z, color.r, color.g, color.b,
                    0.0f, 1.0f, 0.0f, 0.0f, -1.0f, -1.0f });
            }
            for (const auto edge : edges)
                indices.push_back(base + edge);
        }

        glm::mat4 DebugBoxTransform(const glm::vec3& center, const glm::vec3& size)
        {
            return glm::scale(glm::translate(glm::mat4(1.0f), center), size);
        }

        glm::mat4 DebugPartsBounds(std::span<const Wall> parts)
        {
            glm::vec3 min = parts.front().center - parts.front().size * 0.5f;
            glm::vec3 max = parts.front().center + parts.front().size * 0.5f;
            for (const auto& part : parts.subspan(1))
            {
                min = glm::min(min, part.center - part.size * 0.5f);
                max = glm::max(max, part.center + part.size * 0.5f);
            }
            return DebugBoxTransform((min + max) * 0.5f, max - min);
        }
#endif

        bool UploadBoxSurface(Mesh& mesh, std::span<const Wall> boxes)
        {
            std::vector<GLfloat> vertices;
            std::vector<GLuint> indices;
            BuildBoxSurface(boxes, vertices, indices);
            if (indices.empty())
                return false;

            mesh.Upload(vertices, indices);
            return mesh.IsValid();
        }

        bool UploadAdditionalMaterialLayers(const LevelTextureDesc& desc, int width, int height, int maxTextureSize)
        {
            for (std::size_t i = 0; i < desc.sourceMaterials.size(); ++i)
            {
                const auto& material = desc.sourceMaterials[i];
                PngImage layer;
                for (std::size_t channel = 0; channel < desc.sourceSuffixes.size(); ++channel)
                {
                    const wchar_t* suffix = desc.sourceSuffixes[channel];
                    if (channel == 0 && suffix == nullptr)
                    {
                        // AO 맵이 없으면 추가 차폐를 적용하지 않는다.
                        layer.pixels.resize(static_cast<std::size_t>(width) * height * 4, 255);
                        continue;
                    }
                    if (channel == 1 && !desc.premultiplyOpacity && material.fallbackRoughness >= 0)
                    {
                        for (std::size_t pixel = 0; pixel < layer.pixels.size(); pixel += 4)
                            layer.pixels[pixel + 1] = static_cast<unsigned char>(material.fallbackRoughness);
                        continue;
                    }

                    const std::wstring path = std::wstring(L"assets/textures/") + material.stem + suffix;
                    auto source = DecodePng(path.c_str(), maxTextureSize, width, height);
                    if (source.pixels.empty())
                    {
                        std::wcerr << L"Cannot load material map: " << path << L'\n';
                        return false;
                    }
                    if (channel == 0)
                    {
                        layer = std::move(source);
                        continue;
                    }

                    if (desc.premultiplyOpacity)
                    {
                        for (std::size_t pixel = 0; pixel < layer.pixels.size(); pixel += 4)
                        {
                            const unsigned char alpha = source.pixels[pixel];
                            for (std::size_t component = 0; component < 3; ++component)
                                layer.pixels[pixel + component] = static_cast<unsigned char>((layer.pixels[pixel + component] * alpha + 127) / 255);
                            layer.pixels[pixel + 3] = alpha;
                        }
                    }
                    else
                    {
                        // 표면 맵은 R=AO, G=거칠기, B=높이, A=금속성의 형식을 사용한다.
                        for (std::size_t pixel = 0; pixel < layer.pixels.size(); pixel += 4)
                        {
                            layer.pixels[pixel + channel] = source.pixels[pixel];
                            layer.pixels[pixel + 3] = 0;
                        }
                    }
                }

                const GLint layerIndex = desc.layers + static_cast<GLint>(i);
                glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, layerIndex, width, height, 1,
                    GL_RGBA, GL_UNSIGNED_BYTE, layer.pixels.data());
            }
            return true;
        }

        GLuint LoadLevelTexture(const LevelTextureDesc& desc, float anisotropy)
        {
            GLint maxTextureSize = 0;
            glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTextureSize);
            const auto image = DecodePng(desc.path, maxTextureSize * desc.layers);
            if (image.pixels.empty() || image.width > maxTextureSize || image.height % desc.layers != 0
                || image.height / desc.layers > maxTextureSize)
            {
                std::wcerr << L"Cannot load level texture: " << desc.path << L'\n';
                return 0;
            }

            GLuint texture = 0;
            glGenTextures(1, &texture);
            if (!texture)
                return 0;

            constexpr GLenum target = GL_TEXTURE_2D_ARRAY;
            glBindTexture(target, texture);
            glTexParameteri(target, GL_TEXTURE_WRAP_S, desc.wrapMode);
            glTexParameteri(target, GL_TEXTURE_WRAP_T, desc.wrapMode);
            glTexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(target, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            if (anisotropy > 1.0f)
                glTexParameterf(target, GL_TEXTURE_MAX_ANISOTROPY, anisotropy);

            // 세로로 쌓인 PNG의 각 조각을 독립 레이어로 올려 밉맵 경계를 분리한다.
            const int layerHeight = image.height / desc.layers;
            const GLsizei totalLayers = desc.layers + static_cast<GLsizei>(desc.sourceMaterials.size());
            glTexImage3D(target, 0, GL_RGBA8, image.width, layerHeight, totalLayers, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glTexSubImage3D(target, 0, 0, 0, 0, image.width, layerHeight, desc.layers, GL_RGBA, GL_UNSIGNED_BYTE, image.pixels.data());
            if (!UploadAdditionalMaterialLayers(desc, image.width, layerHeight, maxTextureSize))
            {
                glBindTexture(target, 0);
                glDeleteTextures(1, &texture);
                return 0;
            }
            glGenerateMipmap(target);
            glBindTexture(target, 0);
            return texture;
        }
    }

    bool Renderer::Initialize(int width, int height)
    {
        SetViewport(width, height);
        glDepthFunc(GL_LESS);
        glClearDepth(1.0);
        if (!m_sceneShader.LoadFromFiles("shaders/scene.vert", "shaders/scene.frag")
            || !m_sceneShader.BindUniformBlock("RoomDecalBlock", RoomDecalBinding))
            return false;

        float maxAnisotropy = 1.0f;
        if (GLEW_VERSION_4_6 || GLEW_ARB_texture_filter_anisotropic || GLEW_EXT_texture_filter_anisotropic)
            glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY, &maxAnisotropy);
        const float levelAnisotropy = std::min(8.0f, maxAnisotropy);

        static_assert(std::tuple_size_v<decltype(m_levelTextures)> == std::size(LevelTextures));
        m_sceneShader.Use();
        for (std::size_t i = 0; i < m_levelTextures.size(); ++i)
        {
            const auto& texture = LevelTextures[i];
            m_levelTextures[i] = LoadLevelTexture(texture, levelAnisotropy);
            if (!m_levelTextures[i])
                return false;

            m_sceneShader.SetInt(texture.uniform, static_cast<int>(i + 1));
        }

        return m_cube.CreateCube(1.0f, 1.0f, 1.0f)
            && UploadBoxSurface(m_exitDoorMesh, ExitDoorRenderParts)
            && UploadBoxSurface(m_batteryMesh, BatteryParts)
            && UploadBoxSurface(m_heldLanternMesh, HeldLanternParts)
            && UploadBoxSurface(m_leverHousingMesh, LeverHousingParts)
            && UploadBoxSurface(m_leverHandleMesh, LeverHandleParts)
            && UploadBoxSurface(m_noteMesh, HintNoteParts);
    }

    void Renderer::Shutdown()
    {
        glDeleteBuffers(1, &m_roomDecalBuffer);
        m_roomDecalBuffer = 0;
        glDeleteTextures(static_cast<GLsizei>(m_levelTextures.size()), m_levelTextures.data());
        m_levelTextures.fill(0);
        m_levelMesh.Destroy();
        m_exitDoorMesh.Destroy();
        m_batteryMesh.Destroy();
        m_leverHousingMesh.Destroy();
        m_leverHandleMesh.Destroy();
        m_noteMesh.Destroy();
        m_heldLanternMesh.Destroy();
#if defined(_DEBUG)
        m_debugLevelHitboxes.Destroy();
        m_debugUnitHitbox.Destroy();
#endif
        m_cube.Destroy();
        m_sceneShader.Destroy();
    }

    void Renderer::SetViewport(int width, int height)
    {
        m_width  = width;
        m_height = height;
        glViewport(0, 0, width, height);
    }

    void Renderer::BeginScene(const Camera& camera, const Lantern& lantern, const glm::vec3& lanternDirection)
    {
        const auto light = lantern.Light();
        BeginScene(camera, lanternDirection, { 1.0f, 0.92f, 0.78f }, light.range, light.intensity);
    }

    void Renderer::BeginScene(const Camera& camera, const glm::vec3& lightDirection,
        const glm::vec3& lightColor, float lightRange, float lightIntensity)
    {
        BeginScene(camera);

        m_sceneUnlit = false;
        m_sceneShader.SetInt("uUnlit", 0);
        m_sceneShader.SetInt("uLightOn", lightIntensity > 0.0f ? 1 : 0);
        m_sceneShader.SetVec3("uLightPos", camera.Position());
        m_sceneShader.SetVec3("uLightDir", lightDirection);
        m_sceneShader.SetVec3("uLightColor", lightColor);
        m_sceneShader.SetVec3("uEyePos", camera.Position());
        m_sceneShader.SetFloat("uLightRange", lightRange);
        m_sceneShader.SetFloat("uLightIntensity", lightIntensity);
        m_sceneShader.SetFloat("uBeamOuterCos", Lantern::BeamOuterCos);
        m_sceneShader.SetFloat("uBeamInnerCos", Lantern::BeamInnerCos);
    }

    void Renderer::BeginScene(const Camera& camera)
    {
        m_sceneUnlit = true;
        glEnable(GL_DEPTH_TEST);
        m_sceneShader.Use();

        const float aspect = static_cast<float>(m_width) / static_cast<float>(m_height);
        m_sceneShader.SetMat4("view", camera.ViewMatrix());
        m_sceneShader.SetMat4("projection", camera.ProjectionMatrix(aspect));
        m_sceneShader.SetInt("uUnlit", 1);
        m_sceneShader.SetInt("uFlickerLightsOn", 0);
    }

    void Renderer::SetFlickeringLightTime(float elapsedSeconds) const
    {
        bool anyLightOn = false;
        for (std::uint32_t i = 0; i < std::size(FlickerLightPower); ++i)
        {
            const float power = FlickerPower(elapsedSeconds, i);
            m_sceneShader.SetFloat(FlickerLightPower[i], power);
            anyLightOn |= power > 0.0f;
        }
        m_sceneShader.SetInt("uFlickerLightsOn", anyLightOn ? 1 : 0);
    }

    void Renderer::DrawMesh(const Mesh& mesh, const glm::mat4& model, const glm::vec3& color)
    {
        m_sceneShader.SetMat4("model", model);
        m_sceneShader.SetVec3("uObjectColor", color);
        mesh.Draw();
    }

    bool Renderer::PrepareLevel(const Level& level)
    {
        std::vector<Wall> boxes;
        boxes.reserve(level.Walls().size() + level.Fixtures().size() + level.Surfaces().size());
        boxes.insert(boxes.end(), level.Walls().begin(), level.Walls().end());
        boxes.insert(boxes.end(), level.Fixtures().begin(), level.Fixtures().end());
        boxes.insert(boxes.end(), level.Surfaces().begin(), level.Surfaces().end());

        if (!UploadBoxSurface(m_levelMesh, boxes))
            return false;
#if defined(_DEBUG)
        PrepareDebugHitboxes(level);
#endif

        m_sceneShader.Use();
        m_sceneShader.SetFloat("uCorridorWallInset", Level::WallThickness * 0.5f);
        m_sceneShader.SetInt("uFirstFurnitureKind", static_cast<int>(SurfaceKind::RecordsDeskWorktop));
        m_sceneShader.SetInt("uFurnitureMaterialCount", static_cast<int>(Level::FurnitureMaterialCount));
        m_sceneShader.SetInt("uKitchenCounterFrontKind", static_cast<int>(SurfaceKind::KitchenCounterFront));
        m_sceneShader.SetInt("uConnectorFloorKind", static_cast<int>(SurfaceKind::ConnectorFloor));
        m_sceneShader.SetInt("uLobbyBalconyFloorKind", static_cast<int>(SurfaceKind::LobbyBalconyFloor));
        m_sceneShader.SetInt("uFirstLeverMaterialKind", static_cast<int>(SurfaceKind::LeverHousing));
        m_sceneShader.SetInt("uFirstCeilingLightKind", static_cast<int>(SurfaceKind::MainCorridorDiffuser));
        m_sceneShader.SetInt("uCeilingFixtureDiffuserKind", static_cast<int>(SurfaceKind::CeilingFixtureDiffuser));
        m_sceneShader.SetFloat("uDeskWorktopLayer", static_cast<float>(DeskWorktopLayer));
        constexpr SurfaceKind largeSurfaceKinds[] = { SurfaceKind::RecordsDeskWorktop, SurfaceKind::ResearchWorkbenchWorktop,
            SurfaceKind::PrepWorkbenchWorktop, SurfaceKind::ComputingDeskWorktop, SurfaceKind::OpticsWorkbenchWorktop,
            SurfaceKind::KitchenCounterWorktop, SurfaceKind::DiningTableWorktop, SurfaceKind::LobbyReceptionDeskWorktop,
            SurfaceKind::LobbyStairStone, SurfaceKind::LobbyBalconyFloor, SurfaceKind::InstrumentationWorkbenchWorktop,
            SurfaceKind::WorkshopWorkbenchWorktop };
        for (std::size_t i = 0; i < std::size(largeSurfaceKinds); ++i)
        {
            const std::string uniform = "uLargeSurfaceKinds[" + std::to_string(i) + "]";
            m_sceneShader.SetInt(uniform.c_str(), static_cast<int>(largeSurfaceKinds[i]));
        }
        const auto corridors = Level::ResearchCorridorBounds();
        for (std::size_t i = 0; i < corridors.size(); ++i)
        {
            const std::string uniform = "uResearchCorridors[" + std::to_string(i) + "]";
            m_sceneShader.SetVec3((uniform + ".minCorner").c_str(), corridors[i].min);
            m_sceneShader.SetVec3((uniform + ".maxCorner").c_str(), corridors[i].max);
        }

        const auto& lights = level.CeilingLights();
        for (std::size_t i = 0; i < lights.size(); ++i)
        {
            const auto& light = lights[i];
            const std::string uniform = "uCeilingLights[" + std::to_string(i) + "]";
            m_sceneShader.SetVec3((uniform + ".position").c_str(), light.position);
            m_sceneShader.SetVec3((uniform + ".bounds.minCorner").c_str(), light.bounds.min);
            m_sceneShader.SetVec3((uniform + ".bounds.maxCorner").c_str(), light.bounds.max);
            m_sceneShader.SetVec3((uniform + ".extension.minCorner").c_str(), light.extension.min);
            m_sceneShader.SetVec3((uniform + ".extension.maxCorner").c_str(), light.extension.max);
        }
        m_sceneShader.SetInt("uStartRoomLightIndex", static_cast<int>(Level::StartRoomLightIndex));
        const auto startRoomPowerUniform = "uCeilingLightPower[" + std::to_string(Level::StartRoomLightIndex) + "]";
        m_sceneShader.SetFloat(startRoomPowerUniform.c_str(), StartRoomLightPower);

        const auto rooms = Level::TexturedRoomBounds();
        for (std::size_t i = 0; i < rooms.size(); ++i)
        {
            const std::string uniform = "uTexturedRooms[" + std::to_string(i) + "]";
            const auto floorLayer = i < PackedRoomCount ? 4 + 3 * i : AdditionalRoomFirstLayer + 3 * (i - PackedRoomCount);
            m_sceneShader.SetVec3((uniform + ".bounds.minCorner").c_str(), rooms[i].min);
            m_sceneShader.SetVec3((uniform + ".bounds.maxCorner").c_str(), rooms[i].max);
            m_sceneShader.SetFloat((uniform + ".floorLayer").c_str(), static_cast<float>(floorLayer));
        }

        const auto uploadHorizontalDecals = [&](const auto& decals, const std::string& rectUniform, const std::string& transformUniform)
        {
            for (std::size_t i = 0; i < decals.size(); ++i)
            {
                const auto& decal = decals[i];
                const auto suffix = "[" + std::to_string(i) + "]";
                const float angle = glm::radians(decal.rotationDegrees);
                m_sceneShader.SetVec4((rectUniform + suffix).c_str(), { decal.center, decal.size });
                m_sceneShader.SetVec4((transformUniform + suffix).c_str(),
                    { std::cos(angle), std::sin(angle), decal.opacity, static_cast<float>(decal.material) });
            }
        };
        uploadHorizontalDecals(Level::ResearchFloorDecals(), "uFloorDecalRects", "uFloorDecalTransforms");
        uploadHorizontalDecals(Level::ResearchCeilingDecals(), "uCeilingDecalRects", "uCeilingDecalTransforms");
        uploadHorizontalDecals(Level::StartRoomFloorDecals(), "uStartRoomFloorRects", "uStartRoomFloorTransforms");
        uploadHorizontalDecals(Level::StartRoomCeilingDecals(), "uStartRoomCeilingRects", "uStartRoomCeilingTransforms");

        const auto wallDecals = Level::ResearchWallDecals();
        for (std::size_t i = 0; i < wallDecals.size(); ++i)
        {
            const auto& decal = wallDecals[i];
            const auto suffix = "[" + std::to_string(i) + "]";
            m_sceneShader.SetVec4(("uWallDecalRects" + suffix).c_str(), { decal.center.z, decal.center.y, decal.size });
            m_sceneShader.SetVec3(("uWallDecalSettings" + suffix).c_str(),
                { decal.center.x, decal.opacity, static_cast<float>(decal.material) });
        }
        const auto startRoomWallDecals = Level::StartRoomWallDecals();
        for (std::size_t i = 0; i < startRoomWallDecals.size(); ++i)
        {
            const auto& decal = startRoomWallDecals[i];
            const auto suffix = "[" + std::to_string(i) + "]";
            m_sceneShader.SetVec3(("uStartRoomWallCenters" + suffix).c_str(), decal.center);
            m_sceneShader.SetVec4(("uStartRoomWallSettings" + suffix).c_str(),
                { decal.size, decal.opacity, static_cast<float>(decal.material) });
        }
        return UploadRoomDecals(level);
    }

    bool Renderer::UploadRoomDecals(const Level& level)
    {
        const auto rooms = Level::RoomSurfaceDecals();
        RoomDecalBlock block;
        std::size_t next = 0;
        for (std::size_t i = 0; i < rooms.size(); ++i)
        {
            const auto& room = rooms[i];
            if (next + room.floor.size() + room.ceiling.size() + room.walls.size() > block.decals.size())
            {
                std::cerr << "Room decal buffer capacity exceeded.\n";
                return false;
            }

            const std::vector<Level::RoomDecal>* surfaces[] = { &room.floor, &room.ceiling, &room.walls };
            auto& range = block.ranges[i];
            for (int face = 0; face < 3; ++face)
            {
                range[face] = static_cast<int>(next);
                for (const auto& decal : *surfaces[face])
                {
                    const float angle = glm::radians(decal.rotationDegrees);
                    block.decals[next++] = { { decal.center, 0.0f }, { decal.size, std::cos(angle), std::sin(angle) },
                        { decal.opacity, static_cast<float>(decal.material), decal.wallNormal } };
                }
            }
            range.w = static_cast<int>(next);
        }

        std::size_t nextSeam = 0;
        const auto& roomSeams = level.WallSeams();
        for (std::size_t i = 0; i < roomSeams.size(); ++i)
        {
            const auto& seams = roomSeams[i];
            const std::size_t ceilingStart = nextSeam + seams.floor.size();
            const std::size_t end = ceilingStart + seams.ceiling.size();
            if (end > block.wallSeams.size())
            {
                std::cerr << "Room wall seam buffer capacity exceeded.\n";
                return false;
            }

            block.weather[i] = { { nextSeam, ceilingStart, end, 0 }, { seams.heights, 0.0f, 0.0f } };
            std::copy(seams.floor.begin(), seams.floor.end(), block.wallSeams.begin() + nextSeam);
            std::copy(seams.ceiling.begin(), seams.ceiling.end(), block.wallSeams.begin() + ceilingStart);
            nextSeam = end;
        }

        if (!m_roomDecalBuffer)
            glGenBuffers(1, &m_roomDecalBuffer);
        if (!m_roomDecalBuffer)
            return false;

        glBindBuffer(GL_UNIFORM_BUFFER, m_roomDecalBuffer);
        glBufferData(GL_UNIFORM_BUFFER, sizeof(block), &block, GL_STATIC_DRAW);
        glBindBufferBase(GL_UNIFORM_BUFFER, RoomDecalBinding, m_roomDecalBuffer);
        glBindBuffer(GL_UNIFORM_BUFFER, 0);
        return true;
    }

    void Renderer::BindLevelTextures() const
    {
        for (std::size_t i = 0; i < m_levelTextures.size(); ++i)
        {
            glActiveTexture(GL_TEXTURE1 + static_cast<GLenum>(i));
            glBindTexture(GL_TEXTURE_2D_ARRAY, m_levelTextures[i]);
        }
        glActiveTexture(GL_TEXTURE0);
    }

    void Renderer::DrawLevel(bool useLevelTextures, const Level* level)
    {
        if (useLevelTextures)
        {
            BindLevelTextures();
            m_sceneShader.SetInt("uUseLevelTextures", 1);
        }

        DrawMesh(m_levelMesh, glm::mat4(1.0f), glm::vec3(1.0f));
        if (level)
            DrawExitDoor(*level);
        if (useLevelTextures)
            m_sceneShader.SetInt("uUseLevelTextures", 0);
    }

    void Renderer::DrawExitDoor(const Level& level)
    {
        const auto panels = level.ExitDoorPanels();
        for (std::size_t i = 0; i < panels.size(); ++i)
        {
            const auto& panel = panels[i];
            auto model = glm::translate(glm::mat4(1.0f), panel.center);
            auto localSize = panel.size;
            if (level.IsExitOpen())
            {
                // 열린 문은 정면 재질과 함께 회전하고, 월드 크기는 충돌 박스와 일치한다.
                const float angle = i == 0 ? glm::half_pi<float>() : -glm::half_pi<float>();
                model = glm::rotate(model, angle, { 0.0f, 1.0f, 0.0f });
                localSize = { panel.size.z, panel.size.y, panel.size.x };
            }
            DrawMesh(m_exitDoorMesh, glm::scale(model, localSize), panel.color);
        }
    }

    void Renderer::DrawBatteryPickup(const BatteryPickup& battery)
    {
        if (!battery.available)
            return;

        DrawMesh(m_batteryMesh, glm::translate(glm::mat4(1.0f), battery.position), glm::vec3(1.0f));
    }

    void Renderer::DrawLever(const Lever& lever, bool useLevelTextures)
    {
        if (useLevelTextures)
        {
            BindLevelTextures();
            m_sceneShader.SetInt("uUseLevelTextures", 1);
        }

        const glm::mat4 base = glm::translate(glm::mat4(1.0f), lever.position);
        DrawMesh(m_leverHousingMesh, base, glm::vec3(1.0f));
        DrawMesh(m_leverHandleMesh, LeverHandleTransform(base, lever.raised), glm::vec3(1.0f));
        if (useLevelTextures)
            m_sceneShader.SetInt("uUseLevelTextures", 0);

        const glm::mat4 indicator = glm::scale(glm::translate(base, { 0.125f, 0.185f, 0.0f }), { 0.07f, 0.07f, 0.04f });
        const glm::vec3 color = lever.raised ? glm::vec3(0.30f, 0.70f, 0.52f) : glm::vec3(0.76f, 0.39f, 0.20f);
        DrawMesh(m_cube, indicator, color);
    }

    void Renderer::DrawNote(const Note& note, bool useLevelTextures)
    {
        if (useLevelTextures)
        {
            BindLevelTextures();
            m_sceneShader.SetInt("uUseLevelTextures", 1);
        }

        DrawMesh(m_noteMesh, glm::translate(glm::mat4(1.0f), note.position), glm::vec3(1.0f));
        if (useLevelTextures)
            m_sceneShader.SetInt("uUseLevelTextures", 0);
    }

    void Renderer::DrawMonster(const Monster& monster)
    {
        const glm::vec3 halfSize = Monster::BodyHalfSize;
        const glm::mat4 model = glm::scale(glm::translate(glm::mat4(1.0f), monster.BodyCenter()), 2.0f * halfSize);
        m_sceneShader.SetFloat("uMinLightStrength", Monster::VisibleLightThreshold);
        DrawMesh(m_cube, model, { 0.85f, 0.27f, 0.21f });
        m_sceneShader.SetFloat("uMinLightStrength", 0.0f);
    }

    void Renderer::DrawPlayerBody(const Player& player, const Lantern& lantern)
    {
        const float intensity = m_sceneUnlit ? 1.0f : lantern.Light().intensity;
        if (intensity <= 0.0f)
            return;

        const glm::vec3 right = player.ViewCamera().Right();
        const glm::vec3 up{ 0.0f, 1.0f, 0.0f };
        const glm::mat4 bodyTransform{
            glm::vec4(right, 0.0f),
            glm::vec4(up, 0.0f),
            glm::vec4(glm::cross(right, up), 0.0f),
            glm::vec4(player.FeetPosition(), 1.0f)
        };

        // 가까운 옷과 신발에 랜턴 빛이 은은하게 퍼지는 효과를 색으로 표현한다.
        m_sceneShader.SetInt("uUnlit", 1);
        const glm::vec3 spill = m_sceneUnlit
            ? glm::vec3(1.0f)
            : glm::vec3(0.85f, 0.76f, 0.64f) * intensity;
        const auto drawPart = [&](const glm::vec3& center, const glm::vec3& size, const glm::vec3& color)
            {
                const glm::mat4 model = glm::scale(glm::translate(bodyTransform, center), size);
                DrawMesh(m_cube, model, color * spill);
            };

        const glm::vec3 trousers{ 0.30f, 0.37f, 0.41f };
        const glm::vec3 boots{ 0.29f, 0.25f, 0.22f };

        // 카메라보다 몸통을 살짝 뒤에 두어 고개를 숙였을 때 발끝이 보이게 한다.
        drawPart({ 0.0f, 1.20f, 0.135f }, { 0.45f, 0.50f, 0.16f }, JacketColor);
        drawPart({ -0.26f, 1.30f, 0.105f }, { 0.08f, 0.30f, 0.06f }, JacketColor);
        drawPart({ -0.26f, 1.115f, 0.105f }, { 0.07f, 0.09f, 0.05f }, SkinColor);
        drawPart({ 0.0f, 0.88f, 0.135f }, { 0.45f, 0.16f, 0.16f }, trousers);
        for (float x : { -0.11f, 0.11f })
        {
            drawPart({ x, 0.68f, 0.127f }, { 0.17f, 0.32f, 0.16f }, trousers);
            drawPart({ x, 0.29f, 0.125f }, { 0.14f, 0.49f, 0.17f }, trousers * 0.88f);
            drawPart({ x, 0.075f, 0.02f }, { 0.16f, 0.15f, 0.27f }, boots);
        }
        m_sceneShader.SetInt("uUnlit", m_sceneUnlit ? 1 : 0);
    }

#if defined(_DEBUG)
    void Renderer::PrepareDebugHitboxes(const Level& level)
    {
        std::vector<GLfloat> vertices;
        std::vector<GLuint> indices;
        const auto append = [&](const std::vector<Wall>& boxes, const glm::vec3& color)
        {
            for (const auto& box : boxes)
                AppendDebugBox(box.center, box.size, color, vertices, indices);
        };
        append(level.Surfaces(), DebugSurfaceColor);
        append(level.Walls(), DebugCollisionColor);
        append(level.Fixtures(), DebugCollisionColor);
        append(level.CollisionOnlyBoxes(), DebugHiddenColliderColor);
        m_debugLevelHitboxes.Upload(vertices, indices);

        if (!m_debugUnitHitbox.IsValid())
        {
            vertices.clear();
            indices.clear();
            AppendDebugBox(glm::vec3(0.0f), glm::vec3(1.0f), glm::vec3(1.0f), vertices, indices);
            m_debugUnitHitbox.Upload(vertices, indices);
        }
    }

    void Renderer::DrawDebugBox(const glm::mat4& transform, const glm::vec3& color)
    {
        m_sceneShader.SetMat4("model", transform);
        m_sceneShader.SetVec3("uObjectColor", color);
        m_debugUnitHitbox.Draw(GL_LINES);
    }

    void Renderer::DrawDebugHitboxes(const Game& game)
    {
        m_sceneShader.SetInt("uUnlit", 1);
        glDepthMask(GL_FALSE);
        glDepthFunc(GL_LEQUAL);
        // 충돌 박스 선과 실제 표면의 깊이가 겹칠 때 생기는 깜빡임을 줄인다.
        glDepthRange(0.0, 0.99999);

        m_sceneShader.SetMat4("model", glm::mat4(1.0f));
        m_sceneShader.SetVec3("uObjectColor", glm::vec3(1.0f));
        m_debugLevelHitboxes.Draw(GL_LINES);
        for (const auto& panel : game.Level().ExitDoorPanels())
            DrawDebugBox(DebugBoxTransform(panel.center, panel.size), DebugCollisionColor);

        DrawDebugBox(DebugBoxTransform(game.Player().BodyCenter(), 2.0f * Player::BodyHalfSize), DebugPlayerColor);
        DrawDebugBox(DebugBoxTransform(game.Monster().BodyCenter(), 2.0f * Monster::BodyHalfSize), DebugMonsterColor);

        static const glm::mat4 batteryBounds = DebugPartsBounds(BatteryParts);
        for (const auto& battery : game.Batteries())
            if (battery.available)
                DrawDebugBox(glm::translate(glm::mat4(1.0f), battery.position) * batteryBounds, DebugPropColor);

        static const glm::mat4 leverHousingBounds = DebugPartsBounds(LeverHousingParts);
        static const glm::mat4 leverHandleBounds = DebugPartsBounds(LeverHandleParts);
        for (const auto& lever : game.Levers())
        {
            const auto base = glm::translate(glm::mat4(1.0f), lever.position);
            DrawDebugBox(base * leverHousingBounds, DebugPropColor);
            DrawDebugBox(LeverHandleTransform(base, lever.raised) * leverHandleBounds, DebugPropColor);
        }
        for (const auto& note : game.Notes())
            DrawDebugBox(DebugBoxTransform(note.position, NoteSize), DebugPropColor);

        glDepthRange(0.0, 1.0);
        glDepthFunc(GL_LESS);
        glDepthMask(GL_TRUE);
        m_sceneShader.SetInt("uUnlit", m_sceneUnlit ? 1 : 0);
    }
#endif

    void Renderer::DrawHeldLantern(const Lantern& lantern, [[maybe_unused]] bool showHitboxes)
    {
        const float intensity = m_sceneUnlit ? 1.0f : lantern.Light().intensity;
        if (intensity <= 0.0f)
            return;

        // 맵의 깊이만 지운다. 손과 랜턴 부품끼리는 깊이 테스트를 한다.
        glClear(GL_DEPTH_BUFFER_BIT);

        m_sceneShader.SetInt("uUnlit", 1);

        // BeginScene()에서 설정한 투영 행렬은 그래도 사용한다.
        m_sceneShader.SetMat4("view", glm::mat4(1.0f));

        DrawMesh(m_heldLanternMesh, glm::mat4(1.0f), glm::vec3(intensity));
#if defined(_DEBUG)
        if (showHitboxes)
        {
            static const glm::mat4 bounds = DebugPartsBounds(HeldLanternParts);
            glDepthFunc(GL_LEQUAL);
            DrawDebugBox(bounds, DebugPropColor);
            glDepthFunc(GL_LESS);
        }
#endif
    }

    void Renderer::EndScene()
    {
        glDisable(GL_DEPTH_TEST);
    }
}
