#include "render/Renderer.h"

#include "game/Level.h"
#include "render/PngImage.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <span>
#include <string>
#include <utility>

namespace ag
{
    namespace
    {
        constexpr float StartRoomLightPower = 0.52f;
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
            L"battery-body", L"battery-cap", L"battery-terminal",
            L"exhibition-room-floor", L"exhibition-room-wall", L"exhibition-room-ceiling",
            L"kitchen-floor", L"kitchen-wall", L"kitchen-ceiling",
            L"main-lobby-floor", L"main-lobby-wall", L"main-lobby-ceiling",
            L"monster-face", L"monster-torso", L"monster-limb", L"monster-joint"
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
        constexpr GLsizei FirstMonsterMaterialLayer = AdditionalRoomFirstLayer + 3 * (Level::TexturedRoomCount - PackedRoomCount);
        constexpr GLuint RoomDecalBinding = 0;
        constexpr std::size_t RoomDecalCapacity = 128; // scene/inputs.glsl의 RoomDecalBlock과 일치한다.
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

    bool Renderer::LoadLevelMaterials()
    {
        if (!m_sceneShader.BindUniformBlock("RoomDecalBlock", RoomDecalBinding))
            return false;

        constexpr GLsizei MaterialLayers = FirstMonsterMaterialLayer + static_cast<GLsizei>(MonsterMaterial::Count);
        constexpr GLsizei PackedMaterialLayers = MaterialLayers - static_cast<GLsizei>(std::size(AdditionalMaterialSources));

        constexpr LevelTextureDesc LevelTextures[] = {
            { L"assets/textures/level-materials-color.png", "uMaterialColor", GL_REPEAT, PackedMaterialLayers, ColorSource, AdditionalMaterialSources },
            { L"assets/textures/level-materials-normal.png", "uMaterialNormal", GL_REPEAT, PackedMaterialLayers, NormalSource, AdditionalMaterialSources },
            { L"assets/textures/level-materials-surface.png", "uMaterialSurface", GL_REPEAT, PackedMaterialLayers, SurfaceSources, AdditionalMaterialSources },
            { L"assets/textures/corridor-decals-color-opacity.png", "uDecalColorOpacity", GL_CLAMP_TO_EDGE, PackedDecalLayers, DecalColorSources, AdditionalDecalSources, true },
            { L"assets/textures/corridor-decals-normal.png", "uDecalNormal", GL_CLAMP_TO_EDGE, PackedDecalLayers, NormalSource, AdditionalDecalSources },
            { L"assets/textures/corridor-decals-surface.png", "uDecalSurface", GL_CLAMP_TO_EDGE, PackedDecalLayers, DecalSurfaceSources, AdditionalDecalSources },
        };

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
        m_sceneShader.SetInt("uFirstMonsterMaterialLayer", FirstMonsterMaterialLayer);

        return true;
    }

    GLint Renderer::MonsterMaterialLayer(MonsterMaterial material)
    {
        return FirstMonsterMaterialLayer + static_cast<GLint>(material);
    }

    bool Renderer::PrepareLevelMaterials(const Level& level)
    {
        m_sceneShader.Use();
        m_sceneShader.SetFloat("uCorridorWallInset", Level::WallThickness * 0.5f);
        m_sceneShader.SetInt("uFirstFurnitureKind", static_cast<int>(SurfaceKind::RecordsDeskWorktop));
        m_sceneShader.SetInt("uFurnitureMaterialCount", static_cast<int>(Level::FurnitureMaterialCount));
        m_sceneShader.SetInt("uKitchenCounterFrontKind", static_cast<int>(SurfaceKind::KitchenCounterFront));
        m_sceneShader.SetInt("uConnectorFloorKind", static_cast<int>(SurfaceKind::ConnectorFloor));
        m_sceneShader.SetInt("uLobbyBalconyFloorKind", static_cast<int>(SurfaceKind::LobbyBalconyFloor));
        m_sceneShader.SetInt("uFirstLeverMaterialKind", static_cast<int>(SurfaceKind::LeverHousing));
        m_sceneShader.SetInt("uFirstBatteryMaterialKind", static_cast<int>(SurfaceKind::BatteryBody));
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
}
