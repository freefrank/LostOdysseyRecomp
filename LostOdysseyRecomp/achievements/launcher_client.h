#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// Achievements in RecompLauncher. The launcher starts the game with RL_SESSION naming a local
// pipe (Windows) or socket; unlocks go there as Recomp Achievements messages, one JSON object
// per line (github.com/elripalda/RecompAchievements, docs/SPEC.md, "The channel"). The launcher
// does the rest: toasts, profile, Ranked or Casual. Not started by it, every call does nothing.
//
// The library of that project is not used: it needs the rcheevos sources for memory rules, which
// an Xbox 360 title does not have. A worker thread owns the connection, so no call waits for it.
namespace achievements::launcher {
struct Title {
    uint16_t id = 0;
    std::string name, description; // UTF-8
    uint16_t score = 0;
};
struct Session {
    std::string endpoint; // RL_SESSION
    std::string version;  // the game's own
    std::vector<Title> titles;
    std::vector<uint16_t> earned;                 // before this session: kept there, never Ranked
    std::function<uint64_t()> frame;              // frames presented so far
    std::function<void(const std::string&)> log;
};
// Once, before the game's code runs.
void Start(Session session);
// The game awarded it, earned before or not.
void Award(uint16_t id);
void SaveLoaded();
// A debug-menu cheat took effect: unlocks no longer count as Ranked this session.
void Cheated();
// The launcher shows the unlocks itself, so the game's own toast stays hidden.
bool ShowsToasts();
}
