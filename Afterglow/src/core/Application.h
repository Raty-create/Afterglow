#pragma once

#include "core/ScreenState.h"
#include "core/Time.h"
#include "platform/Input.h"

#include <cstddef>

namespace ag
{
    class Window;
    class Renderer;
    class Game;
    class HUD;
    class ScreenOverlay;

    // 프로그램 전체 수명 주기를 관리한다.
    // 플랫폼(창/입력) -> 게임 로직 -> 렌더링 순으로 한 프레임을 진행한다.
    class Application
    {
    public:
        Application();
        ~Application();

        bool Initialize();
        void Run();
        void Shutdown();

        ScreenState Screen() const { return m_screen; }
        void SetScreen(ScreenState next) { m_screen = next; }

    private:
        enum class StartTransition { None, FadeOut, FadeIn };

        void Update(float deltaSeconds);
        void UpdateTitleMenu();
        void UpdateSettings();
        void UpdateStartTransition(float deltaSeconds);
        void Render();
        void RenderTitle();
        void RenderStartFade();

        Window*         m_window  = nullptr;
        Renderer*       m_renderer = nullptr;
        Game*           m_game    = nullptr;
        HUD*            m_hud     = nullptr;
        ScreenOverlay*  m_overlay = nullptr;

        Input           m_input;
        Time            m_time;
        ScreenState     m_screen  = ScreenState::Title;
        StartTransition m_startTransition = StartTransition::None;
        float           m_transitionSeconds = 0.0f;
        std::size_t     m_sensitivityIndex = 0;
        bool            m_running = false;

#if defined(_DEBUG)
        // 렌더링에서만 사용하는 개발용 토글이다.
        bool m_debugUnlit = false;
#endif
    };
}
