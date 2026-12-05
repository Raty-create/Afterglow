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
    // 메뉴, 힌트 메모, 페이드와 게임 결과 화면을 그리는 2D 오버레이다.
    class ScreenOverlay
    {
    public:
        struct SettingsControl
        {
            enum class Action { None, Decrease, Increase, Back };
            Action action = Action::None;
            SettingRow row = SettingRow::Sensitivity;
        };

        bool Initialize();
        void Shutdown();

        // 커서 위치에 해당하는 메뉴 항목 조회
        static TitleMenuItem TitleItemAt(const glm::vec2& cursorNdc, int width, int height);
        static GameOverMenuItem GameOverItemAt(const glm::vec2& cursorNdc, int width, int height);
        static PauseMenuItem PauseItemAt(const glm::vec2& cursorNdc, int width, int height);
        static SettingsControl SettingsControlAt(const glm::vec2& cursorNdc, int width, int height, bool paused = false);
        static bool IsKeyGuideBackAt(const glm::vec2& cursorNdc, int width, int height);

        // 타이틀, 설정, 일시정지 메뉴 그리기
        void RenderTitle(int width, int height, const glm::vec2& cursorNdc, bool showSettings,
                         const SettingIndices& settings) const;
        void RenderPause(int width, int height, const glm::vec2& cursorNdc, bool showSettings,
                         const SettingIndices& settings) const;
        void RenderKeyGuide(int width, int height, const glm::vec2& cursorNdc) const;

        // 페이드, 힌트 메모, 붙잡힘 연출
        void RenderFade(float opacity) const;
        void RenderNote(std::wstring_view text, int width, int height, bool useLevelTextures);
        void RenderCaught(int width, int height, float blur, float darkness);

        // 결과 화면 그리기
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

        struct KeyGuideRow
        {
            OverlayTexture key;
            OverlayTexture action;
        };

        // 이미지 로딩과 OpenGL 텍스처 업로드
        static OverlayTexture LoadPng(const wchar_t* path);
        static OverlayTexture UploadTexture(int width, int height, GLint internalFormat,
                                            GLenum format, const unsigned char* pixels);

        // 폰트 로딩과 글자 마스크 생성
        static OverlayTexture CreateTextMask(const wchar_t* text, const wchar_t* fontFace,
                                             int fontHeight, int letterSpacing);
        bool InitializeText();
        void ReleaseNoteFont();
        void UpdateNoteText(std::wstring_view text, int contentWidth);

        // 2D 그리기 상태와 사각형·텍스처 렌더링
        void BeginDraw() const;
        void EndDraw() const;
        void DrawMenuPanel(const glm::vec2& halfSize, const glm::vec2& pixelToNdc) const;
        void DrawTitleLogo(const glm::vec2& pixelToNdc, float centerY) const;
        void DrawSettingsControls(SettingsControl hovered, const glm::vec2& pixelToNdc,
                                  const glm::vec2& offset, const SettingIndices& settings) const;
        void DrawQuad(const glm::vec2& center, const glm::vec2& halfSize, const glm::vec4& color) const;
        void DrawTexture(const OverlayTexture& texture, const glm::vec2& center,
                         const glm::vec2& pixelToNdc, const glm::vec4& color) const;

        // 오버레이 셰이더와 사각형 정점 버퍼
        Shader m_shader;
        GLuint m_vao = 0;
        GLuint m_vbo = 0;

        // 화면 이미지와 붙잡힘 효과용 장면 캡처
        OverlayTexture m_title;
        OverlayTexture m_gameOver;
        OverlayTexture m_notePaper;
        OverlayTexture m_sceneCapture;

        // 메뉴, 감도, 음량의 글자 텍스처
        std::array<OverlayTexture, static_cast<std::size_t>(TitleMenuItem::Count)> m_menu;
        std::array<OverlayTexture, static_cast<std::size_t>(GameOverMenuItem::Count)> m_gameOverMenu;
        OverlayTexture m_pauseTitle;
        OverlayTexture m_resumeLabel;
        std::array<OverlayTexture, static_cast<std::size_t>(SettingRow::Count)> m_settingTitles;
        std::array<OverlayTexture, config::MouseSensitivityPercent.size()> m_sensitivityLabels;
        std::array<OverlayTexture, config::VolumePercent.size()> m_volumeLabels;
        OverlayTexture m_decreaseSetting;
        OverlayTexture m_increaseSetting;
        OverlayTexture m_back;
        std::array<KeyGuideRow, 9> m_keyGuideRows;

        // 메모 폰트와 마지막으로 렌더링한 본문 캐시
        void* m_noteFont = nullptr;
        std::wstring m_cachedNote;
        std::vector<OverlayTexture> m_noteLines;
    };
}
