#include "game/Game.h"

#include "platform/Input.h"

#include <random>
#include <string_view>
#include <variant>

namespace ag
{
    namespace
    {
        using Order = std::array<LeverId, config::LeverCount>;

        constexpr auto E = LeverId::Exhibition; // 전시실
        constexpr auto L = LeverId::Lab;        // 연구실
        constexpr auto U = LeverId::Utilities;  // 설비실

        struct PuzzleVariant
        {
            Order order;
            std::array<std::wstring_view, 2> clues;
        };

        // '잔광' 실험의 목적과 보고서에서 빠진 관측 기록 및 장비 위치표
        constexpr std::wstring_view EquipmentNote =
            L"야간 근무 인수인계\n"
            L"선임연구원 퓨처\n\n"
            L"‘잔광’은 전원이 끊긴 뒤에도 남는 빛을 기록하는 실험이다. "
            L"전시실 안내판에는 외부에 공개할 결과만 띄웠다. "
            L"정전 뒤 관측된 형체는 보고서에서 빠졌다. 내 서명이 들어간 보고서였다.\n\n"
            L"정문을 열려면 이번 근무조의 복구 순서대로 레버를 올려야 한다. "
            L"기록실 사고 보고서와 계측실 교대 일지에 복구 당시 장비 상태를 나눠 적었다. "
            L"장비 이름은 아래 위치표를 참고할 것.\n\n"
            L"전시실 - 안내판\n"
            L"연구실 - 분석기\n"
            L"설비실 - 환기 장치";

        // 관측창 너머의 형체와 연구원 발타자르의 실종을 기록
        constexpr std::wstring_view IncidentNote =
            L"관측실 사고 보고서\n"
            L"선임연구원 퓨처\n\n"
            L"어젯밤 관측창에 사람 모양의 윤곽이 남았다. 처음에는 유리에 비친 발타자르인 줄 알았다. "
            L"발타자르가 창을 가리려고 천을 들자 윤곽이 유리 너머에서 한 걸음 다가왔다.\n\n"
            L"발타자르는 관측창 앞에서 손전등을 두 번 깜빡였다. 두 번째 불빛에 그것이 몸을 돌렸다. "
            L"아침에 복도에서 발타자르의 출입증을 주웠다. 오늘 교대 명단에는 이미 그의 이름이 빠져 있었다.\n\n"
            L"오늘 복구 중 확인한 장비 상태\n";

        // 시설기사의 관찰을 통해 괴물이 랜턴 밝기에 어떻게 반응하는지 짐작 가능
        constexpr std::wstring_view ShiftNote =
            L"계측실 교대 일지\n"
            L"시설기사 스파크\n\n"
            L"퓨처는 발타자르의 출입증을 쥔 채 2층 난간 쪽으로 향했다. "
            L"나는 계측실에 남았다. 문 밖에서 끌리는 소리가 가까워졌다가, 손전등을 끄자 멀어졌다.\n\n"
            L"손전등을 약하게 켰을 때는 문 앞까지 와서야 멈췄다. "
            L"밝기를 올렸더니 복도 반대편에서부터 이쪽으로 달려왔다. "
            L"정문으로 갈 사람은 발밑을 확인할 만큼만 켜라.\n\n"
            L"오늘 복구 중 확인한 장비 상태\n";

        constexpr std::array<PuzzleVariant, 6> PuzzleVariants{ {
            { { E, L, U },{
                L"안내판은 분석기를 켜기 전에 이미 켜져 있었다.",
                L"분석기가 작동할 때 환기 장치는 아직 대기 중이었다."
            } },
            { { E, U, L },{
                L"환기 장치를 점검하러 갔을 때 안내판은 이미 켜져 있었다.",
                L"환기 장치가 돌아가기 시작할 때 분석기는 꺼져 있었다."
            } },
            { { L, E, U },{
                L"안내판을 켜러 갔을 때 분석기는 이미 작동 중이었다.",
                L"안내판이 켜졌을 때 환기 장치는 아직 대기 중이었다."
            } },
            { { L, U, E },{
                L"환기 장치가 돌기 전에 분석기 로그가 먼저 찍혔다.",
                L"환기 장치가 돌아갔지만 안내판은 아직 꺼져 있었다."
            } },
            { { U, E, L },{
                L"안내판이 켜지기 전부터 환기 장치 소리가 들렸다.",
                L"안내판을 확인했을 때 분석기는 아직 꺼져 있었다."
            } },
            { { U, L, E },{
                L"분석기를 켜러 갔을 때 환기 장치는 이미 돌고 있었다.",
                L"분석기 로그가 찍힌 뒤에야 안내판이 켜졌다."
            } }
        } };
    }

    bool Game::Initialize()
    {
        m_level.Initialize();
        Reset();
        m_monster.PrepareNavigation(m_level);
        return true;
    }

