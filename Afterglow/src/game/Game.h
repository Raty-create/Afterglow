#pragma once

#include "core/Config.h"
#include "game/BatteryPickup.h"
#include "game/Lantern.h"
#include "game/Lever.h"
#include "game/Level.h"
#include "game/Monster.h"
#include "game/Note.h"
#include "game/Player.h"

#include <array>
#include <optional>

namespace ag
{
    class Input;

    // 게임 규칙 전체를 총괄한다.
    //  - 레버 3개를 정해진 순서대로 올리면 탈출문이 열린다. 순서를 틀리면 전부 초기화된다.
    //  - 랜턴 밝기에서 계산한 감지 거리로 괴물이 빛을 감지한다.
    //  - 괴물에게 붙잡히면 게임오버, 문에 도달하면 탈출 성공.
    class Game
    {
    public:
        // 게임 초기화와 새 게임 시작
        bool Initialize();
        void Reset();

        // 한 프레임을 진행하고 발이 닿은 경우 발소리 정보를 반환한다.
        std::optional<Footstep> Update(float deltaSeconds, const Input& input);
        void SetMouseSensitivity(float sensitivity) { m_player.SetMouseSensitivity(sensitivity); }

        // 레벨, 캐릭터, 조명 상태
        const ag::Level&   Level() const { return m_level; }
        const ag::Player&  Player() const { return m_player; }
        const ag::Monster& Monster() const { return m_monster; }
        const ag::Lantern& Lantern() const { return m_lantern; }

        // 레벨에 배치된 상호작용 오브젝트
        const auto& Batteries() const { return m_batteries; }
        const auto& Levers() const { return m_levers; }
        const auto& Notes() const { return m_notes; }

        // 현재 읽는 메모와 배터리 보유량
        const Note* ReadingNote() const { return m_readingNote ? &m_notes[*m_readingNote] : nullptr; }
        int SpareBatteries() const { return m_spareBatteries; }

        // 플레이 종료 조건
        bool IsEscaped() const { return m_escaped; }
        bool IsCaught() const { return m_caught; }

    private:
        // 랜턴 입력과 레벨 오브젝트 상호작용 처리
        void UpdateLanternInput(const Input& input);
        void UpdateInteraction(const Input& input);
        void TryActivateLever(Lever& lever);

        // 한 게임에서 유지하는 레벨과 캐릭터 상태
        ag::Level   m_level;
        ag::Player  m_player;
        ag::Monster m_monster;
        ag::Lantern m_lantern;

        // 레벨에 배치한 오브젝트와 열어 둔 메모
        std::array<Lever, config::LeverCount> m_levers{};
        std::array<BatteryPickup, config::BatteryPickupCount> m_batteries{};
        std::array<Note, config::NoteCount> m_notes{};
        std::optional<std::size_t> m_readingNote;

        // 배터리 보유량과 퍼즐 진행 상태
        int  m_spareBatteries = 0;
        int  m_nextLeverIndex = 0;   // 정답 순서에서 다음으로 확인할 위치
        std::size_t m_puzzleVariantIndex = 0;

        // 탈출과 붙잡힘 결과
        bool m_escaped        = false;
        bool m_caught         = false;

#if defined(_DEBUG) || defined(AFTERGLOW_DEMO_CONTROLS)
        // 괴물의 랜턴 감지 비활성화
        bool m_debugIgnoreLantern = false;
#endif
    };
}
