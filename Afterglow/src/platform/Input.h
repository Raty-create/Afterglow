#pragma once

#include <optional>

namespace ag
{
    // Window에서 받은 키보드와 마우스 입력을 프레임 단위로 보관한다.
    class Input
    {
    public:
        void BeginFrame();   // 프레임 시작: 이동량/눌림 이벤트 초기화

        // 창 이벤트 수신
        void OnKeyDown(int keyCode);
        void OnKeyUp(int keyCode);
        void OnMouseMove(float deltaX, float deltaY);
        void OnMouseWheel(float delta);
        void OnMouseButton(int button, bool down, const glm::vec2& cursorNdc);

        // 키보드의 현재 상태와 이번 프레임의 눌림 조회
        bool IsKeyDown(int keyCode) const;
        bool WasKeyPressed(int keyCode) const;    // 이번 프레임에 새로 눌림

        // 이번 프레임의 마우스 이동량과 휠 입력
        float MouseDeltaX() const { return m_mouseDeltaX; }
        float MouseDeltaY() const { return m_mouseDeltaY; }
        float WheelDelta() const { return m_wheelDelta; }

        // 이번 프레임에 누른 마우스 버튼과 위치
        bool WasMouseButtonPressed(int button) const;
        std::optional<glm::vec2> MousePressPosition(int button) const;

        static constexpr int KeyCount = GLFW_KEY_LAST + 1;
        static constexpr int MouseButtons = 3;

    private:
        // 현재 키 상태와 이번 프레임의 키 눌림
        bool m_keyDown[KeyCount] = {};
        bool m_keyPressed[KeyCount] = {};

        // 현재 버튼 상태와 이번 프레임의 눌림 및 좌표
        bool m_mouseDown[MouseButtons] = {};
        bool m_mousePressed[MouseButtons] = {};
        glm::vec2 m_mousePressPosition[MouseButtons]{};

        // 프레임 안에서 누적한 이동량과 휠 입력
        float m_mouseDeltaX = 0.0f;
        float m_mouseDeltaY = 0.0f;
        float m_wheelDelta  = 0.0f;
    };
}
