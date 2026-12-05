#pragma once

#include "game/Lantern.h"

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace ag
{
    class Level;

    enum class BtResult { Success, Failure, Running };

    // 시력이 아니라 빛을 감지한다.
    // 감지 거리는 랜턴 밝기에서 오고, 벽에 가려지면 감지 반경이 줄어든다.
    class Monster
    {
    public:
        static constexpr glm::vec3 BodyHalfSize{ 0.28f, 0.90f, 0.28f };
        static constexpr float VisibleLightThreshold = 0.0225f;

        void Reset(const glm::vec3& spawn);
        void PrepareNavigation(const Level& level);
        bool Update(float dt, const Level& level, const Lantern::LightSettings& light,
            const glm::vec3& playerFeet, const glm::vec3& lanternPosition, const glm::vec3& lanternDirection);
        
        const glm::vec3& Position() const { return m_position; }
        glm::vec3 BodyCenter() const { return m_position + glm::vec3(0.0f, BodyHalfSize.y, 0.0f); }

    private:
        enum class State { Patrolling, Alerted, Chasing, Searching };

        struct NavNode
        {
            glm::vec3 position;
            std::array<int, 4> neighbors{ -1, -1, -1, -1 };
        };

        bool DetectsLantern(const Level& level, const Lantern::LightSettings& light, const glm::vec3& playerFeet,
            const glm::vec3& lanternPosition, const glm::vec3& lanternDirection) const;
        BtResult MoveTo(const glm::vec3& target, float speed, float dt, const Level& level);
        bool CanWalkSegment(const Level& level, const glm::vec3& from, const glm::vec3& to, float sampleSpacing = 0.1f);
        std::vector<glm::vec3> BuildRoute(const Level& level, const glm::vec3& from, const glm::vec3& goal);
        std::vector<glm::vec3> CenterCorridorRoute(const Level& level, const glm::vec3& from,
                                                  const std::vector<glm::vec3>& route);
        BtResult NavigateTo(const glm::vec3& goal, float speed, float dt, const Level& level);
        void ShufflePatrolOrder();

        glm::vec3 m_position{ 0.0f };
        State m_state = State::Patrolling;
        float m_alertSecondsRemaining = 0.0f;
        std::optional<glm::vec3> m_lastSeen;
        float m_searchSeconds = 0.0f;
        bool m_searchArrived = false;

        std::array<int, 6> m_patrolOrder{ 0, 1, 2, 3, 4, 5 };
        std::size_t m_patrolIndex = 0;

        std::vector<NavNode> m_navNodes;
        std::vector<glm::vec3> m_route;
        std::size_t m_routeIndex = 0;
        float m_routeRetrySeconds = 0.0f;
        float m_routeStallSeconds = 0.0f;
        float m_routeBestDistance = 0.0f;
    };
}
