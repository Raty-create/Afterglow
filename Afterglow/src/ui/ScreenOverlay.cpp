#include "ui/ScreenOverlay.h"

#include "game/Note.h"

#define NOMINMAX
#undef APIENTRY
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <fstream>
#include <iostream>
#include <sstream>
#include <iterator>
#include <limits>
#include <string>
#include <vector>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")

namespace ag
{
    namespace
    {
        constexpr float LayoutWidth = 820.0f;
        constexpr float MaxWidthRatio = 0.86f;
        constexpr float TitleWidth = 960.0f;
        constexpr float MenuFirstRow = -27.0f;
        constexpr float MenuRowSpacing = 51.0f;
        constexpr glm::vec2 DecreaseCenter{ -58.0f, MenuFirstRow - MenuRowSpacing };
        constexpr glm::vec2 IncreaseCenter{ 58.0f, MenuFirstRow - MenuRowSpacing };
        constexpr glm::vec2 BackCenter{ 0.0f, MenuFirstRow - 2.0f * MenuRowSpacing };
        constexpr auto MenuFontFace = L"Pretendard Medium";
        constexpr auto NoteFontFace = L"Noto Sans KR Light";
        constexpr int TextMaskPadding = 8;
        constexpr int NoteWidth = 480;
        constexpr float NoteHeight = NoteWidth * 297.0f / 210.0f;
        constexpr int NoteMargin = 36;
        constexpr int NoteFontHeight = 19;
        constexpr int NoteFooterFontHeight = 16;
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

        bool Contains(const glm::vec2& cursorNdc, const glm::vec2& center,
            const glm::vec2& size, const glm::vec2& pixelToNdc)
        {
            return glm::all(glm::lessThanEqual(glm::abs(cursorNdc - center * pixelToNdc),
                size * pixelToNdc * 0.5f));
        }

        HFONT CreateUiFont(const wchar_t* fontFace, int fontHeight)
        {
            return CreateFontW(-fontHeight, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                DEFAULT_PITCH, fontFace);
        }

