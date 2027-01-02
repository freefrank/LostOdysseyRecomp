#pragma once
#include <cstdint>

// Cheats / Battle/Field: append the exact numbers (traced from the battle code)
// to skill descriptions, e.g. Guard Heal "... (10% of max HP)". Edits the
// loaded description strings in guest memory; game files are not touched.
// Off by default; saved as skill_details in settings.ini.
namespace debug_menu::skill_details {
bool Enabled();
void SetEnabled(bool enabled);
// Guest game thread only (engine tick): applies or restores the texts.
void Tick(uint8_t* base);
} // namespace debug_menu::skill_details
