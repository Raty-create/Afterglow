#include "core/Application.h"

#include "core/Config.h"
#include "game/Game.h"
#include "platform/Window.h"
#include "render/Camera.h"
#include "render/Renderer.h"
#include "ui/HUD.h"
#include "ui/ScreenOverlay.h"

namespace ag
{
    namespace
    {
        constexpr float ScreenFadeOutSeconds = 1.05f;
        constexpr float ScreenFadeInSeconds = 1.25f;
        constexpr float GameOverTransitionSeconds = 3.2f;
        constexpr float GameOverImageFadeSeconds = 1.2f;
        constexpr float GameOverMenuFadeSeconds = 0.7f;
        constexpr float EscapeLogoHoldSeconds = 3.0f;
    }

    Application::Application()
        : m_sensitivityIndex(config::MouseSensitivityPercent.size() / 2)
    {
    }
    Application::~Application() = default;

    bool Application::Initialize()
    {
        m_window = new Window();
        if (!m_window->Create("잔광 (Afterglow)", config::DefaultWindowWidth, config::DefaultWindowHeight, &m_input))
            return false;

        m_renderer = new Renderer();
        if (!m_renderer->Initialize(m_window->Width(), m_window->Height()))
            return false;

        m_game = new Game();
        m_hud  = new HUD();
        m_overlay = new ScreenOverlay();

        if (!m_game->Initialize() || !m_renderer->PrepareLevel(m_game->Level())
            || !m_hud->Initialize() || !m_overlay->Initialize())
            return false;

        m_time.Reset();
        m_screen = ScreenState::Title;
        m_running = true;
        return true;
    }

    void Application::Run()
    {
        while (m_running)
        {
            m_input.BeginFrame();

            const int oldWidth = m_window->Width();
            const int oldHeight = m_window->Height();
            if (!m_window->PumpMessages())
                break;

            m_time.Tick();
            Update(m_time.DeltaSeconds());
            if (!m_running)
                break;

            const int width = m_window->Width();
            const int height = m_window->Height();
            if (width == 0 || height == 0)
                continue;

            if (width != oldWidth || height != oldHeight)
                m_renderer->SetViewport(width, height);

            Render();
            RenderScreenFade();
            m_window->SwapBuffers();
        }
    }

    void Application::Update(float deltaSeconds)
    {
        if (m_screenTransition != ScreenTransition::None)
        {
            UpdateScreenTransition(deltaSeconds);
            return;
        }

        if (m_screen == ScreenState::Settings)
        {
            UpdateSettings();
            return;
        }

        if (m_screen == ScreenState::Title)
        {
            UpdateTitleMenu();
            return;
        }

        if (m_screen == ScreenState::Escaped)
        {
            m_escapeLogoHoldSeconds += deltaSeconds;
            if (m_escapeLogoHoldSeconds >= EscapeLogoHoldSeconds)
                BeginFadeOut(ScreenState::Title);
            return;
        }

        if (m_input.WasKeyPressed(GLFW_KEY_ESCAPE)
            && !(m_screen == ScreenState::Playing && m_game->ReadingNote()))
        {
            m_running = false;
            return;
        }

        if (m_screen == ScreenState::Playing)
        {
            if (m_caughtSeconds)
            {
                *m_caughtSeconds += deltaSeconds;
                if (*m_caughtSeconds >= GameOverTransitionSeconds)
                {
                    m_caughtSeconds.reset();
                    m_gameOverFadeSeconds = 0.0f;
                    m_screen = ScreenState::GameOver;
                    m_window->ReleaseCursor();
                }
                return;
            }

#if defined(_DEBUG)
            if (m_input.WasKeyPressed(GLFW_KEY_L))
                m_debugUnlit = !m_debugUnlit;
            if (m_input.WasKeyPressed(GLFW_KEY_T))
                m_debugDisableTextures = !m_debugDisableTextures;
            if (m_input.WasKeyPressed(GLFW_KEY_H))
                m_debugShowHitboxes = !m_debugShowHitboxes;
#endif
            m_game->Update(deltaSeconds, m_input);
            if (m_game->IsEscaped())
                BeginFadeOut(ScreenState::Escaped);
            else if (m_game->IsCaught())
                m_caughtSeconds = 0.0f;
        }
        else if (m_screen == ScreenState::GameOver)
        {
            UpdateGameOver(deltaSeconds);
        }
    }

