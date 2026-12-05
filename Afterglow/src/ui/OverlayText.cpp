#include "ui/ScreenOverlay.h"

#define NOMINMAX
#undef APIENTRY
#include <Windows.h>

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

namespace ag
{
    namespace
    {
        constexpr auto MenuFontFace = L"Pretendard Medium";
        constexpr auto NoteFontFace = L"Noto Sans KR Light";
        constexpr int TextMaskPadding = 8;
        constexpr int NoteFontHeight = 19;
        constexpr int NoteFooterFontHeight = 16;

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

        std::vector<std::wstring> WrapNoteLines(std::wstring_view text, int contentWidth)
        {
            std::vector<std::wstring> lines;
            const HDC dc = CreateCompatibleDC(nullptr);
            if (!dc)
                return lines;

            const HFONT font = CreateUiFont(NoteFontFace, NoteFontHeight);
            const auto previousFont = font ? SelectObject(dc, font) : nullptr;
            if (previousFont)
            {
                const int maxWidth = contentWidth - 2 * TextMaskPadding;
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

    bool ScreenOverlay::InitializeText()
    {
        constexpr auto fontPath = "assets/fonts/Pretendard-Medium.ttf";
        const HANDLE font = LoadPrivateFont(fontPath);
        if (!font)
        {
            std::cerr << "Cannot load menu font: " << fontPath << '\n';
            return false;
        }

        constexpr auto fontFace = MenuFontFace;
        constexpr std::array menuText{ L"새 게임", L"설정", L"키 가이드", L"종료" };
        for (std::size_t i = 0; i < m_menu.size(); ++i)
            m_menu[i] = CreateTextMask(menuText[i], fontFace, 24, 2);
        constexpr std::array gameOverMenuText{ L"재시작", L"타이틀로 돌아가기", L"종료" };
        for (std::size_t i = 0; i < m_gameOverMenu.size(); ++i)
            m_gameOverMenu[i] = CreateTextMask(gameOverMenuText[i], fontFace, 24, 2);
        m_pauseTitle = CreateTextMask(L"일시정지", fontFace, 31, 2);
        m_resumeLabel = CreateTextMask(L"계속하기", fontFace, 24, 2);
        constexpr std::array settingTitles{ L"마우스 감도", L"배경음", L"효과음" };
        for (std::size_t i = 0; i < m_settingTitles.size(); ++i)
            m_settingTitles[i] = CreateTextMask(settingTitles[i], fontFace, 24, 1);
        for (std::size_t i = 0; i < m_sensitivityLabels.size(); ++i)
        {
            const auto label = std::to_wstring(config::MouseSensitivityPercent[i]) + L"%";
            m_sensitivityLabels[i] = CreateTextMask(label.c_str(), fontFace, 20, 1);
        }
        for (std::size_t i = 0; i < m_volumeLabels.size(); ++i)
        {
            const auto label = std::to_wstring(config::VolumePercent[i]) + L"%";
            m_volumeLabels[i] = CreateTextMask(label.c_str(), fontFace, 20, 1);
        }
        m_decreaseSetting = CreateTextMask(L"−", fontFace, 26, 0);
        m_increaseSetting = CreateTextMask(L"+", fontFace, 26, 0);
        m_back = CreateTextMask(L"뒤로", fontFace, 20, 1);

        constexpr const wchar_t* keyGuideText[][2] = {
            { L"W / A / S / D", L"이동" },
            { L"마우스 이동", L"시점 회전" },
            { L"Shift + W", L"달리기 (A / D로 대각선 이동)" },
            { L"Ctrl + WASD", L"웅크린 채 이동" },
            { L"마우스 휠", L"랜턴 밝기 조절 (꺼짐 / 약 / 중 / 강)" },
            { L"F", L"배터리 줍기, 레버 조작, 메모 열기·닫기" },
            { L"R", L"예비 배터리로 교체" },
            { L"Esc", L"일시정지 / 메모 또는 가이드 닫기" },
            { L"마우스 왼쪽 클릭", L"메뉴 항목 선택" },
        };
        static_assert(std::size(keyGuideText) == std::tuple_size_v<decltype(m_keyGuideRows)>);
        for (std::size_t i = 0; i < m_keyGuideRows.size(); ++i)
        {
            m_keyGuideRows[i].key = CreateTextMask(keyGuideText[i][0], fontFace, 19, 1);
            m_keyGuideRows[i].action = CreateTextMask(keyGuideText[i][1], fontFace, 21, 0);
        }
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
            && isLoaded(m_pauseTitle) && isLoaded(m_resumeLabel)
            && std::all_of(m_settingTitles.begin(), m_settingTitles.end(), isLoaded)
            && std::all_of(m_sensitivityLabels.begin(), m_sensitivityLabels.end(), isLoaded)
            && std::all_of(m_volumeLabels.begin(), m_volumeLabels.end(), isLoaded)
            && std::all_of(m_keyGuideRows.begin(), m_keyGuideRows.end(), [&](const KeyGuideRow& row) {
                return isLoaded(row.key) && isLoaded(row.action);
            })
            && isLoaded(m_decreaseSetting) && isLoaded(m_increaseSetting)
            && isLoaded(m_back);
    }

    void ScreenOverlay::ReleaseNoteFont()
    {
        if (m_noteFont)
        {
            RemoveFontMemResourceEx(m_noteFont);
            m_noteFont = nullptr;
        }
    }

    void ScreenOverlay::UpdateNoteText(std::wstring_view text, int contentWidth)
    {
        for (const auto& line : m_noteLines)
            glDeleteTextures(1, &line.texture);
        m_noteLines.clear();

        for (const auto& line : WrapNoteLines(text, contentWidth))
            m_noteLines.push_back(line.empty() ? OverlayTexture{} : CreateTextMask(line.c_str(), NoteFontFace,
                NoteFontHeight, 0));
        m_noteLines.push_back(CreateTextMask(L"F / Esc 닫기", NoteFontFace, NoteFooterFontHeight, 0));

        m_cachedNote = text;
    }
}
