#include "core/Application.h"

#include "core/Config.h"
#include "game/Game.h"
#include "platform/Window.h"
#include "render/Camera.h"
#include "render/Renderer.h"
#include "ui/HUD.h"
#include "ui/ScreenOverlay.h"

#include <span>

namespace ag
{
    namespace
    {
        constexpr float ScreenFadeOutSeconds = 1.05f;
        constexpr float ScreenFadeInSeconds = 1.25f;
        constexpr float GameOverTransitionSeconds = 3.2f;
        constexpr float GameOverImageFadeSeconds = 1.2f;
        constexpr float GameOverMenuFadeSeconds = 0.7f;
        constexpr float EscapeLeadInSeconds = 0.90f;
        constexpr float EscapeAudioSeconds = 6.20f;
        constexpr float EscapeLogoHoldSeconds = 3.0f;
    }

    Application::Application()
        : m_settingIndices{ config::MouseSensitivityPercent.size() / 2,
            config::VolumePercent.size() - 1, config::VolumePercent.size() - 1 }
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

        m_audio.Initialize();
        m_audio.PlayTitleAmbience();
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

            m_time.Tick(m_screen != ScreenState::Paused);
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

        if (m_screen == ScreenState::KeyGuide)
        {
            UpdateKeyGuide();
            return;
        }

        if (m_screen == ScreenState::Title)
        {
            UpdateTitleMenu();
            return;
        }

        if (m_screen == ScreenState::Paused)
        {
            m_audio.UpdateChaseMusic(!m_caughtSeconds && m_game->Monster().IsChasing(), deltaSeconds);
            UpdatePauseMenu();
            return;
        }

        if (m_screen == ScreenState::Escaped)
        {
            m_escapeLogoHoldSeconds += deltaSeconds;
            if (m_escapeLogoHoldSeconds >= EscapeLogoHoldSeconds)
                BeginFadeOut(ScreenState::Title);
            return;
        }

        if (m_screen == ScreenState::Playing)
        {
            if (m_input.WasKeyPressed(GLFW_KEY_ESCAPE) && !m_game->ReadingNote() && !m_escapeLeadInSeconds)
            {
                m_screen = ScreenState::Paused;
                m_pausePage = PausePage::Menu;
                m_window->ReleaseCursor();
                m_audio.StopFootsteps();
                return;
            }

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

#if defined(_DEBUG) || defined(AFTERGLOW_DEMO_CONTROLS)
            if (m_input.WasKeyPressed(GLFW_KEY_L))
                m_debugUnlit = !m_debugUnlit;
            if (m_input.WasKeyPressed(GLFW_KEY_T))
                m_debugDisableTextures = !m_debugDisableTextures;
            if (m_input.WasKeyPressed(GLFW_KEY_H))
                m_debugShowHitboxes = !m_debugShowHitboxes;
#endif
            const auto footstep = m_game->Update(deltaSeconds, m_input);

            if (m_game->IsEscaped())
            {
                if (!m_escapeLeadInSeconds.has_value())
                {
                    m_escapeLeadInSeconds = 0.0f;
                    m_audio.PlayEscape();
                    return;
                }

                *m_escapeLeadInSeconds += deltaSeconds;
                if (*m_escapeLeadInSeconds >= EscapeLeadInSeconds)
                {
                    BeginFadeOut(ScreenState::Escaped);
                    m_transitionSeconds = *m_escapeLeadInSeconds - EscapeLeadInSeconds;
                    m_escapeLeadInSeconds.reset();
                }
            }
            else if (m_game->IsCaught())
            {
                m_audio.Stop();
                m_caughtSeconds = 0.0f;
            }
            else
            {
                m_audio.UpdateChaseMusic(m_game->Monster().IsChasing(), deltaSeconds);
                if (footstep)
                    m_audio.PlayFootstep(*footstep);
            }
        }
        else if (m_screen == ScreenState::GameOver)
        {
            if (m_input.WasKeyPressed(GLFW_KEY_ESCAPE))
                m_running = false;
            else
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
        case TitleMenuItem::KeyGuide:
            m_screen = ScreenState::KeyGuide;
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
            // 탈출 페이드가 끝나도 효과음이 잦아들 때까지 검은 화면을 유지한다.
            const float duration = m_transitionTarget == ScreenState::Escaped
                ? EscapeAudioSeconds - EscapeLeadInSeconds
                : ScreenFadeOutSeconds;
            if (m_transitionSeconds < duration)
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
        m_showEscapeAfterglow = target == ScreenState::Title && m_screen == ScreenState::Escaped;

        if (target == ScreenState::Playing || target == ScreenState::Title)
        {
            m_game->Reset();
            m_caughtSeconds.reset();
            m_escapeLeadInSeconds.reset();
        }

        if (target == ScreenState::Playing)
        {
            m_window->CaptureCursor();

            m_audio.PlayAmbience();
        }
        else if (target == ScreenState::Escaped)
            m_escapeLogoHoldSeconds = 0.0f;
        else if (target == ScreenState::Title)
        {
            m_window->ReleaseCursor();
            m_audio.PlayTitleAmbience();
        }

        m_screen = target;
        m_screenTransition = ScreenTransition::FadeIn;
        m_transitionSeconds = 0.0f;
    }

