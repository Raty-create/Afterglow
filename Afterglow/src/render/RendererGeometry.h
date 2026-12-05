#pragma once

#include "game/Level.h"

namespace ag::renderer_geometry
{
    // 플레이어의 옷과 손 색상, 힌트 메모 크기
    inline const glm::vec3 JacketColor{ 0.48f, 0.54f, 0.50f };
    inline const glm::vec3 SkinColor{ 0.57f, 0.38f, 0.28f };
    inline constexpr glm::vec3 NoteSize{ 0.22f, 0.008f, 0.29f };

    // 배터리 부품은 겹치는 면을 제거한 후 그린다.
    inline const Wall BatteryParts[] = {
        { { 0.0f, -0.025f, 0.0f }, { 0.14f, 0.25f, 0.14f }, { 0.12f, 0.55f, 0.47f }, SurfaceKind::BatteryBody },
        { { 0.0f, 0.1125f, 0.0f }, { 0.14f, 0.025f, 0.14f }, { 0.95f, 0.60f, 0.18f }, SurfaceKind::BatteryCap },
        { { 0.0f, 0.1375f, 0.0f }, { 0.06f, 0.025f, 0.06f }, { 0.85f, 0.86f, 0.88f }, SurfaceKind::BatteryTerminal },
        { { 0.0f, 0.025f, -0.071f }, { 0.066f, 0.014f, 0.004f }, { 0.94f, 0.95f, 0.88f } },
        { { 0.0f, 0.025f, -0.071f }, { 0.014f, 0.066f, 0.004f }, { 0.94f, 0.95f, 0.88f } }
    };

    // 플레이어가 든 랜턴과 오른손
    inline const Wall HeldLanternParts[] = {
        { { 0.25f, -0.12f, -0.31f }, { 0.08f, 0.06f, 0.22f }, JacketColor },
        { { 0.25f, -0.12f, -0.455f }, { 0.07f, 0.05f, 0.09f }, SkinColor },
        { { 0.25f, -0.12f, -0.48f }, { 0.10f, 0.01f, 0.01f }, { 0.25f, 0.23f, 0.24f } },
        { { 0.20f, -0.15f, -0.48f }, { 0.01f, 0.07f, 0.01f }, { 0.25f, 0.23f, 0.24f } },
        { { 0.30f, -0.15f, -0.48f }, { 0.01f, 0.07f, 0.01f }, { 0.25f, 0.23f, 0.24f } },
        { { 0.25f, -0.18f, -0.48f }, { 0.12f, 0.03f, 0.12f }, { 0.21f, 0.23f, 0.24f } },
        { { 0.25f, -0.33f, -0.48f }, { 0.12f, 0.03f, 0.12f }, { 0.21f, 0.23f, 0.24f } },
        { { 0.25f, -0.255f, -0.48f }, { 0.09f, 0.12f, 0.09f }, { 1.00f, 0.75f, 0.35f } }
    };

    // 레버 고정판과 회전하는 손잡이
    inline const Wall LeverHousingParts[] = {
        { { 0.0f, 0.0f, 0.08f }, { 0.44f, 0.64f, 0.09f }, { 0.36f, 0.39f, 0.39f }, SurfaceKind::LeverHousing },
        { { 0.0f, 0.0f, 0.03f }, { 0.36f, 0.53f, 0.055f }, { 0.55f, 0.56f, 0.48f },
            SurfaceKind::LeverHousing, SurfaceKind::LeverFaceplate, { 0.0f, 0.0f, -1.0f } },
        { { 0.0f, 0.0f, 0.0f }, { 0.16f, 0.16f, 0.08f }, { 0.23f, 0.26f, 0.26f }, SurfaceKind::LeverHousing }
    };

    inline const Wall LeverHandleParts[] = {
        { { 0.0f, 0.13f, 0.0f }, { 0.05f, 0.30f, 0.05f }, { 0.59f, 0.60f, 0.58f }, SurfaceKind::LeverShaft },
        { { 0.0f, 0.28f, 0.0f }, { 0.20f, 0.08f, 0.08f }, { 0.76f, 0.32f, 0.17f }, SurfaceKind::LeverGrip }
    };

    inline glm::mat4 LeverHandleTransform(const glm::mat4& base, bool raised)
    {
        // 손잡이의 두 자세 모두 방 안쪽(-Z)을 향한다.
        const float angle = glm::radians(raised ? -30.0f : -145.0f);
        const glm::mat4 pivot = glm::translate(base, { 0.0f, 0.0f, -0.035f });
        return glm::rotate(pivot, angle, { 1.0f, 0.0f, 0.0f });
    }
}
