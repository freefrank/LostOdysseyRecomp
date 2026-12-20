#pragma once

#include <cstdint>

struct PPCContext;

namespace scripted_walk
{
// Once per engine tick on the game thread, with the game time it advanced.
void EngineTick(PPCContext& ctx, uint8_t* base, double seconds);
}
