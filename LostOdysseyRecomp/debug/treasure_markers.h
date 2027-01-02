#pragma once
#include <cstdint>

// Cheats / Battle/Field: mark uncollected treasures (fiItem actors) on the
// game's own field Navigation minimap. The markers are drawn by the guest
// minimap code path with its own world->panel matrix, so they line up on every
// map, including rotated ones. Off by default; saved as treasure_markers in
// settings.ini.
namespace debug_menu::treasure_markers {
bool Enabled();
void SetEnabled(bool enabled);
// Guest game thread only (engine tick): rescans loaded levels for treasures.
void Tick(PPCContext& ctx, uint8_t* base);
} // namespace debug_menu::treasure_markers
