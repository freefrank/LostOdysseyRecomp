#include <stdafx.h>
#include "treasure_markers.h"
#include "cheats.h"
#include <host_ui/host_ui.h>
#include <os/logger.h>
#include <settings/config.h>
#include <atomic>
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <mutex>
#include <string_view>
#include <unordered_map>
#include <vector>

// Native minimap icon pass (called by the field minimap draw sub_82309408
// while the panel scissor is set): r3 = minimap manager (it draws the player
// icon at manager + 84), r4 = HUD (canvas at +116). Native Canvas triangle: r3 canvas,
// r4/r5/r6 -> float2 positions, r7 -> three FLinearColor vertex colours.
extern "C" PPC_FUNC(__imp__sub_8230B670);
extern "C" PPC_FUNC(__imp__sub_8230A7D0);

namespace debug_menu::treasure_markers {
namespace {
std::atomic<bool>& EnabledFlag()
{
    static std::atomic<bool> enabled{settings::GetConfig().treasureMarkers};
    return enabled;
}

constexpr uint32_t WorldSlot = 0x83318744, EngineSlot = 0x83315FB4;
constexpr uint32_t NamesSlot = 0x833690D0, NameCountSlot = 0x833690D4;
// Minimap manager fields used by sub_82309408 and its icon helpers.
constexpr uint32_t PanelMatrix = 464;    // 4x4 row-vector world -> canvas matrix
// Item actor fields (verified live on several maps and after save reload).
// Names/offsets from the game's UE3 reflection data: +0x208 m_ItemName (FString:
// UTF-16 data pointer, length incl. terminator), +0x258 m_State, +0x2B8 m_GlobalTBoxID.
constexpr uint32_t ItemCollected = 0x258, ItemName = 0x208, ItemSaveId = 0x2B8;
// Currency pickups are named 宝：お金（小/中/大） ("treasure: money (S/M/L)").
// (+0x20C, once taken for a "category" with 8 = currency, is the name's length.)
constexpr std::u16string_view CurrencyPrefix = u"\u5B9D\uFF1A\u304A\u91D1";
// fgGimmickDowsing +0x234 mp_Item: the fiItem dug up at that spot.
constexpr uint32_t DowsingItem = 0x234;
// fgGimmickDowsing +0x238 m_State (EDowsingState): 0 NONE = no hint yet or no locator of
// its m_Level, 1 IDLE (glowing), 2 CHECK, 3 IDLEWAIT, 4 END. Hint/dug bits live in
// PlayData + 0x31EBC; the game's tick sub_829C4078 moves NONE -> IDLE once both hold.
constexpr uint32_t DowsingState = 0x238;
bool DowsingActive(uint8_t* base, uint32_t spot)
{
    const uint8_t state = PPC_LOAD_U8(spot + DowsingState);
    return state >= 1 && state <= 3;
}
// fgGimmickTouchPoint +0x204 flag word; m_IsLock = 0x80000000. The game's touch
// check sub_829C15D0 refuses a locked point, so an item sitting on one can't be
// picked up until the map's script unlocks it (nbe_0 balloon/doll/gondola model).
constexpr uint32_t TouchFlags = 0x204, TouchLocked = 0x80000000u;
// fgGimmickTreasureBox: +0x218 bools (m_IsLock 0x80000000), +0x24C mp_Item. A chest
// the script hasn't revealed yet is locked and/or hidden (Actor bHidden: +0x70,
// 0x40000000); its touch point sits ~50 units from the item, beyond TouchRadius.
constexpr uint32_t ChestFlags = 0x218, ChestLocked = 0x80000000u, ChestItem = 0x24C;
constexpr uint32_t ActorFlags = 0x70, ActorHidden = 0x40000000u;
// Pickup items sit 0-5 units from their touch point.
constexpr float TouchRadius = 16.0f;
// Height difference (world units) beyond which an item counts as another floor.
constexpr float FloorDelta = 220.0f;
// Opened-treasure bits, indexed by save ID: big-endian u32 words at
// PlayData + 0x303F8 (= cheats root + 0x303F0), bit (id % 32) of word id / 32.
// Found by diffing two saves; the fiItem +0x258 flag is not restored for
// script-spawned treasures, this bit array is.
constexpr uint32_t OpenedBits = 0x303F8;

// Normal loot, currency, or no save slot (save ID -1; likely unobtainable).
// Dowsing = an fgGimmickDowsing spot's mp_Item (dug up, no chest); these can
// have save ID -1 too (nbe_0), so Dowsing wins over NoSaveId.
// Locked = on a locked touch point or in a locked/hidden chest (not obtainable yet).
// NoSaveId and Locked items are not drawn.
enum class Kind : uint8_t { Loot, Currency, NoSaveId, Dowsing, Locked };
// Fallback: dowsing spots sit ~30 units from their item (u3n_0 save ID 606).
constexpr float DowsingRadius = 64.0f;
struct Point { float x, y, z; Kind kind; uint32_t actor; };
std::mutex mutex;
std::vector<Point> points; // guarded by mutex
float playerHeight = NAN;  // guarded by mutex; pawn Z, NaN if unknown
uint64_t nextScan = 0;
uint32_t scannedWorld = 0;
enum class ActorType : uint8_t { Other, Item, Dowsing, TouchPoint, Chest };
std::unordered_map<uint32_t, ActorType> actorType; // class object -> type

bool Address(uint32_t p) { return p >= 0x100000 && p < 0x7BFF0000 && !(p & 3); }

bool NameIs(uint8_t* base, uint32_t object, std::u16string_view expected)
{
    if (!Address(object)) return false;
    const uint32_t names = PPC_LOAD_U32(NamesSlot), count = PPC_LOAD_U32(NameCountSlot);
    const uint32_t index = PPC_LOAD_U32(object + 0x2C);
    if (!Address(names) || count > 1000000 || index >= count) return false;
    const uint32_t entry = PPC_LOAD_U32(names + index * 4);
    if (!Address(entry)) return false;
    for (size_t i = 0; i <= expected.size(); ++i)
    {
        const char16_t c = char16_t(PPC_LOAD_U16(entry + 16 + uint32_t(i) * 2));
        if (i == expected.size()) return c == 0;
        if (c != expected[i]) return false;
    }
    return false;
}

float F32(uint8_t* base, uint32_t p) { return std::bit_cast<float>(PPC_LOAD_U32(p)); }

bool NameStartsWith(uint8_t* base, uint32_t item, std::u16string_view prefix)
{
    const uint32_t data = PPC_LOAD_U32(item + ItemName), length = PPC_LOAD_U32(item + ItemName + 4);
    if (!Address(data) || length <= prefix.size() || length > 256) return false;
    for (size_t i = 0; i < prefix.size(); ++i)
        if (char16_t(PPC_LOAD_U16(data + uint32_t(i) * 2)) != prefix[i]) return false;
    return true;
}

void Publish(std::vector<Point> next, float height = NAN)
{
    std::lock_guard lock(mutex);
    points = std::move(next);
    playerHeight = height;
}

// GEngine.GamePlayers[0] -> controller -> possessed pawn (as teleport.cpp).
float PlayerHeight(uint8_t* base)
{
    const uint32_t engine = PPC_LOAD_U32(EngineSlot);
    if (!Address(engine)) return NAN;
    const uint32_t players = PPC_LOAD_U32(engine + 0x2B8), count = PPC_LOAD_U32(engine + 0x2BC);
    if (!Address(players) || count == 0 || count > 4) return NAN;
    const uint32_t player = PPC_LOAD_U32(players);
    const uint32_t controller = Address(player) ? PPC_LOAD_U32(player + 0x40) : 0;
    const uint32_t pawn = Address(controller) ? PPC_LOAD_U32(controller + 0x204) : 0;
    if (!Address(pawn) || PPC_LOAD_U32(pawn + 0x210) != controller) return NAN;
    return F32(base, pawn + 0x100);
}

bool OpenedInSave(uint8_t* base, uint32_t playData, uint32_t id)
{
    if (!playData || id > 0xFFFF) return false;
    const uint32_t word = playData + OpenedBits + (id / 32) * 4;
    if (!debug_menu::cheats::GuestRangeValid(word, 4)) return false;
    return (PPC_LOAD_U32(word) >> (id % 32)) & 1;
}

std::vector<Point> Scan(uint8_t* base, uint32_t playData)
{
    std::vector<Point> result;
    const uint32_t world = PPC_LOAD_U32(WorldSlot);
    if (!Address(world)) return result;
    if (world != scannedWorld) { actorType.clear(); scannedWorld = world; }
    std::vector<Point> dowsing;
    std::vector<uint32_t> dowsingItems, inactiveDowsingItems;
    std::vector<Point> lockedTouch;
    std::vector<uint32_t> lockedChestItems;
    const uint32_t levels = PPC_LOAD_U32(world + 0x44), levelCount = PPC_LOAD_U32(world + 0x48);
    if (!Address(levels) || levelCount > 128) return result;
    for (uint32_t l = 0; l < levelCount; ++l)
    {
        const uint32_t level = PPC_LOAD_U32(levels + l * 4);
        if (!Address(level) || !NameIs(base, PPC_LOAD_U32(level + 0x34), u"Level")) continue;
        const uint32_t actors = PPC_LOAD_U32(level + 0x3C), count = PPC_LOAD_U32(level + 0x40);
        if (!Address(actors) || count > 16384) continue;
        for (uint32_t i = 0; i < count; ++i)
        {
            const uint32_t actor = PPC_LOAD_U32(actors + i * 4);
            if (!Address(actor) || PPC_LOAD_U32(actor + 0x28) != level) continue;
            const uint32_t cls = PPC_LOAD_U32(actor + 0x34);
            auto found = actorType.find(cls);
            if (found == actorType.end())
                found = actorType.emplace(cls, NameIs(base, cls, u"fiItem") ? ActorType::Item
                    : NameIs(base, cls, u"fgGimmickDowsing") ? ActorType::Dowsing
                    : NameIs(base, cls, u"fgGimmickTouchPoint") ? ActorType::TouchPoint
                    : NameIs(base, cls, u"fgGimmickTreasureBox") ? ActorType::Chest : ActorType::Other).first;
            if (found->second == ActorType::Chest)
            {
                const bool unavailable = (PPC_LOAD_U32(actor + ChestFlags) & ChestLocked)
                    || (PPC_LOAD_U32(actor + ActorFlags) & ActorHidden);
                const uint32_t item = PPC_LOAD_U32(actor + ChestItem);
                if (unavailable && Address(item) && lockedChestItems.size() < 1024) lockedChestItems.push_back(item);
                continue;
            }
            if (found->second == ActorType::TouchPoint)
            {
                if (!(PPC_LOAD_U32(actor + TouchFlags) & TouchLocked)) continue;
                const Point t{F32(base, actor + 0xF8), F32(base, actor + 0xFC), F32(base, actor + 0x100), Kind::Locked, actor};
                if (std::isfinite(t.x) && std::isfinite(t.y) && std::isfinite(t.z) && lockedTouch.size() < 4096) lockedTouch.push_back(t);
                continue;
            }
            if (found->second == ActorType::Dowsing)
            {
                const Point d{F32(base, actor + 0xF8), F32(base, actor + 0xFC), F32(base, actor + 0x100), Kind::Dowsing, actor};
                if (std::isfinite(d.x) && std::isfinite(d.y) && std::isfinite(d.z) && dowsing.size() < 1024) dowsing.push_back(d);
                const uint32_t item = PPC_LOAD_U32(actor + DowsingItem);
                if (Address(item) && dowsingItems.size() < 1024) dowsingItems.push_back(item);
                if (Address(item) && !DowsingActive(base, actor) && inactiveDowsingItems.size() < 1024)
                    inactiveDowsingItems.push_back(item);
                continue;
            }
            if (found->second != ActorType::Item) continue;
            if (PPC_LOAD_U8(actor + ItemCollected) != 0) continue;
            const uint32_t saveId = PPC_LOAD_U32(actor + ItemSaveId);
            if (saveId != 0xFFFFFFFFu && OpenedInSave(base, playData, saveId)) continue;
            const Kind kind = saveId == 0xFFFFFFFFu ? Kind::NoSaveId
                : NameStartsWith(base, actor, CurrencyPrefix) ? Kind::Currency : Kind::Loot;
            const Point p{F32(base, actor + 0xF8), F32(base, actor + 0xFC), F32(base, actor + 0x100), kind, actor};
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) continue;
            if (result.size() < 1024) result.push_back(p);
        }
    }
    for (auto& p : result)
    {
        if (std::find(dowsingItems.begin(), dowsingItems.end(), p.actor) != dowsingItems.end())
        {
            p.kind = Kind::Dowsing;
            if (std::find(inactiveDowsingItems.begin(), inactiveDowsingItems.end(), p.actor) != inactiveDowsingItems.end())
                p.actor = 0; // dropped below: the game doesn't show this spot yet
            continue;
        }
        bool locked = std::find(lockedChestItems.begin(), lockedChestItems.end(), p.actor) != lockedChestItems.end();
        if (!locked) for (const auto& t : lockedTouch)
        {
            const float dx = p.x - t.x, dy = p.y - t.y, dz = p.z - t.z;
            if (dx * dx + dy * dy + dz * dz < TouchRadius * TouchRadius) { locked = true; break; }
        }
        if (locked) { p.kind = Kind::Locked; continue; }
        if (p.kind == Kind::NoSaveId) continue;
        for (const auto& d : dowsing)
        {
            const float dx = p.x - d.x, dy = p.y - d.y, dz = p.z - d.z;
            if (dx * dx + dy * dy + dz * dz < DowsingRadius * DowsingRadius)
            {
                p.kind = Kind::Dowsing;
                if (!DowsingActive(base, d.actor)) p.actor = 0;
                break;
            }
        }
    }
    // Dowsing items only while the game shows their spot (hint known, locator owned).
    std::erase_if(result, [](const Point& p) {
        return p.kind == Kind::NoSaveId || p.kind == Kind::Locked || (p.kind == Kind::Dowsing && p.actor == 0);
    });
    return result;
}

struct Vec2 { float x, y; };
struct Color { float r, g, b, a; };

// Draw one triangle through the native Canvas batch, with a call frame on the
// live guest stack below the hooked function's entry r1 (unused at this point).
void Triangle(const PPCContext& ctx, uint8_t* base, uint32_t canvas, Vec2 a, Vec2 b, Vec2 c, Color color)
{
    PPCContext draw = ctx;
    const uint32_t sp = (ctx.r1.u32 - 0x400) & ~0xFu;
    const uint32_t data = sp + 0x200; // above the callee's frame, below ctx.r1
    PPC_STORE_U32(sp, ctx.r1.u32);
    const Vec2 v[3] = {a, b, c};
    for (uint32_t i = 0; i < 3; ++i)
    {
        PPC_STORE_U32(data + i * 8, std::bit_cast<uint32_t>(v[i].x));
        PPC_STORE_U32(data + i * 8 + 4, std::bit_cast<uint32_t>(v[i].y));
        const uint32_t col = data + 32 + i * 16;
        PPC_STORE_U32(col, std::bit_cast<uint32_t>(color.r));
        PPC_STORE_U32(col + 4, std::bit_cast<uint32_t>(color.g));
        PPC_STORE_U32(col + 8, std::bit_cast<uint32_t>(color.b));
        PPC_STORE_U32(col + 12, std::bit_cast<uint32_t>(color.a));
    }
    draw.r1.u64 = sp;
    draw.r3.u64 = canvas;
    draw.r4.u64 = data;
    draw.r5.u64 = data + 8;
    draw.r6.u64 = data + 16;
    draw.r7.u64 = data + 32;
    __imp__sub_8230A7D0(draw, base);
}

enum class Shape { Diamond, Square, Circle, Up, Down };

void Marker(const PPCContext& ctx, uint8_t* base, uint32_t canvas, Vec2 c, Shape shape, float r, Color color)
{
    if (shape == Shape::Circle)
    {
        constexpr int Segments = 12;
        constexpr float Step = 6.2831853f / Segments;
        for (int i = 0; i < Segments; ++i)
        {
            const Vec2 a{c.x + r * std::cos(Step * i), c.y + r * std::sin(Step * i)};
            const Vec2 b{c.x + r * std::cos(Step * (i + 1)), c.y + r * std::sin(Step * (i + 1))};
            Triangle(ctx, base, canvas, c, a, b, color);
        }
        return;
    }
    if (shape == Shape::Square)
    {
        const float h = r * 0.8f;
        const Vec2 tl{c.x - h, c.y - h}, tr{c.x + h, c.y - h}, br{c.x + h, c.y + h}, bl{c.x - h, c.y + h};
        Triangle(ctx, base, canvas, tl, tr, br, color);
        Triangle(ctx, base, canvas, tl, br, bl, color);
        return;
    }
    if (shape == Shape::Diamond)
    {
        const Vec2 top{c.x, c.y - r}, right{c.x + r, c.y}, bottom{c.x, c.y + r}, left{c.x - r, c.y};
        Triangle(ctx, base, canvas, top, right, bottom, color);
        Triangle(ctx, base, canvas, top, bottom, left, color);
        return;
    }
    const float s = shape == Shape::Up ? -1.0f : 1.0f; // tip direction on screen
    Triangle(ctx, base, canvas, {c.x, c.y + s * r * 1.15f},
        {c.x + r, c.y - s * r * 0.75f}, {c.x - r, c.y - s * r * 0.75f}, color);
}

void Draw(const PPCContext& ctx, uint8_t* base)
{
    const uint32_t manager = ctx.r3.u32;
    const uint32_t hud = ctx.r4.u32;
    if (!Address(manager) || !Address(hud)) return;
    const uint32_t canvas = PPC_LOAD_U32(hud + 116);
    if (!Address(canvas)) return;
    std::array<float, 16> m{};
    for (uint32_t i = 0; i < 16; ++i)
    {
        m[i] = F32(base, manager + PanelMatrix + i * 4);
        if (!std::isfinite(m[i])) return;
    }
    std::vector<Point> copy;
    float playerZ = NAN;
    {
        std::lock_guard lock(mutex);
        copy = points;
        playerZ = playerHeight;
    }
    if (copy.empty()) return;
    const bool floors = std::isfinite(playerZ);
    static bool loggedMatrix = false;
    if (!loggedMatrix)
    {
        loggedMatrix = true;
        LOG_INFO("treasure markers: first draw, panel matrix x=({},{},{},{}) y=({},{},{},{}) playerZ={}",
            m[0], m[4], m[8], m[12], m[1], m[5], m[9], m[13], playerZ);
    }
    constexpr Color outline{0.02f, 0.02f, 0.02f, 0.9f};
    // Colour = kind; shape = floor (diamond same floor, triangle above/below).
    constexpr Color loot{1.0f, 0.5f, 0.05f, 1.0f};      // orange
    constexpr Color currency{1.0f, 0.9f, 0.15f, 1.0f};  // yellow
    constexpr Color dowsingSpot{0.7f, 0.3f, 1.0f, 1.0f}; // purple
    for (const auto& p : copy)
    {
        // Same transform as the native map pieces and icons: v * M (row vector).
        const Vec2 c{p.x * m[0] + p.y * m[4] + p.z * m[8] + m[12],
                     p.x * m[1] + p.y * m[5] + p.z * m[9] + m[13]};
        if (!std::isfinite(c.x) || !std::isfinite(c.y) || std::abs(c.x) > 8192 || std::abs(c.y) > 8192) continue;
        Shape shape = Shape::Diamond;
        if (floors && p.z - playerZ > FloorDelta) shape = Shape::Up;
        else if (floors && playerZ - p.z > FloorDelta) shape = Shape::Down;
        const bool same = shape == Shape::Diamond;
        if (same && p.kind == Kind::Dowsing) shape = Shape::Circle;
        Marker(ctx, base, canvas, c, shape, same ? 5.0f : 4.5f, outline);
        const Color fill = p.kind == Kind::Currency ? currency
            : p.kind == Kind::Dowsing ? dowsingSpot : loot;
        Marker(ctx, base, canvas, c, shape, same ? 3.5f : 3.0f, fill);
    }
}
} // namespace

