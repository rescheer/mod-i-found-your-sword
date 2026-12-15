#include "AP_Log.h"
#include "Containers.h"
#include "DatabaseEnv.h"
#include "Define.h"
#include "items/AP_Gear.h"
#include "items/AP_GearPool.h"
#include "items/AP_StartingGear.h"
#include "ItemTemplate.h"
#include "ObjectMgr.h"
#include "Optional.h"
#include "Player.h"
#include "SharedDefines.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <initializer_list>
#include <tuple>
#include <utility>
#include <vector>

namespace
{
    using ModArchipelaWoW::Items::StartingGearRole;
    using ModArchipelaWoW::Items::WeaponSet;
    using Weights = std::array<float, MAX_ITEM_MOD>;

    // The pieces come from this many levels under the starting level, about what a character that
    // quested its way up would be wearing.
    constexpr uint32 LEVELS_BELOW_MIN = 3;
    constexpr uint32 LEVELS_BELOW_MAX = 10;
    // Any piece within this share of the best score may be picked, so two characters of a role
    // don't always start out dressed alike.
    constexpr float NEAR_BEST_SCORE = 0.9f;
    // A piece of lighter armor than the character can wear only wins on clearly better stats: a holy
    // paladin takes intellect plate when there is any, and intellect cloth over strength plate.
    constexpr float LIGHTER_ARMOR_FACTOR = 0.5f;
    // An off-hand weapon hits for half its damage.
    constexpr float OFF_HAND_DPS_FACTOR = 0.5f;

    Weights MakeWeights(std::initializer_list<std::pair<ItemModType, float>> entries)
    {
        Weights weights{};
        for (const auto& [type, weight] : entries)
        {
            weights[type] = weight;
        }
        return weights;
    }

    const Weights STRENGTH_MELEE = MakeWeights({
        { ITEM_MOD_STRENGTH, 1.0f }, { ITEM_MOD_AGILITY, 0.5f }, { ITEM_MOD_STAMINA, 0.3f }, { ITEM_MOD_ATTACK_POWER, 0.5f },
        { ITEM_MOD_HIT_RATING, 0.7f }, { ITEM_MOD_CRIT_RATING, 0.6f }, { ITEM_MOD_HASTE_RATING, 0.4f },
        { ITEM_MOD_EXPERTISE_RATING, 0.6f }, { ITEM_MOD_ARMOR_PENETRATION_RATING, 0.5f } });

    const Weights AGILITY_MELEE = MakeWeights({
        { ITEM_MOD_AGILITY, 1.0f }, { ITEM_MOD_STRENGTH, 0.5f }, { ITEM_MOD_STAMINA, 0.3f }, { ITEM_MOD_ATTACK_POWER, 0.5f },
        { ITEM_MOD_HIT_RATING, 0.7f }, { ITEM_MOD_CRIT_RATING, 0.6f }, { ITEM_MOD_HASTE_RATING, 0.5f },
        { ITEM_MOD_EXPERTISE_RATING, 0.6f }, { ITEM_MOD_ARMOR_PENETRATION_RATING, 0.5f } });

    const Weights ENHANCEMENT = MakeWeights({
        { ITEM_MOD_AGILITY, 1.0f }, { ITEM_MOD_STRENGTH, 0.6f }, { ITEM_MOD_INTELLECT, 0.3f }, { ITEM_MOD_STAMINA, 0.3f },
        { ITEM_MOD_ATTACK_POWER, 0.5f }, { ITEM_MOD_SPELL_POWER, 0.3f }, { ITEM_MOD_HIT_RATING, 0.7f },
        { ITEM_MOD_CRIT_RATING, 0.6f }, { ITEM_MOD_HASTE_RATING, 0.5f }, { ITEM_MOD_EXPERTISE_RATING, 0.5f } });

    const Weights RANGED = MakeWeights({
        { ITEM_MOD_AGILITY, 1.0f }, { ITEM_MOD_INTELLECT, 0.3f }, { ITEM_MOD_STAMINA, 0.3f }, { ITEM_MOD_ATTACK_POWER, 0.5f },
        { ITEM_MOD_RANGED_ATTACK_POWER, 0.5f }, { ITEM_MOD_HIT_RATING, 0.7f }, { ITEM_MOD_CRIT_RATING, 0.6f },
        { ITEM_MOD_HASTE_RATING, 0.4f }, { ITEM_MOD_ARMOR_PENETRATION_RATING, 0.5f } });

