#pragma once

#include "core/ScreenState.h"
#include "core/Time.h"
#include "platform/Audio.h"
#include "platform/Input.h"

#include <cstddef>
#include <optional>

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
        // 애플리케이션의 생성, 실행, 종료
        Application();
        ~Application();

        bool Initialize();
        void Run();
        void Shutdown();

    private:
        enum class ScreenTransition { None, FadeOut, FadeIn };
        enum class PausePage { Menu, Settings, KeyGuide };

        // 프레임 갱신과 메뉴 입력 처리
        void Update(float deltaSeconds);
        void UpdateTitleMenu();
        void UpdateSettings();
        void UpdateKeyGuide();
        void UpdatePauseMenu();
        void UpdateGameOver(float deltaSeconds);

        // 화면 전환과 페이드 진행
        void UpdateScreenTransition(float deltaSeconds);
        void BeginFadeOut(ScreenState target);
        void SwitchScreenWithFadeIn(ScreenState target);

        // 화면과 페이드 렌더링
        void Render();
        void RenderTitle();
        void RenderScreenFade();

        // 창, 게임, 렌더링 및 UI 구성 요소
        Window*         m_window  = nullptr;
        Renderer*       m_renderer = nullptr;
        Game*           m_game    = nullptr;
        HUD*            m_hud     = nullptr;
        ScreenOverlay*  m_overlay = nullptr;
        Audio m_audio;

        // 프레임 입력과 경과 시간
        Input m_input;
        Time m_time;

        // 현재 화면, 전환 대상과 페이드 경과 시간
        ScreenState m_screen  = ScreenState::Title;
        ScreenTransition m_screenTransition = ScreenTransition::None;
        ScreenState m_transitionTarget = ScreenState::Playing;
        float m_transitionSeconds = 0.0f;
        PausePage m_pausePage = PausePage::Menu;

        // 붙잡힘, 게임 오버 메뉴, 탈출 로고의 경과 시간
        std::optional<float> m_caughtSeconds;
        float m_gameOverFadeSeconds = 0.0f;
        float m_escapeLogoHoldSeconds = 0.0f;

        SettingIndices m_settingIndices;
        bool m_running = false;

        // 탈출 효과음 재생 중의 대기와 타이틀 복귀 연출
        std::optional<float> m_escapeLeadInSeconds;
        bool m_showEscapeAfterglow = false;

#if defined(_DEBUG) || defined(AFTERGLOW_DEMO_CONTROLS)
        // 렌더링에서만 사용하는 개발용 토글이다.
        bool m_debugUnlit = false;
        bool m_debugDisableTextures = false;
        bool m_debugShowHitboxes = false;
#endif
    };
}
