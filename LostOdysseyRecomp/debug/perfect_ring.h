#pragma once
#include <settings/config.h>

namespace debug_menu
{
    settings::PerfectRing GetPerfectRing();
    void SetPerfectRing(settings::PerfectRing mode);

    constexpr bool RingSpanValid(uint32_t address, uint32_t bytes)
    {
        return address >= 0x10000 && address % 4 == 0 && uint64_t(address) + bytes <= 0x100000000ull;
    }

    // Input states: 0 waiting, 1 contracting, 2 released.
    constexpr bool AssistRing(settings::PerfectRing mode, unsigned input, double trigger)
    {
        return input <= 1 && (mode == settings::PerfectRing::Automatic ||
            (mode == settings::PerfectRing::Assisted && (input == 1 || trigger > 0)));
    }

    // A frame can step over the Perfect window. Only search for a missed
    // grade on the return trip or final tick, never during normal contraction.
    inline constexpr int RingHold = -1, RingUnchanged = -2;
    inline constexpr unsigned RingMaxProgress = 100, PerfectGrade = 2;
    template<class Grade>
    int PerfectRelease(float progress, bool returning, bool expired, Grade grade)
    {
        if (!(progress >= 0 && progress <= RingMaxProgress)) return RingUnchanged;
        if (grade(unsigned(progress)) == PerfectGrade) return int(progress);
        if (!returning && !expired) return RingHold;
        for (int i = RingMaxProgress; i >= 0; --i)
            if (grade(i) == PerfectGrade) return i;
        return RingUnchanged;
    }
}