    const Weights PLATE_TANK = MakeWeights({
        { ITEM_MOD_STAMINA, 1.0f }, { ITEM_MOD_DEFENSE_SKILL_RATING, 1.0f }, { ITEM_MOD_DODGE_RATING, 0.8f },
        { ITEM_MOD_PARRY_RATING, 0.8f }, { ITEM_MOD_BLOCK_RATING, 0.6f }, { ITEM_MOD_BLOCK_VALUE, 0.3f },
        { ITEM_MOD_STRENGTH, 0.5f }, { ITEM_MOD_AGILITY, 0.5f }, { ITEM_MOD_EXPERTISE_RATING, 0.4f },
        { ITEM_MOD_HIT_RATING, 0.3f }, { ITEM_MOD_INTELLECT, 0.1f } });

    const Weights BEAR_TANK = MakeWeights({
        { ITEM_MOD_STAMINA, 1.0f }, { ITEM_MOD_AGILITY, 1.0f }, { ITEM_MOD_DODGE_RATING, 0.8f },
        { ITEM_MOD_DEFENSE_SKILL_RATING, 0.5f }, { ITEM_MOD_STRENGTH, 0.4f }, { ITEM_MOD_ATTACK_POWER, 0.3f },
        { ITEM_MOD_HIT_RATING, 0.3f }, { ITEM_MOD_EXPERTISE_RATING, 0.4f } });

    const Weights CASTER = MakeWeights({
        { ITEM_MOD_SPELL_POWER, 1.0f }, { ITEM_MOD_INTELLECT, 0.5f }, { ITEM_MOD_SPIRIT, 0.2f }, { ITEM_MOD_STAMINA, 0.2f },
        { ITEM_MOD_HIT_RATING, 0.7f }, { ITEM_MOD_CRIT_RATING, 0.6f }, { ITEM_MOD_HASTE_RATING, 0.6f },
        { ITEM_MOD_MANA_REGENERATION, 0.2f }, { ITEM_MOD_SPELL_PENETRATION, 0.1f } });

    const Weights HEALER = MakeWeights({
        { ITEM_MOD_SPELL_POWER, 1.0f }, { ITEM_MOD_INTELLECT, 0.6f }, { ITEM_MOD_SPIRIT, 0.5f }, { ITEM_MOD_STAMINA, 0.2f },
        { ITEM_MOD_MANA_REGENERATION, 0.8f }, { ITEM_MOD_CRIT_RATING, 0.5f }, { ITEM_MOD_HASTE_RATING, 0.6f } });

    // Armor is weighed per point, which runs in the hundreds on plate: enough to settle a tie for most
    // roles, and a real stat for the tanks.
    constexpr float ARMOR_TIEBREAK = 0.005f;
    constexpr float CASTER_ARMOR = 0.002f;
    constexpr float TANK_ARMOR = 0.02f;
    constexpr float BEAR_ARMOR = 0.03f;

    // Weapon damage outweighs a weapon's stats for those who swing it. A caster's wand is its damage at
    // low levels.
    constexpr float WEAPON_DPS = 2.0f;
    constexpr float HUNTER_RANGED_DPS = 3.0f;
    constexpr float TANK_DPS = 0.5f;
    constexpr float WAND_DPS = 1.0f;
    constexpr float HEALER_WAND_DPS = 0.5f;

    const std::vector<WeaponSet> CASTER_WEAPONS = { WeaponSet::TwoHand, WeaponSet::OneHandHoldable, WeaponSet::OneHand };
    const std::vector<WeaponSet> SHIELD_CASTER_WEAPONS = { WeaponSet::OneHandShield, WeaponSet::OneHandHoldable, WeaponSet::TwoHand, WeaponSet::OneHand };
    const std::vector<WeaponSet> SHIELD_TANK_WEAPONS = { WeaponSet::OneHandShield };
    const std::vector<WeaponSet> SHIELD_TANK_FALLBACK = { WeaponSet::OneHand, WeaponSet::TwoHand };

