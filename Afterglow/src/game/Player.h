#pragma once

#include "core/Config.h"
#include "render/Camera.h"

namespace ag
{
    class Input;
    class Level;

    // 플레이어 이동과 시점 회전을 담당한다.
    class Player
    {
    public:
        static constexpr glm::vec3 BodyHalfSize{ 0.25f, 0.90f, 0.25f };
        void Reset(const glm::vec3& spawnPosition);
        void Update(float deltaSeconds, const Input& input, const Level& level);
        void SetMouseSensitivity(float sensitivity) { m_mouseSensitivity = sensitivity; }
        const Camera& ViewCamera() const { return m_camera; }
        glm::vec3 FeetPosition() const;
        glm::vec3 BodyCenter() const { return m_camera.Position() + EyeToBodyCenter; }

    private:
        static constexpr glm::vec3 EyeToBodyCenter{ 0.0f, BodyHalfSize.y - config::PlayerEyeHeight, 0.0f };
        Camera m_camera;
        float m_mouseSensitivity = config::MouseSensitivity;
    };
}
