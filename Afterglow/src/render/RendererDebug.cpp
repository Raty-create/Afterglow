#include "render/Renderer.h"

#if defined(_DEBUG) || defined(AFTERGLOW_DEMO_CONTROLS)

#include "game/Game.h"
#include "render/RendererGeometry.h"

#include <span>

namespace ag
{
    using namespace renderer_geometry;

    namespace
    {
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
    }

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

        const auto& player = game.Player();
        DrawDebugBox(DebugBoxTransform(player.BodyCenter(), 2.0f * player.CollisionHalfSize()), DebugPlayerColor);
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

    void Renderer::DrawHeldLanternHitbox(const glm::mat4& rightArm)
    {
        static const glm::mat4 bounds = DebugPartsBounds(HeldLanternParts);
        glDepthFunc(GL_LEQUAL);
        DrawDebugBox(rightArm * bounds, DebugPropColor);
        glDepthFunc(GL_LESS);
    }
}

#endif
