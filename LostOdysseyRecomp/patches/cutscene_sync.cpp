#include <stdafx.h>
#include "cutscene_sync.h"
#include <apu/audio.h>
#include <cpu/guest_thread.h>
#include <bit>

extern "C" PPC_FUNC(__imp__sub_822C5598);

namespace
{
// Where the cutscene player's own per-frame call (sub_82374E28) returns to.
// Other sequences step through the same function and keep the game's time.
constexpr uint32_t PlayerReturn = 0x8237513C;
constexpr uint32_t Position = 0x100;
cutscene_sync::Clock sceneClock; // game thread only
}

// StepInterp(interp, seconds): advances a Matinee sequence.
PPC_FUNC(sub_822C5598)
{
    if (uint32_t(ctx.lr) == PlayerReturn && ctx.f1.f64 > 0)
    {
        const float position = std::bit_cast<float>(PPC_LOAD_U32(ctx.r3.u32 + Position));
        ctx.f1.f64 = float(ctx.f1.f64 * sceneClock.Rate(LostOdysseyActiveGameTimeNs() / 1e9, apu::GuestSeconds(), position));
    }
    __imp__sub_822C5598(ctx, base);
}
