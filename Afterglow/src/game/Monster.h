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

    // 랜턴 빛을 감지하며 행동 트리로 경계, 추적, 수색, 순찰을 선택한다.
    class Monster
    {
    public:
        // 몸체 충돌 크기와 랜턴 빛 감지 임계값
        static constexpr glm::vec3 BodyHalfSize{ 0.28f, 0.90f, 0.28f };
        static constexpr float VisibleLightThreshold = 0.0225f;

        struct RenderPose
        {
            float yaw = 0.0f;
            float upperBodyPitch = 0.0f;
            float armPitch = 0.0f;
            float armSwing = 0.0f;
            float legSwing = 0.0f;
        };

        // 스폰, 이동 그래프 생성, 프레임 갱신
        void Reset(const glm::vec3& spawn);
        void PrepareNavigation(const Level& level);
        bool Update(float dt, const Level& level, const Lantern::LightSettings& light,
            const glm::vec3& playerFeet, const glm::vec3& lanternPosition, const glm::vec3& lanternDirection);

        // 월드 좌표와 애니메이션 상태 조회
        const glm::vec3& Position() const { return m_position; }
        glm::vec3 BodyCenter() const { return m_position + glm::vec3(0.0f, BodyHalfSize.y, 0.0f); }
        const RenderPose& Pose() const { return m_pose; }
        bool IsChasing() const { return m_state == State::Chasing; }

    private:
        enum class State { Patrolling, Alerted, Chasing, Searching };

        // 걸을 수 있는 격자점과 인접한 네 방향의 노드 인덱스
        struct NavNode
        {
            glm::vec3 position;
            std::array<int, 4> neighbors{ -1, -1, -1, -1 };
        };

        // 랜턴 감지 판정과 현재 행동에 따른 자세 갱신
        bool DetectsLantern(const Level& level, const Lantern::LightSettings& light, const glm::vec3& playerFeet,
            const glm::vec3& lanternPosition, const glm::vec3& lanternDirection) const;
        void UpdatePose(float dt, const glm::vec3& previousPosition);

        // 추적 이동, 경로 탐색, 순찰 목적지 갱신
        void ChasePlayer(const glm::vec3& playerFeet, float dt, const Level& level);
        BtResult MoveTo(const glm::vec3& target, float speed, float dt, const Level& level);
        bool CanWalkSegment(const Level& level, const glm::vec3& from, const glm::vec3& to, float sampleSpacing = 0.1f);
        std::vector<glm::vec3> BuildRoute(const Level& level, const glm::vec3& from, const glm::vec3& goal);
        std::vector<glm::vec3> CenterCorridorRoute(const Level& level, const glm::vec3& from,
                                                  const std::vector<glm::vec3>& route);
        BtResult NavigateTo(const glm::vec3& goal, float speed, float dt, const Level& level);
        void ShufflePatrolOrder();

        // 위치, 회전 목표, 현재 걷기 자세
        glm::vec3 m_position{ 0.0f };
        RenderPose m_pose;
        float m_targetYaw = 0.0f;
        float m_gaitPhase = 0.0f;

        // 행동 상태와 마지막 감지 위치의 수색 진행
        State m_state = State::Patrolling;
        float m_alertSecondsRemaining = 0.0f;
        std::optional<glm::vec3> m_lastSeen;
        float m_searchSeconds = 0.0f;
        bool m_searchArrived = false;

        // 순찰 목적지 방문 순서와 현재 순번
        std::array<int, 6> m_patrolOrder{ 0, 1, 2, 3, 4, 5 };
        std::size_t m_patrolIndex = 0;

        // 이동 그래프, 현재 경로, 재탐색과 정체 판정에 쓰는 값
        std::vector<NavNode> m_navNodes;
        std::vector<glm::vec3> m_route;
        std::size_t m_routeIndex = 0;
        float m_routeRetrySeconds = 0.0f;
        float m_routeStallSeconds = 0.0f;
        float m_routeBestDistance = 0.0f;
    };
}
