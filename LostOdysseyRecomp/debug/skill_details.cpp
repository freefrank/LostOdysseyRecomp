#include <stdafx.h>
#include "skill_details.h"
#include <kernel/heap.h>
#include <kernel/memory.h>
#include <os/logger.h>
#include <settings/config.h>
#include <array>
#include <atomic>
#include <string_view>

// Skill descriptions: a TArray<FString> indexed by skill ID, held in the static
// battle data block at 0x83264978 (+0x98 data pointer, +0x9C count = 512 in the
// USA/Europe build; ID 49 = Guard Heal "Recovers HP when Defend is used.").
// The same block's +0x48 is the skill table (104 bytes per ID) that the battle
// setup sub_82AC0888 turns into status flags.
//
// Numbers and where they come from:
// - Guard Heal (49) sets status 105, Relax (50) status 106, Stand Ready (51)
//   status 107. sub_82B1F3A0 runs for a defending unit: 105 heals
//   int(MaxHP * 0.1) HP (min 1), 106 restores int(MaxMP * 0.1) MP (min 1),
//   107 adds MaxHP * 0.125 to GC, capped at MaxHP. 0.1 = float at 0x82000DAC,
//   0.125 at 0x82000B3C; MaxHP/MaxMP = battle unit +2592/+2620.
// - Chance rolls use sub_82AA0838(rng, chance, ...): roll 0..99, success if
//   chance >= roll, so a chance of N succeeds (N+1)% of the time.
//   Counter / Spell Counter / Weapon Guard (status 232/233/234): chance = table
//   value 10 (50 for the "2" versions); several sources take the max, and
//   "Increases counterattack rate" raises both counters to at least 20
//   (sub_82AC0888). Counter Guard 109, Absorb Attack 139, Absorb Magic 140:
//   chance 30 (sub_82B1FDF8, sub_82B1FF20, sub_82B09258). Lucky 0 Magic Damage
//   129: chance 5 (sub_82B0A3B0). Double counter damage 238: chance 10, x2
//   (sub_82B21148). Lucky GC Ignore 112: GC still applies when a chance-30 roll
//   succeeds, so it is ignored 69% of the time (sub_82B20EF0).
// - Power Guard 108: Defend multiplies damage by 0.6 instead of 0.8
//   (sub_82B0A260; 0x82000B5C / 0x82000D50).
// - MP cost 236: cost - cost/4 (sub_82AC1AF0). Casting time 252: the lowest
//   table value applies, as a percentage (sub_82ACD770).
// - Auto HP/MP 250/251: each turn MaxHP (MaxMP) * 0.0625 (0x82218384) * value 1
//   (sub_82ACB120).
// - Resourceful 102 (all items) and Potion Booster 104 (healing items): x1.5
//   (sub_82B097A0 sets the flag, 0x82000E1C = 1.5).
// - Stat skills, level = table value, summed over equipped skills
//   (sub_82AC0888): max HP/MP +10% of base per level, attack/defense +5% of
//   base per level, magic defense and evasion +5 per level.
// - Absorb (sub_82B21970): on a normal Attack the absorb effects need a
//   chance-50 roll; MP absorb 230 = table value 5/10 % of damage, weapon HP
//   absorb 20%; absorb boost 239 doubles both (its table value is unused).
//   Drain Shower 103 divides the amount by the number of allies.
// - Steal rate 110: steal chances x2 (sub_82B08F88, sub_82B22100).
// - Loot (sub_82AC2140): each party member with 145 shrinks the 0..99 rarity
//   roll by 5 (common tier >= 50). Double Loot 147: chance-5 roll for x2
//   (sub_82AC20B0).
// - Critical Heal 98: 10% of max HP on a critical hit (sub_82B22948).
// - Critical HP = status 1: HP <= MaxHP * 0.125 (sub_82B2B468). Persistence
//   135 sets HP to 1 and clears itself (once per battle). MP Guard 141 needs
//   status 1. Crisis skills 154-158 fire on status 1 (sub_82AF82D0).
// - Command attacks: each command's handler (sub_82B0CD88..) sets a mode, and
//   sub_82B09D98 adjusts the damage by mode: 1 sets the critical flag (x1.5 in
//   sub_82B22948, 0x82000E1C) = Power Hit; 2 +50% per member of difference;
//   3 +row(+88)% summed over equipped skills (mostly 1); 4 +50% per 5 empty
//   slots (min 1x). Mode-to-command matched by description, not by a table.
// - Wall/Walla/Wallus: target GC += MaxHP * row(+76) * 0.01 (sub_82B10DD8);
//   action +120 = row +76 is confirmed by the Ultimate Hit handler
//   (sub_82B0D088 uses it as the turn count).
// - Element Resistance Up (157-161): element statuses 48-52 with value 0;
//   sub_82B09470 turns that into reaction code 6, and every damage handler
//   (e.g. sub_82B0B178) then does int((damage + 1) * 0.5) (0x8201F9F0).
// - Items: equipment row +48 picks an effect row (block +0xC, 96 bytes);
//   effect +68 = power, +64 = MP part of HP+MP items, +32 = kind. Handlers are
//   registered per kind by sub_82AD1378 (kind k at +216 + 4k). For items
//   (action +77 set) sub_82B09B30 returns the power unchanged, with no random
//   spread (sub_82B0A188): kind 1 HP sub_82B0A568, 23 MP sub_82B0A698,
//   24 HP+MP sub_82B0A7A0. Potion Booster etc. then x1.5.
// - Revive (kind 7, sub_82B0FFF0) and spirit magic 130 (kind 18, sub_82B12870):
//   sub_82B2B9E0 mode 4/5 sets HP/MP to max / effect +52 (+56 for MP).
// - Damage Up rings: ring row +184 = enhancement row 768+X (type +184,
//   level +192; 11-13 are the "+" rings, same numbers). sub_82B20D38: Lv 1/2/3
//   = x1.25/x1.5/x1.75; sub_82AA0E10 gives the full value for timing result 2
//   and 1 + (x-1)*0.25 for result 1 (assumed Perfect / Good). Other types,
//   checked with sub_82AA0890(type, mask, level): 1 element sub_82B207A0
//   (x1.5/2/3, only vs an enemy weak to it), 2 creature killer sub_82B20B30
//   (x1.5/2/3), 3 ailment sub_82AA0E98 (chance 30/60/100), 4 absorb
//   sub_82B22100 (HP 10/20/30, MP 5/10/20 % of damage), 5 crit sub_82B20270
//   (+20/30/40), 6 steal sub_82B22100 (60/80/100, x2 with status 110), 7 GC
//   sub_82AC7650 (mask 0 chance 60/80/100; mask 1 GC damage x2/x4/x8, only for
//   result 2). Chance values go through sub_82AA0DB0 (full / quarter) and then
//   the (N+1)% roll. Type 9 (casting delay, sub_82AC7240): Attack/command hits
//   on a target with a pending spell add 12/8/4 ticks (Good: a quarter) on top of
//   the Mental Stability base delay 8/4/2/0.
namespace debug_menu::skill_details {
namespace {
std::atomic<bool>& EnabledFlag()
{
    static std::atomic<bool> enabled{settings::GetConfig().skillDetails};
    return enabled;
}
} // namespace

bool Enabled() { return EnabledFlag().load(std::memory_order_relaxed); }

void SetEnabled(bool enabled)
{
    EnabledFlag().store(enabled, std::memory_order_relaxed);
    if (!settings::SaveSkillDetails(enabled))
        LOG_WARNING("debug menu: failed to persist skill details setting");
    LOG_INFO("debug menu: skill details {}", enabled);
}

namespace {
constexpr uint32_t MinCount = 64, MaxCount = 4096;
// Description TArray<FString>s in the static battle data block 0x83264978,
// each indexed by ID: +0x98 skills (512), +0xA4 equipment and items (1024,
// same IDs as the 196-byte equipment table at +0x0), +0x8C white/spirit magic
// (256, same IDs as the 96-byte effect table at +0xC), +0xB0 ring
// enhancements (256, enhancement ID = equipment row 768+ID; shown in the
// Equip screen's Enhancements panel).
enum class Table : uint8_t { Skill, Equipment, Magic, Enhancement, Count };
constexpr std::array<uint32_t, size_t(Table::Count)> TableArray{0x83264A10, 0x83264A1C, 0x83264A04, 0x83264A28};

struct Detail
{
    uint32_t id;
    std::u16string_view original;
    std::u16string_view suffix;
    Table table = Table::Skill;
    // When set, replaces the whole text instead of appending `suffix` (used for
    // the small Enhancements panel, where the numbers go on their own line).
    std::u16string_view replacement = {};
};
// Descriptions go through a printf-style formatter: write '%%' for '%'
// (a bare "12.5% of" showed as "12.50f", i.e. "% o" became octal 0).
// `original` guards against a different build or language: an entry is only
// changed when its current text matches.
constexpr std::array Details{
    Detail{49, u"Recovers HP when Defend is used.", u" (10%% of max HP)"},
    Detail{50, u"Recovers MP when Defend is used.", u" (10%% of max MP)"},
    Detail{51, u"Recovers GC when using Defend while being attacked.", u" (12.5%% of max HP)"},
    Detail{40, u"Randomly performs a counter attack against the enemy's regular attacks.", u" (11%% chance)"},
    Detail{41, u"Randomly performs a black magic counter attack against the enemy's magical attacks.", u" (11%% chance)"},
    Detail{42, u"Occasionally guards from the enemy's attacks.", u" (11%% chance)"},
    Detail{43, u"Occasionally absorbs the damage inflicted by enemies.", u" (31%% chance)"},
    Detail{44, u"Occasionally absorbs the magic damage inflicted by enemies.", u" (31%% chance)"},
    Detail{47, u"Occasionally guards against enemy counterattacks.", u" (31%% chance)"},
    Detail{52, u"Defend becomes stronger.", u" (Defend: 60%% damage taken instead of 80%%)"},
    Detail{53, u"Occasionally ignores GC when causing damage to the enemy.", u" (69%% chance)"},
    Detail{57, u"Automatic HP recovery at the end of every turn.", u" (6.25%% of max HP)"},
    Detail{58, u"Automatic MP recovery at the end of every turn.", u" (6.25%% of max MP)"},
    Detail{59, u"Slightly reduces spell-casting time.", u" (75%% of normal)"},
    Detail{60, u"Reduces spell-casting time.", u" (50%% of normal)"},
    Detail{61, u"Reduces the MP used by Skills and Magic.", u" (-25%%)"},
    Detail{65, u"Occasionally doubles the counterattack damage.", u" (11%% chance)"},
    Detail{66, u"Increases counterattack rate.", u" (Counter and Spell Counter at least 21%%)"},
    Detail{70, u"Increases the effect of items used during battles.", u" (x1.5)"},
    Detail{71, u"Boosts the amount of HP restored by healing items during battle.", u" (x1.5)"},
    Detail{124, u"Increases max HP.", u" (+10%%)"},
    Detail{125, u"Increases max HP.", u" (+20%%)"},
    Detail{126, u"Increases max HP.", u" (+30%%)"},
    Detail{127, u"Increases max HP.", u" (+40%%)"},
    Detail{128, u"Increases max MP.", u" (+10%%)"},
    Detail{129, u"Increases max MP.", u" (+20%%)"},
    Detail{130, u"Increases max MP.", u" (+30%%)"},
    Detail{131, u"Increases max MP.", u" (+40%%)"},
    Detail{132, u"Increases physical attack power.", u" (+5%%)"},
    Detail{133, u"Increases physical attack power.", u" (+10%%)"},
    Detail{134, u"Increases physical defense.", u" (+5%%)"},
    Detail{135, u"Increases physical defense.", u" (+10%%)"},
    Detail{136, u"Increases magical defense.", u" (+5)"},
    Detail{137, u"Increases magical defense.", u" (+10)"},
    Detail{138, u"Increases evasion rate against normal attacks.", u" (+5)"},
    Detail{181, u"Occasionally decreases the damage inflicted by magic to 0.", u" (6%% chance)"},
    Detail{219, u"Performs a frequently successful counter attack against the enemy's regular attacks.", u" (51%% chance)"},
    Detail{220, u"Performs a frequently successful magical counter attack against the enemy's magical attacks.", u" (51%% chance)"},
    Detail{221, u"Frequently guards from the enemy's attacks.", u" (51%% chance)"},
    Detail{222, u"Significantly reduces spell-casting time.", u" (25%% of normal)"},
    Detail{34, u"Allows the user to absorb a small amount of MP with the Attack command.", u" (5%% of damage, 51%% chance)"},
    Detail{35, u"Allows the user to absorb a larger amount of MP with the Attack command.", u" (10%% of damage, 51%% chance)"},
    Detail{37, u"Shares absorbed HP or MP with all allies when attacking.", u" (split evenly)"},
    Detail{45, u"Damage taken from MP instead of HP when HP is low.", u" (at 12.5%% HP or less)"},
    Detail{46, u"Stays alive even when damage taken depletes HP to 0.", u" (left at 1 HP, once per battle)"},
    Detail{62, u"Increases the success rate of Steal.", u" (x2)"},
    Detail{67, u"Boosts the effects of absorption attacks.", u" (absorbed amount x2)"},
    Detail{68, u"Boosts the effects of absorption attacks.", u" (absorbed amount x2)"},
    Detail{72, u"Increases the chance of obtaining items after winning a battle.", u" (common drop 50%% -> 47%%, stacks per member)"},
    Detail{73, u"Doubles the gold obtained after winning a battle.", u" (whole party, doesn't stack)"},
    Detail{74, u"Occasionally doubles the items obtained after winning a battle.", u" (6%% per item; whole party, doesn't stack)"},
    Detail{75, u"Doubles the experience obtained after winning a battle.", u" (whole party, doesn't stack)"},
    Detail{76, u"Doubles the SP obtained after winning a battle.", u" (whole party, doesn't stack)"},
    Detail{173, u"HP recovery when critical hits occur.", u" (10%% of max HP)"},
    Detail{176, u"Complete Defense will be activated in Critical HP status (once per battle).", u" (Critical HP: 12.5%% or less)"},
    Detail{177, u"Magic-casting time reduced during Critical HP status.", u" (at 12.5%% HP or less)"},
    Detail{178, u"Automatically recovers HP during Critical HP status.", u" (at 12.5%% HP or less)"},
    Detail{179, u"Increased Magical and Physical attack power during Critical HP status.", u" (at 12.5%% HP or less)"},
    Detail{180, u"Increased Magical and Physical Defense during Critical HP status.", u" (at 12.5%% HP or less)"},
    Detail{21, u"Inflicts a powerful and damaging attack on one enemy.", u" (always a critical hit: x1.5; 1-D)"},
    Detail{23, u"Inflicts damage on one enemy based on the member difference.", u" (+50%% per enemy more than your party; 1-D)"},
    Detail{24, u"Inflicts damage on one enemy based on currently equipped skills.", u" (+1%% per equipped skill; 1-D)"},
    Detail{25, u"Inflicts damage on one enemy depending on your allies' empty Skill Slots.", u" (+50%% per 5 empty slots; 1-D)"},
    Detail{31, u"Slightly increases GC of the front row.", u" (+10%% of max HP; 1-H)"},
    Detail{32, u"Increases GC of the front row.", u" (+20%% of max HP; 2-S)"},
    Detail{33, u"Significantly increases GC of the front row.", u" (+40%% of max HP; 3-S)"},
    Detail{29, u"Inflicts damage on enemy front row and reduces enemy GC.", u" (x0.5 damage; GC -10%% of target max HP; 1-H)"},
    Detail{2, u"Steals an item from one enemy.", u" (31%% chance)"},
    Detail{3, u"Taunted enemy will direct attacks against user.", u" (81%% chance, 3 turns)"},
    Detail{11, u"Transfers some of the user's MP to another party member.", u" (12.5%% of the user's current MP)"},
    Detail{12, u"Transfers some of the user's MP to another party member.", u" (25%% of the user's current MP)"},
    Detail{13, u"Turns remaining HP into MP (once per battle).", u" (MP + 33.3%% of current HP)"},
    Detail{14, u"Recovers the HP of one party member.", u" (100 HP, +10%% per caster heal rank above 1)"},
    Detail{15, u"Puts enemies to sleep and ends the battle.", u" (11%% chance)"},
    Detail{17, u"Raises the abilities of one party member.", u" (+2 levels, 3 turns)"},
    Detail{4, u"Reduces GC loss when attacked for a short while.", u" (GC loss halved, 3 turns)"},
    Detail{5, u"Nullifies all damage for a while.", u" (2 turns)"},
    Detail{19, u"Nullifies the enemy's counter attack (once per battle).", u" (3 turns)"},
    Detail{7, u"Two spells can be cast consecutively.", u" (casting time: longer one + half of the shorter)"},
    Detail{8, u"Two spells can be cast consecutively.", u" (casting time: longer one + half of the shorter)"},
    Detail{9, u"Reduces the spell-casting time for one party member.", u" (next spell x0.5; user can't act until it's cast, max 3 turns)"},
    Detail{10, u"Reduces the spell-casting time of the user.", u" (casting time x0.7, 3 turns)"},
    Detail{54, u"Reduces interference with magic-casting speed caused by enemy attacks.", u" (delay when hit: 8 -> 4)"},
    Detail{139, u"Reduces interference to magic-casting caused by enemy attacks.", u" (casting delay when hit: 8 -> 2)"},
    Detail{69, u"Boosts the amount of HP restored by healing magic.", u" (x1.25)"},
    Detail{157, u"Reduces Fire Element damage.", u" (damage halved)", Table::Skill},
    Detail{158, u"Reduces Water Element damage.", u" (damage halved)", Table::Skill},
    Detail{159, u"Reduces Wind Element damage.", u" (damage halved)", Table::Skill},
    Detail{160, u"Reduces Earth Element damage.", u" (damage halved)", Table::Skill},
    Detail{161, u"Reduces Fire, Water, Wind, and Earth Element damage.", u" (damage halved)", Table::Skill},
    Detail{448, u"Medicine that slightly restores HP of one party member.", u" (100 HP)", Table::Equipment},
    Detail{449, u"Strong medicine that restores HP of one party member.", u" (500 HP)", Table::Equipment},
    Detail{450, u"High-quality medicine that greatly restores HP of one party member.", u" (1000 HP)", Table::Equipment},
    Detail{452, u"Magic medicine that slightly restores MP of one party member.", u" (50 MP)", Table::Equipment},
    Detail{453, u"Strong magic medicine that restores MP of one party member.", u" (250 MP)", Table::Equipment},
    Detail{454, u"High-quality magic medicine that greatly restores MP of one party member.", u" (500 MP)", Table::Equipment},
    Detail{456, u"A herbal medicine that slightly restores HP and MP of one party member.", u" (100 HP, 50 MP)", Table::Equipment},
    Detail{457, u"A gold-colored medicine that restores HP and MP of one party member.", u" (500 HP, 250 MP)", Table::Equipment},
    Detail{477, u"Tail feather that revives a KO'd ally and slightly restores HP.", u" (revives with 25%% of max HP)", Table::Equipment},
    Detail{481, u"A drink that raises an ally's physical attack power during battle.", u" (Attack +60%%)", Table::Equipment},
    Detail{484, u"A magic stone that inflicts light Fire Element damage on one enemy.", u" (158 damage)", Table::Equipment},
    Detail{485, u"A magic stone that inflicts medium Fire Element damage on one enemy.", u" (528 damage)", Table::Equipment},
    Detail{486, u"A magic stone that inflicts major Fire Element damage on one enemy.", u" (1306 damage)", Table::Equipment},
    Detail{487, u"A magic stone that inflicts light Water Element damage on one enemy.", u" (158 damage)", Table::Equipment},
    Detail{488, u"A magic stone that inflicts medium Water Element damage on one enemy.", u" (528 damage)", Table::Equipment},
    Detail{489, u"A magic stone that inflicts major Water Element damage on one enemy.", u" (1306 damage)", Table::Equipment},
    Detail{490, u"A magic stone that inflicts light Wind Element damage on one enemy.", u" (158 damage)", Table::Equipment},
    Detail{491, u"A magic stone that inflicts medium Wind Element damage on one enemy.", u" (528 damage)", Table::Equipment},
    Detail{492, u"A magic stone that inflicts major Wind Element damage on one enemy.", u" (1306 damage)", Table::Equipment},
    Detail{493, u"A magic stone that inflicts light Earth Element damage on one enemy.", u" (158 damage)", Table::Equipment},
    Detail{494, u"A magic stone that inflicts medium Earth Element damage on one enemy.", u" (528 damage)", Table::Equipment},
    Detail{495, u"A magic stone that inflicts major Earth Element damage on one enemy.", u" (1306 damage)", Table::Equipment},
    Detail{1, u"Inflicts fire damage.", u"", Table::Enhancement, u"Inflicts fire damage.\\n(if weak: Perfect x1.5, Good x1.125)"},
    Detail{2, u"Inflicts severe fire damage.", u"", Table::Enhancement, u"Inflicts severe fire damage.\\n(if weak: Perfect x2, Good x1.25)"},
    Detail{3, u"Inflicts critical fire damage.", u"", Table::Enhancement, u"Inflicts critical fire damage.\\n(if weak: Perfect x3, Good x1.5)"},
    Detail{4, u"Inflicts water damage.", u"", Table::Enhancement, u"Inflicts water damage.\\n(if weak: Perfect x1.5, Good x1.125)"},
    Detail{5, u"Inflicts severe water damage.", u"", Table::Enhancement, u"Inflicts severe water damage.\\n(if weak: Perfect x2, Good x1.25)"},
    Detail{6, u"Inflicts critical water damage.", u"", Table::Enhancement, u"Inflicts critical water damage.\\n(if weak: Perfect x3, Good x1.5)"},
    Detail{7, u"Inflicts wind damage.", u"", Table::Enhancement, u"Inflicts wind damage.\\n(if weak: Perfect x1.5, Good x1.125)"},
    Detail{8, u"Inflicts severe wind damage.", u"", Table::Enhancement, u"Inflicts severe wind damage.\\n(if weak: Perfect x2, Good x1.25)"},
    Detail{9, u"Inflicts critical wind damage.", u"", Table::Enhancement, u"Inflicts critical wind damage.\\n(if weak: Perfect x3, Good x1.5)"},
    Detail{10, u"Inflicts earth damage.", u"", Table::Enhancement, u"Inflicts earth damage.\\n(if weak: Perfect x1.5, Good x1.125)"},
    Detail{11, u"Inflicts severe earth damage.", u"", Table::Enhancement, u"Inflicts severe earth damage.\\n(if weak: Perfect x2, Good x1.25)"},
    Detail{12, u"Inflicts critical earth damage.", u"", Table::Enhancement, u"Inflicts critical earth damage.\\n(if weak: Perfect x3, Good x1.5)"},
    Detail{13, u"Inflicts fire damage. Effective area is widened.", u"", Table::Enhancement, u"Inflicts fire damage. Wider area.\\n(if weak: Perfect x1.5, Good x1.125)"},
    Detail{14, u"Inflicts severe fire damage. Effective area is widened.", u"", Table::Enhancement, u"Inflicts severe fire damage. Wider area.\\n(if weak: Perfect x2, Good x1.25)"},
    Detail{15, u"Inflicts critical fire damage. Effective area is widened.", u"", Table::Enhancement, u"Inflicts critical fire damage. Wider area.\\n(if weak: Perfect x3, Good x1.5)"},
    Detail{16, u"Inflicts water damage. Effective area is widened.", u"", Table::Enhancement, u"Inflicts water damage. Wider area.\\n(if weak: Perfect x1.5, Good x1.125)"},
    Detail{17, u"Inflicts severe water damage. Effective area is widened.", u"", Table::Enhancement, u"Inflicts severe water damage. Wider area.\\n(if weak: Perfect x2, Good x1.25)"},
    Detail{18, u"Inflicts critical water damage. Effective area is widened.", u"", Table::Enhancement, u"Inflicts critical water damage. Wider area.\\n(if weak: Perfect x3, Good x1.5)"},
    Detail{19, u"Inflicts wind damage. Effective area is widened.", u"", Table::Enhancement, u"Inflicts wind damage. Wider area.\\n(if weak: Perfect x1.5, Good x1.125)"},
    Detail{20, u"Inflicts severe wind damage. Effective area is widened.", u"", Table::Enhancement, u"Inflicts severe wind damage. Wider area.\\n(if weak: Perfect x2, Good x1.25)"},
    Detail{21, u"Inflicts critical wind damage. Effective area is widened.", u"", Table::Enhancement, u"Inflicts critical wind damage. Wider area.\\n(if weak: Perfect x3, Good x1.5)"},
    Detail{22, u"Inflicts earth damage. Effective area is widened.", u"", Table::Enhancement, u"Inflicts earth damage. Wider area.\\n(if weak: Perfect x1.5, Good x1.125)"},
    Detail{23, u"Inflicts severe earth damage. Effective area is widened.", u"", Table::Enhancement, u"Inflicts severe earth damage. Wider area.\\n(if weak: Perfect x2, Good x1.25)"},
    Detail{24, u"Inflicts critical earth damage. Effective area is widened.", u"", Table::Enhancement, u"Inflicts critical earth damage. Wider area.\\n(if weak: Perfect x3, Good x1.5)"},
    Detail{25, u"Inflicts significant damage on enemy beasts.", u"", Table::Enhancement, u"Inflicts significant damage on enemy beasts.\\n(Perfect x1.5, Good x1.125)"},
    Detail{26, u"Inflicts massive damage on enemy beasts.", u"", Table::Enhancement, u"Inflicts massive damage on enemy beasts.\\n(Perfect x2, Good x1.25)"},
    Detail{27, u"Inflicts critical damage on enemy beasts.", u"", Table::Enhancement, u"Inflicts critical damage on enemy beasts.\\n(Perfect x3, Good x1.5)"},
    Detail{28, u"Inflicts significant damage on mechanical enemies.", u"", Table::Enhancement, u"Inflicts significant damage on mechanical enemies.\\n(Perfect x1.5, Good x1.125)"},
    Detail{29, u"Inflicts massive damage on mechanical enemies.", u"", Table::Enhancement, u"Inflicts massive damage on mechanical enemies.\\n(Perfect x2, Good x1.25)"},
    Detail{30, u"Inflicts critical damage on mechanical enemies.", u"", Table::Enhancement, u"Inflicts critical damage on mechanical enemies.\\n(Perfect x3, Good x1.5)"},
    Detail{31, u"Inflicts significant damage on magical enemies.", u"", Table::Enhancement, u"Inflicts significant damage on magical enemies.\\n(Perfect x1.5, Good x1.125)"},
    Detail{32, u"Inflicts massive damage on magical enemies.", u"", Table::Enhancement, u"Inflicts massive damage on magical enemies.\\n(Perfect x2, Good x1.25)"},
    Detail{33, u"Inflicts critical damage on magical enemies.", u"", Table::Enhancement, u"Inflicts critical damage on magical enemies.\\n(Perfect x3, Good x1.5)"},
    Detail{34, u"Inflicts significant damage on aerial enemies.", u"", Table::Enhancement, u"Inflicts significant damage on aerial enemies.\\n(Perfect x1.5, Good x1.125)"},
    Detail{35, u"Inflicts massive damage on aerial enemies.", u"", Table::Enhancement, u"Inflicts massive damage on aerial enemies.\\n(Perfect x2, Good x1.25)"},
    Detail{36, u"Inflicts critical damage on aerial enemies.", u"", Table::Enhancement, u"Inflicts critical damage on aerial enemies.\\n(Perfect x3, Good x1.5)"},
    Detail{37, u"Inflicts significant damage on organic enemies.", u"", Table::Enhancement, u"Inflicts significant damage on organic enemies.\\n(Perfect x1.5, Good x1.125)"},
    Detail{38, u"Inflicts massive damage on organic enemies.", u"", Table::Enhancement, u"Inflicts massive damage on organic enemies.\\n(Perfect x2, Good x1.25)"},
    Detail{39, u"Inflicts critical damage on organic enemies.", u"", Table::Enhancement, u"Inflicts critical damage on organic enemies.\\n(Perfect x3, Good x1.5)"},
    Detail{40, u"Inflicts significant damage on enemy Kelolons.", u"", Table::Enhancement, u"Inflicts significant damage on enemy Kelolons.\\n(Perfect x1.5, Good x1.125)"},
    Detail{41, u"Inflicts massive damage on enemy Kelolons.", u"", Table::Enhancement, u"Inflicts massive damage on enemy Kelolons.\\n(Perfect x2, Good x1.25)"},
    Detail{42, u"Inflicts critical damage on enemy Kelolons.", u"", Table::Enhancement, u"Inflicts critical damage on enemy Kelolons.\\n(Perfect x3, Good x1.5)"},
    Detail{43, u"Inflicts significant damage on hardened enemies.", u"", Table::Enhancement, u"Inflicts significant damage on hardened enemies.\\n(Perfect x1.5, Good x1.125)"},
    Detail{44, u"Inflicts massive damage on hardened enemies.", u"", Table::Enhancement, u"Inflicts massive damage on hardened enemies.\\n(Perfect x2, Good x1.25)"},
    Detail{45, u"Inflicts critical damage on hardened enemies.", u"", Table::Enhancement, u"Inflicts critical damage on hardened enemies.\\n(Perfect x3, Good x1.5)"},
    Detail{46, u"Inflicts significant damage on Spirit Magic enemies.", u"", Table::Enhancement, u"Inflicts significant damage on Spirit Magic enemies.\\n(Perfect x1.5, Good x1.125)"},
    Detail{47, u"Inflicts massive damage on Spirit Magic enemies.", u"", Table::Enhancement, u"Inflicts massive damage on Spirit Magic enemies.\\n(Perfect x2, Good x1.25)"},
    Detail{48, u"Inflicts critical damage on Spirit Magic enemies.", u"", Table::Enhancement, u"Inflicts critical damage on Spirit Magic enemies.\\n(Perfect x3, Good x1.5)"},
    Detail{49, u"Inflicts significant damage on enemy beasts. Effective area is widened.", u"", Table::Enhancement, u"Inflicts significant damage on enemy beasts. Wider area.\\n(Perfect x1.5, Good x1.125)"},
    Detail{50, u"Inflicts massive damage on enemy beasts. Effective area is widened.", u"", Table::Enhancement, u"Inflicts massive damage on enemy beasts. Wider area.\\n(Perfect x2, Good x1.25)"},
    Detail{51, u"Inflicts critical damage on enemy beasts. Effective area is widened.", u"", Table::Enhancement, u"Inflicts critical damage on enemy beasts. Wider area.\\n(Perfect x3, Good x1.5)"},
    Detail{52, u"Inflicts significant damage on mechanical enemies. Effective area is widened.", u"", Table::Enhancement, u"Inflicts significant damage on mechanical enemies. Wider area.\\n(Perfect x1.5, Good x1.125)"},
    Detail{53, u"Inflicts massive damage on mechanical enemies. Effective area is widened.", u"", Table::Enhancement, u"Inflicts massive damage on mechanical enemies. Wider area.\\n(Perfect x2, Good x1.25)"},
    Detail{54, u"Inflicts critical damage on mechanical enemies. Effective area is widened.", u"", Table::Enhancement, u"Inflicts critical damage on mechanical enemies. Wider area.\\n(Perfect x3, Good x1.5)"},
    Detail{55, u"Inflicts significant damage on magical enemies. Effective area is widened.", u"", Table::Enhancement, u"Inflicts significant damage on magical enemies. Wider area.\\n(Perfect x1.5, Good x1.125)"},
    Detail{56, u"Inflicts massive damage on magical enemies. Effective area is widened.", u"", Table::Enhancement, u"Inflicts massive damage on magical enemies. Wider area.\\n(Perfect x2, Good x1.25)"},
    Detail{57, u"Inflicts critical damage on magical enemies. Effective area is widened.", u"", Table::Enhancement, u"Inflicts critical damage on magical enemies. Wider area.\\n(Perfect x3, Good x1.5)"},
    Detail{58, u"Inflicts significant damage on aerial enemies. Effective area is widened.", u"", Table::Enhancement, u"Inflicts significant damage on aerial enemies. Wider area.\\n(Perfect x1.5, Good x1.125)"},
    Detail{59, u"Inflicts massive damage on aerial enemies. Effective area is widened.", u"", Table::Enhancement, u"Inflicts massive damage on aerial enemies. Wider area.\\n(Perfect x2, Good x1.25)"},
    Detail{60, u"Inflicts critical damage on aerial enemies. Effective area is widened.", u"", Table::Enhancement, u"Inflicts critical damage on aerial enemies. Wider area.\\n(Perfect x3, Good x1.5)"},
    Detail{61, u"Inflicts significant damage on organic enemies. Effective area is widened.", u"", Table::Enhancement, u"Inflicts significant damage on organic enemies. Wider area.\\n(Perfect x1.5, Good x1.125)"},
    Detail{62, u"Inflicts massive damage on organic enemies. Effective area is widened.", u"", Table::Enhancement, u"Inflicts massive damage on organic enemies. Wider area.\\n(Perfect x2, Good x1.25)"},
    Detail{63, u"Inflicts critical damage on organic enemies. Effective area is widened.", u"", Table::Enhancement, u"Inflicts critical damage on organic enemies. Wider area.\\n(Perfect x3, Good x1.5)"},
    Detail{64, u"Inflicts significant damage on enemy Kelolon. Effective area is widened.", u"", Table::Enhancement, u"Inflicts significant damage on enemy Kelolon. Wider area.\\n(Perfect x1.5, Good x1.125)"},
    Detail{65, u"Inflicts massive damage on enemy Kelolon. Effective area is widened.", u"", Table::Enhancement, u"Inflicts massive damage on enemy Kelolon. Wider area.\\n(Perfect x2, Good x1.25)"},
    Detail{66, u"Inflicts critical damage on enemy Kelolon. Effective area is widened.", u"", Table::Enhancement, u"Inflicts critical damage on enemy Kelolon. Wider area.\\n(Perfect x3, Good x1.5)"},
    Detail{67, u"Inflicts significant damage on hardened enemies. Effective area is widened.", u"", Table::Enhancement, u"Inflicts significant damage on hardened enemies. Wider area.\\n(Perfect x1.5, Good x1.125)"},
    Detail{68, u"Inflicts massive damage on hardened enemies. Effective area is widened.", u"", Table::Enhancement, u"Inflicts massive damage on hardened enemies. Wider area.\\n(Perfect x2, Good x1.25)"},
    Detail{69, u"Inflicts critical damage on hardened enemies. Effective area is widened.", u"", Table::Enhancement, u"Inflicts critical damage on hardened enemies. Wider area.\\n(Perfect x3, Good x1.5)"},
    Detail{70, u"Inflicts significant damage on Spirit Magic enemies. Effective area is widened.", u"", Table::Enhancement, u"Inflicts significant damage on Spirit Magic enemies. Wider area.\\n(Perfect x1.5, Good x1.125)"},
    Detail{71, u"Inflicts massive damage on Spirit Magic enemies. Effective area is widened.", u"", Table::Enhancement, u"Inflicts massive damage on Spirit Magic enemies. Wider area.\\n(Perfect x2, Good x1.25)"},
    Detail{72, u"Inflicts critical damage on Spirit Magic enemies. Effective area is widened.", u"", Table::Enhancement, u"Inflicts critical damage on Spirit Magic enemies. Wider area.\\n(Perfect x3, Good x1.5)"},
    Detail{73, u"Occasionally causes $500$Poison.", u"", Table::Enhancement, u"Occasionally causes $500$Poison.\\n(Perfect 31%%, Good 8%%)"},
    Detail{74, u"Frequently causes $500$Poison.", u"", Table::Enhancement, u"Frequently causes $500$Poison.\\n(Perfect 61%%, Good 16%%)"},
    Detail{75, u"Almost certainly causes $500$Poison.", u"", Table::Enhancement, u"Almost certainly causes $500$Poison.\\n(Perfect 100%%, Good 26%%)"},
    Detail{76, u"Occasionally causes $501$Toxin.", u"", Table::Enhancement, u"Occasionally causes $501$Toxin.\\n(Perfect 31%%, Good 8%%)"},
    Detail{77, u"Frequently causes $501$Toxin.", u"", Table::Enhancement, u"Frequently causes $501$Toxin.\\n(Perfect 61%%, Good 16%%)"},
    Detail{78, u"Almost certainly causes $501$Toxin.", u"", Table::Enhancement, u"Almost certainly causes $501$Toxin.\\n(Perfect 100%%, Good 26%%)"},
    Detail{79, u"Occasionally causes $511$Paralysis.", u"", Table::Enhancement, u"Occasionally causes $511$Paralysis.\\n(Perfect 31%%, Good 8%%)"},
    Detail{80, u"Frequently causes $511$Paralysis.", u"", Table::Enhancement, u"Frequently causes $511$Paralysis.\\n(Perfect 61%%, Good 16%%)"},
    Detail{81, u"Almost certainly causes $511$Paralysis.", u"", Table::Enhancement, u"Almost certainly causes $511$Paralysis.\\n(Perfect 100%%, Good 26%%)"},
    Detail{82, u"Occasionally causes $502$Blind.", u"", Table::Enhancement, u"Occasionally causes $502$Blind.\\n(Perfect 31%%, Good 8%%)"},
    Detail{83, u"Frequently causes $502$Blind.", u"", Table::Enhancement, u"Frequently causes $502$Blind.\\n(Perfect 61%%, Good 16%%)"},
    Detail{84, u"Almost certainly causes $502$Blind.", u"", Table::Enhancement, u"Almost certainly causes $502$Blind.\\n(Perfect 100%%, Good 26%%)"},
    Detail{85, u"Occasionally causes $513$Terror.", u"", Table::Enhancement, u"Occasionally causes $513$Terror.\\n(Perfect 31%%, Good 8%%)"},
    Detail{86, u"Frequently causes $513$Terror.", u"", Table::Enhancement, u"Frequently causes $513$Terror.\\n(Perfect 61%%, Good 16%%)"},
    Detail{87, u"Almost certainly causes $513$Terror.", u"", Table::Enhancement, u"Almost certainly causes $513$Terror.\\n(Perfect 100%%, Good 26%%)"},
    Detail{88, u"Occasionally causes $504$Seal.", u"", Table::Enhancement, u"Occasionally causes $504$Seal.\\n(Perfect 31%%, Good 8%%)"},
    Detail{89, u"Frequently causes $504$Seal.", u"", Table::Enhancement, u"Frequently causes $504$Seal.\\n(Perfect 61%%, Good 16%%)"},
    Detail{90, u"Almost certainly causes $504$Seal.", u"", Table::Enhancement, u"Almost certainly causes $504$Seal.\\n(Perfect 100%%, Good 26%%)"},
    Detail{91, u"Occasionally causes $510$Sleep.", u"", Table::Enhancement, u"Occasionally causes $510$Sleep.\\n(Perfect 31%%, Good 8%%)"},
    Detail{92, u"Frequently causes $510$Sleep.", u"", Table::Enhancement, u"Frequently causes $510$Sleep.\\n(Perfect 61%%, Good 16%%)"},
    Detail{93, u"Almost certainly causes $510$Sleep.", u"", Table::Enhancement, u"Almost certainly causes $510$Sleep.\\n(Perfect 100%%, Good 26%%)"},
    Detail{94, u"Occasionally causes $505$Petrify.", u"", Table::Enhancement, u"Occasionally causes $505$Petrify.\\n(Perfect 31%%, Good 8%%)"},
    Detail{95, u"Frequently causes $505$Petrify.", u"", Table::Enhancement, u"Frequently causes $505$Petrify.\\n(Perfect 61%%, Good 16%%)"},
    Detail{96, u"Almost certainly causes $505$Petrify.", u"", Table::Enhancement, u"Almost certainly causes $505$Petrify.\\n(Perfect 100%%, Good 26%%)"},
    Detail{97, u"Occasionally kills the enemy instantly.", u"", Table::Enhancement, u"Occasionally kills the enemy instantly.\\n(Perfect 31%%, Good 8%%)"},
    Detail{98, u"Occasionally causes $500$Poison.\\nEffective area is widened.", u"", Table::Enhancement, u"Occasionally causes $500$Poison. Wider area.\\n(Perfect 31%%, Good 8%%)"},
    Detail{99, u"Frequently causes $500$Poison.\\nEffective area is widened.", u"", Table::Enhancement, u"Frequently causes $500$Poison. Wider area.\\n(Perfect 61%%, Good 16%%)"},
    Detail{100, u"Almost certainly causes $500$Poison.\\nEffective area is widened.", u"", Table::Enhancement, u"Almost certainly causes $500$Poison. Wider area.\\n(Perfect 100%%, Good 26%%)"},
    Detail{101, u"Occasionally causes $501$Toxin.\\nEffective area is widened.", u"", Table::Enhancement, u"Occasionally causes $501$Toxin. Wider area.\\n(Perfect 31%%, Good 8%%)"},
    Detail{102, u"Frequently causes $501$Toxin.\\nEffective area is widened.", u"", Table::Enhancement, u"Frequently causes $501$Toxin. Wider area.\\n(Perfect 61%%, Good 16%%)"},
    Detail{103, u"Almost certainly causes $501$Toxin.\\nEffective area is widened.", u"", Table::Enhancement, u"Almost certainly causes $501$Toxin. Wider area.\\n(Perfect 100%%, Good 26%%)"},
    Detail{104, u"Occasionally causes $511$Paralysis.\\nEffective area is widened.", u"", Table::Enhancement, u"Occasionally causes $511$Paralysis. Wider area.\\n(Perfect 31%%, Good 8%%)"},
    Detail{105, u"Frequently causes $511$Paralysis.\\nEffective area is widened.", u"", Table::Enhancement, u"Frequently causes $511$Paralysis. Wider area.\\n(Perfect 61%%, Good 16%%)"},
    Detail{106, u"Almost certainly causes $511$Paralysis.\\nEffective area is widened.", u"", Table::Enhancement, u"Almost certainly causes $511$Paralysis. Wider area.\\n(Perfect 100%%, Good 26%%)"},
    Detail{107, u"Occasionally causes $502$Blind.\\nEffective area is widened.", u"", Table::Enhancement, u"Occasionally causes $502$Blind. Wider area.\\n(Perfect 31%%, Good 8%%)"},
    Detail{108, u"Frequently causes $502$Blind.\\nEffective area is widened.", u"", Table::Enhancement, u"Frequently causes $502$Blind. Wider area.\\n(Perfect 61%%, Good 16%%)"},
    Detail{109, u"Almost certainly causes $502$Blind.\\nEffective area is widened.", u"", Table::Enhancement, u"Almost certainly causes $502$Blind. Wider area.\\n(Perfect 100%%, Good 26%%)"},
    Detail{110, u"Occasionally causes $513$Terror.\\nEffective area is widened.", u"", Table::Enhancement, u"Occasionally causes $513$Terror. Wider area.\\n(Perfect 31%%, Good 8%%)"},
    Detail{111, u"Frequently causes $513$Terror.\\nEffective area is widened.", u"", Table::Enhancement, u"Frequently causes $513$Terror. Wider area.\\n(Perfect 61%%, Good 16%%)"},
    Detail{112, u"Almost certainly causes $513$Terror.\\nEffective area is widened.", u"", Table::Enhancement, u"Almost certainly causes $513$Terror. Wider area.\\n(Perfect 100%%, Good 26%%)"},
    Detail{113, u"Occasionally causes $504$Seal.\\nEffective area is widened.", u"", Table::Enhancement, u"Occasionally causes $504$Seal. Wider area.\\n(Perfect 31%%, Good 8%%)"},
    Detail{114, u"Frequently causes $504$Seal.\\nEffective area is widened.", u"", Table::Enhancement, u"Frequently causes $504$Seal. Wider area.\\n(Perfect 61%%, Good 16%%)"},
    Detail{115, u"Almost certainly causes $504$Seal.\\nEffective area is widened.", u"", Table::Enhancement, u"Almost certainly causes $504$Seal. Wider area.\\n(Perfect 100%%, Good 26%%)"},
    Detail{116, u"Occasionally causes $510$Sleep.\\nEffective area is widened.", u"", Table::Enhancement, u"Occasionally causes $510$Sleep. Wider area.\\n(Perfect 31%%, Good 8%%)"},
    Detail{117, u"Frequently causes $510$Sleep.\\nEffective area is widened.", u"", Table::Enhancement, u"Frequently causes $510$Sleep. Wider area.\\n(Perfect 61%%, Good 16%%)"},
    Detail{118, u"Almost certainly causes $510$Sleep.\\nEffective area is widened.", u"", Table::Enhancement, u"Almost certainly causes $510$Sleep. Wider area.\\n(Perfect 100%%, Good 26%%)"},
    Detail{119, u"Occasionally causes $505$Petrify.\\nEffective area is widened.", u"", Table::Enhancement, u"Occasionally causes $505$Petrify. Wider area.\\n(Perfect 31%%, Good 8%%)"},
    Detail{120, u"Frequently causes $505$Petrify.\\nEffective area is widened.", u"", Table::Enhancement, u"Frequently causes $505$Petrify. Wider area.\\n(Perfect 61%%, Good 16%%)"},
    Detail{121, u"Almost certainly causes $505$Petrify.\\nEffective area is widened.", u"", Table::Enhancement, u"Almost certainly causes $505$Petrify. Wider area.\\n(Perfect 100%%, Good 26%%)"},
    Detail{123, u"Absorbs a small amount of enemy MP.", u"", Table::Enhancement, u"Absorbs a small amount of enemy MP.\\n(Perfect 5%%, Good 1.25%% of damage)"},
    Detail{124, u"Absorbs enemy MP.", u"", Table::Enhancement, u"Absorbs enemy MP.\\n(Perfect 10%%, Good 2.5%% of damage)"},
    Detail{125, u"Absorbs a significant amount of enemy MP.", u"", Table::Enhancement, u"Absorbs a significant amount of enemy MP.\\n(Perfect 20%%, Good 5%% of damage)"},
    Detail{126, u"Absorbs a small amount of enemy MP. Effective area is widened.", u"", Table::Enhancement, u"Absorbs a small amount of enemy MP. Wider area.\\n(Perfect 5%%, Good 1.25%% of damage)"},
    Detail{127, u"Absorbs enemy MP. Effective area is widened.", u"", Table::Enhancement, u"Absorbs enemy MP. Wider area.\\n(Perfect 10%%, Good 2.5%% of damage)"},
    Detail{128, u"Absorbs a significant amount of enemy MP. Effective area is widened.", u"", Table::Enhancement, u"Absorbs a significant amount of enemy MP. Wider area.\\n(Perfect 20%%, Good 5%% of damage)"},
    Detail{129, u"Slightly increases the chance of critical hits.", u"", Table::Enhancement, u"Slightly increases the chance of critical hits.\\n(Perfect +20%%, Good +5%%)"},
    Detail{130, u"Increases the chance of critical hits.", u"", Table::Enhancement, u"Increases the chance of critical hits.\\n(Perfect +30%%, Good +7%%)"},
    Detail{131, u"Significantly increases the chance of critical hits.", u"", Table::Enhancement, u"Significantly increases the chance of critical hits.\\n(Perfect +40%%, Good +10%%)"},
    Detail{132, u"Slightly increases the chance of critical hits. Effective area is widened.", u"", Table::Enhancement, u"Slightly increases the chance of critical hits. Wider area.\\n(Perfect +20%%, Good +5%%)"},
    Detail{133, u"Increases the chance of critical hits. Effective area is widened.", u"", Table::Enhancement, u"Increases the chance of critical hits. Wider area.\\n(Perfect +30%%, Good +7%%)"},
    Detail{134, u"Significantly increases the chance of critical hits. Effective area is widened.", u"", Table::Enhancement, u"Significantly increases the chance of critical hits. Wider area.\\n(Perfect +40%%, Good +10%%)"},
    Detail{135, u"Occasionally steals items from enemies.", u"", Table::Enhancement, u"Occasionally steals items from enemies.\\n(Perfect 61%%, Good 16%%)"},
    Detail{136, u"Frequently steals items from enemies.", u"", Table::Enhancement, u"Frequently steals items from enemies.\\n(Perfect 81%%, Good 21%%)"},
    Detail{137, u"Almost certainly steals items from enemies.", u"", Table::Enhancement, u"Almost certainly steals items from enemies.\\n(Perfect 100%%, Good 26%%)"},
    Detail{138, u"Occasionally steals items from enemies. Effective area is widened.", u"", Table::Enhancement, u"Occasionally steals items from enemies. Wider area.\\n(Perfect 61%%, Good 16%%)"},
    Detail{139, u"Frequently steals items from enemies. Effective area is widened.", u"", Table::Enhancement, u"Frequently steals items from enemies. Wider area.\\n(Perfect 81%%, Good 21%%)"},
    Detail{140, u"Almost certainly steals items from enemies. Effective area is widened.", u"", Table::Enhancement, u"Almost certainly steals items from enemies. Wider area.\\n(Perfect 100%%, Good 26%%)"},
    Detail{141, u"Occasionally steals rare items from enemies.", u"", Table::Enhancement, u"Occasionally steals rare items from enemies.\\n(Perfect 61%%, Good 16%%)"},
    Detail{142, u"Frequently steals rare items from enemies.", u"", Table::Enhancement, u"Frequently steals rare items from enemies.\\n(Perfect 81%%, Good 21%%)"},
    Detail{143, u"Almost certainly steals rare items from enemies.", u"", Table::Enhancement, u"Almost certainly steals rare items from enemies.\\n(Perfect 100%%, Good 26%%)"},
    Detail{144, u"Occasionally steals rare items from enemies. Effective area is widened.", u"", Table::Enhancement, u"Occasionally steals rare items from enemies. Wider area.\\n(Perfect 61%%, Good 16%%)"},
    Detail{145, u"Frequently steals rare items from enemies. Effective area is widened.", u"", Table::Enhancement, u"Frequently steals rare items from enemies. Wider area.\\n(Perfect 81%%, Good 21%%)"},
    Detail{146, u"Almost certainly steals rare items from enemies. Effective area is widened.", u"", Table::Enhancement, u"Almost certainly steals rare items from enemies. Wider area.\\n(Perfect 100%%, Good 26%%)"},
    Detail{147, u"Occasionally neutralizes enemy GC.", u"", Table::Enhancement, u"Occasionally neutralizes enemy GC.\\n(Perfect 61%%, Good 16%%)"},
    Detail{148, u"Frequently neutralizes enemy GC.", u"", Table::Enhancement, u"Frequently neutralizes enemy GC.\\n(Perfect 81%%, Good 21%%)"},
    Detail{149, u"Almost certainly neutralizes enemy GC.", u"", Table::Enhancement, u"Almost certainly neutralizes enemy GC.\\n(Perfect 100%%, Good 26%%)"},
    Detail{151, u"Occasionally neutralizes enemy GC. Effective area is widened.", u"", Table::Enhancement, u"Occasionally neutralizes enemy GC. Wider area.\\n(Perfect 61%%, Good 16%%)"},
    Detail{152, u"Frequently neutralizes enemy GC. Effective area is widened.", u"", Table::Enhancement, u"Frequently neutralizes enemy GC. Wider area.\\n(Perfect 81%%, Good 21%%)"},
    Detail{153, u"Almost certainly neutralizes enemy GC. Effective area is widened.", u"", Table::Enhancement, u"Almost certainly neutralizes enemy GC. Wider area.\\n(Perfect 100%%, Good 26%%)"},
    Detail{163, u"Absorbs a small amount of enemy HP.", u"", Table::Enhancement, u"Absorbs a small amount of enemy HP.\\n(Perfect 10%%, Good 2.5%% of damage)"},
    Detail{164, u"Absorbs enemy HP.", u"", Table::Enhancement, u"Absorbs enemy HP.\\n(Perfect 20%%, Good 5%% of damage)"},
    Detail{165, u"Absorbs a significant amount of enemy HP.", u"", Table::Enhancement, u"Absorbs a significant amount of enemy HP.\\n(Perfect 30%%, Good 7.5%% of damage)"},
    Detail{166, u"Absorbs a small amount of enemy HP. Effective area is widened.", u"", Table::Enhancement, u"Absorbs a small amount of enemy HP. Wider area.\\n(Perfect 10%%, Good 2.5%% of damage)"},
    Detail{167, u"Absorbs enemy HP. Effective area is widened.", u"", Table::Enhancement, u"Absorbs enemy HP. Wider area.\\n(Perfect 20%%, Good 5%% of damage)"},
    Detail{168, u"Absorbs a significant amount of enemy HP. Effective area is widened.", u"", Table::Enhancement, u"Absorbs a significant amount of enemy HP. Wider area.\\n(Perfect 30%%, Good 7.5%% of damage)"},
    Detail{169, u"Slightly increases attack damage.", u"", Table::Enhancement, u"Slightly increases attack damage.\\n(Perfect x1.25, Good x1.0625)"},
    Detail{170, u"Increases attack damage.", u"", Table::Enhancement, u"Increases attack damage.\\n(Perfect x1.5, Good x1.125)"},
    Detail{171, u"Significantly increases attack damage.", u"", Table::Enhancement, u"Significantly increases attack damage.\\n(Perfect x1.75, Good x1.1875)"},
    Detail{172, u"Slightly increases attack damage. Effective area is widened.", u"", Table::Enhancement, u"Slightly increases attack damage. Wider area.\\n(Perfect x1.25, Good x1.0625)"},
    Detail{173, u"Increases attack damage. Effective area is widened.", u"", Table::Enhancement, u"Increases attack damage. Wider area.\\n(Perfect x1.5, Good x1.125)"},
    Detail{174, u"Significantly increases attack damage. Effective area is widened.", u"", Table::Enhancement, u"Significantly increases attack damage. Wider area.\\n(Perfect x1.75, Good x1.1875)"},
    Detail{175, u"Slightly increases magic delay effect.", u"", Table::Enhancement, u"Slightly increases magic delay effect.\\n(spell delay: Perfect +4, Good +1)"},
    Detail{176, u"Increases magic delay effect.", u"", Table::Enhancement, u"Increases magic delay effect.\\n(spell delay: Perfect +8, Good +2)"},
    Detail{177, u"Significantly increases magic delay effect.", u"", Table::Enhancement, u"Significantly increases magic delay effect.\\n(spell delay: Perfect +12, Good +3)"},
    Detail{178, u"Slightly increases magic delay effect. Effective area is widened.", u"", Table::Enhancement, u"Slightly increases magic delay effect. Wider area.\\n(spell delay: Perfect +4, Good +1)"},
    Detail{179, u"Increases magic delay effect. Effective area is widened.", u"", Table::Enhancement, u"Increases magic delay effect. Wider area.\\n(spell delay: Perfect +8, Good +2)"},
    Detail{180, u"Significantly increases magic delay effect. Effective area is widened.", u"", Table::Enhancement, u"Significantly increases magic delay effect. Wider area.\\n(spell delay: Perfect +12, Good +3)"},
    Detail{12, u"Restores small amount of HP to a KO'd party member.", u" (25%% of max HP)", Table::Magic},
    Detail{130, u"Sacrifice own life to revive all party members with some HP and MP.", u" (revives at 25%% of max HP and 12.5%% of max MP)", Table::Magic},
    Detail{129, u"Casts a random spirit magic.", u" (learned only; up to Lv 8: 50%%, Lv 6: 25%%, Lv 4: 15%%, Lv 2: 10%%)", Table::Magic},
    Detail{131, u"Inflicts a random amount of damage on one enemy.", u" (random 1 to 50 x caster level; ignores defense)", Table::Magic},
    Detail{198, u"Revives all KO'd party members and recovers a large amount of HP.", u" (33.3%% of max HP)", Table::Magic},
    Detail{23, u"Creates a weak barrier that absorbs damage and protects the party member it surrounds.", u" (absorbs 500 damage)", Table::Magic},
    Detail{24, u"Creates a barrier that absorbs damage and protects the party member it surrounds.", u" (absorbs 1000 damage)", Table::Magic},
    Detail{31, u"Creates a strong barrier that absorbs damage and protects the party member it surrounds.", u" (absorbs 2000 damage)", Table::Magic},
    Detail{25, u"Creates a magic-reflecting barrier for one party member.", u" (reflects 3 spells)", Table::Magic},
    Detail{120, u"Increases one party member's ability to evade status ailments.", u" (immune to 1 random ailment)", Table::Magic},
    Detail{121, u"Increases the elemental weakness of one enemy.", u" (weakness x1.5 -> x1.75)", Table::Magic},
    Detail{128, u"Expels one enemy away from the battle.", u" (11%% chance)", Table::Magic},
    Detail{62, u"Bestows one party member with Fire Element counterattack.", u" (5 counterattacks)", Table::Magic},
    Detail{63, u"Bestows one party member with a Water Element counterattack.", u" (5 counterattacks)", Table::Magic},
    Detail{64, u"Bestows one party member with a Wind Element counterattack.", u" (5 counterattacks)", Table::Magic},
    Detail{65, u"Bestows one party member with an Earth Element counterattack.", u" (5 counterattacks)", Table::Magic},
    Detail{193, u"Enables all party members to inflict Fire Element counterattacks.", u" (5 counterattacks)", Table::Magic},
    Detail{194, u"Enables all party members to inflict Water Element counterattacks.", u" (5 counterattacks)", Table::Magic},
    Detail{195, u"Enables all party members to inflict Wind Element counterattacks.", u" (5 counterattacks)", Table::Magic},
    Detail{196, u"Enables all party members to inflict Earth Element counterattacks.", u" (5 counterattacks)", Table::Magic},
    Detail{14, u"Slightly increases the physical defense of one party member.", u" (Defense +30%%)", Table::Magic},
    Detail{15, u"Increases the physical defense of one party member.", u" (Defense +50%%)", Table::Magic},
    Detail{18, u"Slightly increases the physical defense of all party members.", u" (Defense +30%%)", Table::Magic},
    Detail{20, u"Increases the physical defense of all party members.", u" (Defense +50%%)", Table::Magic},
    Detail{16, u"Slightly increases the magical defense of one party member.", u" (magic damage taken -30%%)", Table::Magic},
    Detail{17, u"Increases the magical defense of one party member.", u" (magic damage taken -50%%)", Table::Magic},
    Detail{19, u"Slightly increases the magical defense of all party members.", u" (magic damage taken -30%%)", Table::Magic},
    Detail{21, u"Increases the magical defense of all party members.", u" (magic damage taken -50%%)", Table::Magic},
    Detail{109, u"Increases evasion rate of one party member.", u" (Evasion +10)", Table::Magic},
    Detail{110, u"Slightly increases the physical attack of one party member.", u" (Attack +30%%)", Table::Magic},
    Detail{111, u"Increases the physical attack of one party member.", u" (Attack +60%%)", Table::Magic},
    Detail{114, u"Increases the physical attack of all party members.", u" (Attack +60%%)", Table::Magic},
    Detail{112, u"Slightly increases the magical attack of one party member.", u" (magic damage +10%%)", Table::Magic},
    Detail{113, u"Increases the magical attack of one party member.", u" (magic damage +20%%)", Table::Magic},
    Detail{115, u"Increases the magical attack of all party members.", u" (magic damage +20%%)", Table::Magic},
    Detail{22, u"Increases the amount of HP recovered by healing spells for one party member.", u" (healing received x1.25)", Table::Magic},
    Detail{71, u"Slows down the magic casting time of one enemy.", u" (casting time x1.3)", Table::Magic},
    Detail{116, u"Increases the speed of one party member.", u" (attack time halved)", Table::Magic},
    Detail{117, u"Decreases the speed of one enemy.", u" (attack time x2)", Table::Magic},
    Detail{118, u"Speeds up the skill activation time of one party member.", u" (skill time halved)", Table::Magic},
    Detail{119, u"Slows down the skill activation time of one enemy.", u" (skill time x1.5)", Table::Magic},
    Detail{103, u"Gives one party member weak gradual HP recovery.", u" (6.25%% of max HP per turn, 5 turns)", Table::Magic},
    Detail{104, u"Gives one party member moderate gradual HP recovery.", u" (12.5%% of max HP per turn, 5 turns)", Table::Magic},
    Detail{105, u"Gives one party member strong gradual HP recovery.", u" (18.75%% of max HP per turn, 5 turns)", Table::Magic},
    Detail{126, u"Halves the HP of one enemy.", u" (11%% chance)", Table::Magic},
    Detail{80, u"Inflicts damage on one enemy based on your current HP.", u"", Table::Magic, u"Inflicts damage on one enemy based on the caster's level. (Magic Attack x0.5 per 5 caster levels)"},
    Detail{127, u"Inflicts damage on one enemy based on HP the user has lost.", u" (damage = HP lost)", Table::Magic},
    Detail{32, u"Inflicts damage on all enemies based on your current HP.", u" (current HP split among enemies; ignores defense)", Table::Magic},
    Detail{150, u"Slightly heals and casts Regenerate on a party member.", u" (100 HP, +10%%/heal rank over 1; then 6.25%% max HP/turn, 5 turns)", Table::Magic},
    Detail{151, u"Heals and casts Regenera on a party member.", u" (300 HP, +10%%/heal rank over 1; then 12.5%% max HP/turn, 5 turns)", Table::Magic},
    Detail{152, u"Greatly heals and casts Regenerus on a party member.", u" (1500 HP, +10%%/heal rank over 1; then 18.75%% max HP/turn, 5 turns)", Table::Magic},
    Detail{153, u"Slightly heals and casts Regenerate on all party members.", u" (80 HP, +10%%/heal rank over 1; then 6.25%% max HP/turn, 5 turns)", Table::Magic},
    Detail{154, u"Heals and casts Regenera on all party members.", u" (250 HP, +10%%/heal rank over 1; then 12.5%% max HP/turn, 5 turns)", Table::Magic},
    Detail{155, u"Greatly heals and casts Regenerus on all party members.", u" (1200 HP, +10%%/heal rank over 1; then 18.75%% max HP/turn, 5 turns)", Table::Magic},
    Detail{156, u"Slightly recovers the HP of a row of allies and cures them of $500$Poison.", u" (100 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{157, u"Slightly recovers the HP of a row of allies and cures them of $511$Paralysis.", u" (100 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{158, u"Slightly recovers the HP of a row of allies and cures them of $504$Seal.", u" (100 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{159, u"Slightly recovers the HP of a row of allies and cures them of $505$Petrify.", u" (100 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{160, u"Slightly recovers the HP of a row of allies and cures them of status ailments.", u" (100 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{161, u"Recovers the HP of a row of allies and cures them of $500$Poison.", u" (300 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{162, u"Recovers the HP of a row of allies and cures them of $511$Paralysis.", u" (300 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{163, u"Recovers the HP of a row of allies and cures them of $504$Seal.", u" (300 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{164, u"Recovers the HP of a row of allies and cures them of $505$Petrify.", u" (300 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{165, u"Recovers the HP of a row of allies and cures them of status ailments.", u" (300 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{166, u"Greatly recovers the HP of a row of allies and cures them of $500$Poison.", u" (1500 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{167, u"Greatly recovers the HP of a row of allies and cures them of $511$Paralysis.", u" (1500 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{168, u"Greatly recovers the HP of a row of allies and cures them of $504$Seal.", u" (1500 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{169, u"Greatly recovers the HP of a row of allies and cures them of $505$Petrify.", u" (1500 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{170, u"Greatly recovers the HP of a row of allies and cures them of status ailments.", u" (1500 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{22, u"Bypasses any defense and directly inflicts damage on one enemy.", u" (1-H)"},
    Detail{26, u"Consecutively attacks one enemy twice in a row.", u" (1-D)"},
    Detail{27, u"Consecutively attacks one enemy three times in a row.", u" (2-S)"},
    Detail{28, u"Inflicts damage on all enemies. (Unable to act for several turns. Reduces GC to 0.)", u"", Table::Skill, u"Inflicts damage on all enemies, ignoring defense. (Unable to act for 4 turns. Reduces GC to 0; 3-S)"},
    Detail{30, u"Inflicts damage on all enemies.", u" (2-D)"},
    Detail{1, u"Slightly recovers the HP of one party member.", u" (100 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{2, u"Recovers the HP of one party member.", u" (500 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{3, u"Greatly recovers the HP of one party member.", u" (1000 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{4, u"Slightly recovers the HP of all allies.", u" (80 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{5, u"Recovers the HP of all allies.", u" (400 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{6, u"Greatly recovers the HP of all party members.", u" (800 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{28, u"Inflicts small Light damage and $502$Blind on all enemies.", u" (0.25x Magic Atk, capped at 200 before modifiers)", Table::Magic},
    Detail{29, u"Inflicts Light damage and $502$Blind on all enemies.", u" (0.75x Magic Atk, capped at 500 before modifiers)", Table::Magic},
    Detail{50, u"Inflicts a moderate amount of Fire Element damage on one enemy.", u" (1x Magic Atk, capped at 300 before modifiers)", Table::Magic},
    Detail{51, u"Inflicts a significant amount of Fire Element damage on one enemy.", u" (2x Magic Atk, capped at 1000 before modifiers)", Table::Magic},
    Detail{52, u"Inflicts a massive amount of Fire Element damage on one enemy.", u" (3x Magic Atk, capped at 3000 before modifiers)", Table::Magic},
    Detail{53, u"Inflicts a moderate amount of Water Element damage on one enemy.", u" (1x Magic Atk, capped at 300 before modifiers)", Table::Magic},
    Detail{54, u"Inflicts a significant amount of Water Element damage on one enemy.", u" (2x Magic Atk, capped at 1000 before modifiers)", Table::Magic},
    Detail{55, u"Inflicts a massive amount of Water Element damage on one enemy.", u" (3x Magic Atk, capped at 3000 before modifiers)", Table::Magic},
    Detail{56, u"Inflicts a moderate amount of Wind Element damage on one enemy.", u" (1x Magic Atk, capped at 300 before modifiers)", Table::Magic},
    Detail{57, u"Inflicts a significant amount of Wind Element damage on one enemy.", u" (2x Magic Atk, capped at 1000 before modifiers)", Table::Magic},
    Detail{58, u"Inflicts a massive amount of Wind Element damage on one enemy.", u" (3x Magic Atk, capped at 3000 before modifiers)", Table::Magic},
    Detail{59, u"Inflicts a moderate amount of Earth Element damage on one enemy.", u" (1x Magic Atk, capped at 300 before modifiers)", Table::Magic},
    Detail{60, u"Inflicts a significant amount of Earth Element damage on one enemy.", u" (2x Magic Atk, capped at 1000 before modifiers)", Table::Magic},
    Detail{61, u"Inflicts a massive amount of Earth Element damage on one enemy.", u" (3x Magic Atk, capped at 3000 before modifiers)", Table::Magic},
    Detail{74, u"Inflicts a moderate amount of random Elemental damage on all enemies.", u" (0.75x Magic Atk, capped at 300 before modifiers)", Table::Magic},
    Detail{75, u"Inflicts a significant amount of random Elemental damage on all enemies.", u" (1.5x Magic Atk, capped at 1000 before modifiers)", Table::Magic},
    Detail{76, u"Inflicts a massive amount of random Elemental damage on all enemies.", u" (2.25x Magic Atk, capped at 3000 before modifiers)", Table::Magic},
    Detail{77, u"Inflicts weak physical damage on one enemy.", u" (1.5x Magic Atk, capped at 500 before modifiers)", Table::Magic},
    Detail{78, u"Inflicts physical damage on one enemy.", u" (2.5x Magic Atk, capped at 1500 before modifiers)", Table::Magic},
    Detail{79, u"Inflicts powerful physical damage on one enemy.", u" (3.5x Magic Atk, capped at 4000 before modifiers)", Table::Magic},
    Detail{100, u"Slightly recovers the HP of a row of party members.", u" (50 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{101, u"Recovers the HP of a row of party members.", u" (250 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{102, u"Greatly recovers the HP of a row of party members.", u" (500 HP, +10%% per caster heal rank above 1)", Table::Magic},
    Detail{106, u"Inflicts low non-elemental damage on all enemies.", u" (0.5x Magic Atk, capped at 300 before modifiers)", Table::Magic},
    Detail{107, u"Inflicts moderate non-elemental damage on all enemies.", u" (1x Magic Atk, capped at 1000 before modifiers)", Table::Magic},
    Detail{108, u"Inflicts high non-elemental damage on all enemies.", u" (1.5x Magic Atk, capped at 3000 before modifiers)", Table::Magic},
    Detail{181, u"Inflicts a moderate amount of Fire Element damage on all enemies.", u" (1x Magic Atk, capped at 300 before modifiers)", Table::Magic},
    Detail{182, u"Inflicts a significant amount of Fire Element damage on all enemies.", u" (2x Magic Atk, capped at 1000 before modifiers)", Table::Magic},
    Detail{183, u"Inflicts a massive amount of Fire Element damage on all enemies.", u" (3x Magic Atk, capped at 3000 before modifiers)", Table::Magic},
    Detail{184, u"Inflicts a moderate amount of Water Element damage on all enemies.", u" (1x Magic Atk, capped at 300 before modifiers)", Table::Magic},
    Detail{185, u"Inflicts a significant amount of Water Element damage on all enemies.", u" (2x Magic Atk, capped at 1000 before modifiers)", Table::Magic},
    Detail{186, u"Inflicts a massive amount of Water Element damage on all enemies.", u" (3x Magic Atk, capped at 3000 before modifiers)", Table::Magic},
    Detail{187, u"Inflicts a moderate amount of Wind Element damage on all enemies.", u" (1x Magic Atk, capped at 300 before modifiers)", Table::Magic},
    Detail{188, u"Inflicts a significant amount of Wind Element damage on all enemies.", u" (2x Magic Atk, capped at 1000 before modifiers)", Table::Magic},
    Detail{189, u"Inflicts a massive amount of Wind Element damage on all enemies.", u" (3x Magic Atk, capped at 3000 before modifiers)", Table::Magic},
    Detail{190, u"Inflicts a moderate amount of Earth Element damage on all enemies.", u" (1x Magic Atk, capped at 300 before modifiers)", Table::Magic},
    Detail{191, u"Inflicts a significant amount of Earth Element damage on all enemies.", u" (2x Magic Atk, capped at 1000 before modifiers)", Table::Magic},
    Detail{192, u"Inflicts a massive amount of Earth Element damage on all enemies.", u" (3x Magic Atk, capped at 3000 before modifiers)", Table::Magic},
};

// ours = the patched FString data ("%%" escapes, as printf-formatted screens
// need); plain = the same text with "%%" collapsed to "%", for the raw draw.
struct Saved { uint32_t data = 0, count = 0, max = 0, ours = 0, plain = 0; };
std::array<Saved, Details.size()> saved{};
std::array<uint32_t, size_t(Table::Count)> patchedArray{};
bool applied = false;

bool Address(uint32_t p) { return p >= 0x100000 && p < 0x7BFF0000; }

bool TextIs(uint8_t* base, uint32_t data, uint32_t count, std::u16string_view text)
{
    if (!Address(data) || count != text.size() + 1) return false;
    for (uint32_t i = 0; i < text.size(); ++i)
        if (PPC_LOAD_U16(data + i * 2) != uint16_t(text[i])) return false;
    return PPC_LOAD_U16(data + uint32_t(text.size()) * 2) == 0;
}

int Apply(uint8_t* base, Table table, uint32_t array)
{
    int patched = 0;
    for (size_t i = 0; i < Details.size(); ++i)
    {
        const Detail& d = Details[i];
        if (d.table != table) continue;
        const uint32_t entry = array + d.id * 12;
        Saved& s = saved[i];
        const uint32_t data = PPC_LOAD_U32(entry), count = PPC_LOAD_U32(entry + 4);
        if (s.ours && data == s.ours) { ++patched; continue; } // already applied
        if (!TextIs(base, data, count, d.original)) continue;
        const uint32_t length = d.replacement.empty()
            ? uint32_t(d.original.size() + d.suffix.size()) : uint32_t(d.replacement.size());
        if (!s.ours)
        {
            void* memory = g_userHeap.Alloc(2 * (length + 1));
            if (!memory) continue;
            s.ours = g_memory.MapVirtual(memory);
            uint32_t at = 0;
            if (!d.replacement.empty())
                for (char16_t c : d.replacement) PPC_STORE_U16(s.ours + 2 * at++, uint16_t(c));
            else
            {
                for (char16_t c : d.original) PPC_STORE_U16(s.ours + 2 * at++, uint16_t(c));
                for (char16_t c : d.suffix) PPC_STORE_U16(s.ours + 2 * at++, uint16_t(c));
            }
            PPC_STORE_U16(s.ours + 2 * at, 0);
            if (void* copy = g_userHeap.Alloc(2 * (length + 1)))
            {
                s.plain = g_memory.MapVirtual(copy);
                uint32_t out = 0;
                for (uint32_t in = 0; in < at; ++in)
                {
                    const uint16_t c = PPC_LOAD_U16(s.ours + 2 * in);
                    if (c == u'%' && in + 1 < at && PPC_LOAD_U16(s.ours + 2 * (in + 1)) == u'%') ++in;
                    PPC_STORE_U16(s.plain + 2 * out++, c);
                }
                PPC_STORE_U16(s.plain + 2 * out, 0);
            }
        }
        s.data = data; s.count = count; s.max = PPC_LOAD_U32(entry + 8);
        PPC_STORE_U32(entry, s.ours);
        PPC_STORE_U32(entry + 4, length + 1);
        PPC_STORE_U32(entry + 8, length + 1);
        ++patched;
    }
    return patched;
}

void Restore(uint8_t* base, Table table, uint32_t array)
{
    for (size_t i = 0; i < Details.size(); ++i)
    {
        if (Details[i].table != table) continue;
        Saved& s = saved[i];
        const uint32_t entry = array + Details[i].id * 12;
        if (!s.ours || !s.data || PPC_LOAD_U32(entry) != s.ours) continue;
        PPC_STORE_U32(entry, s.data);
        PPC_STORE_U32(entry + 4, s.count);
        PPC_STORE_U32(entry + 8, s.max);
        s.data = 0;
    }
}
} // namespace

uint32_t PlainText(uint32_t text)
{
    if (!applied || !text) return text;
    for (const Saved& s : saved)
        if (s.ours == text && s.plain) return s.plain;
    return text;
}

void Tick(uint8_t* base)
{
    const bool want = Enabled();
    if (!want && !applied) return;
    for (size_t t = 0; t < TableArray.size(); ++t)
    {
        const Table table = Table(t);
        const uint32_t array = PPC_LOAD_U32(TableArray[t]);
        const uint32_t count = PPC_LOAD_U32(TableArray[t] + 4);
        if (!Address(array) || count < MinCount || count > MaxCount) continue;
        if (array != patchedArray[t])
        {
            // A reloaded array has fresh strings; ours stay allocated and get reused.
            for (size_t i = 0; i < Details.size(); ++i)
                if (Details[i].table == table) saved[i].data = 0;
            patchedArray[t] = array;
            if (want)
                LOG_INFO("skill details: table {} at {:#x}, {} entries patched", t, array,
                    Apply(base, table, array));
            continue;
        }
        if (want) Apply(base, table, array);
        else Restore(base, table, array);
    }
    if (applied && !want)
    {
        for (uint32_t& a : patchedArray) a = 0;
        LOG_INFO("skill details restored");
    }
    applied = want;
}
} // namespace debug_menu::skill_details

// sub_8289FA88 draws a string as-is (no printf). The accessory info panel
// sub_828BD2C0 hands it the granted skill's description FString data directly,
// so "%%" would show literally there. (The skill panel near 0x828BCD44 copies
// the text and replaces "%%" with "%" itself, so it never passes our pointer.)
extern "C" PPC_FUNC(__imp__sub_8289FA88);
PPC_FUNC(sub_8289FA88)
{
    ctx.r4.u64 = debug_menu::skill_details::PlainText(ctx.r4.u32);
    __imp__sub_8289FA88(ctx, base);
}
