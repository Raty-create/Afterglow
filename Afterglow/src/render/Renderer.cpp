#include "render/Renderer.h"

#include "game/BatteryPickup.h"
#include "render/BoxSurface.h"
#include "render/Camera.h"
#include "render/Mesh.h"
#include "render/ObjModel.h"
#include "render/RendererGeometry.h"
#include "game/Level.h"
#include "game/Lantern.h"
#include "game/Lever.h"
#include "game/Note.h"
#include "game/Monster.h"
#include "game/Player.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string>

namespace ag
{
    using namespace renderer_geometry;

    namespace
    {
        constexpr const char* FlickerLightPower[] = {
            "uCeilingLightPower[0]", "uCeilingLightPower[1]", "uCeilingLightPower[2]", "uCeilingLightPower[3]",
            "uCeilingLightPower[4]", "uCeilingLightPower[5]", "uCeilingLightPower[6]"
        };
        static_assert(std::size(FlickerLightPower) == Level::StartRoomLightIndex);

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

        const Wall ExitDoorRenderParts[] = {
            { .center = glm::vec3(0.0f), .size = glm::vec3(1.0f),
              .kind = SurfaceKind::LobbyExitDoorFrame, .frontKind = SurfaceKind::LobbyExitDoorLeaf,
              .frontNormal = { 0.0f, 0.0f, 1.0f }, .useFrontMaterialOnBack = true }
        };

        const Wall HintNoteParts[] = {
            { .center = glm::vec3(0.0f), .size = NoteSize, .color = Note::PaperColor,
              .frontKind = SurfaceKind::HintNotePaper, .frontNormal = { 0.0f, 1.0f, 0.0f } }
        };

        glm::mat4 PitchAroundJoint(const glm::vec3& joint, float angle)
        {
            const auto atJoint = glm::translate(glm::mat4(1.0f), joint);
            return glm::translate(glm::rotate(atJoint, angle, { 1.0f, 0.0f, 0.0f }), -joint);
        }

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

    }

    bool Renderer::Initialize(int width, int height)
    {
        SetViewport(width, height);
        glDepthFunc(GL_LESS);
        glClearDepth(1.0);
        if (!m_sceneShader.LoadFromFiles("shaders/scene.vert", "shaders/scene.frag")
            || !LoadLevelMaterials())
            return false;

        return m_cube.CreateCube(1.0f, 1.0f, 1.0f)
            && UploadBoxSurface(m_exitDoorMesh, ExitDoorRenderParts)
            && UploadBoxSurface(m_batteryMesh, BatteryParts)
            && UploadBoxSurface(m_heldLanternMesh, HeldLanternParts)
            && UploadBoxSurface(m_leverHousingMesh, LeverHousingParts)
            && UploadBoxSurface(m_leverHandleMesh, LeverHandleParts)
            && UploadBoxSurface(m_noteMesh, HintNoteParts)
            && LoadMonsterModel();
    }

