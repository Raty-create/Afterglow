#pragma once

#include "render/Shader.h"

namespace ag
{
    class HUD
    {
    public:
        bool Initialize();
        void Shutdown();

        void RenderBattery(float charge, int spareBatteries, int width, int height,
                           float deltaSeconds);

    private:
        // 배터리 UI를 그리는 셰이더와 정점 버퍼
        Shader m_shader;
        GLuint m_vao = 0;
        GLuint m_vbo = 0;

        // 잔량 경고의 점멸 시간과 보간된 표시 잔량
        float m_pulseSeconds = 0.0f;
        float m_displayedCharge = 0.0f;
    };
}
