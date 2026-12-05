#pragma once

#include "core/Config.h"
#include "game/Footstep.h"
#include "render/Camera.h"

#include <optional>

namespace ag
{
    class Input;
    class Level;

    // 플레이어 이동과 시점 회전을 담당한다.
    class Player
    {
    public:
        // 스폰과 프레임 갱신
        void Reset(const glm::vec3& spawnPosition);
        std::optional<Footstep> Update(float deltaSeconds, const Input& input, const Level& level);

        // 마우스 시점 조작과 게임 판정에 쓰는 기본 카메라
        void SetMouseSensitivity(float sensitivity) { m_mouseSensitivity = sensitivity; }
        const Camera& ViewCamera() const { return m_camera; }

        // 충돌 상자의 반크기와 월드 좌표
        static constexpr glm::vec3 BodyHalfSize{ 0.25f, 0.90f, 0.25f };
        glm::vec3 CollisionHalfSize() const;
        glm::vec3 FeetPosition() const;
        glm::vec3 BodyCenter() const;

        // 렌더링에 쓰는 팔다리 스윙과 흔들림이 적용된 카메라
        float WalkSwing() const { return m_walkSwing; }
        Camera RenderCamera() const;

    private:
        // 웅크리기 전환과 현재 시점 높이에 맞는 충돌 상자 계산
        void UpdateStance(bool wantsCrouch, float deltaSeconds, const Level& level);
        static glm::vec3 HalfSizeAtEyeHeight(float eyeHeight);

        // 실제 이동 거리에 따라 보행 자세를 갱신하고 발이 닿는 순간을 반환한다.
        bool UpdateWalkSwing(float distance, float deltaSeconds, FootstepPace pace);

        // 기본 시점, 지면에서 눈까지의 높이, 마우스 입력 설정
        Camera m_camera;
        float m_eyeHeight = config::PlayerEyeHeight;
        float m_mouseSensitivity = config::MouseSensitivity;

        // 걷기 주기, 팔다리 스윙, 카메라의 좌우·상하 흔들림
        float m_walkPhase = 0.0f;
        float m_walkSwing = 0.0f;
        glm::vec2 m_walkBob{ 0.0f };
    };
}
