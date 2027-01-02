#include <stdafx.h>
#include <achievements/launcher_client.h>
#include <os/logger.h>
#include "battle_menu.h"
#include "perfect_ring.h"
#include <kernel/memory.h>
#include <bit>
#include "opening_state.h"
#include <host_ui/host_ui.h>

extern std::atomic<uint32_t> g_presentedSwaps;
extern "C" PPC_FUNC(__imp__sub_8238A640);
extern "C" PPC_FUNC(__imp__sub_82AAA7C8);
extern "C" PPC_FUNC(__imp__sub_82AC6D88);
extern "C" PPC_FUNC(__imp__sub_82B15960);
void ArmGuestWriteWatchpoint(uint32_t address, uint32_t length);

namespace
{
    std::atomic<settings::PerfectRing>& RingMode()
    {
        static std::atomic<settings::PerfectRing> mode{settings::GetConfig().perfectRing};
        return mode;
    }
}

settings::PerfectRing debug_menu::GetPerfectRing()
{
    return RingMode().load(std::memory_order_relaxed);
}

void debug_menu::SetPerfectRing(settings::PerfectRing mode)
{
    if (mode > settings::PerfectRing::Automatic) mode = settings::PerfectRing::Off;
    RingMode().store(mode, std::memory_order_relaxed);
    if (!settings::SavePerfectRing(mode)) LOG_WARNING("Failed to save Perfect Ring mode");
}

// Intercept only the active ring, never global controller input.
// A zero trigger freezes progress and takes the game's native release path.
void PerfectRingInput(PPCRegister& object, PPCRegister& trigger)
{
    const auto mode = debug_menu::GetPerfectRing();
    if (mode == settings::PerfectRing::Off) return;
    auto* base = g_memory.base;
    const uint32_t ring = object.u32;
    if (!base || !debug_menu::RingSpanValid(ring, 0x48)) return;
    const auto input = PPC_LOAD_U8(ring + 4);
    if (!debug_menu::AssistRing(mode, input, trigger.f64)) return;
    const uint32_t table = PPC_LOAD_U32(ring + 0x44);
    if (!debug_menu::RingSpanValid(table, (debug_menu::RingMaxProgress + 1) * sizeof(uint32_t))) return;
    const float progress = std::bit_cast<float>(uint32_t(PPC_LOAD_U32(ring + 0x18)));
    const float remaining = std::bit_cast<float>(uint32_t(PPC_LOAD_U32(ring + 0xc)));
    const int target = debug_menu::PerfectRelease(progress, PPC_LOAD_U8(ring) != 0, remaining <= 0,
        [&](unsigned i) { return PPC_LOAD_U32(table + i * 4); });
    if (target == debug_menu::RingUnchanged) return;
    if (target >= 0 && (input == 1 || remaining <= 0)) {
        // Keep fractional progress unless this tick skipped the scoring window.
        if (int(progress) != target)
            PPC_STORE_U32(ring + 0x18, std::bit_cast<uint32_t>(float(target)));
        trigger.f64 = 0;
    } else {
        trigger.f64 = 1;
    }
}

// Observe the guest's ring update on its owning thread.
PPC_FUNC(sub_82B15960)
{
    const uint32_t ring = ctx.r3.u32;
    __imp__sub_82B15960(ctx, base);
    static const bool trace = getenv("LO_RING_TRACE") != nullptr;
    if (!trace) return;
    const auto number = [&](uint32_t offset) {
        const uint32_t bits = PPC_LOAD_U32(ring + offset);
        float value;
        memcpy(&value, &bits, sizeof(value));
        return value;
    };
    LOG_INFO("ring: swap={} object={:#x} phase={} input={} visual={} time={} progress={} perfect={} size={} center={},{} alpha={},{}",
        g_presentedSwaps.load(), ring, PPC_LOAD_U8(ring + 2), PPC_LOAD_U8(ring + 4),
        PPC_LOAD_U8(ring + 0x5c), number(0xc), number(0x18), number(0x20),
        number(0x64), number(0x24), number(0x28), number(0x78), number(0x88));
}

namespace
{
    enum class State { Unavailable, Ready, Pending, Applied, Cancelled };
    std::atomic<State> state{State::Unavailable};
    std::atomic<uint64_t> lastBattleTick{0};
    std::atomic<uint32_t> battleNumber{0};
    uint64_t Now()
    {
        return host_ui::GetActiveGameTimeMs();
    }
}