    const std::vector<StartingGearRole>& GetAllRoles()
    {
        static const std::vector<StartingGearRole> roles = {
            { 1, CLASS_WARRIOR, "Damage", "Icons/Ability_Warrior_SavageBlow", STRENGTH_MELEE, ARMOR_TIEBREAK, WEAPON_DPS, 0.0f, false,
                { WeaponSet::TwoHand, WeaponSet::DualWield }, { WeaponSet::OneHandShield, WeaponSet::OneHand } },
            { 2, CLASS_WARRIOR, "Protection", "Icons/Ability_Warrior_DefensiveStance", PLATE_TANK, TANK_ARMOR, TANK_DPS, 0.0f, false,
                SHIELD_TANK_WEAPONS, SHIELD_TANK_FALLBACK },

            { 3, CLASS_PALADIN, "Holy", "Icons/Spell_Holy_HolyBolt", HEALER, CASTER_ARMOR, 0.0f, 0.0f, false, SHIELD_CASTER_WEAPONS, {} },
            { 4, CLASS_PALADIN, "Protection", "Icons/Spell_Holy_DevotionAura", PLATE_TANK, TANK_ARMOR, TANK_DPS, 0.0f, false,
                SHIELD_TANK_WEAPONS, SHIELD_TANK_FALLBACK },
            { 5, CLASS_PALADIN, "Retribution", "Icons/Spell_Holy_AuraOfLight", STRENGTH_MELEE, ARMOR_TIEBREAK, WEAPON_DPS, 0.0f, false,
                { WeaponSet::TwoHand }, { WeaponSet::OneHandShield, WeaponSet::OneHand } },

            // A hunter's melee weapon is there for its stats
            { 6, CLASS_HUNTER, "Hunter", "Icons/Ability_Hunter_SniperShot", RANGED, ARMOR_TIEBREAK, 0.0f, HUNTER_RANGED_DPS, false,
                { WeaponSet::TwoHand, WeaponSet::DualWield, WeaponSet::OneHand }, {} },

            { 7, CLASS_ROGUE, "Rogue", "Icons/Ability_Rogue_Eviscerate", AGILITY_MELEE, ARMOR_TIEBREAK, WEAPON_DPS, 0.0f, false,
                { WeaponSet::DualWield }, { WeaponSet::OneHand } },

            { 8, CLASS_PRIEST, "Healing", "Icons/Spell_Holy_PowerWordShield", HEALER, CASTER_ARMOR, 0.0f, HEALER_WAND_DPS, false, CASTER_WEAPONS, {} },
            { 9, CLASS_PRIEST, "Shadow", "Icons/Spell_Shadow_ShadowWordPain", CASTER, CASTER_ARMOR, 0.0f, WAND_DPS, false, CASTER_WEAPONS, {} },

            { 10, CLASS_DEATH_KNIGHT, "Tank", "Icons/Spell_Deathknight_BloodPresence", PLATE_TANK, TANK_ARMOR, TANK_DPS, 0.0f, false,
                { WeaponSet::TwoHand }, { WeaponSet::DualWield, WeaponSet::OneHand } },
            { 11, CLASS_DEATH_KNIGHT, "Damage", "Icons/Spell_Deathknight_FrostPresence", STRENGTH_MELEE, ARMOR_TIEBREAK, WEAPON_DPS, 0.0f, false,
                { WeaponSet::TwoHand, WeaponSet::DualWield }, { WeaponSet::OneHand } },

            { 12, CLASS_SHAMAN, "Elemental", "Icons/Spell_Nature_Lightning", CASTER, CASTER_ARMOR, 0.0f, 0.0f, false, SHIELD_CASTER_WEAPONS, {} },
            { 13, CLASS_SHAMAN, "Enhancement", "Icons/Spell_Nature_LightningShield", ENHANCEMENT, ARMOR_TIEBREAK, WEAPON_DPS, 0.0f, false,
                { WeaponSet::DualWield, WeaponSet::TwoHand, WeaponSet::OneHandShield, WeaponSet::OneHand }, {} },
            { 14, CLASS_SHAMAN, "Restoration", "Icons/Spell_Nature_MagicImmunity", HEALER, CASTER_ARMOR, 0.0f, 0.0f, false, SHIELD_CASTER_WEAPONS, {} },

            { 15, CLASS_MAGE, "Mage", "Icons/Spell_Frost_FrostBolt02", CASTER, CASTER_ARMOR, 0.0f, WAND_DPS, false, CASTER_WEAPONS, {} },
            { 16, CLASS_WARLOCK, "Warlock", "Icons/Spell_Shadow_ShadowBolt", CASTER, CASTER_ARMOR, 0.0f, WAND_DPS, false, CASTER_WEAPONS, {} },

            // In bear and cat form a weapon's damage counts for nothing, only its feral attack power
            { 17, CLASS_DRUID, "Balance", "Icons/Spell_Nature_StarFall", CASTER, CASTER_ARMOR, 0.0f, 0.0f, false, CASTER_WEAPONS, {} },
            { 18, CLASS_DRUID, "Feral Tank", "Icons/Ability_Racial_BearForm", BEAR_TANK, BEAR_ARMOR, 0.0f, 0.0f, true,
                { WeaponSet::TwoHand }, { WeaponSet::OneHand } },
            { 19, CLASS_DRUID, "Feral Damage", "Icons/Ability_Druid_CatForm", AGILITY_MELEE, ARMOR_TIEBREAK, 0.0f, 0.0f, true,
                { WeaponSet::TwoHand }, { WeaponSet::OneHand } },
            { 20, CLASS_DRUID, "Restoration", "Icons/Spell_Nature_HealingTouch", HEALER, CASTER_ARMOR, 0.0f, 0.0f, false, CASTER_WEAPONS, {} },
        };
        return roles;
    }

