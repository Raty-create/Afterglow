#include "ui/ScreenOverlay.h"

#include "game/Note.h"
#include "render/PngImage.h"

#include <algorithm>
#include <iostream>
#include <span>

namespace ag
{
    namespace
    {
        constexpr float LayoutWidth = 820.0f;
        constexpr float MaxWidthRatio = 0.86f;
        constexpr float TitleWidth = 960.0f;
        constexpr float MenuFirstRow = -27.0f;
        constexpr float MenuRowSpacing = 51.0f;
        constexpr glm::vec2 PauseItemSize{ 286.0f, 44.0f };
        constexpr glm::vec2 KeyGuideBackCenter{ 0.0f, -226.0f };
        constexpr glm::vec2 KeyGuideBackSize{ 148.0f, 42.0f };
        constexpr glm::vec2 PauseSettingsOffset{ 0.0f, 96.0f };
        constexpr glm::vec4 TitleMenuColor{ 0.66f, 0.68f, 0.66f, 1.0f };
        constexpr glm::vec4 MenuHighlightColor{ 0.87f, 0.99f, 0.88f, 1.0f };
        constexpr float SettingsLabelX = -96.0f;
        constexpr float SettingsDecreaseX = 12.0f;
        constexpr float SettingsValueX = 70.0f;
        constexpr float SettingsIncreaseX = 128.0f;
        constexpr glm::vec2 SettingsBackCenter{ 0.0f, MenuFirstRow - 3.0f * MenuRowSpacing };
        constexpr int NoteWidth = 480;
        constexpr float NoteHeight = NoteWidth * 297.0f / 210.0f;
        constexpr int NoteMargin = 36;
        constexpr float NoteRowHeight = 29.0f;

        glm::vec2 PixelToNdc(int width, int height)
        {
            const float scale = std::min(height / 900.0f, width * MaxWidthRatio / LayoutWidth);
            return { 2.0f * scale / width, 2.0f * scale / height };
        }

        glm::vec2 MenuItemCenter(std::size_t index)
        {
            return { 0.0f, MenuFirstRow - MenuRowSpacing * index };
        }

        glm::vec2 GameOverItemCenter(std::size_t index)
        {
            return { 0.0f, -70.0f - MenuRowSpacing * index };
        }

        glm::vec2 PauseItemCenter(std::size_t index)
        {
            return { 0.0f, 74.0f - MenuRowSpacing * index };
        }

        glm::vec2 SettingCenter(std::size_t index, float x)
        {
            return { x, MenuFirstRow - MenuRowSpacing * index };
        }

        bool Contains(const glm::vec2& cursorNdc, const glm::vec2& center,
            const glm::vec2& size, const glm::vec2& pixelToNdc)
        {
            return glm::all(glm::lessThanEqual(glm::abs(cursorNdc - center * pixelToNdc),
                size * pixelToNdc * 0.5f));
        }
    }

    TitleMenuItem ScreenOverlay::TitleItemAt(const glm::vec2& cursorNdc, int width, int height)
    {
        if (width <= 0 || height <= 0)
            return TitleMenuItem::Count;

        const auto pixelToNdc = PixelToNdc(width, height);
        for (std::size_t i = 0; i < static_cast<std::size_t>(TitleMenuItem::Count); ++i)
            if (Contains(cursorNdc, MenuItemCenter(i), { 138.0f, 44.0f }, pixelToNdc))
                return static_cast<TitleMenuItem>(i);
        return TitleMenuItem::Count;
    }

    GameOverMenuItem ScreenOverlay::GameOverItemAt(const glm::vec2& cursorNdc, int width, int height)
    {
        if (width <= 0 || height <= 0)
            return GameOverMenuItem::Count;

        const auto pixelToNdc = PixelToNdc(width, height);
        for (std::size_t i = 0; i < static_cast<std::size_t>(GameOverMenuItem::Count); ++i)
            if (Contains(cursorNdc, GameOverItemCenter(i), { 240.0f, 44.0f }, pixelToNdc))
                return static_cast<GameOverMenuItem>(i);
        return GameOverMenuItem::Count;
    }

    PauseMenuItem ScreenOverlay::PauseItemAt(const glm::vec2& cursorNdc, int width, int height)
    {
        if (width <= 0 || height <= 0)
            return PauseMenuItem::Count;

        const auto pixelToNdc = PixelToNdc(width, height);
        for (std::size_t i = 0; i < static_cast<std::size_t>(PauseMenuItem::Count); ++i)
            if (Contains(cursorNdc, PauseItemCenter(i), PauseItemSize, pixelToNdc))
                return static_cast<PauseMenuItem>(i);
        return PauseMenuItem::Count;
    }