    void Application::UpdateTitleMenu()
    {
        const auto click = m_input.MousePressPosition(GLFW_MOUSE_BUTTON_LEFT);
        if (!click)
            return;

        switch (ScreenOverlay::TitleItemAt(*click, m_window->Width(), m_window->Height()))
        {
        case TitleMenuItem::NewGame:
            BeginFadeOut(ScreenState::Playing);
            break;
        case TitleMenuItem::Settings:
            m_screen = ScreenState::Settings;
            break;
        case TitleMenuItem::Quit:
            m_screen = ScreenState::Quit;
            m_running = false;
            break;
        case TitleMenuItem::Count:
            break;
        }
    }

    void Application::UpdateScreenTransition(float deltaSeconds)
    {
        m_transitionSeconds += deltaSeconds;
        if (m_screenTransition == ScreenTransition::FadeOut)
        {
            if (m_transitionSeconds < ScreenFadeOutSeconds)
                return;

            // 화면이 완전히 어두워진 시점에 목적 화면으로 전환한다.
            SwitchScreenWithFadeIn(m_transitionTarget);
        }
        else if (m_transitionSeconds >= ScreenFadeInSeconds)
        {
            m_screenTransition = ScreenTransition::None;
            m_time.Reset();
        }
    }

    void Application::BeginFadeOut(ScreenState target)
    {
        m_transitionTarget = target;
        m_screenTransition = ScreenTransition::FadeOut;
        m_transitionSeconds = 0.0f;
    }

    void Application::SwitchScreenWithFadeIn(ScreenState target)
    {
        if (target == ScreenState::Playing || target == ScreenState::Title)
            m_game->Reset();

        if (target == ScreenState::Playing)
            m_window->CaptureCursor();
        else if (target == ScreenState::Escaped)
            m_escapeLogoHoldSeconds = 0.0f;
        else if (target == ScreenState::Title && m_screen == ScreenState::Escaped)
            m_window->ReleaseCursor();

        m_screen = target;
        m_screenTransition = ScreenTransition::FadeIn;
        m_transitionSeconds = 0.0f;
    }

    void Application::UpdateGameOver(float deltaSeconds)
    {
        constexpr float fadeSeconds = GameOverImageFadeSeconds + GameOverMenuFadeSeconds;
        if (m_gameOverFadeSeconds < fadeSeconds)
        {
            m_gameOverFadeSeconds = glm::min(m_gameOverFadeSeconds + deltaSeconds, fadeSeconds);
            return;
        }

        const auto click = m_input.MousePressPosition(GLFW_MOUSE_BUTTON_LEFT);
        if (!click)
            return;

        switch (ScreenOverlay::GameOverItemAt(*click, m_window->Width(), m_window->Height()))
        {
        case GameOverMenuItem::Restart:
            SwitchScreenWithFadeIn(ScreenState::Playing);
            break;
        case GameOverMenuItem::Title:
            BeginFadeOut(ScreenState::Title);
            break;
        case GameOverMenuItem::Quit:
            m_screen = ScreenState::Quit;
            m_running = false;
            break;
        case GameOverMenuItem::Count:
            break;
        }
    }

    void Application::RenderScreenFade()
    {
        if (m_screenTransition == ScreenTransition::None)
            return;

        const bool fadeOut = m_screenTransition == ScreenTransition::FadeOut;
        const float duration = fadeOut ? ScreenFadeOutSeconds : ScreenFadeInSeconds;
        const float progress = glm::smoothstep(0.0f, duration, m_transitionSeconds);
        m_overlay->RenderFade(fadeOut ? progress : 1.0f - progress);
    }

    void Application::UpdateSettings()
    {
        if (m_input.WasKeyPressed(GLFW_KEY_ESCAPE))
        {
            m_screen = ScreenState::Title;
            return;
        }

        const auto click = m_input.MousePressPosition(GLFW_MOUSE_BUTTON_LEFT);
        if (!click)
            return;

        const auto control = ScreenOverlay::SettingsControlAt(*click, m_window->Width(), m_window->Height());
        using Control = ScreenOverlay::SettingsControl;
        if (control == Control::Back)
        {
            m_screen = ScreenState::Title;
            return;
        }

        const auto previousIndex = m_sensitivityIndex;
        if (control == Control::Decrease && m_sensitivityIndex > 0)
            --m_sensitivityIndex;
        else if (control == Control::Increase && m_sensitivityIndex + 1 < config::MouseSensitivityPercent.size())
            ++m_sensitivityIndex;

        if (m_sensitivityIndex != previousIndex)
            m_game->SetMouseSensitivity(config::MouseSensitivity * config::MouseSensitivityPercent[m_sensitivityIndex] / 100.0f);
    }

