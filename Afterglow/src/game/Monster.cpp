#include "game/Monster.h"

#include "game/Level.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <initializer_list>

namespace ag
{
    namespace
    {
        using Task = std::function<BtResult()>;

        BtResult PrioritySelector(std::initializer_list<Task> children)
        {
            for (const auto& child : children)
            {
                const BtResult result = child();
                if (result != BtResult::Failure)
                    return result;
            }

            return BtResult::Failure;
        }

        template <typename Action>  BtResult When(bool condition, Action action)
        {
            return condition ? action() : BtResult::Failure;
        }

        const std::array PatrolPoints{
            glm::vec3{  0.0f,  0.0f,  34.0f },  // 2층 주 복도
            glm::vec3{  0.0f,  0.0f,  14.0f },  // 2층 주 복도
            glm::vec3{  5.5f,  0.0f,  -4.75f }, // 2층 난간
            glm::vec3{  4.5f, -4.2f, -23.0f },  // 1층 로비
            glm::vec3{ 12.75f, 0.0f,  37.0f },  // 2층 서비스 복도
            glm::vec3{ 12.75f, 0.0f,  15.0f }   // 2층 서비스 복도
        };
        constexpr float AlertSeconds = 2.0f;
    }
    
    void Monster::Reset(const glm::vec3& spawn)
    {
        m_position = spawn;
        m_state = State::Patrolling;
        m_alertSecondsRemaining = 0.0f;
        m_lastSeen.reset();
        m_searchSeconds = 0.0f;
        m_searchArrived = false;
        m_patrolIndex = 0;
        ShufflePatrolOrder();
        m_route.clear();
        m_routeRetrySeconds = 0.0f;
    }

    bool Monster::DetectsLantern(const Level& level, const Lantern::LightSettings& light, const glm::vec3& playerFeet,
        const glm::vec3& lanternPosition, const glm::vec3& lanternDirection) const
    {
        if (light.intensity <= 0.0f)
            return false;

        // 정면에서는 현재 모델의 몸 표면에 닿은 빛을 장면 셰이더와 같은 기준으로 판정한다.
        const glm::vec3 bodyCenter = BodyCenter();
        const glm::vec3 surface = glm::clamp(lanternPosition, bodyCenter - BodyHalfSize, bodyCenter + BodyHalfSize);
        const glm::vec3 toSurface = surface - lanternPosition;
        const float distance = glm::length(toSurface);
        if (distance >= light.range)
            return false;

        const float directionCos = distance > 0.0001f ? glm::dot(toSurface / distance, lanternDirection) : 1.0f;
        const glm::vec3 sensor = m_position + glm::vec3(0.0f, 1.4f, 0.0f);
        const bool nearbySpill = std::abs(playerFeet.y - m_position.y) < 0.4f
            && glm::distance(lanternPosition, sensor) <= light.range * 0.25f;
        if (directionCos <= Lantern::BeamOuterCos)
            return nearbySpill;

        const bool visible = light.StrengthAt(distance, directionCos) >= VisibleLightThreshold;
        if (nearbySpill)
            return visible || level.BlocksInteraction(lanternPosition, surface);
        return visible && !level.BlocksInteraction(lanternPosition, surface);
    }

    bool Monster::Update(float dt, const Level& level, const Lantern::LightSettings& light, const glm::vec3& playerFeet,
        const glm::vec3& lanternPosition, const glm::vec3& lanternDirection)
    {
        m_routeRetrySeconds = std::max(0.0f, m_routeRetrySeconds - dt);
        const bool detectsLight = DetectsLantern(level, light, playerFeet, lanternPosition, lanternDirection);

        const glm::vec3 contactHeight{ 0.0f,0.9f,0.0f };
        const bool canCatch = glm::length(playerFeet - m_position) <= 0.55f
            && !level.BlocksInteraction(m_position + contactHeight, playerFeet + contactHeight);

        bool caught = false;
        PrioritySelector({
            [&] {
                return When(canCatch, [&] {
                    caught = true;
                    return BtResult::Success;
                });
            },
            [&] {
                const bool firstDetection = detectsLight && m_state == State::Patrolling;
                return When(firstDetection || m_state == State::Alerted, [&] {
                    if (detectsLight)
                        m_lastSeen = playerFeet;

                    if (firstDetection)
                    {
                        m_state = State::Alerted;
                        m_alertSecondsRemaining = AlertSeconds;
                        m_searchSeconds = 0.0f;
                        m_searchArrived = false;
                        m_route.clear();
                        return BtResult::Running;
                    }

                    m_alertSecondsRemaining -= dt;
                    if (m_alertSecondsRemaining > 0.0f)
                        return BtResult::Running;

                    // 대기가 끝난 뒤 남은 시간만 다음 행동에 사용한다.
                    dt = -m_alertSecondsRemaining;
                    m_alertSecondsRemaining = 0.0f;
                    m_state = State::Searching;
                    return BtResult::Failure;
                });
            },
            [&] {
                return When(detectsLight, [&] {
                    m_state = State::Chasing;
                    m_lastSeen = playerFeet;
                    m_searchSeconds = 0.0f;
                    m_searchArrived = false;
                    m_route.clear();
                    ChasePlayer(playerFeet, dt, level);
                    return BtResult::Running;
                });
            },
            [&] {
                return When(m_lastSeen.has_value(), [&] {
                    m_state = State::Searching;
                    if (!m_searchArrived)
                    {
                        const auto result = NavigateTo(*m_lastSeen, 1.8f, dt, level);
                        if (result != BtResult::Success)
                        {
                            if (result == BtResult::Failure)
                                m_lastSeen.reset();
                            return result;
                        }
                        m_searchArrived = true;
                    }

                    m_searchSeconds += dt;
                    if (m_searchSeconds < 4.0f)
                        return BtResult::Running;

                    m_lastSeen.reset();
                    return BtResult::Failure;
                });
            },
            [&] {
                m_state = State::Patrolling;
                const auto& goal = PatrolPoints[m_patrolOrder[m_patrolIndex]];
                const auto result = NavigateTo(goal, 1.4f, dt, level);

                if (result == BtResult::Running)
                    return result;

                // 도착했거나 경로를 찾지 못했다면 다음 목적지를 시도한다.
                if (++m_patrolIndex == m_patrolOrder.size())
                {
                    const int last = m_patrolOrder.back();
                    ShufflePatrolOrder();

                    if (m_patrolOrder.front() == last)
                        std::swap(m_patrolOrder[0], m_patrolOrder[1]);

                    m_patrolIndex = 0;
                }

                return result;
            }
        });

        return caught;
    }
}
