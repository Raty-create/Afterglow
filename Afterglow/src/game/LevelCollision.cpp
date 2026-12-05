#include "game/Level.h"

#include <algorithm>
#include <cmath>

namespace ag
{
    bool Level::TryGetFloor(glm::vec2 position, float currentY, float& floorY, FootstepSurface* footstepSurface) const
    {
        constexpr float maxStepHeight = 0.23f;
        bool found = false;
        for (const auto& surface : m_walkSurfaces)
        {
            if (position.x < surface.min.x || position.x > surface.max.x
                || position.y < surface.min.y || position.y > surface.max.y)
                continue;
            const float t = (position.y - surface.min.y) / (surface.max.y - surface.min.y);
            const float y = glm::mix(surface.southY, surface.northY, t);
            const float distance = std::abs(y - currentY);
            // 계단 첫 단과 아래층 바닥이 겹치면 오를 수 있는 높은 쪽을 택한다.
            if (distance < maxStepHeight && (!found || y > floorY))
            {
                floorY = y;
                if (footstepSurface)
                    *footstepSurface = surface.footstepSurface;
                found = true;
            }
        }
        return found;
    }

    bool Level::BlocksInteraction(const glm::vec3& from, const glm::vec3& to) const
    {
        const glm::vec3 direction = to - from;
        constexpr float epsilon = 0.0001f;
        const auto blocks = [&](const Wall& box)
        {
            const glm::vec3 min = box.center - box.size * 0.5f;
            const glm::vec3 max = box.center + box.size * 0.5f;
            float enter = 0.0f;
            float exit = 1.0f;

            for (int axis = 0; axis < 3; ++axis)
            {
                if (std::abs(direction[axis]) < epsilon)
                {
                    if (from[axis] < min[axis] || from[axis] > max[axis])
                        return false;
                    continue;
                }

                float a = (min[axis] - from[axis]) / direction[axis];
                float b = (max[axis] - from[axis]) / direction[axis];
                if (a > b)
                    std::swap(a, b);

                enter = std::max(enter, a);
                exit = std::min(exit, b);
                if (enter >= exit)
                    return false;
            }

            return exit > epsilon && enter < 1.0f - epsilon;
        };

        const auto panels = ExitDoorPanels();

        return std::any_of(m_walls.begin(), m_walls.end(), blocks)
            || std::any_of(m_fixtures.begin(), m_fixtures.end(), blocks)
            || std::any_of(m_surfaces.begin(), m_surfaces.end(), blocks)
            || std::any_of(panels.begin(), panels.end(), blocks);
    }

    bool Level::IntersectsWall(const glm::vec3& center, const glm::vec3& halfSize) const
    {
        const auto overlaps = [&](const Wall& obstacle)
        {
            const glm::vec3 distance = glm::abs(center - obstacle.center);
            const glm::vec3 reach = halfSize + obstacle.size * 0.5f;
            return distance.x < reach.x && distance.y < reach.y && distance.z < reach.z;
        };

        const auto panels = ExitDoorPanels();

        return std::any_of(m_walls.begin(), m_walls.end(), overlaps)
            || std::any_of(m_fixtures.begin(), m_fixtures.end(), overlaps)
            || std::any_of(m_collisionOnly.begin(), m_collisionOnly.end(), overlaps)
            || std::any_of(panels.begin(), panels.end(), overlaps);
    }
}