    void Application::UpdatePauseMenu()
    {
        if (m_pausePage == PausePage::Settings)
        {
            UpdateSettings();
            return;
        }
        if (m_pausePage == PausePage::KeyGuide)
        {
            UpdateKeyGuide();
            return;
        }

        auto item = PauseMenuItem::Count;
        if (m_input.WasKeyPressed(GLFW_KEY_ESCAPE))
            item = PauseMenuItem::Resume;
        else if (const auto click = m_input.MousePressPosition(GLFW_MOUSE_BUTTON_LEFT))
            item = ScreenOverlay::PauseItemAt(*click, m_window->Width(), m_window->Height());

        switch (item)
        {
        case PauseMenuItem::Resume:
            m_screen = ScreenState::Playing;
            m_window->CaptureCursor();
            break;
        case PauseMenuItem::Settings:
            m_pausePage = PausePage::Settings;
            break;
        case PauseMenuItem::KeyGuide:
            m_pausePage = PausePage::KeyGuide;
            break;
        case PauseMenuItem::Title:
            BeginFadeOut(ScreenState::Title);
            break;
        case PauseMenuItem::Quit:
            m_screen = ScreenState::Quit;
            m_running = false;
            break;
        case PauseMenuItem::Count:
            break;
        }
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
        const bool paused = m_screen == ScreenState::Paused;
        const auto click = m_input.MousePressPosition(GLFW_MOUSE_BUTTON_LEFT);
        using Action = ScreenOverlay::SettingsControl::Action;
        const auto control = click
            ? ScreenOverlay::SettingsControlAt(*click, m_window->Width(), m_window->Height(), paused)
            : ScreenOverlay::SettingsControl{};
        if (m_input.WasKeyPressed(GLFW_KEY_ESCAPE) || control.action == Action::Back)
        {
            if (paused)
                m_pausePage = PausePage::Menu;
            else
                m_screen = ScreenState::Title;
            return;
        }

        if (control.action == Action::None)
            return;

        auto& index = m_settingIndices[static_cast<std::size_t>(control.row)];
        const std::span<const int> options = control.row == SettingRow::Sensitivity
            ? std::span<const int>(config::MouseSensitivityPercent) : std::span<const int>(config::VolumePercent);
        const auto previousIndex = index;
        if (control.action == Action::Decrease && index > 0)
            --index;
        else if (control.action == Action::Increase && index + 1 < options.size())
            ++index;
        if (index == previousIndex)
            return;

        const float scale = options[index] / 100.0f;
        switch (control.row)
        {
        case SettingRow::Sensitivity:
            m_game->SetMouseSensitivity(config::MouseSensitivity * scale);
            break;
        case SettingRow::Music:
            m_audio.SetMusicVolume(scale);
            break;
        case SettingRow::Effects:
            m_audio.SetEffectsVolume(scale);
            break;
        case SettingRow::Count:
            break;
        }
    }