bool debug_menu::RequestVictory()
{
    const bool paused = host_ui::IsGamePaused();
    if (!paused && Now() - lastBattleTick.load() > 1000) return false;
    State expected = State::Ready;
    if (state.compare_exchange_strong(expected, State::Pending))
    {
        LOG_INFO("debug menu: victory requested for current battle");
        return true;
    }
    return false;
}

void debug_menu::CancelVictory()
{
    State expected = State::Pending;
    state.compare_exchange_strong(expected, State::Cancelled);
}

const wchar_t* debug_menu::Status()
{
    const bool paused = host_ui::IsGamePaused();
    if (!paused && Now() - lastBattleTick.load() > 1000) return L"当前没有可跳过的战斗 / No active battle";
    switch (state.load())
    {
    case State::Ready: return L"战斗中：可请求判胜 / Battle active";
    case State::Pending: return L"等待战斗空闲或回合边界… / Waiting for safe phase";
    case State::Applied: return L"已进入胜利收尾 / Victory requested in game";
    case State::Cancelled: return L"请求已取消 / Cancelled";
    default: return L"当前没有可跳过的战斗 / No active battle";
    }
}

uint32_t debug_menu::CurrentBattle()
{
    const uint64_t last = lastBattleTick.load();
    return last && Now() - last <= 1000 ? battleNumber.load() : 0;
}

// Battle core tick, called on the guest game thread. Keep UI requests atomic;
// never mutate guest state from the video/window thread.
PPC_FUNC(sub_8238A640)
{
    const uint32_t core = ctx.r3.u32;
    const uint32_t phase = PPC_LOAD_U32(core + 0x38);
    static const bool watchResource = getenv("LO_TRACE_PERSISTENT_MODEL") != nullptr;
    if (watchResource && core == 0x832ca0e8 && g_presentedSwaps >= 2300)
    {
        const uint32_t data = PPC_LOAD_U32(core + 0x20);
        if (data) ArmGuestWriteWatchpoint(data + 0x80, 4);
    }
    static uint32_t previousPhase = ~0u;
    static uint64_t previousTick = 0;
    const uint64_t now = Now();
    if (core == 0x832ca0e8 && PPC_LOAD_U32(core + 0x15cc) == 2 && phase >= 1 && phase <= 10)
    {
        if (previousTick == 0 || now - previousTick > 1000 || previousPhase == 0 ||
            (phase < previousPhase && previousPhase >= 12))
        {
            if (state != State::Pending)
                state = State::Ready;
        }
        if (state == State::Cancelled) state = State::Ready;
        if (lastBattleTick.load() == 0 || now - lastBattleTick.load() > 1000) ++battleNumber;
        lastBattleTick = now;
        // Deterministic one-shot input for local integration tests, disabled by default.
        static const uint32_t testAt = getenv("LO_DEBUG_WIN_AT") ? strtoul(getenv("LO_DEBUG_WIN_AT"), nullptr, 10) : 0;
        static bool testSent = false;
        if (testAt && !testSent && g_presentedSwaps >= testAt)
        {
            testSent = true;
            debug_menu::RequestVictory();
        }
        // Command setup/selection has no executing attack. Otherwise wait until
        // the normal end-of-action/end-of-turn boundary rather than cutting a cinematic.
        if (state == State::Pending && (phase == 2 || phase == 3 || phase == 6 || phase == 10))
        {
            PPCContext saved = ctx;
            const uint32_t resultManager = PPC_LOAD_U32(0x83291dc0);
            if (!resultManager) { state = State::Unavailable; __imp__sub_8238A640(ctx, base); return; }
            debug_menu::CompleteOpeningResourceTransition(base, core);
            ctx.r4.u64 = 11;
            ctx.r5.u64 = 1;
            __imp__sub_82AAA7C8(ctx, base);
            // The ordinary victory branch enters phase 11 and calls this result
            // initializer. Phase 12 is defeat; forcing a phase alone is incomplete.
            ctx.r3.u64 = resultManager;
            __imp__sub_82AC6D88(ctx, base);
            ctx = saved;
            state = State::Applied;
            achievements::launcher::Cheated();
            LOG_INFO("debug menu: entered native victory phase from {} at swap {}", phase, g_presentedSwaps.load());
        }
    }
    else if (state == State::Pending)
        state = State::Unavailable;
    if (phase != previousPhase)
    {
        LOG_INFO("battle debug: core {:#x} phase {} -> {} scene {}", core, previousPhase, phase, PPC_LOAD_U32(core + 0x15cc));
        previousPhase = phase;
    }
    previousTick = now;
    __imp__sub_8238A640(ctx, base);
}
