#pragma once

namespace ag
{
    // 프레임 간 시간과 타이머 초기화 이후의 누적 시간을 관리한다.
    class Time
    {
    public:
        void Reset();      // 타이머 기준점 초기화
        void Tick(bool advanceElapsed = true); // 프레임 간 시간은 항상 갱신한다.

        float DeltaSeconds() const { return m_delta; }
        float ElapsedSeconds() const { return m_elapsed; }

    private:
        double m_lastCounter = 0.0;
        float  m_delta       = 0.0f;
        float  m_elapsed     = 0.0f;
    };
}
