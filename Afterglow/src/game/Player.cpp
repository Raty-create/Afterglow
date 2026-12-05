#include "game/Player.h"
#include "game/Level.h"

#include "core/Config.h"
#include "platform/Input.h"

#include <algorithm>
#include <cmath>

namespace ag
{
    void Player::Reset(const glm::vec3& spawnPosition)
    {
        m_camera = Camera{};
        m_camera.SetPosition(spawnPosition);
        m_eyeHeight = config::PlayerEyeHeight;
        m_walkPhase = 0.0f;
        m_walkSwing = 0.0f;
        m_walkBob = glm::vec2(0.0f);
    }

    glm::vec3 Player::FeetPosition() const
    {
        return m_camera.Position() - glm::vec3(0.0f, m_eyeHeight, 0.0f);
    }

    glm::vec3 Player::HalfSizeAtEyeHeight(float eyeHeight)
    {
        const float heightOffset = eyeHeight - config::PlayerEyeHeight;
        return BodyHalfSize + glm::vec3(0.0f, heightOffset * 0.5f, 0.0f);
    }

    glm::vec3 Player::CollisionHalfSize() const
    {
        return HalfSizeAtEyeHeight(m_eyeHeight);
    }

    glm::vec3 Player::BodyCenter() const
    {
        const float bodyOffsetY = CollisionHalfSize().y - m_eyeHeight;
        return m_camera.Position() + glm::vec3(0.0f, bodyOffsetY, 0.0f);
    }

    void Player::UpdateStance(bool wantsCrouch, float deltaSeconds, const Level& level)
    {
        constexpr float transitionSeconds = 0.18f;
        constexpr float heightChange = config::PlayerEyeHeight - config::PlayerCrouchEyeHeight;
        const float maxChange = heightChange * deltaSeconds / transitionSeconds;
        const float target = wantsCrouch ? config::PlayerCrouchEyeHeight : config::PlayerEyeHeight;
        const float nextEyeHeight = m_eyeHeight + std::clamp(target - m_eyeHeight, -maxChange, maxChange);
        if (nextEyeHeight == m_eyeHeight)
            return;

        const glm::vec3 feet = FeetPosition();
        const glm::vec3 halfSize = HalfSizeAtEyeHeight(nextEyeHeight);
        const glm::vec3 center = feet + glm::vec3(0.0f, halfSize.y, 0.0f);
        // 일어설 때 늘어나는 충돌 상자가 머리 위 장애물에 닿으면 현재 높이를 유지한다.
        if (nextEyeHeight > m_eyeHeight && level.IntersectsWall(center, halfSize))
            return;

        m_eyeHeight = nextEyeHeight;
        m_camera.SetPosition(feet + glm::vec3(0.0f, m_eyeHeight, 0.0f));
    }

    void Player::Update(float deltaSeconds, const Input& input, const Level& level)
    {
        m_camera.AddLook(input.MouseDeltaX() * m_mouseSensitivity,
                         input.MouseDeltaY() * m_mouseSensitivity);
        if (deltaSeconds <= 0.0f)
            return;

        const bool wantsCrouch = input.IsKeyDown(GLFW_KEY_LEFT_CONTROL) || input.IsKeyDown(GLFW_KEY_RIGHT_CONTROL);
        UpdateStance(wantsCrouch, deltaSeconds, level);

        const bool moveForward = input.IsKeyDown(GLFW_KEY_W);
        const bool moveBackward = input.IsKeyDown(GLFW_KEY_S);
        const bool wantsSprint = input.IsKeyDown(GLFW_KEY_LEFT_SHIFT) || input.IsKeyDown(GLFW_KEY_RIGHT_SHIFT);

        glm::vec3 forward = m_camera.Forward();
        forward.y = 0.0f;
        forward = glm::normalize(forward);
        const glm::vec3 right = m_camera.Right();

        glm::vec3 direction{ 0.0f };
        if (moveForward)
            direction += forward;
        if (moveBackward)
            direction -= forward;
        if (input.IsKeyDown(GLFW_KEY_D))
            direction += right;
        if (input.IsKeyDown(GLFW_KEY_A))
            direction -= right;

        if (glm::dot(direction, direction) == 0.0f)
        {
            UpdateWalkSwing(0.0f, deltaSeconds);
            return;
        }

        float speed = config::PlayerWalkSpeed;
        if (wantsCrouch || m_eyeHeight < config::PlayerEyeHeight)
        {
            speed = config::PlayerCrouchSpeed;
        }
        else if (wantsSprint && moveForward && !moveBackward)
        {
            speed = config::PlayerSprintSpeed;
        }

        const glm::vec3 displacement = glm::normalize(direction) * (speed * deltaSeconds);

        constexpr float maxStepDistance = 0.1f;
        const int stepCount = std::max(1, static_cast<int>(std::ceil(glm::length(displacement) / maxStepDistance)));
        const glm::vec3 step = displacement / static_cast<float>(stepCount);

        const glm::vec3 previousPosition = m_camera.Position();
        glm::vec3 position = previousPosition;
        const glm::vec3 halfSize = CollisionHalfSize();
        const glm::vec3 eyeToBodyCenter{ 0.0f, halfSize.y - m_eyeHeight, 0.0f };
        const auto tryMove = [&](glm::vec3 candidate)
        {
            const float currentFloorY = position.y - m_eyeHeight;
            float nextFloorY;
            if (!level.TryGetFloor({ candidate.x, candidate.z }, currentFloorY, nextFloorY))
                return;
            candidate.y = nextFloorY + m_eyeHeight;
            if (!level.IntersectsWall(candidate + eyeToBodyCenter, halfSize))
                position = candidate;
        };
        for (int i = 0; i < stepCount; ++i)
        {
            glm::vec3 candidate = position;
            candidate.x += step.x;
            tryMove(candidate);

            candidate = position;   // X 이동 결과를 반영한 위치에서 Z를 검사한다.
            candidate.z += step.z;
            tryMove(candidate);
        }

        m_camera.SetPosition(position);
        const glm::vec3 movement = position - previousPosition;
        UpdateWalkSwing(glm::length(glm::vec2(movement.x, movement.z)), deltaSeconds);
    }

    void Player::UpdateWalkSwing(float distance, float deltaSeconds)
    {
        // 충돌로 막힌 이동이나 계단의 높이 변화는 보행 주기를 진행시키지 않는다.
        constexpr float cycleDistance = 1.8f;
        constexpr float fullTurn = glm::two_pi<float>();
        m_walkPhase = std::fmod(m_walkPhase + fullTurn * distance / cycleDistance, fullTurn);

        const float stride = std::min(distance / (config::PlayerWalkSpeed * deltaSeconds), 1.0f);
        const float target = std::sin(m_walkPhase) * stride;
        const float blend = 1.0f - std::exp(-22.0f * deltaSeconds);
        m_walkSwing = glm::mix(m_walkSwing, target, blend);

        const glm::vec2 targetBob{
            0.030f * target,
            0.028f * std::sin(2.0f * m_walkPhase) * stride
        };
        m_walkBob = glm::mix(m_walkBob, targetBob, blend);
    }

    Camera Player::RenderCamera() const
    {
        Camera camera = m_camera;
        const glm::vec3 offset = m_camera.Right() * m_walkBob.x + glm::vec3(0.0f, m_walkBob.y, 0.0f);
        camera.SetPosition(m_camera.Position() + offset);
        return camera;
    }
}