    void Game::Reset()
    {
        m_player.Reset(m_level.SpawnPosition());
        m_monster.Reset({ 0.0f,0.0f,20.0f });
        m_lantern = ag::Lantern{};
        m_level.ResetExit();
        m_spareBatteries = 1;
        const auto& batteryPositions = m_level.BatteryPositions();
        for (std::size_t i = 0; i < m_batteries.size(); ++i)
        {
            m_batteries[i].position = batteryPositions[i];
            m_batteries[i].available = true;
        }
        const auto& leverPositions = m_level.LeverPositions();
        m_levers[0] = { LeverId::Exhibition, leverPositions[0], false };
        m_levers[1] = { LeverId::Lab, leverPositions[1], false };
        m_levers[2] = { LeverId::Utilities, leverPositions[2], false };

        static std::mt19937 rng{ std::random_device{}() };
        std::uniform_int_distribution<std::size_t> pick(0, PuzzleVariants.size() - 1);
        m_puzzleVariantIndex = pick(rng);

        const auto& puzzle = PuzzleVariants[m_puzzleVariantIndex];
        const auto& positions = m_level.NotePositions();

        m_notes[0] = { positions[0], std::wstring(EquipmentNote) };
        m_notes[1] = { positions[1], std::wstring(IncidentNote) };
        m_notes[1].text += puzzle.clues[0];
        m_notes[2] = { positions[2], std::wstring(ShiftNote) };
        m_notes[2].text += puzzle.clues[1];
        m_readingNote.reset();

        m_nextLeverIndex = 0;
        m_escaped        = false;
        m_caught         = false;
    }

    std::optional<Footstep> Game::Update(float deltaSeconds, const Input& input)
    {
        if (m_escaped || m_caught)
            return std::nullopt;

#if defined(_DEBUG) || defined(AFTERGLOW_DEMO_CONTROLS)
        if (input.WasKeyPressed(GLFW_KEY_B))
            m_debugIgnoreLantern = !m_debugIgnoreLantern;
        if (input.WasKeyPressed(GLFW_KEY_E))
        {
            for (auto& lever : m_levers)
                lever.raised = true;
            m_nextLeverIndex = static_cast<int>(m_levers.size());
            m_level.OpenExit();
        }
#endif

        if (m_readingNote)
        {
            if (input.WasKeyPressed(GLFW_KEY_F) || input.WasKeyPressed(GLFW_KEY_ESCAPE))
                m_readingNote.reset();
            return std::nullopt;
        }

        UpdateLanternInput(input);
        const auto footstep = m_player.Update(deltaSeconds, input, m_level);
        if (m_level.ReachedExit(m_player.FeetPosition()))
        {
            m_escaped = true;
            return std::nullopt;
        }
        UpdateInteraction(input);
        if (m_readingNote)
            return footstep;

        m_lantern.Update(deltaSeconds);
        const auto& camera = m_player.ViewCamera();
        auto lightForMonster = m_lantern.Light();
#if defined(_DEBUG) || defined(AFTERGLOW_DEMO_CONTROLS)
        if (m_debugIgnoreLantern)
            lightForMonster = {};
#endif
        m_caught = m_monster.Update(deltaSeconds, m_level, lightForMonster,
            m_player.FeetPosition(), camera.Position(), camera.Forward());
        return footstep;
    }

    void Game::UpdateLanternInput(const Input& input)
    {
        // 3단계 밝기 조절
        const float wheel = input.WheelDelta();
        if (wheel > 0.0f)
            m_lantern.StepBrightness(+1);
        else if (wheel < 0.0f)
            m_lantern.StepBrightness(-1);

        // 배터리 교체
        if (input.WasKeyPressed(GLFW_KEY_R) && m_spareBatteries > 0 && m_lantern.Charge() < 1.0f)
        {
            --m_spareBatteries;
            m_lantern.Refill();
        }
    }

    void Game::UpdateInteraction(const Input& input)
    {
        if (!input.WasKeyPressed(GLFW_KEY_F))
            return;

        const auto& camera = m_player.ViewCamera();
        float nearestDistance = 2.0f;
        std::variant<std::monostate, BatteryPickup*, Lever*, std::size_t> target;

        const auto isCloserTarget = [&](const glm::vec3& position)
            {
                const glm::vec3 offset = position - camera.Position();
                const float distance = glm::length(offset);
                if (distance <= 0.001f || distance > nearestDistance)
                    return false;

                // 시선 중심에서 약 26도 안에 있는 것만 선택한다.
                if (glm::dot(camera.Forward(), offset / distance) < 0.9f)
                    return false;

                // 벽 뒤에서의 선택은 차단한다.
                if (m_level.BlocksInteraction(camera.Position(), position))
                    return false;

                nearestDistance = distance;
                return true;
            };

        for (auto& battery : m_batteries)
        {
            if (battery.available && isCloserTarget(battery.position))
                target = &battery;
        }

        for (auto& lever : m_levers)
        {
            if (isCloserTarget(lever.position))
                target = &lever;
        }

        for (std::size_t i = 0; i < m_notes.size(); ++i)
        {
            if (isCloserTarget(m_notes[i].position))
                target = i;
        }

        if (auto* battery = std::get_if<BatteryPickup*>(&target))
        {
            (*battery)->available = false;
            ++m_spareBatteries;
        }
        else if (auto* lever = std::get_if<Lever*>(&target))
        {
            TryActivateLever(**lever);
        }
        else if (const auto* noteIndex = std::get_if<std::size_t>(&target))
        {
            m_readingNote = *noteIndex;
        }
    }

    void Game::TryActivateLever(Lever& lever)
    {
        const auto& order = PuzzleVariants[m_puzzleVariantIndex].order;
        const auto next = static_cast<std::size_t>(m_nextLeverIndex);
        if (lever.raised || next >= order.size())
            return;

        if (lever.id == order[next])
        {
            lever.raised = true;
            ++m_nextLeverIndex;

            if (next + 1 == order.size())
                m_level.OpenExit();

            return;
        }

        for (auto& item : m_levers)
            item.raised = false;

        m_nextLeverIndex = 0;
    }
}
