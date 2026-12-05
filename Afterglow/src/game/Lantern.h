#pragma once

#include "core/Config.h"

namespace ag
{
    // 랜턴은 조명이면서 동시에 게임 규칙이다.
    // 밝기 단계(4단계)가 곧 괴물의 감지 거리가 되고, 연료가 떨어지면 배터리를 교체해야 한다.
    class Lantern
    {
    public:
        static constexpr float BeamOuterCos = 0.55f;
        static constexpr float BeamInnerCos = 0.94f;

        struct LightSettings
        {
            float intensity;
            float range;

            float StrengthAt(float distance, float directionCos) const;
        };

        void StepBrightness(int direction);
        LightSettings Light() const;

        void Update(float deltaSeconds);

        float Charge() const;
        void Refill();

    private:
        int   m_brightnessIndex = 2;
        float m_charge = 1.0f;
    };
}