    /// The slot-agnostic kinds a piece is chosen by. A one-hander is both a main and an off-hand candidate.
    enum class Piece : uint8
    {
        Head,
        Neck,
        Shoulders,
        Back,
        Chest,
        Wrists,
        Hands,
        Waist,
        Legs,
        Feet,
        Finger,
        Trinket,
        Ranged,
        TwoHand,
        MainHand,
        OffHandWeapon,
        Shield,
        Holdable,

        Count
    };

    constexpr std::pair<Piece, uint8> SINGLE_SLOTS[] = {
        { Piece::Head, EQUIPMENT_SLOT_HEAD },
        { Piece::Neck, EQUIPMENT_SLOT_NECK },
        { Piece::Shoulders, EQUIPMENT_SLOT_SHOULDERS },
        { Piece::Back, EQUIPMENT_SLOT_BACK },
        { Piece::Chest, EQUIPMENT_SLOT_CHEST },
        { Piece::Wrists, EQUIPMENT_SLOT_WRISTS },
        { Piece::Hands, EQUIPMENT_SLOT_HANDS },
        { Piece::Waist, EQUIPMENT_SLOT_WAIST },
        { Piece::Legs, EQUIPMENT_SLOT_LEGS },
        { Piece::Feet, EQUIPMENT_SLOT_FEET },
        { Piece::Ranged, EQUIPMENT_SLOT_RANGED },
    };

    struct Scored
    {
        const ItemTemplate* item;
        float score;
    };

    using Candidates = std::array<std::vector<Scored>, static_cast<std::size_t>(Piece::Count)>;

    std::vector<Piece> PiecesOf(const ItemTemplate* item)
    {
        switch (item->InventoryType)
        {
            case INVTYPE_HEAD: return { Piece::Head };
            case INVTYPE_NECK: return { Piece::Neck };
            case INVTYPE_SHOULDERS: return { Piece::Shoulders };
            case INVTYPE_CLOAK: return { Piece::Back };
            case INVTYPE_CHEST:
            case INVTYPE_ROBE: return { Piece::Chest };
            case INVTYPE_WRISTS: return { Piece::Wrists };
            case INVTYPE_HANDS: return { Piece::Hands };
            case INVTYPE_WAIST: return { Piece::Waist };
            case INVTYPE_LEGS: return { Piece::Legs };
            case INVTYPE_FEET: return { Piece::Feet };
            case INVTYPE_FINGER: return { Piece::Finger };
            case INVTYPE_TRINKET: return { Piece::Trinket };
            case INVTYPE_RANGED:
            case INVTYPE_RANGEDRIGHT:
            case INVTYPE_THROWN:
            case INVTYPE_RELIC: return { Piece::Ranged };
            case INVTYPE_2HWEAPON: return { Piece::TwoHand };
            case INVTYPE_WEAPON: return { Piece::MainHand, Piece::OffHandWeapon };
            case INVTYPE_WEAPONMAINHAND: return { Piece::MainHand };
            case INVTYPE_WEAPONOFFHAND: return { Piece::OffHandWeapon };
            case INVTYPE_SHIELD: return { Piece::Shield };
            case INVTYPE_HOLDABLE: return { Piece::Holdable };
            default: return {};
        }
    }

