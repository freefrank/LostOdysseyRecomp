#include <stdafx.h>
#include "cheats.h"
#include "fast_forward.h"
#include "menu_overlay.h"
#include <achievements/launcher_client.h>
#include <kernel/memory.h>
#include <kernel/xex_loader.h>
#include <settings/menu.h>
#include <host_ui/host_ui.h>
#include <hid/android_touch.h>
#include <SDL3/SDL.h>
#include <optional>

namespace debug_menu::cheats {
namespace {
constexpr uint32_t EngineSlot = 0x83315FB4, WorldSlot = 0x83318744, SceneSlot = 0x832CB6B4;
constexpr uint32_t RetailEditorFlag = 0x831EAD88; // CT v1.4 retail flag readers
std::optional<uint8_t> savedEditorFlag;
uint64_t nextSnapshot = 0;
bool AllocationContains(uint32_t p, uint32_t length) {
    if (p < 0x100000 || (p & 3) || p >= 0x7C000000 || length > 0x7C000000-p) return false;
    uint32_t allocation = 0, size = 0;
    return g_pageAllocator.FindAllocation(g_pageAllocator.virtualRegion, p, allocation, size) &&
        p >= allocation && p-allocation <= size && length <= size-(p-allocation);
}
bool ImageContains(uint32_t p, uint32_t length) {
    return XexLoader::s_imageBase && p >= XexLoader::s_imageBase &&
        uint64_t(p)+length <= uint64_t(XexLoader::s_imageBase)+XexLoader::s_imageSize;
}
uint32_t PlayData(PPCContext& ctx, uint8_t* base, uint32_t engine) {
    if (!AllocationContains(engine, 4)) return 0;
    const auto vtable = PPC_LOAD_U32(engine);
    if (!ImageContains(vtable, 0x164)) return 0;
    const auto getter = PPC_LOAD_U32(vtable+0x160) & ~3u;
    if (getter < PPC_CODE_BASE ||
        uint64_t(getter) >= uint64_t(PPC_CODE_BASE)+PPC_CODE_SIZE || !ImageContains(getter, 4)) return 0;
    auto* function = g_memory.FindFunction(getter);
    if (!function) return 0;
    // The unique CT Gold AOB in the published v0.6.15 executable resolves
    // GEngine -> vtable+0x160 -> returned PlayData -> Gold at +0x4C.
    // Call that guest getter rather than relying on a battle-core pointer.
    struct Restore { PPCContext& target; PPCContext saved; ~Restore() { target = saved; } } restore{ctx, ctx};
    ctx.r3.u64 = engine;
    ctx.ctr.u64 = getter;
    function(ctx, base);
    return ctx.r3.u32;
}
void ApplyEditor(uint8_t* base, bool enabled) {
    if (!ImageContains(RetailEditorFlag, 1)) {
        savedEditorFlag.reset(); session.EditorApplied(false); return;
    }
    auto& flag = base[RetailEditorFlag];
    if (enabled) {
        if (!savedEditorFlag) savedEditorFlag = flag;
        flag = 0;
    } else if (savedEditorFlag) {
        if (flag == 0) flag = *savedEditorFlag; // do not overwrite a new game-authored value
        savedEditorFlag.reset();
    }
    session.EditorApplied(enabled);
}
}
uint32_t CurrentPlayData(PPCContext& ctx, uint8_t* base) {
    if (!base || !ImageContains(EngineSlot, 4)) return 0;
    return PlayData(ctx, base, PPC_LOAD_U32(EngineSlot));
}
bool GuestRangeValid(uint32_t p, uint32_t length) { return AllocationContains(p, length); }
void Tick(PPCContext& ctx, uint8_t* base) {
    const uint64_t now = host_ui::GetActiveGameTimeMs();
    const auto previous = session.Get();
    if (now < nextSnapshot && !session.HasPending() && !previous.editorRequested && !savedEditorFlag) return;
    nextSnapshot = now + 250;
    Context context;
    Memory memory{{}};
    if (!base || !ImageContains(EngineSlot, 4) || !ImageContains(WorldSlot, 4) || !ImageContains(SceneSlot, 4)) {
        session.Tick(context, memory, false);
        if (base) ApplyEditor(base, false);
        return;
    }
    const auto world = PPC_LOAD_U32(WorldSlot), scene = PPC_LOAD_U32(SceneSlot);
    // Same observed free-roaming gate as teleport.cpp. CT HP/MP are explicitly
    // OUT-OF-BATTLE fields; do not advertise them as battle invulnerability.
    const bool field = scene == 0 || scene == 10;
    if (field && AllocationContains(world, 0x54)) {
        const auto level = PPC_LOAD_U32(world+0x50);
        if (AllocationContains(level, 4)) {
            const auto playData = PlayData(ctx, base, PPC_LOAD_U32(EngineSlot));
            // CT LO_BASE = Gold address - 0x44 = returned PlayData + 8.
            if (AllocationContains(playData, data::DataSize+8)) {
                context = {playData+8, world, level};
                memory.bytes = {base+context.root, data::DataSize};
            }
        }
    }
    session.Tick(context, memory, field);
    const auto current = session.Get();
    ApplyEditor(base, current.enabled && current.available && current.editorRequested);
    if (current.result == Result::Applied || savedEditorFlag) achievements::launcher::Cheated();
}
void PollHostControls() {
    // Called by debug_menu::Update on the existing SDL window/event thread.
    // Borrow HID's already-open controllers; never open, close or own devices.
    static uint32_t gameWindow = 0;
    auto* focus = SDL_GetKeyboardFocus();
    if (gameWindow && !SDL_GetWindowFromID(gameWindow)) gameWindow = 0;
    if (!gameWindow && focus) gameWindow = SDL_GetWindowID(focus);
    const auto edit = session.Get();
    static const bool backgroundRun = std::getenv("LO_BACKGROUND") != nullptr;
    const bool allowed = focus && SDL_GetWindowID(focus) == gameWindow &&
        !(SDL_GetWindowFlags(focus) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN)) &&
        !backgroundRun && !host_ui::IsStopping() &&
        !host_ui::IsGamePaused() && !IsOverlayVisible() && !settings::IsOpen() &&
        !edit.editorRequested && !edit.editorApplied;
    const auto binding = fast_forward::GetStatus().button;
    fast_forward::Buttons buttons;
    bool connected = false;
    uint64_t devices = 14695981039346656037ull;
    static uint64_t previousDevices = 0;
    if (allowed) {
        int count = 0;
        SDL_JoystickID* ids = SDL_GetGamepads(&count);
        for (int i = 0; i < count; ++i) {
            const auto instance = ids[i];
            auto* controller = SDL_GetGamepadFromID(instance);
            if (!controller || !SDL_GamepadConnected(controller)) continue;
            connected = true;
            devices = (devices ^ uint32_t(instance)) * 1099511628211ull;
            auto trigger = [&](SDL_GamepadAxis axis) {
                return uint8_t(std::max(0, int(SDL_GetGamepadAxis(controller, axis))) >> 7);
            };
            auto button = [&](SDL_GamepadButton input) {
                return uint8_t(SDL_GetGamepadButton(controller, input) ? 255 : 0);
            };
            buttons.lt = std::max(buttons.lt, trigger(SDL_GAMEPAD_AXIS_LEFT_TRIGGER));
            buttons.rt = std::max(buttons.rt, trigger(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
            buttons.lb = std::max(buttons.lb, button(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER));
            buttons.rb = std::max(buttons.rb, button(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER));
        }
        SDL_free(ids);
    }
#if LO_PLATFORM_ANDROID
    // On-screen inputs count as a controller, as they do for the game (#194).
    if (allowed) {
        const auto touch = hid::android_touch::Snapshot();
        auto button = [&](uint16_t mask) { return uint8_t((touch.buttons & mask) ? 255 : 0); };
        buttons.lt = std::max(buttons.lt, touch.leftTrigger);
        buttons.rt = std::max(buttons.rt, touch.rightTrigger);
        buttons.lb = std::max(buttons.lb, button(XAMINPUT_GAMEPAD_LEFT_SHOULDER));
        buttons.rb = std::max(buttons.rb, button(XAMINPUT_GAMEPAD_RIGHT_SHOULDER));
        connected = true;
    }
#endif
    // A newly connected controller must not inherit a prior device's armed press.
    if (devices != previousDevices) { fast_forward::Release(); previousDevices = devices; }
    const auto input = fast_forward::SelectButton(binding, buttons);
    fast_forward::Sample(input.button, input.pair, allowed && connected);
}
} // namespace debug_menu::cheats