    bool Renderer::LoadMonsterModel()
    {
        const auto parts = LoadObjParts("assets/models/monster.obj");
        if (parts.empty())
            return false;

        struct Limb
        {
            const char* group;
            const char* joint;
            MonsterMotion motion;
        };
        constexpr std::array limbs{
            Limb{ "LeftArm", "LeftShoulderJoint", MonsterMotion::LeftArm },
            Limb{ "RightArm", "RightShoulderJoint", MonsterMotion::RightArm },
            Limb{ "LeftLeg", "LeftHipJoint", MonsterMotion::LeftLeg },
            Limb{ "RightLeg", "RightHipJoint", MonsterMotion::RightLeg }
        };

        const auto centerOf = [](const ObjPartData& data)
        {
            const auto& vertices = data.vertices;
            glm::vec3 low{ vertices[0], vertices[1], vertices[2] };
            glm::vec3 high = low;
            for (std::size_t i = Mesh::VertexFloatCount; i < vertices.size(); i += Mesh::VertexFloatCount)
            {
                const glm::vec3 point{ vertices[i], vertices[i + 1], vertices[i + 2] };
                low = glm::min(low, point);
                high = glm::max(high, point);
            }
            return (low + high) * 0.5f;
        };

        const auto pelvis = parts.find("Pelvis");
        if (pelvis == parts.end())
        {
            std::cerr << "Monster OBJ is missing the Pelvis group\n";
            return false;
        }

        decltype(m_monsterPivots) pivots{};
        pivots[static_cast<std::size_t>(MonsterMotion::UpperBody)] = centerOf(pelvis->second);
        decltype(m_monsterParts) meshes;
        for (const char* fixed : { "Pelvis", "LeftHipJoint", "RightHipJoint" })
            meshes[fixed].motion = MonsterMotion::Fixed;

        for (const auto& limb : limbs)
        {
            const auto mesh = parts.find(limb.group);
            const auto joint = parts.find(limb.joint);
            if (mesh == parts.end() || joint == parts.end())
            {
                std::cerr << "Monster OBJ is missing " << limb.group << " or " << limb.joint << '\n';
                return false;
            }

            pivots[static_cast<std::size_t>(limb.motion)] = centerOf(joint->second);
            auto& part = meshes[limb.group];
            part.motion = limb.motion;
            part.materialLayer = MonsterMaterialLayer(MonsterMaterial::Limb);
            const auto& vertices = mesh->second.vertices;
            for (std::size_t i = 0; i < vertices.size(); i += Mesh::VertexFloatCount)
                part.floorPoints.emplace_back(vertices[i], vertices[i + 1], vertices[i + 2]);
        }

        for (const auto& [name, data] : parts)
        {
            auto& part = meshes[name];
            part.mesh.Upload(data.vertices, data.indices);
            if (!part.mesh.IsValid())
                return false;
            part.color = data.color;
            if (name == "Head")
                part.materialLayer = MonsterMaterialLayer(MonsterMaterial::Face);
            else if (name == "Torso" || name == "Pelvis")
                part.materialLayer = MonsterMaterialLayer(MonsterMaterial::Torso);
            else if (name.ends_with("Joint"))
                part.materialLayer = MonsterMaterialLayer(MonsterMaterial::Joint);
        }
        m_monsterPivots = pivots;
        m_monsterParts.swap(meshes);
        return true;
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
        m_monsterParts.clear();
#if defined(_DEBUG) || defined(AFTERGLOW_DEMO_CONTROLS)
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

    void Renderer::BeginScene(const Camera& camera, const Lantern& lantern, const glm::vec3& lanternDirection,
        std::optional<glm::vec3> lightPosition)
    {
        const auto light = lantern.Light();
        BeginScene(camera, lanternDirection, { 1.0f, 0.92f, 0.78f }, light.range, light.intensity, lightPosition);
    }

    void Renderer::BeginScene(const Camera& camera, const glm::vec3& lightDirection,
        const glm::vec3& lightColor, float lightRange, float lightIntensity,
        std::optional<glm::vec3> lightPosition)
    {
        BeginScene(camera);

        m_sceneUnlit = false;
        m_sceneShader.SetInt("uUnlit", 0);
        m_sceneShader.SetInt("uLightOn", lightIntensity > 0.0f ? 1 : 0);
        m_sceneShader.SetVec3("uLightPos", lightPosition.value_or(camera.Position()));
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

    void Renderer::SetTitleAfterglow(const glm::vec3& position, float power)
    {
        m_sceneShader.SetVec3("uTitleAfterglowPos", position);
        m_sceneShader.SetFloat("uTitleAfterglowPower", power);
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
#if defined(_DEBUG) || defined(AFTERGLOW_DEMO_CONTROLS)
        PrepareDebugHitboxes(level);
#endif

        return PrepareLevelMaterials(level);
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

    void Renderer::DrawBatteryPickup(const BatteryPickup& battery, bool useLevelTextures)
    {
        if (!battery.available)
            return;

        if (useLevelTextures)
        {
            BindLevelTextures();
            m_sceneShader.SetInt("uUseLevelTextures", 1);
        }

        DrawMesh(m_batteryMesh, glm::translate(glm::mat4(1.0f), battery.position), glm::vec3(1.0f));
        if (useLevelTextures)
            m_sceneShader.SetInt("uUseLevelTextures", 0);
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

    void Renderer::DrawMonster(const Monster& monster, bool useLevelTextures)
    {
        const auto& pose = monster.Pose();
        const glm::mat4 identity(1.0f);
        const auto pitch = [&](MonsterMotion motion, const glm::mat4& parent, float angle)
        {
            const auto& pivot = m_monsterPivots[static_cast<std::size_t>(motion)];
            const auto atJoint = glm::translate(parent, pivot);
            return glm::translate(glm::rotate(atJoint, angle, { 1.0f, 0.0f, 0.0f }), -pivot);
        };
        using Motion = MonsterMotion;
        const auto upperBody = pitch(Motion::UpperBody, identity, pose.upperBodyPitch);
        const std::array transforms{
            identity,
            upperBody,
            pitch(Motion::LeftArm, upperBody, pose.armPitch + pose.armSwing),
            pitch(Motion::RightArm, upperBody, pose.armPitch - pose.armSwing),
            pitch(Motion::LeftLeg, identity, -pose.legSwing),
            pitch(Motion::RightLeg, identity, pose.legSwing)
        };
        static_assert(transforms.size() == MonsterMotionCount);

        // 움직이는 손이나 발이 바닥 아래로 내려가면 모델을 그만큼 들어 올린다.
        float lowest = 0.0f;
        for (const auto& [name, part] : m_monsterParts)
        {
            const auto& transform = transforms[static_cast<std::size_t>(part.motion)];
            for (const auto& point : part.floorPoints)
                lowest = std::min(lowest, (transform * glm::vec4(point, 1.0f)).y);
        }
        const glm::vec3 position = monster.Position() - glm::vec3(0.0f, lowest, 0.0f);
        const auto model = glm::rotate(glm::translate(identity, position), pose.yaw, { 0.0f, 1.0f, 0.0f });

        if (useLevelTextures)
            BindLevelTextures();
        for (const auto& [name, part] : m_monsterParts)
        {
            if (useLevelTextures)
                m_sceneShader.SetInt("uMonsterMaterialLayer", part.materialLayer);
            DrawMesh(part.mesh, model * transforms[static_cast<std::size_t>(part.motion)], part.color);
        }
        if (useLevelTextures)
            m_sceneShader.SetInt("uMonsterMaterialLayer", 0);
    }

    void Renderer::DrawPlayerBody(const Player& player, const Lantern& lantern)
    {
        const float intensity = m_sceneUnlit ? 1.0f : lantern.Light().intensity;
        if (intensity <= 0.0f)
            return;

        const glm::vec3 right = player.ViewCamera().Right();
        const glm::vec3 up{ 0.0f, 1.0f, 0.0f };
        const float heightScale = player.CollisionHalfSize().y / Player::BodyHalfSize.y;
        const glm::mat4 bodyTransform{
            glm::vec4(right, 0.0f),
            glm::vec4(up * heightScale, 0.0f),
            glm::vec4(glm::cross(right, up), 0.0f),
            glm::vec4(player.FeetPosition(), 1.0f)
        };

        // 가까운 옷과 신발에 랜턴 빛이 은은하게 퍼지는 효과를 색으로 표현한다.
        m_sceneShader.SetInt("uUnlit", 1);
        const glm::vec3 spill = m_sceneUnlit
            ? glm::vec3(1.0f)
            : glm::vec3(0.85f, 0.76f, 0.64f) * intensity;
        const auto drawPart = [&](const glm::vec3& center, const glm::vec3& size, const glm::vec3& color,
                                  const glm::mat4& pose = glm::mat4(1.0f))
            {
                const glm::mat4 model = glm::scale(glm::translate(bodyTransform * pose, center), size);
                DrawMesh(m_cube, model, color * spill);
            };

        const float swing = player.WalkSwing();
        const glm::vec3 trousers{ 0.30f, 0.37f, 0.41f };
        const glm::vec3 boots{ 0.29f, 0.25f, 0.22f };

        // 카메라보다 몸통을 살짝 뒤에 두어 고개를 숙였을 때 발끝이 보이게 한다.
        drawPart({ 0.0f, 1.20f, 0.135f }, { 0.45f, 0.50f, 0.16f }, JacketColor);
        const auto leftArm = PitchAroundJoint({ -0.26f, 1.43f, 0.105f }, 0.23f * swing);
        drawPart({ -0.26f, 1.30f, 0.105f }, { 0.08f, 0.30f, 0.06f }, JacketColor, leftArm);
        drawPart({ -0.26f, 1.115f, 0.105f }, { 0.07f, 0.09f, 0.05f }, SkinColor, leftArm);
        for (float x : { -0.11f, 0.11f })
        {
            const float angle = (x < 0.0f ? -0.24f : 0.24f) * swing;
            const auto leg = PitchAroundJoint({ x, 0.95f, 0.125f }, angle);
            // 회전해도 다리 윗부분이 몸통에 닿고 부츠 밑창이 바닥 아래로 내려가지 않게 한다.
            drawPart({ x, 0.56f, 0.125f }, { 0.17f, 0.84f, 0.16f }, trousers, leg);
            auto bootCenter = glm::vec3(leg * glm::vec4(x, 0.075f, 0.02f, 1.0f));
            bootCenter.y = std::max(bootCenter.y, 0.075f);
            drawPart(bootCenter, { 0.16f, 0.15f, 0.27f }, boots);
        }
        m_sceneShader.SetInt("uUnlit", m_sceneUnlit ? 1 : 0);
    }

    void Renderer::DrawHeldLantern(const Player& player, const Lantern& lantern, [[maybe_unused]] bool showHitboxes)
    {
        const float intensity = m_sceneUnlit ? 1.0f : lantern.Light().intensity;
        if (intensity <= 0.0f)
            return;

        // 맵의 깊이만 지운다. 손과 랜턴 부품끼리는 깊이 테스트를 한다.
        glClear(GL_DEPTH_BUFFER_BIT);

        m_sceneShader.SetInt("uUnlit", 1);

        // BeginScene()에서 설정한 투영 행렬은 그래도 사용한다.
        m_sceneShader.SetMat4("view", glm::mat4(1.0f));

        const auto rightArm = PitchAroundJoint({ 0.25f, -0.12f, -0.20f }, -0.08f * player.WalkSwing());
        DrawMesh(m_heldLanternMesh, rightArm, glm::vec3(intensity));
#if defined(_DEBUG) || defined(AFTERGLOW_DEMO_CONTROLS)
        if (showHitboxes)
            DrawHeldLanternHitbox(rightArm);
#endif
    }

    void Renderer::EndScene()
    {
        glDisable(GL_DEPTH_TEST);
    }
}
