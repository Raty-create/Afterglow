#pragma once

namespace ag
{
    enum class FootstepSurface { CoatedFloor, Stone, Count };
    enum class FootstepPace { Walk, Sprint, Crouch };

    struct Footstep
    {
        FootstepSurface surface;
        FootstepPace pace;
    };
}
