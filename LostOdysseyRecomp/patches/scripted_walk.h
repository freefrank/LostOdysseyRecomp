#pragma once

#include <cstdint>

struct PPCContext;

namespace scripted_walk
{
// Once per engine tick on the game thread.
void EngineTick(PPCContext& ctx, uint8_t* base);
}