    void Application::UpdateKeyGuide()
    {
        const auto click = m_input.MousePressPosition(GLFW_MOUSE_BUTTON_LEFT);
        const bool clickedBack = click && ScreenOverlay::IsKeyGuideBackAt(*click, m_window->Width(), m_window->Height());
        if (!m_input.WasKeyPressed(GLFW_KEY_ESCAPE) && !clickedBack)
            return;

        if (m_screen == ScreenState::Paused)
            m_pausePage = PausePage::Menu;
        else
            m_screen = ScreenState::Title;
    }

    void Application::Render()
    {
        if (m_screen == ScreenState::Title || m_screen == ScreenState::Settings || m_screen == ScreenState::KeyGuide)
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
#if defined(_DEBUG) || defined(AFTERGLOW_DEMO_CONTROLS)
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
#if defined(_DEBUG) || defined(AFTERGLOW_DEMO_CONTROLS)
        if (m_debugShowHitboxes)
            m_renderer->DrawDebugHitboxes(*m_game);
        m_renderer->DrawHeldLantern(m_game->Player(), m_game->Lantern(), m_debugShowHitboxes);
#else
        m_renderer->DrawHeldLantern(m_game->Player(), m_game->Lantern());
#endif
        m_renderer->EndScene();
        const bool paused = m_screen == ScreenState::Paused;
        if (m_screen == ScreenState::Playing || paused)
        {
            const int width = m_window->Width();
            const int height = m_window->Height();
            m_hud->RenderBattery(m_game->Lantern().Charge(), m_game->SpareBatteries(),
                width, height, paused ? 0.0f : m_time.DeltaSeconds());
            if (const auto* note = m_game->ReadingNote())
                m_overlay->RenderNote(note->text, width, height, useLevelTextures);
            if (m_caughtSeconds)
            {
                const float progress = *m_caughtSeconds / GameOverTransitionSeconds;
                const float blur = glm::smoothstep(0.0f, 0.85f, progress);
                const float darkness = glm::smoothstep(0.0f, 1.0f, progress);
                m_overlay->RenderCaught(width, height, blur, darkness);
            }
            if (paused)
            {
                if (m_pausePage == PausePage::KeyGuide)
                    m_overlay->RenderKeyGuide(width, height, m_window->CursorNdc());
                else
                    m_overlay->RenderPause(width, height, m_window->CursorNdc(), m_pausePage == PausePage::Settings,
                        m_settingIndices);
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

        if (m_showEscapeAfterglow && m_screenTransition == ScreenTransition::FadeIn)
        {
            const float t = m_transitionSeconds;
            const float rise = glm::smoothstep(0.55f, 0.80f, t);
            const float fall = 1.0f - glm::smoothstep(0.85f, 1.20f, t);

            const glm::vec3 glowPosition = doorCenter + glm::vec3(-5.0f, -0.8f, 5.0f);

            m_renderer->SetTitleAfterglow(glowPosition, 0.28f * rise * fall);
        }

        m_renderer->DrawLevel(true, &level);
        m_renderer->EndScene();

        if (m_screen == ScreenState::KeyGuide)
            m_overlay->RenderKeyGuide(m_window->Width(), m_window->Height(), m_window->CursorNdc());
        else
            m_overlay->RenderTitle(m_window->Width(), m_window->Height(), m_window->CursorNdc(),
                m_screen == ScreenState::Settings, m_settingIndices);
    }

    void Application::Shutdown()
    {
        m_running = false;
        m_audio.Shutdown();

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