    /// The narrower ratings count as the general ones, and the deprecated spell bonuses as spell power.
    uint32 GeneralStat(uint32 type)
    {
        switch (type)
        {
            case ITEM_MOD_HIT_MELEE_RATING:
            case ITEM_MOD_HIT_RANGED_RATING:
            case ITEM_MOD_HIT_SPELL_RATING:
                return ITEM_MOD_HIT_RATING;
            case ITEM_MOD_CRIT_MELEE_RATING:
            case ITEM_MOD_CRIT_RANGED_RATING:
            case ITEM_MOD_CRIT_SPELL_RATING:
                return ITEM_MOD_CRIT_RATING;
            case ITEM_MOD_HASTE_MELEE_RATING:
            case ITEM_MOD_HASTE_RANGED_RATING:
            case ITEM_MOD_HASTE_SPELL_RATING:
                return ITEM_MOD_HASTE_RATING;
            case ITEM_MOD_SPELL_HEALING_DONE:
            case ITEM_MOD_SPELL_DAMAGE_DONE:
                return ITEM_MOD_SPELL_POWER;
            default:
                return type;
        }
    }

    uint32 HeaviestArmor(const Player* player)
    {
        if (player->HasSkill(SKILL_PLATE_MAIL)) return ITEM_SUBCLASS_ARMOR_PLATE;
        if (player->HasSkill(SKILL_MAIL)) return ITEM_SUBCLASS_ARMOR_MAIL;
        if (player->HasSkill(SKILL_LEATHER)) return ITEM_SUBCLASS_ARMOR_LEATHER;
        return ITEM_SUBCLASS_ARMOR_CLOTH;
    }

    float Score(const ItemTemplate* item, const StartingGearRole& role, uint32 heaviestArmor, float dpsFactor)
    {
        float score = 0.0f;
        for (uint32 i = 0; i < item->StatsCount && i < MAX_ITEM_PROTO_STATS; ++i)
        {
            uint32 type = GeneralStat(item->ItemStat[i].ItemStatType);
            if (type < MAX_ITEM_MOD)
            {
                score += role.stats[type] * item->ItemStat[i].ItemStatValue;
            }
        }

        score += role.armor * item->Armor + role.stats[ITEM_MOD_BLOCK_VALUE] * item->Block;

        if (item->Class == ITEM_CLASS_WEAPON)
        {
            score += (item->IsRangedWeapon() ? role.rangedDps : role.meleeDps) * dpsFactor * item->getDPS();
            if (role.feral)
            {
                score += role.stats[ITEM_MOD_ATTACK_POWER] * item->getFeralBonus();
            }
        }

        // Cloaks are filed under cloth, and every class wears them.
        bool armorType = item->Class == ITEM_CLASS_ARMOR && item->InventoryType != INVTYPE_CLOAK &&
            item->SubClass >= ITEM_SUBCLASS_ARMOR_CLOTH && item->SubClass <= ITEM_SUBCLASS_ARMOR_PLATE;
        if (armorType && item->SubClass < heaviestArmor)
        {
            score *= LIGHTER_ARMOR_FACTOR;
        }

        return score;
    }

    Optional<Scored> Choose(const std::vector<Scored>& candidates, uint32 excludedItemId = 0)
    {
        float best = 0.0f;
        for (const Scored& candidate : candidates)
        {
            if (candidate.item->ItemId != excludedItemId)
            {
                best = std::max(best, candidate.score);
            }
        }

        if (best <= 0.0f)
        {
            return {};
        }

        std::vector<Scored> top;
        for (const Scored& candidate : candidates)
        {
            if (candidate.item->ItemId != excludedItemId && candidate.score >= best * NEAR_BEST_SCORE)
            {
                top.push_back(candidate);
            }
        }

        return Acore::Containers::SelectRandomContainerElement(top);
    }

    struct WeaponPick
    {
        float score;
        std::vector<ModArchipelaWoW::Items::StartingGearPiece> pieces;
    };