    void Application::Render()
    {
        if (m_screen == ScreenState::Title || m_screen == ScreenState::Settings)
        {
            RenderTitle();
            return;
        }

        if (m_screen == ScreenState::GameOver)
        {
            const float imageOpacity = glm::smoothstep(0.0f, GameOverImageFadeSeconds, m_gameOverFadeSeconds);
            const float menuOpacity = glm::smoothstep(GameOverImageFadeSeconds,
                GameOverImageFadeSeconds + GameOverMenuFadeSeconds, m_gameOverFadeSeconds);
            m_overlay->RenderGameOver(m_window->Width(), m_window->Height(), m_window->CursorNdc(),
                imageOpacity, menuOpacity);
            return;
        }

        if (m_screen == ScreenState::Escaped)
        {
            m_overlay->RenderEscaped(m_window->Width(), m_window->Height());
            return;
        }

        glClearColor(0.08f, 0.10f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        const auto& viewCamera = m_game->Player().ViewCamera();
        const auto& renderCamera = m_game->Player().RenderCamera();

        bool useLevelTextures = true;
#if defined(_DEBUG)
        useLevelTextures = !m_debugDisableTextures;
        if (m_debugUnlit)
            m_renderer->BeginScene(renderCamera);
        else
#endif
        {
            m_renderer->BeginScene(renderCamera, m_game->Lantern(), viewCamera.Forward(), viewCamera.Position());
            m_renderer->SetFlickeringLightTime(m_time.ElapsedSeconds());
        }
        m_renderer->DrawLevel(useLevelTextures, &m_game->Level());
        for (const auto& battery : m_game->Batteries())
            m_renderer->DrawBatteryPickup(battery, useLevelTextures);
        for (const auto& lever : m_game->Levers())
            m_renderer->DrawLever(lever, useLevelTextures);
        for (const auto& note : m_game->Notes())
            m_renderer->DrawNote(note, useLevelTextures);
        m_renderer->DrawMonster(m_game->Monster(), useLevelTextures);
        m_renderer->DrawPlayerBody(m_game->Player(), m_game->Lantern());
#if defined(_DEBUG)
        if (m_debugShowHitboxes)
            m_renderer->DrawDebugHitboxes(*m_game);
        m_renderer->DrawHeldLantern(m_game->Player(), m_game->Lantern(), m_debugShowHitboxes);
#else
        m_renderer->DrawHeldLantern(m_game->Player(), m_game->Lantern());
#endif
        m_renderer->EndScene();
        if (m_screen == ScreenState::Playing)
        {
            m_hud->RenderBattery(m_game->Lantern().Charge(), m_game->SpareBatteries(),
                m_window->Width(), m_window->Height(), m_time.DeltaSeconds());
            if (const auto* note = m_game->ReadingNote())
                m_overlay->RenderNote(note->text, m_window->Width(), m_window->Height(), useLevelTextures);
            if (m_caughtSeconds)
            {
                const float progress = *m_caughtSeconds / GameOverTransitionSeconds;
                const float blur = glm::smoothstep(0.0f, 0.85f, progress);
                const float darkness = glm::smoothstep(0.0f, 1.0f, progress);
                m_overlay->RenderCaught(m_window->Width(), m_window->Height(), blur, darkness);
            }
        }
    }

    void Application::RenderTitle()
    {
        const auto& level = m_game->Level();
        const glm::vec3 doorCenter = level.ExitDoorCenter();

        Camera camera;
        // 2층 계단 오른쪽 난간 뒤에서 로비와 정문을 함께 내려다본다.
        camera.SetFovY(62.0f);
        camera.SetPosition(doorCenter + glm::vec3(4.3f, 4.325f, 19.8f));
        camera.LookAt(doorCenter + glm::vec3(-1.4f, 1.65f, 0.0f));

        glClearColor(0.015f, 0.021f, 0.019f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        m_renderer->BeginScene(camera, camera.Forward(), { 0.63f, 0.76f, 0.72f }, 38.0f, 0.78f);
        m_renderer->DrawLevel(true, &level);
        m_renderer->EndScene();

        m_overlay->RenderTitle(m_window->Width(), m_window->Height(), m_window->CursorNdc(),
            m_screen == ScreenState::Settings, m_sensitivityIndex);
    }

    void Application::Shutdown()
    {
        m_running = false;

        if (m_overlay)
            m_overlay->Shutdown();
        delete m_overlay;
        if (m_hud)
            m_hud->Shutdown();
        delete m_hud;
        delete m_game;

        if (m_renderer)
            m_renderer->Shutdown();
        delete m_renderer;

        if (m_window)
            m_window->Destroy();
        delete m_window;

        m_overlay  = nullptr;
        m_hud      = nullptr;
        m_game     = nullptr;
        m_renderer = nullptr;
        m_window   = nullptr;
    }
}
