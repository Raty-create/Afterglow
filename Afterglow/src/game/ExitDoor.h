#pragma once



namespace ag
{
    // 탈출문. 레버 3개를 올바른 순서로 올리면 열린다.
    class ExitDoor
    {
    public:
        void Open() { m_open = true; }
        void Reset() { m_open = false; }
        bool IsOpen() const { return m_open; }

    private:
        bool m_open = false;
    };
}
