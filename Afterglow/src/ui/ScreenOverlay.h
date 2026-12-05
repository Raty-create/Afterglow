#pragma once

#include "core/Config.h"
#include "core/ScreenState.h"
#include "render/Shader.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace ag
{
    // 플레이 이외의 화면(타이틀/게임오버/탈출 성공)에 표시되는 2D 오버레이.
    class ScreenOverlay
    {
    public:
        enum class SettingsControl { None, Decrease, Increase, Back };

        bool Initialize();
        void Shutdown();

        static TitleMenuItem TitleItemAt(const glm::vec2& cursorNdc, int width, int height);
        static GameOverMenuItem GameOverItemAt(const glm::vec2& cursorNdc, int width, int height);
        static SettingsControl SettingsControlAt(const glm::vec2& cursorNdc, int width, int height);
        void RenderTitle(int width, int height, const glm::vec2& cursorNdc, bool showSettings,
                         std::size_t sensitivityIndex) const;
        void RenderFade(float opacity) const;
        void RenderNote(std::wstring_view text, int width, int height, bool useLevelTextures);
        void RenderCaught(int width, int height, float blur, float darkness);
        void RenderGameOver(int width, int height, const glm::vec2& cursorNdc,
                            float imageOpacity, float menuOpacity) const;
        void RenderEscaped(int width, int height) const;

    private:
        struct OverlayTexture
        {
            GLuint texture = 0;
            int width = 0;
            int height = 0;
        };

        static OverlayTexture LoadPng(const wchar_t* path);
        static OverlayTexture CreateTextMask(const wchar_t* text, const wchar_t* fontFace,
                                             int fontHeight, int letterSpacing);
        static OverlayTexture UploadTexture(int width, int height, GLint internalFormat,
                                            GLenum format, const unsigned char* pixels);
        void BeginDraw() const;
        void EndDraw() const;
        void DrawTitleLogo(const glm::vec2& pixelToNdc, float centerY) const;
        void DrawQuad(const glm::vec2& center, const glm::vec2& halfSize, const glm::vec4& color) const;
        void DrawTexture(const OverlayTexture& texture, const glm::vec2& center,
                         const glm::vec2& pixelToNdc, const glm::vec4& color) const;

        Shader m_shader;
        GLuint m_vao = 0;
        GLuint m_vbo = 0;
        OverlayTexture m_title;
        OverlayTexture m_gameOver;
        OverlayTexture m_notePaper;
        OverlayTexture m_sceneCapture;
        std::array<OverlayTexture, static_cast<std::size_t>(TitleMenuItem::Count)> m_menu;
        std::array<OverlayTexture, static_cast<std::size_t>(GameOverMenuItem::Count)> m_gameOverMenu;
        std::array<OverlayTexture, config::MouseSensitivityPercent.size()> m_sensitivityLabels;
        OverlayTexture m_sensitivityTitle;
        OverlayTexture m_decreaseSensitivity;
        OverlayTexture m_increaseSensitivity;
        OverlayTexture m_back;
        void* m_noteFont = nullptr;
        std::wstring m_cachedNote;
        std::vector<OverlayTexture> m_noteLines;
    };
}
