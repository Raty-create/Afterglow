#include "game/Monster.h"

#include "game/Lantern.h"
#include "game/Level.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <map>
#include <queue>
#include <random>
#include <tuple>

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
        constexpr float NavSpacing = 0.5f;
        constexpr float RouteRetryDelay = 0.5f;
        constexpr float AlertSeconds = 2.0f;

        int CorridorAxis(const RoomDesc& corridor)
        {
            return corridor.size.x > corridor.size.y ? 0 : 2;
        }

        glm::vec3 OnCorridorCenter(const RoomDesc& corridor, glm::vec3 point)
        {
            if (CorridorAxis(corridor) == 0)
                point.z = corridor.center.y;
            else
                point.x = corridor.center.x;
            return point;
        }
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

    void Monster::PrepareNavigation(const Level& level)
    {
        m_navNodes.clear();
        m_route.clear();
        m_routeRetrySeconds = 0.0f;

        // 시작점에서 실제로 걸어갈 수 있는 격자만 만든다. 같은 XZ라도 층은 구분한다.
        const auto key = [](const glm::vec3& position)
        {
            return std::tuple{ std::lround(position.x / NavSpacing),
                               std::lround(position.z / NavSpacing),
                               std::lround(position.y * 1000.0f) };
        };
        std::map<decltype(key(m_position)), int> byCell;
        const glm::vec2 origin{ std::round(m_position.x / NavSpacing) * NavSpacing,
                                std::round(m_position.z / NavSpacing) * NavSpacing };
        float y;
        if (!level.TryGetFloor(origin, m_position.y, y))
            return;
        const glm::vec3 root{ origin.x, y, origin.y };
        if (!CanWalkSegment(level, m_position, root))
            return;

        byCell.emplace(key(root), 0);
        m_navNodes.push_back({ root });
        const std::array directions {
            glm::vec2{ NavSpacing, 0.0f }, glm::vec2{ -NavSpacing, 0.0f },
            glm::vec2{ 0.0f, NavSpacing }, glm::vec2{ 0.0f, -NavSpacing }
        };
        for (std::size_t i = 0; i < m_navNodes.size(); ++i)
        {
            const glm::vec3 from = m_navNodes[i].position;
            for (std::size_t d = 0; d < directions.size(); ++d)
            {
                if (m_navNodes[i].neighbors[d] >= 0)
                    continue;

                const glm::vec2 next = glm::vec2(from.x, from.z) + directions[d];
                if (!level.TryGetFloor(next, from.y, y))
                    continue;
                const glm::vec3 to{ next.x, y, next.y };
                if (!CanWalkSegment(level, from, to, NavSpacing * 0.5f))
                    continue;

                const auto [entry, added] = byCell.emplace(key(to), static_cast<int>(m_navNodes.size()));
                const int index = entry->second;
                if (added)
                    m_navNodes.push_back({ to });

                m_navNodes[i].neighbors[d] = index;
                const std::size_t opposite = d ^ 1; // 양수/음수 방향이 짝을 이룬다.
                if (from.y == to.y || CanWalkSegment(level, to, from, NavSpacing * 0.5f))
                    m_navNodes[index].neighbors[opposite] = static_cast<int>(i);
            }
        }
    }

    bool Monster::DetectsLantern(const Level& level, const Lantern& lantern, const glm::vec3& playerFeet,
        const glm::vec3& lanternPosition, const glm::vec3& lanternDirection) const
    {
        const auto light = lantern.Light();
        if (light.intensity <= 0.0f)
            return false;

        // 정면에서는 현재 모델의 몸 표면에 닿은 빛을 장면 셰이더와 같은 기준으로 판정한다.
        const glm::vec3 bodyCenter = m_position + glm::vec3(0.0f, BodyHalfSize.y, 0.0f);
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

    bool Monster::Update(float dt, const Level& level, const Lantern& lantern, const glm::vec3& playerFeet,
        const glm::vec3& lanternPosition, const glm::vec3& lanternDirection)
    {
        m_routeRetrySeconds = std::max(0.0f, m_routeRetrySeconds - dt);
        const bool detectsLight = DetectsLantern(level, lantern, playerFeet, lanternPosition, lanternDirection);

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
                    const auto* corridor = level.CorridorAt(m_position);
                    if (corridor && corridor == level.CorridorAt(playerFeet))
                    {
                        const int axis = CorridorAxis(*corridor);
                        const float distance = playerFeet[axis] - m_position[axis];
                        if (std::abs(distance) > 1.5f)
                        {
                            auto target = OnCorridorCenter(*corridor, m_position);
                            target[axis] += std::copysign(0.75f, distance);
                            if (MoveTo(target, 3.2f, dt, level) != BtResult::Failure)
                                return BtResult::Running;
                        }
                    }
                    MoveTo(playerFeet, 3.2f, dt, level);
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

    BtResult Monster::MoveTo(const glm::vec3& target, float speed, float dt, const Level& level)
    {
        constexpr float arrivalRadius = 0.12f;
        constexpr float maxStep = 0.1f;

        const auto horizontalOffset = [&] {
            return glm::vec2{ target.x - m_position.x, target.z - m_position.z };
        };

        const glm::vec2 offset = horizontalOffset();
        const float distance = glm::length(offset);
        if (distance <= arrivalRadius)
            return std::abs(target.y - m_position.y) <= arrivalRadius ? BtResult::Success : BtResult::Failure;
        if (dt <= 0.0f)
            return BtResult::Running;

        const float travel = std::min(distance, speed * dt);
        const int steps = std::max(1, static_cast<int>(std::ceil(travel / maxStep)));
        const glm::vec2 step = offset / distance * (travel / steps);
        const glm::vec3 start = m_position;

        const auto tryMove = [&](glm::vec3 candidate)
            {
                if (!level.TryGetFloor({ candidate.x, candidate.z }, m_position.y, candidate.y))
                    return;

                const glm::vec3 center = candidate + glm::vec3(0.0f, BodyHalfSize.y, 0.0f);
                if (!level.IntersectsWall(center, BodyHalfSize))
                    m_position = candidate;
            };

        for (int i = 0; i < steps; ++i)
        {
            tryMove(m_position + glm::vec3(step.x, 0.0f, 0.0f));
            tryMove(m_position + glm::vec3(0.0f, 0.0f, step.y));
        }

        if (glm::length(horizontalOffset()) <= arrivalRadius && std::abs(target.y - m_position.y) <= arrivalRadius)
            return BtResult::Success;

        return m_position == start ? BtResult::Failure : BtResult::Running;
    }

    bool Monster::CanWalkSegment(const Level& level, const glm::vec3& from, const glm::vec3& to, float sampleSpacing)
    {
        const glm::vec2 start{ from.x, from.z };
        const glm::vec2 end{ to.x, to.z };
        const int steps = std::max(1, static_cast<int>(std::ceil(glm::length(end - start) / sampleSpacing)));

        float y = from.y;
        const auto halfSize = BodyHalfSize;

        for (int i = 1; i <= steps; ++i)
        {
            const auto point = glm::mix(start, end, static_cast<float>(i) / steps);
            float nextY;
            if (!level.TryGetFloor(point, y, nextY))
                return false;

            if (level.IntersectsWall({ point.x, nextY + halfSize.y, point.y }, halfSize))
                return false;

            y = nextY;
        }

        return std::abs(y - to.y) <= 0.12f;
    }

    std::vector<glm::vec3> Monster::CenterCorridorRoute(const Level& level, const glm::vec3& from,
        const std::vector<glm::vec3>& route)
    {
        struct RouteSample
        {
            glm::vec3 position;
            bool isWaypoint;
        };

        // 직선 경로도 복도 경계를 찾을 수 있게 같은 높이의 구간을 나눈다.
        std::vector<RouteSample> samples{ { from, false } };
        for (const auto& point : route)
        {
            const auto start = samples.back().position;
            if (start.y == point.y)
            {
                const int steps = static_cast<int>(std::ceil(glm::distance(start, point) / NavSpacing));
                for (int i = 1; i < steps; ++i)
                    samples.push_back({ glm::mix(start, point, static_cast<float>(i) / steps), false });
            }
            samples.push_back({ point, true });
        }

        std::vector<glm::vec3> centered{ from };
        const auto append = [&](const glm::vec3& point)
        {
            if (centered.back() != point)
                centered.push_back(point);
        };

        for (std::size_t i = 0; i < samples.size();)
        {
            const auto* corridor = level.CorridorAt(samples[i].position);
            if (!corridor)
            {
                if (samples[i].isWaypoint)
                    append(samples[i].position);
                ++i;
                continue;
            }

            const auto& entry = samples[i].position;
            std::size_t end = i;
            while (end + 1 < samples.size() && level.CorridorAt(samples[end + 1].position) == corridor)
                ++end;

            const auto& exit = samples[end].position;
            const int axis = CorridorAxis(*corridor);
            const auto centerEntry = OnCorridorCenter(*corridor, entry);
            const auto centerExit = OnCorridorCenter(*corridor, exit);
            if (std::abs(exit[axis] - entry[axis]) >= 1.0f
                && CanWalkSegment(level, entry, centerEntry)
                && CanWalkSegment(level, centerEntry, centerExit)
                && CanWalkSegment(level, centerExit, exit))
            {
                // 출입구를 통과하는 원래 경로와 실제 목적지를 그대로 연결한다.
                append(entry);
                append(centerEntry);
                append(centerExit);
                append(exit);
                i = end + 1;
            }
            else
            {
                while (i <= end)
                {
                    if (samples[i].isWaypoint)
                        append(samples[i].position);
                    ++i;
                }
            }
        }

        centered.erase(centered.begin()); // 현재 위치는 이동할 경유점이 아니다.
        if (centered.empty())
            return { route.back() };
        return centered;
    }

    std::vector<glm::vec3> Monster::BuildRoute(const Level& level, const glm::vec3& from, const glm::vec3& goal)
    {
        if (CanWalkSegment(level, from, goal))
            return CenterCorridorRoute(level, from, { goal });

        constexpr int unvisited = -2;
        constexpr int root = -1;
        constexpr float attachmentDistance = 1.5f;
        std::vector<int> parent(m_navNodes.size(), unvisited);
        std::vector<bool> connectsToGoal(m_navNodes.size(), false);

        std::queue<int> pending;

        const auto nearby = [](const glm::vec3& a, const glm::vec3& b)
        {
            const glm::vec3 offset = a - b;
            return glm::dot(offset, offset) <= attachmentDistance * attachmentDistance;
        };
        bool hasGoal = false;
        for (std::size_t i = 0; i < m_navNodes.size(); ++i)
        {
            const auto& point = m_navNodes[i].position;
            if (nearby(from, point) && CanWalkSegment(level, from, point))
            {
                parent[i] = root;
                pending.push(static_cast<int>(i));
            }
            if (nearby(point, goal) && CanWalkSegment(level, point, goal))
            {
                connectsToGoal[i] = true;
                hasGoal = true;
            }
        }
        if (!hasGoal)
            return {};

        while (!pending.empty())
        {
            const int current = pending.front();
            pending.pop();

            if (connectsToGoal[current])
            {
                std::vector<glm::vec3> route;
                for (int i = current; i != root; i = parent[i])
                    route.push_back(m_navNodes[i].position);

                std::reverse(route.begin(), route.end());
                route.push_back(goal);
                return CenterCorridorRoute(level, from, route);
            }

            for (const int next : m_navNodes[current].neighbors)
            {
                if (next < 0 || parent[next] != unvisited)
                    continue;

                parent[next] = current;
                pending.push(next);
            }
        }

        return {};  // 연결된 경로를 찾지 못했다.
    }

    BtResult Monster::NavigateTo(const glm::vec3& goal, float speed, float dt, const Level& level)
    {
        if (m_route.empty())
        {
            if (m_routeRetrySeconds > 0.0f)
                return BtResult::Running;

            m_route = BuildRoute(level, m_position, goal);
            m_routeIndex = 0;

            if (m_route.empty())
            {
                m_routeRetrySeconds = RouteRetryDelay;
                return BtResult::Failure;
            }

            m_routeBestDistance = glm::distance(m_position, m_route.front());
            m_routeStallSeconds = 0.0f;
        }

        const glm::vec3& waypoint = m_route[m_routeIndex];
        const auto result = MoveTo(waypoint, speed, dt, level);
        const float distance = glm::distance(m_position, waypoint);

        if (m_routeBestDistance - distance >= 0.025f)
        {
            m_routeBestDistance = distance;
            m_routeStallSeconds = 0.0f;
        }
        else
            m_routeStallSeconds += dt;

        if (result == BtResult::Failure || (result == BtResult::Running && m_routeStallSeconds >= 0.75f))
        {
            m_route.clear();
            m_routeRetrySeconds = RouteRetryDelay;
            return BtResult::Failure;
        }

        if (result == BtResult::Success)
        {
            if (++m_routeIndex == m_route.size())
            {
                m_route.clear();
                return BtResult::Success;
            }
            m_routeBestDistance = glm::distance(m_position, m_route[m_routeIndex]);
            m_routeStallSeconds = 0.0f;
        }

        return BtResult::Running;
    }

    void Monster::ShufflePatrolOrder()
    {
        static std::mt19937 rng{ std::random_device{}() };
        std::shuffle(m_patrolOrder.begin(), m_patrolOrder.end(), rng);
    }
}
