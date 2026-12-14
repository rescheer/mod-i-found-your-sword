#ifndef _MOD_ARCHIPELAWOW_ITEMS_STARTING_GEAR_H_
#define _MOD_ARCHIPELAWOW_ITEMS_STARTING_GEAR_H_

#include "Define.h"
#include "items/AP_GearPool.h"
#include "ItemTemplate.h"
#include "Optional.h"
#include "Player.h"

#include <array>
#include <vector>

namespace ModArchipelaWoW::Items
{
    /// One way of filling the hands.
    enum class WeaponSet : uint8
    {
        TwoHand,
        DualWield,
        OneHandShield,
        OneHandHoldable,
        OneHand
    };

    /// What a character starting above level 1 can be geared for, and how its gear is scored for it.
    struct StartingGearRole
    {
        uint8 id;
        uint8 playerClass;
        const char* name;
        const char* icon;
        /// Score per point of each ItemModType
        std::array<float, MAX_ITEM_MOD> stats;
        float armor;
        float meleeDps;
        float rangedDps;
        /// Counts a weapon's feral attack power as attack power, for the forms that ignore its damage.
        bool feral;
        /// The best scoring of these, or of the fallbacks when the character can hold none of these.
        std::vector<WeaponSet> weapons;
        std::vector<WeaponSet> fallbackWeapons;
    };

    struct StartingGearPiece
    {
        uint8 slot;
        uint32 itemId;
    };

    /// The gear a character starting above level 1 is given: the uncommon pieces of the gear pool a few
    /// levels under the starting level that suit the role its player picks, and ammo for a bow, crossbow
    /// or gun: a quiver or ammo pouch full for a hunter, a stack for anyone else.
    class StartingGear
    {
    public:
        StartingGear();

        void Build();

        /// The roles a class can pick, in menu order: a class with one is not asked.
        static std::vector<const StartingGearRole*> GetRoles(uint8 playerClass);
        static const StartingGearRole* GetRole(uint8 playerClass, uint8 roleId);

        /// One piece for each equipment slot that has anything worth wearing, from what the character
        /// can wear right now: its weapon skills and armor proficiencies are Archipelago items.
        std::vector<StartingGearPiece> Pick(const GearPool& pool, const StartingGearRole& role, const Player* player, uint8 level) const;
        /// The roomiest vendor quiver (ITEM_SUBCLASS_QUIVER) or ammo pouch (ITEM_SUBCLASS_AMMO_POUCH) the character can use.
        Optional<uint32> PickAmmoBag(const Player* player, uint32 bagSubClass) const;
        /// The best vendor arrows (ITEM_SUBCLASS_ARROW) or bullets (ITEM_SUBCLASS_BULLET) the character can use.
        Optional<uint32> PickAmmo(const Player* player, uint32 ammoSubClass) const;

    private:
        // Vendor-sold for gold, so they are the plain ones every character of the level has access to.
        std::vector<const ItemTemplate*> ammoBags;
        std::vector<const ItemTemplate*> ammo;
    };
}

#endif
