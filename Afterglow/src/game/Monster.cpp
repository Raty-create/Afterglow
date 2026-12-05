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
        m_pose = {};
        m_targetYaw = 0.0f;
        m_gaitPhase = 0.0f;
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
        const bool visible = light.StrengthAt(distance, directionCos) >= VisibleLightThreshold;
        return (nearbySpill || visible) && !level.BlocksInteraction(lanternPosition, surface);
    }

    bool Monster::Update(float dt, const Level& level, const Lantern::LightSettings& light, const glm::vec3& playerFeet,
        const glm::vec3& lanternPosition, const glm::vec3& lanternDirection)
    {
        const glm::vec3 previousPosition = m_position;
        const float frameSeconds = dt;
        m_routeRetrySeconds = std::max(0.0f, m_routeRetrySeconds - dt);
        const bool detectsLight = DetectsLantern(level, light, playerFeet, lanternPosition, lanternDirection);

        const glm::vec3 contactHeight{ 0.0f, 0.9f, 0.0f };
        const glm::vec3 monsterCenter = m_position + contactHeight;
        const glm::vec3 playerCenter = playerFeet + contactHeight;
        const float playerDistance = glm::distance(m_position, playerFeet);
        const bool canCatch = playerDistance <= 0.55f && !level.BlocksInteraction(monsterCenter, playerCenter);

        // 경계나 추격 중에는 랜턴이 켜져 있고 시야가 트여 있으면 빛을 피한 플레이어도 계속 추적한다.
        const bool hasTarget = detectsLight || ((m_state == State::Alerted || m_state == State::Chasing)
            && light.intensity > 0.0f && playerDistance < light.range
            && !level.BlocksInteraction(monsterCenter, playerCenter));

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
                    if (hasTarget)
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
                return When(hasTarget, [&] {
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
                        const auto result = NavigateTo(*m_lastSeen, config::MonsterSearchSpeed, dt, level);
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
                const auto result = NavigateTo(goal, config::MonsterPatrolSpeed, dt, level);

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

        UpdatePose(frameSeconds, previousPosition);
        return caught;
    }

    void Monster::UpdatePose(float dt, const glm::vec3& previousPosition)
    {
        if (dt <= 0.0f)
            return;

        const glm::vec3 offset = m_position - previousPosition;
        const glm::vec2 movement{ offset.x, offset.z };
        const float distance = glm::length(movement);
        const bool moving = distance > 0.00001f;
        if (moving)
            m_targetYaw = std::atan2(movement.x, movement.y);
        else if (m_lastSeen && (m_state == State::Alerted || m_state == State::Chasing))
        {
            const glm::vec3 toTarget = *m_lastSeen - m_position;
            if (glm::length(glm::vec2(toTarget.x, toTarget.z)) > 0.00001f)
                m_targetYaw = std::atan2(toTarget.x, toTarget.z);
        }

        float yaw = m_targetYaw;
        float cycleDistance = 1.10f;
        float gaitSpeed = config::MonsterPatrolSpeed;
        float armSwing = 0.25f;
        float legSwing = 0.25f;
        float upperBodyPitch = 0.0f;
        float armPitch = 0.0f;
        float turnSpeed = glm::radians(420.0f);
        switch (m_state)
        {
        case State::Patrolling:
            break;
        case State::Alerted:
            upperBodyPitch = glm::radians(-5.0f);
            armPitch = glm::radians(-4.0f);
            break;
        case State::Searching:
            cycleDistance = 1.20f;
            gaitSpeed = config::MonsterSearchSpeed;
            armSwing = 0.29f;
            legSwing = 0.28f;
            upperBodyPitch = glm::radians(-2.0f);
            if (m_searchArrived && !moving)
                yaw += glm::radians(30.0f) * std::sin(3.0f * m_searchSeconds);
            break;
        case State::Chasing:
            cycleDistance = 1.55f;
            gaitSpeed = config::MonsterChaseSpeed;
            armSwing = 0.43f;
            legSwing = 0.39f;
            upperBodyPitch = glm::radians(8.0f);
            armPitch = glm::radians(-12.0f);
            turnSpeed = glm::radians(660.0f);
            break;
        }

        constexpr float fullTurn = glm::two_pi<float>();
        const float yawChange = std::remainder(yaw - m_pose.yaw, fullTurn);
        const float maxTurn = turnSpeed * dt;
        m_pose.yaw = std::remainder(m_pose.yaw + std::clamp(yawChange, -maxTurn, maxTurn), fullTurn);

        if (moving)
        {
            const float nextPhase = m_gaitPhase + fullTurn * distance / cycleDistance;
            m_gaitPhase = std::fmod(nextPhase, fullTurn);
        }
        const float gait = moving ? std::sin(m_gaitPhase) * std::min(distance / (dt * gaitSpeed), 1.0f) : 0.0f;
        const float blend = 1.0f - std::exp(-18.0f * dt);
        m_pose.armSwing = glm::mix(m_pose.armSwing, armSwing * gait, blend);
        m_pose.legSwing = glm::mix(m_pose.legSwing, legSwing * gait, blend);
        m_pose.upperBodyPitch = glm::mix(m_pose.upperBodyPitch, upperBodyPitch, blend);
        m_pose.armPitch = glm::mix(m_pose.armPitch, armPitch, blend);
    }
}