    Optional<WeaponPick> PickWeapons(WeaponSet set, const Candidates& candidates, const Player* player)
    {
        auto of = [&](Piece piece) -> const std::vector<Scored>& { return candidates[static_cast<std::size_t>(piece)]; };

        if (set == WeaponSet::TwoHand)
        {
            Optional<Scored> weapon = Choose(of(Piece::TwoHand));
            if (!weapon)
            {
                return {};
            }
            return WeaponPick{ weapon->score, { { EQUIPMENT_SLOT_MAINHAND, weapon->item->ItemId } } };
        }

        Optional<Scored> mainHand = Choose(of(Piece::MainHand));
        if (!mainHand)
        {
            return {};
        }

        WeaponPick pick{ mainHand->score, { { EQUIPMENT_SLOT_MAINHAND, mainHand->item->ItemId } } };

        Optional<Scored> off;
        switch (set)
        {
            case WeaponSet::DualWield:
                if (!player->CanDualWield())
                {
                    return {};
                }
                off = Choose(of(Piece::OffHandWeapon), mainHand->item->ItemId);
                break;
            case WeaponSet::OneHandShield:
                off = Choose(of(Piece::Shield));
                break;
            case WeaponSet::OneHandHoldable:
                off = Choose(of(Piece::Holdable));
                break;
            default:
                return pick;
        }

        if (!off)
        {
            return {};
        }

        pick.score += off->score;
        pick.pieces.push_back({ EQUIPMENT_SLOT_OFFHAND, off->item->ItemId });
        return pick;
    }

    Optional<WeaponPick> PickBestWeapons(const std::vector<WeaponSet>& sets, const Candidates& candidates, const Player* player)
    {
        Optional<WeaponPick> best;
        for (WeaponSet set : sets)
        {
            Optional<WeaponPick> pick = PickWeapons(set, candidates, player);
            if (pick && (!best || pick->score > best->score))
            {
                best = pick;
            }
        }
        return best;
    }

    const ItemTemplate* BestUsable(const std::vector<const ItemTemplate*>& items, const Player* player, uint32 subClass,
        bool (*better)(const ItemTemplate*, const ItemTemplate*))
    {
        const ItemTemplate* best = nullptr;
        for (const ItemTemplate* item : items)
        {
            if (item->SubClass == subClass && player->CanUseItem(item) == EQUIP_ERR_OK && (!best || better(item, best)))
            {
                best = item;
            }
        }
        return best;
    }
}

namespace ModArchipelaWoW::Items
{
    StartingGear::StartingGear() :
        ammoBags(),
        ammo()
    {
    }

    void StartingGear::Build()
    {
        ammoBags.clear();
        ammo.clear();

        // A negative item is a reference to another vendor's list. An extended cost is paid in
        // honor or tokens rather than gold.
        QueryResult result = WorldDatabase.Query("SELECT DISTINCT `item` FROM `npc_vendor` WHERE `item` > 0 AND `ExtendedCost` = 0");
        if (!result)
        {
            AP_LOG_WARN("Could not read the vendor items, characters starting above level 1 will get no quiver or ammo");
            return;
        }

        do
        {
            const ItemTemplate* item = sObjectMgr->GetItemTemplate((*result)[0].Get<uint32>());
            if (!item || item->RequiredReputationFaction != 0)
            {
                continue;
            }

            if (item->Class == ITEM_CLASS_QUIVER && (item->SubClass == ITEM_SUBCLASS_QUIVER || item->SubClass == ITEM_SUBCLASS_AMMO_POUCH))
            {
                ammoBags.push_back(item);
            }
            else if (item->Class == ITEM_CLASS_PROJECTILE && (item->SubClass == ITEM_SUBCLASS_ARROW || item->SubClass == ITEM_SUBCLASS_BULLET))
            {
                ammo.push_back(item);
            }
        } while (result->NextRow());

        AP_LOG_INFO("Loaded {} quivers and ammo pouches and {} ammo for starting gear", ammoBags.size(), ammo.size());
    }

    std::vector<const StartingGearRole*> StartingGear::GetRoles(uint8 playerClass)
    {
        std::vector<const StartingGearRole*> roles;
        for (const StartingGearRole& role : GetAllRoles())
        {
            if (role.playerClass == playerClass)
            {
                roles.push_back(&role);
            }
        }
        return roles;
    }

    const StartingGearRole* StartingGear::GetRole(uint8 playerClass, uint8 roleId)
    {
        for (const StartingGearRole& role : GetAllRoles())
        {
            if (role.playerClass == playerClass && role.id == roleId)
            {
                return &role;
            }
        }
        return nullptr;
    }

