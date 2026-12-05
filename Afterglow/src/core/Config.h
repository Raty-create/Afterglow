#pragma once

#include <array>

// 플레이어 조작, 오브젝트 배치 수, 창 크기의 기본 설정값이다.

namespace ag::config
{
    // 시점 회전과 이동
    inline constexpr float PitchLimitDeg = 85.0f;
    inline constexpr float MouseSensitivity = 0.10f;    // 도/픽셀
    inline constexpr std::array MouseSensitivityPercent{ 50, 75, 100, 125, 150 };
    inline constexpr float PlayerWalkSpeed = 3.0f;      // m/초
    inline constexpr float PlayerSprintSpeed = 5.0f;    // m/초
    inline constexpr float PlayerCrouchSpeed = 1.5f;    // m/초
    inline constexpr float PlayerEyeHeight = 1.6f;      // m
    inline constexpr float PlayerCrouchEyeHeight = 1.1f; // m

    // 배경음과 효과음에 공통으로 쓰는 음량 단계
    inline constexpr std::array VolumePercent{ 0, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100 };

    // 맵에 배치되는 상호작용 오브젝트 수
    inline constexpr int LeverCount = 3;
    inline constexpr int BatteryPickupCount = 8;  // 맵에 배치되는 배터리 수
    inline constexpr int NoteCount = 3;  // 맵에 배치되는 메모 수

    // 기본 창 크기
    inline constexpr int DefaultWindowWidth  = 1920;
    inline constexpr int DefaultWindowHeight = 1080;
}
