#pragma once

#include <array>
#include <cstddef>

namespace ag
{
    enum class ScreenState
    {
        Title,    // 타이틀 메뉴
        Settings, // 타이틀의 설정 화면
        KeyGuide, // 타이틀의 조작 안내 화면
        Playing,  // 플레이: 1인칭 진행
        Paused,   // 일시정지: 현재 장면과 메뉴 표시
        GameOver, // 게임오버: 괴물에게 붙잡힘, 재시작 가능
        Escaped,  // 탈출 성공: 로고 표시 후 타이틀로 복귀
        Quit      // 종료 요청
    };

    enum class TitleMenuItem
    {
        NewGame,
        Settings,
        KeyGuide,
        Quit,
        Count
    };

    enum class GameOverMenuItem
    {
        Restart,
        Title,
        Quit,
        Count
    };

    enum class PauseMenuItem
    {
        Resume,
        Settings,
        KeyGuide,
        Title,
        Quit,
        Count
    };

    enum class SettingRow
    {
        Sensitivity,
        Music,
        Effects,
        Count
    };

    using SettingIndices = std::array<std::size_t, static_cast<std::size_t>(SettingRow::Count)>;
}