    ScreenOverlay::SettingsControl ScreenOverlay::SettingsControlAt(const glm::vec2& cursorNdc,
        int width, int height, bool paused)
    {
        if (width <= 0 || height <= 0)
            return {};

        const auto pixelToNdc = PixelToNdc(width, height);
        const auto offset = paused ? PauseSettingsOffset : glm::vec2(0.0f);
        constexpr glm::vec2 adjustSize{ 40.0f, 40.0f };
        using Action = SettingsControl::Action;
        for (std::size_t i = 0; i < static_cast<std::size_t>(SettingRow::Count); ++i)
        {
            const auto row = static_cast<SettingRow>(i);
            if (Contains(cursorNdc, SettingCenter(i, SettingsDecreaseX) + offset, adjustSize, pixelToNdc))
                return { Action::Decrease, row };
            if (Contains(cursorNdc, SettingCenter(i, SettingsIncreaseX) + offset, adjustSize, pixelToNdc))
                return { Action::Increase, row };
        }
        if (Contains(cursorNdc, SettingsBackCenter + offset, { 112.0f, 44.0f }, pixelToNdc))
            return { Action::Back };
        return {};
    }

    bool ScreenOverlay::IsKeyGuideBackAt(const glm::vec2& cursorNdc, int width, int height)
    {
        return width > 0 && height > 0
            && Contains(cursorNdc, KeyGuideBackCenter, KeyGuideBackSize, PixelToNdc(width, height));
    }

    ScreenOverlay::OverlayTexture ScreenOverlay::LoadPng(const wchar_t* path)
    {
        GLint maxTextureSize = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTextureSize);
        const auto image = DecodePng(path, maxTextureSize);
        if (image.pixels.empty())
            return {};

