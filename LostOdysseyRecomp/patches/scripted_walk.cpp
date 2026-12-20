#include <stdafx.h>
#include "scripted_walk.h"
#include <os/logger.h>
#include <kernel/heap.h>
#include <kernel/memory.h>
#include <bit>
#include <cmath>

extern "C" PPC_FUNC(__imp__sub_82A3A968);
extern "C" PPC_FUNC(__imp__sub_822FA548);

// Event scripts lock the controls, send the player's character to a point and
// wait until it arrives. The wait has no time limit, so anything in the way
// locks the game for good. High Town at story progress 18300 does this when the
// party is outside the closed west gate, where only Save Anywhere can put it.
namespace
{
constexpr uint32_t WalkTask = 1;
constexpr float BlockedSeconds = 3.0f;
constexpr float MovedDistance = 8.0f;

// Actor fields: where it stands, the number of queued movement tasks, and the first (running)
// task with its type and, for a walk, its destination.
constexpr uint32_t ActorLocation = 0xF8;
constexpr uint32_t TaskCount = 11148;
constexpr uint32_t TaskType = 1760;
constexpr uint32_t TaskDestination = 1768;

struct Vector
{
    float x{}, y{}, z{};
    bool operator==(const Vector&) const = default;
};

// Game thread only.
struct Walk
{
    uint32_t actor{};
    Vector destination, from;
    float since{}; // world time of the last movement
    bool placed{};
} walk;

bool Object(uint32_t p)
{
    return p >= 0x100000 && p < 0x7C000000 && !(p & 3);
}

Vector ReadVector(uint8_t* base, uint32_t address)
{
    return {std::bit_cast<float>(PPC_LOAD_U32(address)), std::bit_cast<float>(PPC_LOAD_U32(address + 4)),
        std::bit_cast<float>(PPC_LOAD_U32(address + 8))};
}

void WriteVector(uint8_t* base, uint32_t address, Vector v)
{
    PPC_STORE_U32(address, std::bit_cast<uint32_t>(v.x));
    PPC_STORE_U32(address + 4, std::bit_cast<uint32_t>(v.y));
    PPC_STORE_U32(address + 8, std::bit_cast<uint32_t>(v.z));
}

// WorldInfo.TimeSeconds: stands still while the game is paused.
float WorldTime(uint8_t* base)
{
    const uint32_t world = PPC_LOAD_U32(0x83318744);
    const uint32_t level = Object(world) ? PPC_LOAD_U32(world + 0x50) : 0;
    const uint32_t actors = Object(level) ? PPC_LOAD_U32(level + 0x3C) : 0;
    const uint32_t info = Object(actors) ? PPC_LOAD_U32(actors) : 0;
    return Object(info) ? std::bit_cast<float>(PPC_LOAD_U32(info + 0x310)) : 0.0f;
}

uint32_t PlayerPawn(uint8_t* base)
{
    const uint32_t engine = PPC_LOAD_U32(0x83315FB4);
    if (!Object(engine) || !PPC_LOAD_U32(engine + 0x2BC)) return 0;
    const uint32_t players = PPC_LOAD_U32(engine + 0x2B8);
    if (!Object(players)) return 0;
    const uint32_t player = PPC_LOAD_U32(players);
    if (!Object(player)) return 0;
    const uint32_t controller = PPC_LOAD_U32(player + 0x40);
    if (!Object(controller)) return 0;
    const uint32_t pawn = PPC_LOAD_U32(controller + 0x204);
    return Object(pawn) ? pawn : 0;
}

bool Place(PPCContext& ctx, uint8_t* base, uint32_t actor, Vector target)
{
    static void* memory = g_userHeap.Alloc(16);
    if (!memory) return false;
    const uint32_t vector = g_memory.MapVirtual(memory);
    const PPCContext saved = ctx;
    bool placed = false;
    // Like the game's own "set position" command, try a little higher when the
    // ground is in the way.
    for (int i = 0; i < 5 && !placed; ++i, target.z += 20.0f)
    {
        WriteVector(base, vector, target);
        ctx.r3.u64 = PPC_LOAD_U32(0x83318744);
        ctx.r4.u64 = actor;
        ctx.r5.u64 = vector;
        ctx.r6.u64 = ctx.r7.u64 = ctx.r8.u64 = 0;
        __imp__sub_822FA548(ctx, base);
        placed = ctx.r3.u32 != 0;
        ctx = saved;
    }
    return placed;
}
}

void scripted_walk::EngineTick(PPCContext& ctx, uint8_t* base)
{
    if (!walk.actor) return;
    if (PlayerPawn(base) != walk.actor || !PPC_LOAD_U32(walk.actor + TaskCount))
    {
        walk = {};
        return;
    }
    if (PPC_LOAD_U8(walk.actor + TaskType) != WalkTask) return; // the walk is still queued
    const Vector at = ReadVector(base, walk.actor + ActorLocation);
    const Vector destination = ReadVector(base, walk.actor + TaskDestination);
    const float now = WorldTime(base);
    if (destination != walk.destination)
    {
        walk = {walk.actor, destination, at, now};
        return;
    }
    if (std::hypot(at.x - walk.from.x, at.y - walk.from.y) > MovedDistance)
    {
        walk.from = at;
        walk.since = now;
        return;
    }
    if (now - walk.since < BlockedSeconds) return;
    walk.since = now;
    if (!walk.placed && Place(ctx, base, walk.actor, destination))
    {
        walk.placed = true;
        LOG_WARNING("scripted walk blocked at {},{},{}: moved to {},{},{}", at.x, at.y, at.z,
            destination.x, destination.y, destination.z);
        return;
    }
    // Nowhere to stand there: let the walk end here so the script goes on.
    WriteVector(base, walk.actor + TaskDestination, at);
    LOG_WARNING("scripted walk blocked at {},{},{}: ended short of {},{},{}", at.x, at.y, at.z,
        destination.x, destination.y, destination.z);
}

// Queues a movement task on an actor; the caller fills in the destination.
PPC_FUNC(sub_82A3A968)
{
    const uint32_t actor = ctx.r3.u32, type = ctx.r4.u32;
    __imp__sub_82A3A968(ctx, base);
    if (type == WalkTask && ctx.r3.u32 == 1 && actor == PlayerPawn(base)) walk = {actor};
}
