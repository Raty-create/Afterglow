#pragma once

#include "core/Config.h"

namespace ag
{
    // 밝기 단계와 배터리 잔량으로 조명 세기와 도달 거리를 계산한다.
    class Lantern
    {
    public:
        // 조명 원뿔의 바깥쪽과 안쪽 경계에 쓰는 코사인값
        static constexpr float BeamOuterCos = 0.55f;
        static constexpr float BeamInnerCos = 0.94f;

        struct LightSettings
        {
            float intensity;
            float range;

            float StrengthAt(float distance, float directionCos) const;
        };

        // 밝기 단계 조절과 유효 조명 설정 조회
        void StepBrightness(int direction);
        LightSettings Light() const;

        // 배터리 소모, 잔량 조회, 교체
        void Update(float deltaSeconds);

        float Charge() const;
        void Refill();

    private:
        // 밝기 단계와 정규화된 배터리 잔량
        int   m_brightnessIndex = 2;
        float m_charge = 1.0f;
    };
}
