#pragma once

namespace ag
{
    // 1인칭 카메라. 위치와 yaw/pitch로 시점을 표현하고 뷰/투영 행렬을 만든다.
    class Camera
    {
    public:
        // 카메라 위치와 바라보는 방향
        void SetPosition(const glm::vec3& position) { m_position = position; }
        const glm::vec3& Position() const { return m_position; }
        void LookAt(const glm::vec3& target);

        // 마우스 이동을 각도(도)로 변환한 값을 받는다.
        void AddLook(float deltaXDeg, float deltaYDeg);


        // 투영에 쓰는 수직 시야각 설정
        void SetFovY(float degrees) { m_fovYDeg = degrees; }


        // 시점 기준 방향 벡터 및 뷰·투영 행렬
        glm::vec3 Forward() const;
        glm::vec3 Right() const;

        glm::mat4 ViewMatrix() const;
        glm::mat4 ProjectionMatrix(float aspect) const;

    private:
        // 위치와 회전 각도
        glm::vec3 m_position{};
        float m_yawDeg   = 0.0f;   // 좌우 회전 (y축)
        float m_pitchDeg = 0.0f;   // 상하 회전

        // 수직 시야각과 근거리·원거리 클리핑 평면
        float m_fovYDeg  = 70.0f;
        float m_nearZ    = 0.08f;
        float m_farZ     = 100.0f;
    };
}