    std::vector<StartingGearPiece> StartingGear::Pick(const GearPool& pool, const StartingGearRole& role, const Player* player, uint8 level) const
    {
        uint32 heaviestArmor = HeaviestArmor(player);
        uint32 high = level > LEVELS_BELOW_MIN ? level - LEVELS_BELOW_MIN : 1;
        uint32 low = level > LEVELS_BELOW_MAX ? level - LEVELS_BELOW_MAX : 1;

        Candidates candidates;
        for (GearCategory category : { GearCategory::Weapon, GearCategory::Armor, GearCategory::Jewelry })
        {
            for (uint32 itemLevel = low; itemLevel <= high; ++itemLevel)
            {
                for (const ItemTemplate* item : pool.GetItems(category, ITEM_QUALITY_UNCOMMON, itemLevel))
                {
                    // A random suffix is rolled as the item is created, so the template's stats say
                    // nothing about what the character would get.
                    if (item->RandomProperty != 0 || item->RandomSuffix != 0)
                    {
                        continue;
                    }

                    // CanUseItem leaves the weapon skills and armor proficiencies to the equip check
                    uint32 skill = item->GetSkill();
                    if (player->CanUseItem(item) != EQUIP_ERR_OK || (skill != 0 && !player->HasSkill(skill)))
                    {
                        continue;
                    }

                    // A hunter knows thrown weapons, but its shots and the ammo it is given need a bow or gun
                    if (item->InventoryType == INVTYPE_THROWN && player->getClass() == CLASS_HUNTER)
                    {
                        continue;
                    }

                    for (Piece piece : PiecesOf(item))
                    {
                        float score = Score(item, role, heaviestArmor, piece == Piece::OffHandWeapon ? OFF_HAND_DPS_FACTOR : 1.0f);
                        if (score > 0.0f)
                        {
                            candidates[static_cast<std::size_t>(piece)].push_back({ item, score });
                        }
                    }
                }
            }
        }

        auto of = [&](Piece piece) -> const std::vector<Scored>& { return candidates[static_cast<std::size_t>(piece)]; };

        std::vector<StartingGearPiece> pieces;
        for (const auto& [piece, slot] : SINGLE_SLOTS)
        {
            if (Optional<Scored> chosen = Choose(of(piece)))
            {
                pieces.push_back({ slot, chosen->item->ItemId });
            }
        }

        for (auto [piece, first, second] : { std::tuple{ Piece::Finger, EQUIPMENT_SLOT_FINGER1, EQUIPMENT_SLOT_FINGER2 },
                                             std::tuple{ Piece::Trinket, EQUIPMENT_SLOT_TRINKET1, EQUIPMENT_SLOT_TRINKET2 } })
        {
            Optional<Scored> one = Choose(of(piece));
            if (!one)
            {
                continue;
            }
            pieces.push_back({ static_cast<uint8>(first), one->item->ItemId });

            if (Optional<Scored> two = Choose(of(piece), one->item->ItemId))
            {
                pieces.push_back({ static_cast<uint8>(second), two->item->ItemId });
            }
        }

        Optional<WeaponPick> weapons = PickBestWeapons(role.weapons, candidates, player);
        if (!weapons)
        {
            weapons = PickBestWeapons(role.fallbackWeapons, candidates, player);
        }
        if (weapons)
        {
            pieces.insert(pieces.end(), weapons->pieces.begin(), weapons->pieces.end());
        }

        return pieces;
    }

    Optional<uint32> StartingGear::PickAmmoBag(const Player* player, uint32 bagSubClass) const
    {
        const ItemTemplate* bag = BestUsable(ammoBags, player, bagSubClass,
            [](const ItemTemplate* a, const ItemTemplate* b) { return a->ContainerSlots > b->ContainerSlots; });
        if (!bag)
        {
            return {};
        }
        return bag->ItemId;
    }

    Optional<uint32> StartingGear::PickAmmo(const Player* player, uint32 ammoSubClass) const
    {
        const ItemTemplate* best = BestUsable(ammo, player, ammoSubClass,
            [](const ItemTemplate* a, const ItemTemplate* b) { return a->ItemLevel > b->ItemLevel; });
        if (!best)
        {
            return {};
        }
        return best->ItemId;
    }
}