        HANDLE LoadPrivateFont(const char* path)
        {
            std::ifstream file(path, std::ios::binary);
            std::vector<char> bytes{ std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
            if (bytes.empty() || bytes.size() > std::numeric_limits<DWORD>::max())
                return nullptr;

            DWORD fontCount = 0;
            return AddFontMemResourceEx(bytes.data(), static_cast<DWORD>(bytes.size()), nullptr, &fontCount);
        }

        std::vector<std::wstring> WrapNoteLines(std::wstring_view text)
        {
            std::vector<std::wstring> lines;
            const HDC dc = CreateCompatibleDC(nullptr);
            if (!dc)
                return lines;

            const HFONT font = CreateUiFont(NoteFontFace, NoteFontHeight);
            const auto previousFont = font ? SelectObject(dc, font) : nullptr;
            if (previousFont)
            {
                constexpr int maxWidth = NoteWidth - 2 * (NoteMargin + TextMaskPadding);
                std::wistringstream paragraphs{ std::wstring(text) };
                std::wstring paragraph;
                while (std::getline(paragraphs, paragraph))
                {
                    std::wstring_view remaining = paragraph;
                    if (remaining.empty())
                        lines.emplace_back();

                    while (!remaining.empty())
                    {
                        int fit = 0;
                        SIZE extent{};
                        if (!GetTextExtentExPointW(dc, remaining.data(), static_cast<int>(remaining.size()),
                                maxWidth, &fit, nullptr, &extent))
                            break;

                        auto count = std::min(remaining.size(), static_cast<std::size_t>(std::max(1, fit)));
                        if (count < remaining.size())
                        {
                            const auto space = remaining.rfind(L' ', count);
                            if (space != std::wstring_view::npos && space > 0)
                                count = space;
                        }

                        lines.emplace_back(remaining.substr(0, count));
                        remaining.remove_prefix(count);
                        const auto next = remaining.find_first_not_of(L' ');
                        remaining.remove_prefix(std::min(next, remaining.size()));
                    }
                }
                SelectObject(dc, previousFont);
            }
            if (font)
                DeleteObject(font);
            DeleteDC(dc);
            return lines;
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

    ScreenOverlay::SettingsControl ScreenOverlay::SettingsControlAt(const glm::vec2& cursorNdc,
        int width, int height)
    {
        if (width <= 0 || height <= 0)
            return SettingsControl::None;

        const auto pixelToNdc = PixelToNdc(width, height);
        constexpr glm::vec2 adjustSize{ 40.0f, 40.0f };
        if (Contains(cursorNdc, DecreaseCenter, adjustSize, pixelToNdc))
            return SettingsControl::Decrease;
        if (Contains(cursorNdc, IncreaseCenter, adjustSize, pixelToNdc))
            return SettingsControl::Increase;
        if (Contains(cursorNdc, BackCenter, { 112.0f, 44.0f }, pixelToNdc))
            return SettingsControl::Back;
        return SettingsControl::None;
    }

    ScreenOverlay::OverlayTexture ScreenOverlay::LoadPng(const wchar_t* path)
    {
        const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE)
            return {};

        const auto load = [&]() -> OverlayTexture
        {
            using Microsoft::WRL::ComPtr;
            ComPtr<IWICImagingFactory> factory;
            ComPtr<IWICBitmapDecoder> decoder;
            ComPtr<IWICBitmapFrameDecode> frame;
            ComPtr<IWICFormatConverter> converter;
            if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                    IID_PPV_ARGS(factory.GetAddressOf())))
                || FAILED(factory->CreateDecoderFromFilename(path, nullptr, GENERIC_READ,
                    WICDecodeMetadataCacheOnDemand, decoder.GetAddressOf()))
                || FAILED(decoder->GetFrame(0, frame.GetAddressOf()))
                || FAILED(factory->CreateFormatConverter(converter.GetAddressOf()))
                || FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA,
                    WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom)))
                return {};

            UINT width = 0, height = 0;
            GLint maxTextureSize = 0;
            glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTextureSize);
            if (FAILED(converter->GetSize(&width, &height)) || width == 0 || height == 0 || maxTextureSize <= 0
                || width > static_cast<UINT>(maxTextureSize) || height > static_cast<UINT>(maxTextureSize))
                return {};

            const std::uint64_t byteCount = std::uint64_t{ width } * height * 4;
            if (byteCount > std::numeric_limits<UINT>::max())
                return {};

            std::vector<unsigned char> pixels(static_cast<std::size_t>(byteCount));
            if (FAILED(converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(pixels.size()), pixels.data())))
                return {};

            return UploadTexture(width, height, GL_RGBA8, GL_RGBA, pixels.data());
        };

        const auto texture = load();
        if (SUCCEEDED(initialized))
            CoUninitialize();
        return texture;
    }

    ScreenOverlay::OverlayTexture ScreenOverlay::CreateTextMask(const wchar_t* text, const wchar_t* fontFace,
        int fontHeight, int letterSpacing)
    {
        const HDC dc = CreateCompatibleDC(nullptr);
        if (!dc)
            return {};

        const HFONT font = CreateUiFont(fontFace, fontHeight);
        if (!font)
        {
            DeleteDC(dc);
            return {};
        }

        OverlayTexture mask;
        std::vector<unsigned char> coverage;
        const auto previousFont = SelectObject(dc, font);
        const int length = static_cast<int>(std::wcslen(text));
        SetTextCharacterExtra(dc, letterSpacing);
        SIZE extent{};
        if (previousFont && GetTextExtentPoint32W(dc, text, length, &extent))
        {
            constexpr int padding = TextMaskPadding;
            mask.width = extent.cx + 2 * padding;
            mask.height = extent.cy + 2 * padding;

            BITMAPINFO info{};
            info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            info.bmiHeader.biWidth = mask.width;
            info.bmiHeader.biHeight = -mask.height;
            info.bmiHeader.biPlanes = 1;
            info.bmiHeader.biBitCount = 32;
            info.bmiHeader.biCompression = BI_RGB;
            void* pixels = nullptr;
            const HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
            if (bitmap)
            {
                const auto previousBitmap = SelectObject(dc, bitmap);
                if (previousBitmap)
                {
                    const auto count = static_cast<std::size_t>(mask.width) * mask.height;
                    std::memset(pixels, 0, count * sizeof(std::uint32_t));
                    SetBkMode(dc, TRANSPARENT);
                    SetTextColor(dc, RGB(255, 255, 255));
                    if (TextOutW(dc, padding, padding, text, length))
                    {
                        GdiFlush();
                        coverage.resize(count);
                        const auto* source = static_cast<const std::uint32_t*>(pixels);
                        for (std::size_t i = 0; i < count; ++i)
                            coverage[i] = static_cast<unsigned char>(source[i] & 0xffu);
                    }
                    SelectObject(dc, previousBitmap);
                }
                DeleteObject(bitmap);
            }
        }
        if (previousFont)
            SelectObject(dc, previousFont);
        DeleteObject(font);
        DeleteDC(dc);

        if (coverage.empty())
            return {};

        return UploadTexture(mask.width, mask.height, GL_R8, GL_RED, coverage.data());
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

        constexpr auto fontPath = "assets/fonts/Pretendard-Medium.ttf";
        const HANDLE font = LoadPrivateFont(fontPath);
        if (!font)
        {
            std::cerr << "Cannot load menu font: " << fontPath << '\n';
            return false;
        }

        constexpr auto fontFace = MenuFontFace;
        constexpr std::array menuText{ L"새 게임", L"설정", L"종료" };
        for (std::size_t i = 0; i < m_menu.size(); ++i)
            m_menu[i] = CreateTextMask(menuText[i], fontFace, 24, 2);
        constexpr std::array gameOverMenuText{ L"재시작", L"타이틀로 돌아가기", L"종료" };
        for (std::size_t i = 0; i < m_gameOverMenu.size(); ++i)
            m_gameOverMenu[i] = CreateTextMask(gameOverMenuText[i], fontFace, 24, 2);
        for (std::size_t i = 0; i < m_sensitivityLabels.size(); ++i)
        {
            const auto label = std::to_wstring(config::MouseSensitivityPercent[i]) + L"%";
            m_sensitivityLabels[i] = CreateTextMask(label.c_str(), fontFace, 20, 1);
        }
        m_sensitivityTitle = CreateTextMask(L"마우스 감도", fontFace, 24, 1);
        m_decreaseSensitivity = CreateTextMask(L"−", fontFace, 26, 0);
        m_increaseSensitivity = CreateTextMask(L"+", fontFace, 26, 0);
        m_back = CreateTextMask(L"뒤로", fontFace, 20, 1);
        RemoveFontMemResourceEx(font);

        constexpr auto noteFontPath = "assets/fonts/NotoSansKR-Light.ttf";
        m_noteFont = LoadPrivateFont(noteFontPath);
        if (!m_noteFont)
        {
            std::cerr << "Cannot load note font: " << noteFontPath << '\n';
            return false;
        }

        const auto isLoaded = [](const OverlayTexture& texture) { return texture.texture != 0; };
        return std::all_of(m_menu.begin(), m_menu.end(), isLoaded)
            && std::all_of(m_gameOverMenu.begin(), m_gameOverMenu.end(), isLoaded)
            && std::all_of(m_sensitivityLabels.begin(), m_sensitivityLabels.end(), isLoaded)
            && isLoaded(m_sensitivityTitle) && isLoaded(m_decreaseSensitivity) && isLoaded(m_increaseSensitivity)
            && isLoaded(m_back);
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
        deleteTexture(m_sceneCapture);
        for (auto& item : m_menu)
            deleteTexture(item);
        for (auto& item : m_gameOverMenu)
            deleteTexture(item);
        for (auto& label : m_sensitivityLabels)
            deleteTexture(label);
        for (auto& line : m_noteLines)
            deleteTexture(line);
        m_noteLines.clear();
        m_cachedNote.clear();
        if (m_noteFont)
        {
            RemoveFontMemResourceEx(m_noteFont);
            m_noteFont = nullptr;
        }
        deleteTexture(m_sensitivityTitle);
        deleteTexture(m_decreaseSensitivity);
        deleteTexture(m_increaseSensitivity);
        deleteTexture(m_back);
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

    void ScreenOverlay::RenderTitle(int width, int height, const glm::vec2& cursorNdc, bool showSettings,
        std::size_t sensitivityIndex) const
    {
        if (width <= 0 || height <= 0)
            return;

        BeginDraw();
        const auto pixelToNdc = PixelToNdc(width, height);
        DrawTitleLogo(pixelToNdc, 158.0f);

        m_shader.SetInt("uTextureMode", 1);
        const glm::vec4 normal{ 0.66f, 0.68f, 0.66f, 1.0f };
        const glm::vec4 highlight{ 0.87f, 0.99f, 0.88f, 1.0f };
        if (showSettings)
        {
            const auto hovered = SettingsControlAt(cursorNdc, width, height);
            const glm::vec4 disabled{ 0.36f, 0.38f, 0.37f, 1.0f };
            const auto buttonColor = [&](SettingsControl control, bool enabled)
            {
                if (!enabled)
                    return disabled;
                return control == hovered ? highlight : normal;
            };
            DrawTexture(m_sensitivityTitle, MenuItemCenter(0) * pixelToNdc, pixelToNdc, normal);
            DrawTexture(m_sensitivityLabels[sensitivityIndex],
                { 0.0f, DecreaseCenter.y * pixelToNdc.y }, pixelToNdc, highlight);
            DrawTexture(m_decreaseSensitivity, DecreaseCenter * pixelToNdc, pixelToNdc,
                buttonColor(SettingsControl::Decrease, sensitivityIndex > 0));
            DrawTexture(m_increaseSensitivity, IncreaseCenter * pixelToNdc, pixelToNdc,
                buttonColor(SettingsControl::Increase, sensitivityIndex + 1 < m_sensitivityLabels.size()));
            DrawTexture(m_back, BackCenter * pixelToNdc, pixelToNdc, buttonColor(SettingsControl::Back, true));
        }
        else
        {
            const auto hovered = TitleItemAt(cursorNdc, width, height);
            for (std::size_t i = 0; i < m_menu.size(); ++i)
            {
                const auto& color = i == static_cast<std::size_t>(hovered) ? highlight : normal;
                DrawTexture(m_menu[i], MenuItemCenter(i) * pixelToNdc, pixelToNdc, color);
            }
        }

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

    void ScreenOverlay::RenderNote(std::wstring_view text, int width, int height)
    {
        if (width <= 0 || height <= 0 || text.empty())
            return;

        if (m_cachedNote != text)
        {
            for (const auto& line : m_noteLines)
                glDeleteTextures(1, &line.texture);
            m_noteLines.clear();

            for (const auto& line : WrapNoteLines(text))
                m_noteLines.push_back(line.empty() ? OverlayTexture{} : CreateTextMask(line.c_str(), NoteFontFace,
                    NoteFontHeight, 0));
            m_noteLines.push_back(CreateTextMask(L"F / Esc 닫기", NoteFontFace, NoteFooterFontHeight, 0));

            m_cachedNote = text;
        }

        const float scale = std::min(0.88f * width / NoteWidth, 0.84f * height / NoteHeight);
        const glm::vec2 pixelToNdc{ 2.0f * scale / width, 2.0f * scale / height };

        BeginDraw();
        m_shader.SetInt("uTextureMode", 0);
        DrawQuad(glm::vec2(0.0f), glm::vec2(1.0f), { 0.0f,0.0f,0.0f,0.72f });
        DrawQuad(glm::vec2(0.0f), glm::vec2(NoteWidth, NoteHeight) * pixelToNdc * 0.5f,
            glm::vec4(Note::PaperColor, 1.0f));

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