bool Enabled() { return EnabledFlag().load(std::memory_order_relaxed); }

void SetEnabled(bool enabled)
{
    EnabledFlag().store(enabled, std::memory_order_relaxed);
    if (!settings::SaveTreasureMarkers(enabled))
        LOG_WARNING("debug menu: failed to persist treasure markers setting");
    LOG_INFO("debug menu: treasure markers {}", enabled);
}

void Tick(PPCContext& ctx, uint8_t* base)
{
    if (!Enabled() || !base)
    {
        if (!Enabled()) { nextScan = 0; Publish({}); }
        return;
    }
    const uint64_t now = host_ui::GetActiveGameTimeMs();
    if (now < nextScan) return;
    nextScan = now + 250;
    // No scene-state gate: after the seamless disc 1 -> 2 swap the scene slot
    // stays 2 in the field (teleport/cheats use 0 or 10). Markers are only drawn
    // from the native minimap pass anyway; just require a possessed player pawn.
    const float height = PlayerHeight(base);
    if (!std::isfinite(height)) { Publish({}); return; }
    auto found = Scan(base, debug_menu::cheats::CurrentPlayData(ctx, base));
    static size_t logged = SIZE_MAX;
    if (found.size() != logged)
    {
        logged = found.size();
        LOG_INFO("treasure markers: {} uncollected treasure(s) in loaded levels", logged);
    }
    Publish(std::move(found), height);
}
} // namespace debug_menu::treasure_markers

PPC_FUNC(sub_8230B670)
{
    if (debug_menu::treasure_markers::Enabled())
        debug_menu::treasure_markers::Draw(ctx, base);
    __imp__sub_8230B670(ctx, base);
}