        return UploadTexture(image.width, image.height, GL_RGBA8, GL_RGBA, image.pixels.data());
    }

    ScreenOverlay::OverlayTexture ScreenOverlay::UploadTexture(int width, int height, GLint internalFormat,
        GLenum format, const unsigned char* pixels)
    {
        OverlayTexture texture{ 0, width, height };
        glGenTextures(1, &texture.texture);
        if (!texture.texture)
            return {};

        glBindTexture(GL_TEXTURE_2D, texture.texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        GLint unpackAlignment = 0;
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &unpackAlignment);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0, format, GL_UNSIGNED_BYTE, pixels);
        glPixelStorei(GL_UNPACK_ALIGNMENT, unpackAlignment);
        glBindTexture(GL_TEXTURE_2D, 0);
        return texture;
    }

    bool ScreenOverlay::Initialize()
    {
        if (!m_shader.LoadFromFiles("shaders/ui.vert", "shaders/ui.frag"))
            return false;

        glGenVertexArrays(1, &m_vao);
        glGenBuffers(1, &m_vbo);
        if (!m_vao || !m_vbo)
            return false;

        glBindVertexArray(m_vao);
        glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
        glBufferData(GL_ARRAY_BUFFER, 4 * sizeof(glm::vec4), nullptr, GL_DYNAMIC_DRAW);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(glm::vec4), nullptr);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(glm::vec4),
            reinterpret_cast<const void*>(sizeof(glm::vec2)));
        glEnableVertexAttribArray(1);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        m_title = LoadPng(L"assets/textures/afterglow-title-v4.png");
        if (!m_title.texture)
        {
            std::cerr << "Cannot load title image: assets/textures/afterglow-title-v4.png\n";
            return false;
        }
        m_gameOver = LoadPng(L"assets/textures/game-over.png");
        if (!m_gameOver.texture)
        {
            std::cerr << "Cannot load Game Over image: assets/textures/game-over.png\n";
            return false;
        }
        m_notePaper = LoadPng(L"assets/textures/lever-hint-note-color.png");
        if (!m_notePaper.texture)
        {
            std::cerr << "Cannot load note paper image: assets/textures/lever-hint-note-color.png\n";
            return false;
        }

        return InitializeText();
    }

    void ScreenOverlay::Shutdown()
    {
        const auto deleteTexture = [](OverlayTexture& texture)
        {
            glDeleteTextures(1, &texture.texture);
            texture = {};
        };
        deleteTexture(m_title);
        deleteTexture(m_gameOver);
        deleteTexture(m_notePaper);
        deleteTexture(m_sceneCapture);
        for (auto& item : m_menu)
            deleteTexture(item);
        for (auto& item : m_gameOverMenu)
            deleteTexture(item);
        deleteTexture(m_pauseTitle);
        deleteTexture(m_resumeLabel);
        for (auto& label : m_sensitivityLabels)
            deleteTexture(label);
        for (auto& label : m_volumeLabels)
            deleteTexture(label);
        for (auto& label : m_settingTitles)
            deleteTexture(label);
        for (auto& line : m_noteLines)
            deleteTexture(line);
        m_noteLines.clear();
        m_cachedNote.clear();
        ReleaseNoteFont();
        deleteTexture(m_decreaseSetting);
        deleteTexture(m_increaseSetting);
        deleteTexture(m_back);
        for (auto& row : m_keyGuideRows)
        {
            deleteTexture(row.key);
            deleteTexture(row.action);
        }
        glDeleteBuffers(1, &m_vbo);
        glDeleteVertexArrays(1, &m_vao);
        m_vbo = 0;
        m_vao = 0;
        m_shader.Destroy();
    }

    void ScreenOverlay::DrawTexture(const OverlayTexture& texture, const glm::vec2& center,
        const glm::vec2& pixelToNdc, const glm::vec4& color) const
    {
        const glm::vec2 halfSize = glm::vec2(texture.width, texture.height) * pixelToNdc * 0.5f;
        glBindTexture(GL_TEXTURE_2D, texture.texture);
        DrawQuad(center, halfSize, color);
    }

    void ScreenOverlay::DrawQuad(const glm::vec2& center, const glm::vec2& halfSize, const glm::vec4& color) const
    {
        const glm::vec2 min = center - halfSize;
        const glm::vec2 max = center + halfSize;
        // 텍스처 데이터의 첫 번째 행은 화면 위쪽이다.
        const glm::vec4 vertices[] = {
            { min.x, min.y, 0.0f, 1.0f }, { max.x, min.y, 1.0f, 1.0f },
            { min.x, max.y, 0.0f, 0.0f }, { max.x, max.y, 1.0f, 0.0f }
        };
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices);
        m_shader.SetVec4("uColor", color);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }

    void ScreenOverlay::BeginDraw() const
    {
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        m_shader.Use();
        m_shader.SetInt("uTexture", 0);
        m_shader.SetFloat("uFillRightPx", 0.0f);
        glActiveTexture(GL_TEXTURE0);
        glBindVertexArray(m_vao);
        glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    }

    void ScreenOverlay::EndDraw() const
    {
        glBindTexture(GL_TEXTURE_2D, 0);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glDisable(GL_BLEND);
    }

    void ScreenOverlay::DrawTitleLogo(const glm::vec2& pixelToNdc, float centerY) const
    {
        const float logoWidth = std::min(TitleWidth, 2.0f * MaxWidthRatio / pixelToNdc.x);
        m_shader.SetInt("uTextureMode", 2);
        DrawTexture(m_title, { 0.0f, centerY * pixelToNdc.y },
            pixelToNdc * (logoWidth / m_title.width), glm::vec4(1.0f));
    }

    void ScreenOverlay::DrawSettingsControls(SettingsControl hovered, const glm::vec2& pixelToNdc,
        const glm::vec2& offset, const SettingIndices& settings) const
    {
        constexpr glm::vec4 disabled{ 0.36f, 0.38f, 0.37f, 1.0f };
        using Action = SettingsControl::Action;
        const auto buttonColor = [&](Action action, SettingRow row, bool enabled)
        {
            if (!enabled)
                return disabled;
            return action == hovered.action && row == hovered.row ? MenuHighlightColor : TitleMenuColor;
        };
        for (std::size_t i = 0; i < m_settingTitles.size(); ++i)
        {
            const auto row = static_cast<SettingRow>(i);
            const auto index = settings[i];
            const std::span<const OverlayTexture> values = row == SettingRow::Sensitivity
                ? std::span<const OverlayTexture>(m_sensitivityLabels) : std::span<const OverlayTexture>(m_volumeLabels);
            DrawTexture(m_settingTitles[i], (SettingCenter(i, SettingsLabelX) + offset) * pixelToNdc, pixelToNdc, TitleMenuColor);
            DrawTexture(values[index], (SettingCenter(i, SettingsValueX) + offset) * pixelToNdc, pixelToNdc, MenuHighlightColor);
            DrawTexture(m_decreaseSetting, (SettingCenter(i, SettingsDecreaseX) + offset) * pixelToNdc, pixelToNdc,
                buttonColor(Action::Decrease, row, index > 0));
            DrawTexture(m_increaseSetting, (SettingCenter(i, SettingsIncreaseX) + offset) * pixelToNdc, pixelToNdc,
                buttonColor(Action::Increase, row, index + 1 < values.size()));
        }
        const glm::vec4 backColor = hovered.action == Action::Back ? MenuHighlightColor : TitleMenuColor;
        DrawTexture(m_back, (SettingsBackCenter + offset) * pixelToNdc, pixelToNdc, backColor);
    }

    void ScreenOverlay::RenderTitle(int width, int height, const glm::vec2& cursorNdc, bool showSettings,
        const SettingIndices& settings) const
    {
        if (width <= 0 || height <= 0)
            return;

        BeginDraw();
        const auto pixelToNdc = PixelToNdc(width, height);
        DrawTitleLogo(pixelToNdc, 158.0f);

        m_shader.SetInt("uTextureMode", 1);
        if (showSettings)
        {
            const auto hovered = SettingsControlAt(cursorNdc, width, height);
            DrawSettingsControls(hovered, pixelToNdc, glm::vec2(0.0f), settings);
        }
        else
        {
            const auto hovered = TitleItemAt(cursorNdc, width, height);
            for (std::size_t i = 0; i < m_menu.size(); ++i)
            {
                const auto& color = i == static_cast<std::size_t>(hovered) ? MenuHighlightColor : TitleMenuColor;
                DrawTexture(m_menu[i], MenuItemCenter(i) * pixelToNdc, pixelToNdc, color);
            }
        }

        EndDraw();
    }

    void ScreenOverlay::RenderPause(int width, int height, const glm::vec2& cursorNdc, bool showSettings,
        const SettingIndices& settings) const
    {
        if (width <= 0 || height <= 0)
            return;

        const auto pixelToNdc = PixelToNdc(width, height);
        const glm::vec2 panelHalfSize{ 174.0f, showSettings ? 146.0f : 174.0f };
        const auto& settingsLabel = m_menu[static_cast<std::size_t>(TitleMenuItem::Settings)];
        constexpr glm::vec4 headingColor{ 0.84f, 0.86f, 0.83f, 1.0f };

        BeginDraw();
        DrawMenuPanel(panelHalfSize, pixelToNdc);

        if (showSettings)
        {
            m_shader.SetInt("uTextureMode", 1);
            DrawTexture(settingsLabel, glm::vec2(0.0f, 115.0f) * pixelToNdc, 1.25f * pixelToNdc, headingColor);
            DrawSettingsControls(SettingsControlAt(cursorNdc, width, height, true), pixelToNdc,
                PauseSettingsOffset, settings);
            EndDraw();
            return;
        }

        const auto hovered = PauseItemAt(cursorNdc, width, height);
        if (hovered != PauseMenuItem::Count)
            DrawQuad(PauseItemCenter(static_cast<std::size_t>(hovered)) * pixelToNdc,
                PauseItemSize * pixelToNdc * 0.5f, { 0.13f, 0.17f, 0.15f, 1.0f });

        m_shader.SetInt("uTextureMode", 1);
        DrawTexture(m_pauseTitle, glm::vec2(0.0f, 135.0f) * pixelToNdc, pixelToNdc, headingColor);
        const std::array<const OverlayTexture*, static_cast<std::size_t>(PauseMenuItem::Count)> labels{
            &m_resumeLabel,
            &settingsLabel,
            &m_menu[static_cast<std::size_t>(TitleMenuItem::KeyGuide)],
            &m_gameOverMenu[static_cast<std::size_t>(GameOverMenuItem::Title)],
            &m_gameOverMenu[static_cast<std::size_t>(GameOverMenuItem::Quit)]
        };
        constexpr glm::vec4 normal{ 0.68f, 0.71f, 0.69f, 1.0f };
        for (std::size_t i = 0; i < labels.size(); ++i)
        {
            const auto& color = i == static_cast<std::size_t>(hovered) ? MenuHighlightColor : normal;
            DrawTexture(*labels[i], PauseItemCenter(i) * pixelToNdc, pixelToNdc, color);
        }
        EndDraw();
    }

    void ScreenOverlay::DrawMenuPanel(const glm::vec2& halfSize, const glm::vec2& pixelToNdc) const
    {
        m_shader.SetInt("uTextureMode", 0);
        DrawQuad(glm::vec2(0.0f), glm::vec2(1.0f), { 0.0f, 0.0f, 0.0f, 0.58f });
        DrawQuad(glm::vec2(0.0f), halfSize * pixelToNdc, { 0.20f, 0.22f, 0.21f, 1.0f });
        DrawQuad(glm::vec2(0.0f), (halfSize - glm::vec2(1.0f)) * pixelToNdc, { 0.065f, 0.075f, 0.070f, 1.0f });
    }

    void ScreenOverlay::RenderKeyGuide(int width, int height, const glm::vec2& cursorNdc) const
    {
        if (width <= 0 || height <= 0)
            return;

        const auto pixelToNdc = PixelToNdc(width, height);
        const bool hovered = IsKeyGuideBackAt(cursorNdc, width, height);
        constexpr glm::vec4 keyBackground{ 0.115f, 0.14f, 0.125f, 1.0f };
        constexpr glm::vec4 actionColor{ 0.78f, 0.80f, 0.78f, 1.0f };
        constexpr float firstRowY = 172.0f;
        constexpr float rowSpacing = 40.0f;
        constexpr float keyX = -193.0f;
        constexpr float actionLeft = -73.0f;

        BeginDraw();
        DrawMenuPanel({ 316.0f, 270.0f }, pixelToNdc);
        DrawQuad(glm::vec2(0.0f, 205.0f) * pixelToNdc, glm::vec2(284.0f, 0.5f) * pixelToNdc,
            { 0.20f, 0.24f, 0.22f, 1.0f });
        for (std::size_t i = 0; i < m_keyGuideRows.size(); ++i)
        {
            const float y = firstRowY - rowSpacing * i;
            DrawQuad(glm::vec2(keyX, y) * pixelToNdc, glm::vec2(92.0f, 15.0f) * pixelToNdc, keyBackground);
        }
        DrawQuad(KeyGuideBackCenter * pixelToNdc, KeyGuideBackSize * pixelToNdc * 0.5f,
            hovered ? glm::vec4(0.19f, 0.25f, 0.21f, 1.0f) : keyBackground);

        m_shader.SetInt("uTextureMode", 1);
        const auto& heading = m_menu[static_cast<std::size_t>(TitleMenuItem::KeyGuide)];
        DrawTexture(heading, glm::vec2(0.0f, 235.0f) * pixelToNdc, 1.38f * pixelToNdc, MenuHighlightColor);
        for (std::size_t i = 0; i < m_keyGuideRows.size(); ++i)
        {
            const float y = firstRowY - rowSpacing * i;
            const auto& row = m_keyGuideRows[i];
            DrawTexture(row.key, glm::vec2(keyX, y) * pixelToNdc, pixelToNdc, MenuHighlightColor);
            DrawTexture(row.action, glm::vec2(actionLeft + 0.5f * row.action.width, y) * pixelToNdc,
                pixelToNdc, actionColor);
        }
        DrawTexture(m_back, KeyGuideBackCenter * pixelToNdc, pixelToNdc, hovered ? MenuHighlightColor : actionColor);
        EndDraw();
    }

    void ScreenOverlay::RenderFade(float opacity) const
    {
        if (opacity <= 0.0f)
            return;

        BeginDraw();
        m_shader.SetInt("uTextureMode", 0);
        DrawQuad(glm::vec2(0.0f), glm::vec2(1.0f), { 0.0f, 0.0f, 0.0f, opacity });
        EndDraw();
    }

    void ScreenOverlay::RenderNote(std::wstring_view text, int width, int height, bool useLevelTextures)
    {
        if (width <= 0 || height <= 0 || text.empty())
            return;

        if (m_cachedNote != text)
            UpdateNoteText(text, NoteWidth - 2 * NoteMargin);

        const float scale = std::min(0.88f * width / NoteWidth, 0.84f * height / NoteHeight);
        const glm::vec2 pixelToNdc{ 2.0f * scale / width, 2.0f * scale / height };

        BeginDraw();
        m_shader.SetInt("uTextureMode", 0);
        DrawQuad(glm::vec2(0.0f), glm::vec2(1.0f), { 0.0f,0.0f,0.0f,0.72f });
        const glm::vec2 paperSize = glm::vec2(NoteWidth, NoteHeight) * pixelToNdc;
        if (useLevelTextures)
        {
            m_shader.SetInt("uTextureMode", 2);
            DrawTexture(m_notePaper, glm::vec2(0.0f), paperSize / glm::vec2(m_notePaper.width, m_notePaper.height),
                glm::vec4(1.0f));
        }
        else
        {
            DrawQuad(glm::vec2(0.0f), paperSize * 0.5f, glm::vec4(Note::PaperColor, 1.0f));
        }

        m_shader.SetInt("uTextureMode", 1);
        constexpr glm::vec4 ink{ 0.09f, 0.09f, 0.085f, 1.0f };
        constexpr glm::vec4 footerInk{ 0.21f, 0.20f, 0.19f, 1.0f };
        constexpr float left = -NoteWidth * 0.5f + NoteMargin;
        float y = NoteHeight * 0.5f - NoteMargin - NoteRowHeight * 0.5f;
        for (std::size_t i = 0; i + 1 < m_noteLines.size(); ++i)
        {
            const auto& line = m_noteLines[i];
            if (line.texture)
                DrawTexture(line, glm::vec2(left + line.width * 0.5f, y) * pixelToNdc,
                    pixelToNdc, ink);
            y -= NoteRowHeight;
        }
        const float footerY = -NoteHeight * 0.5f + NoteMargin;
        if (const auto& closeHint = m_noteLines.back(); closeHint.texture)
            DrawTexture(closeHint, { 0.0f, footerY * pixelToNdc.y }, pixelToNdc, footerInk);

        EndDraw();
    }

    void ScreenOverlay::RenderCaught(int width, int height, float blur, float darkness)
    {
        if (width <= 0 || height <= 0 || (blur <= 0.0f && darkness <= 0.0f))
            return;

        if (m_sceneCapture.width != width || m_sceneCapture.height != height)
        {
            glDeleteTextures(1, &m_sceneCapture.texture);
            m_sceneCapture = UploadTexture(width, height, GL_RGB8, GL_RGB, nullptr);
        }

        if (!m_sceneCapture.texture)
        {
            RenderFade(darkness);
            return;
        }

        BeginDraw();
        glBindTexture(GL_TEXTURE_2D, m_sceneCapture.texture);
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, width, height);
        m_shader.SetInt("uTextureMode", 3);
        m_shader.SetFloat("uBlurRadius", 15.0f * (height / 1080.0f) * blur);
        DrawQuad(glm::vec2(0.0f), glm::vec2(1.0f), glm::vec4(glm::vec3(1.0f - darkness), 1.0f));
        EndDraw();
    }

    void ScreenOverlay::RenderGameOver(int width, int height, const glm::vec2& cursorNdc,
        float imageOpacity, float menuOpacity) const
    {
        if (width <= 0 || height <= 0)
            return;

        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        if (imageOpacity <= 0.0f)
            return;

        constexpr float preferredWidth = 850.0f;
        constexpr float centerY = 130.0f;
        const auto pixelToNdc = PixelToNdc(width, height);
        const float imageWidth = std::min(preferredWidth, 2.0f * MaxWidthRatio / pixelToNdc.x);
        BeginDraw();
        m_shader.SetInt("uTextureMode", 2);
        DrawTexture(m_gameOver, { 0.0f, centerY * pixelToNdc.y },
            pixelToNdc * (imageWidth / m_gameOver.width), { 1.0f, 1.0f, 1.0f, imageOpacity });

        if (menuOpacity > 0.0f)
        {
            const auto hovered = menuOpacity >= 1.0f ? GameOverItemAt(cursorNdc, width, height) : GameOverMenuItem::Count;
            const glm::vec3 normal{ 0.72f, 0.68f, 0.67f };
            const glm::vec3 highlight{ 0.99f, 0.66f, 0.63f };
            m_shader.SetInt("uTextureMode", 1);
            for (std::size_t i = 0; i < m_gameOverMenu.size(); ++i)
            {
                const auto& color = i == static_cast<std::size_t>(hovered) ? highlight : normal;
                DrawTexture(m_gameOverMenu[i], GameOverItemCenter(i) * pixelToNdc, pixelToNdc,
                    glm::vec4(color, menuOpacity));
            }
        }

        EndDraw();
    }

    void ScreenOverlay::RenderEscaped(int width, int height) const
    {
        if (width <= 0 || height <= 0)
            return;

        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        BeginDraw();
        DrawTitleLogo(PixelToNdc(width, height), 0.0f);
        EndDraw();
    }
}
