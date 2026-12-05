#pragma once

#include <iostream>

namespace ag
{
    class Input;

    class Window
    {
    public:
        // 창 생성, 종료 요청 및 이벤트 처리
        bool Create(const char* title, int width, int height, Input* input);
        void Destroy();
        bool ShouldClose() const;
        bool PumpMessages();

        // 커서 고정과 정규화 좌표 조회
        void CaptureCursor();
        void ReleaseCursor();
        glm::vec2 CursorNdc() const;

        // 프레임 표시와 프레임버퍼 크기 조회
        void SwapBuffers();
        int Width() const { return m_width; }
        int Height() const { return m_height; }

    private:
        // GLFW 창, 이벤트 전달 대상, 프레임버퍼 크기
        GLFWwindow* m_handle = nullptr;
        Input* m_input       = nullptr;
        int    m_width       = 0;
        int    m_height      = 0;

        // 마우스 이동량 계산에 쓰는 직전 커서 위치
        double m_cursorX     = 0.0;
        double m_cursorY     = 0.0;
        bool   m_hasCursorSample = false;
    };
}
