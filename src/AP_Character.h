#ifndef _MOD_ARCHIPELAWOW_AP_CHARACTER_H_
#define _MOD_ARCHIPELAWOW_AP_CHARACTER_H_

#include "AP_PlayerPosition.h"
#include "AP_Stone.h"
#include "AP_Traps.h"
#include "Creature.h"
#include "DBCStructure.h"
#include "Define.h"
#include "Item.h"
#include "items/AP_ItemsContainer.h"
#include "items/AP_Progressive.h"
#include "items/AP_StartingGear.h"
#include "items/AP_Traps.h"
#include "items/AP_Zones.h"
#include "locations/AP_LocationsContainer.h"
#include "Mail.h"
#include "network/AP_Client.h"
#include "nlohmann/json.hpp"
#include "NPCPackets.h"
#include "ObjectGuid.h"
#include "Optional.h"
#include "Player.h"
#include "QuestDef.h"
#include "Trainer.h"
#include "Unit.h"
#include "WorldPacket.h"

#include <array>
#include <chrono>
#include <cstdint>
#include <list>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace lfg
{
    struct LFGDungeonData;
}

namespace ModArchipelaWoW
{
    class AP_Character
    {
    public:
        struct SlotBinding
        {
            ObjectGuid::LowType guid;
            bool goalCompleted;
        };

        AP_Character(Player* player, std::string slot);
        ~AP_Character();

        static AP_Character* LoadFromDatabase(Player* player);
        static Optional<SlotBinding> GetSlotBinding(const std::string& slot);

        bool Update();
        const Items::ItemsContainer& GetItemsContainer() const;
        const Locations::LocationsContainer& GetLocationsContainer() const;
        Player* GetPlayer();
        /// Null until the character first connects.
        const Network::Client* GetClient() const;
        std::string GetItemName(int64 itemId) const;
        bool IsZoneUnlocked(uint32 zoneId) const;
        /// Whether the seed keeps the character out of the zone until its item arrives.
        bool IsZoneLocked(uint32 zoneId) const;
        bool IsFriendTeleportUnlocked() const;
        const std::unordered_set<uint32>& GetReceivedGlyphs() const;

        // Preferences menu of the Archipelago Stone
        /// Paladins, shamans and druids, which can play either as casters or in melee.
        bool IsHybrid() const;
        bool PrefersCasterHeirlooms() const;
        void ToggleCasterHeirlooms();
        bool PrefersAllArmorTypes() const;
        void ToggleAllArmorTypes();
        bool PrefersCasterWeapons() const;
        void ToggleCasterWeapons();
        /// Whether random weapon rewards may be held-in-off-hand items, which only casters and
        /// hunters get any use of.
        bool WantsHeldOffHands() const;
        /// The level the run ends at, 0 until the slot data has arrived.
        uint8 GetMaxLevel() const;
        /// The level experience can take the character to: the run's, or the one its Progressive Level Caps allow.
        uint8 GetLevelCap() const;
        /// The level a level goal is won at, 0 for the other goals and until the slot data has arrived.
        uint8 GetGoalLevel() const;
        bool PrefersCasterWorldBuffs() const;
        void ToggleCasterWorldBuffs();
        /// The weapon in an heirloom weapon slot, 0 for none yet.
        uint32 GetHeirloomWeapon(uint8 slot) const;
        /// Fills an heirloom weapon slot, and sends its weapon right away if it has already arrived.
        void SetHeirloomWeapon(uint8 slot, uint32 itemId);
        /// Whether the slot's weapon was sent, after which it can no longer be changed.
        bool IsHeirloomWeaponSent(uint8 slot) const;
        /// Heirloom Weapons that arrived before the player filled their slot.
        uint32 GetPendingHeirloomWeapons() const;
        /// Whether the character started above level 1 and its player has yet to pick a role for its starting gear.
        bool IsStartingGearWaiting() const;
        /// Equips the starting gear for one of the class's roles, if it is still waiting.
        void ChooseStartingGearRole(uint8 roleId);
        void Teleport(const Items::ZoneItem& zone);
        bool TeleportToPlayer(Player* target);
        /// AP_StoneShop::GetTierPrice, scaled by the slot's shop price multiplier
        uint32 GetShopTierPrice(uint8 level) const;
        uint32 GetGoldPouchAmount() const;
        void SendLevelReport() const;
        void SendExperienceBar() const;
        bool IsSlotConnected() const;
        /// Checked by this character, or by anyone as far as the server has said.
        bool IsLocationChecked(int32 locationId) const;
        void CheckLocation(int32 locationId);
        /// Hints those of the locations not hinted yet, announcing them to the room. Does nothing while
        /// the slot is disconnected.
        void HintLocations(std::vector<int64> locationIds);
        void SayToArchipelago(const std::string& text);

        // PlayerScripts events
        void OnPlayerAchievementComplete(const AchievementEntry* achievement);
        void OnPlayerCriteriaProgress(const AchievementCriteriaEntry* criteria);
        void OnPlayerDied(const std::string& cause);
        void OnPlayerCompleteQuest(const Quest* quest);
        void OnPlayerGiveXP(uint32& xp, Unit* victim, uint8 xpSource);
        void OnPlayerBeforeGetLevelForXPGain(uint8& level);
        void OnPlayerLevelChanged();
        void OnPlayerSendInitialPacketsBeforeAddToMap();
        void OnPlayerLearnTaxiNode(uint32 nodeId);
        void OnPlayerTextEmote(uint32 textEmote, ObjectGuid target);
        void OnPlayerAfterTakeItemFromMail(uint32 wowItemId);
        bool OnPlayerCanLearnSpell(uint32 spellId);
        void OnPlayerGetTrainerSpellState(uint32 spellId, Trainer::SpellState& state);
        void OnPlayerBeforeReceiveSpellListFromTrainer(WorldPackets::NPC::TrainerList& trainerList);
        void OnPlayerAfterTrainSpell(Creature* trainer, uint32 spellId);
        /// Teaches the spells, and hands over the totems, of the class quests below the starting level:
        /// a run from level 1 would have done them.
        void GiveClassQuestRewardsBelowStart();
        /// Whether this is a death knight starting at the level it is created at, which plays the Ebon Hold
        /// quests instead of being handed their rewards.
        bool PlaysEbonHold() const;
        /// Teaches every spell the class trainers sell below the starting level that is not randomized,
        /// and the higher ranks of every known spell: a run from level 1 would have bought them with
        /// gold this character never got.
        void LearnRanksBelowStart();
        /// Raises every known weapon skill and Defense to the starting level's cap, as far as the character's
        /// own level allows.
        void RaiseSkillsToStart();
        void OnPlayerUpdateSkill(uint32 skillId, uint32 newValue);
        void ReopenTrainerWindow(Creature* trainer);
        void OnPlayerCreateItem(Item* item);
        void OnPlayerBeforeLogout();
        bool OnPlayerChat(uint32 type, const std::string& msg, const std::string& channelName);
        void OnPlayerSpellCast(const Spell* spell);
        void OnPlayerResurrect();

        // GlobalScripts events
        void OnDungeonEncounterCredited(uint32 encounterId);
        void OnInitializeLockedDungeons(uint32& lockData, const lfg::LFGDungeonData* dungeon) const;

        // ItemScripts events
        void OnUseArchipelagoStone(Item* item);
        void OnSelectArchipelagoStoneGossip(Item* item, uint32 sender, uint32 action);
        /// Whether one of the module's consumables can be used now, telling the character why not
        /// when it cannot.
        bool CanUseConsumable(uint32 itemId);
#ifdef MOD_ARCHIPELAWOW_TRANSMOG
        void OnSelectArchipelagoStoneGossipCode(uint32 sender, uint32 action, const char* code);

        // ServerScripts events
        bool CanPacketSend(const WorldPacket& packet);
#endif
        bool CanPacketReceive(const WorldPacket& packet);

    private:
        std::unique_ptr<Network::Client> ap;
        Player* player;
        AP_Stone apStone;
        std::string uuid;
        std::string slot;
        int itemIndex;
        int countedItemIndex;
        double lastDeathTime;
        bool deathLinkEnabled;
        bool itemsSynced;
        bool run;
        std::list<std::string> tags;
        Items::ItemsContainer items;
        Locations::LocationsContainer locations;
        std::unordered_set<uint32> unlockedZones;
        std::unordered_set<uint32> grantedSpells;
        /// The glyph items this slot has received, which the stone can inscribe again at any time.
        std::unordered_set<uint32> receivedGlyphs;
        std::unordered_set<int32> checkedLocations;
        /// This world's locations a hint already gives away, which a Scroll of Divination skips.
        std::unordered_set<int64> hintedLocations;
        std::unordered_map<Items::ProgressiveType, uint32> progressiveCounts;
        PlayerPosition lastUnlockedPosition;
        std::chrono::seconds nextLockedZoneCheck;
        std::chrono::seconds nextSave;
        uint32 goalAchievementId;
        uint8 gearRewardLevelWindow;
        uint32 scrollOfDivinationHints;
        /// Percent of the experience to the next Archipelago level a Tome of Insight gives
        uint32 tomeOfInsightExperience;
        uint32 soulstoneDurationMinutes;
        /// Percent of a Gold Pouch's usual amount
        uint32 goldPouchMultiplier;
        /// Percent of the Stone Shop's own prices
        uint32 shopPriceMultiplier;
        bool casterHeirlooms;
        bool allArmorTypes;
        bool casterWorldBuffs;
        bool casterWeapons;
        /// Random World Buffs received while dead, applied once the character is back to life.
        uint8 pendingWorldBuffs;
        /// Traps received while they could not spring, in the order they arrived.
        std::vector<Items::TrapType> pendingTraps;
        /// Game time until which the pending traps wait, after a teleport.
        std::chrono::milliseconds trapsHeldUntil;
        /// The Bombs Trap going off, if one is.
        Optional<Traps::BombRun> bombRun;
        std::array<uint32, Items::MAX_HEIRLOOM_WEAPON_SLOTS> heirloomWeapons;
        /// Persisted, unlike the senders below: the slots are sent in order, so this is also the
        /// number of slots that can no longer be changed.
        uint8 heirloomWeaponsSent;
        /// Who sent each Heirloom Weapon received so far, in order, so its size is the received count.
        /// Rebuilt from the item list the server replays on every connection, like progressiveCounts.
        std::vector<int> heirloomWeaponSenders;
        /// STARTING_GEAR_*: whether the character is owed its starting gear, or has had it. Only moves forward,
        /// so the start zone item replayed on a later connection cannot hand it out twice.
        uint8 startingGear;
        /// Set once the role menu has opened by itself this login.
        bool startingGearPrompted;
        /// Game time until which the starting gear waits, after a teleport.
        std::chrono::milliseconds startingGearHeldUntil;
        uint8 maxLevel;
        /// The seed's starting level: the Archipelago level never goes below it, as the seed has no Level
        /// locations up to it.
        uint8 startingLevel;
        /// The zone item the character is teleported to, and given its starting gold with, on first receiving
        /// it: the seed's starting zone with a starting level. 0 when there is none.
        int64_t startZoneItemId;
        /// The taxi nodes of the zones below the starting bracket, taught with the starting zone: the seed has
        /// no locations for them.
        std::vector<uint32> startFlightPaths;
        /// Set when the slot's Progressive Level Cap items cap the level experience can reach, which the
        /// character's own level then follows instead of waiting for Level Up items.
        bool progressiveLevelCap;
        /// Progressive Level Cap or Level Up items received, whichever the mode has. Rebuilt from the item list the server replays on every
        /// connection, like progressiveCounts.
        uint32 levelCapItems;
        uint8 apLevel;
        uint32 apExp;
        uint32 xpForLevel;
        bool goalCompleted;
        bool friendTeleportUnlocked;
        bool missedProgressCaughtUp;
        /// Set when the core is about to overwrite the client's experience bar, so Update sends
        /// the Archipelago one again once the core's own update has gone out.
        bool experienceBarStale;
        /// The spell the module is in the middle of handing over, which the block that keeps a
        /// randomized spell out of the character's hands stands aside for. Zero outside a hand-over.
        uint32 grantingSpell;
        /// The messages this character relayed to the room and has already read in its own chat
        /// box, waiting for the room to echo them back so the copy can be dropped.
        std::list<std::string> pendingChatEchoes;

        AP_Character(Player* player, std::string uuid, std::string slot, int itemIndex, uint8 apLevel, uint32 apExp, bool goalCompleted);

        void GivePetXP(uint32 xp, uint8 xpSource) const;
        void GiveArchipelagoExperience(uint32 xp, Unit* victim);
        /// Whether experience has nowhere to go: the level cap reached, the run's or the Progressive Level Caps'.
        bool IsExperienceCapped() const;
        Player* GetSoulstoneTarget() const;
        void ApplySoulstone(Player* target);
        void ApplyWorldBuff();
        void ApplyPendingWorldBuffs();
        void ReceiveTrap(Items::TrapType type);
        void SpringTrap(Items::TrapType type);
        void SpringPendingTraps();
        uint32 GetProgressiveStep(Items::ProgressiveType type) const;
        void ApplyMovementSpeedBonus();
        void RemoveOutgrownProgressiveItems(Items::ProgressiveType type);
        void GrantSpell(uint32 spellId);
        void GrantRidingMount(uint32 rankSpellId);
        void LearnGrantedSpell(uint32 spellId);
        void RemoveUngrantedSpells();
        void RemoveSpellIfUngranted(uint32 spellId);

        void CreateAPClient();
        void AddArchipelagoClientHandlers();
        void ConnectAPSlot();

        void SaveToDatabase();
        void LoadPreferences();
        void SavePreferences();
        void SendPendingHeirloomWeapons();
        /// Gives the starting gear, or opens the role menu for it, once the character is ready for it.
        void UpdateStartingGear();
        /// Whether the gear can be equipped now: the items are synced, the level reached, and the character
        /// alive, out of combat and not on its way somewhere. Tells the character why not when asked to.
        bool CanReceiveStartingGear(bool tell);
        void GiveStartingGear(const Items::StartingGearRole& role);
        void EquipStartingGear(uint8 slot, uint32 itemId);
        void GiveStartingAmmo();
        /// Gives a hunter starting at level 10 or above a random beast as its pet, unless it already has one.
        void GiveStartingPet();
        void SyncLocationChecks();
        void CatchUpMissedProgress();
        /// Writes the quests the character has turned in to the slot's data storage, for the launcher's tracker.
        void SendRewardedQuests();
        void CompleteGoal();
        void RewardItem(int64_t itemId, bool alreadyRewarded, bool alreadyCounted, int sender);
        void MailItemReward(uint32 wowItemId, int64_t apItemId, int sender);
        void CheckIsInLockedZone();
        /// Whether a flight picked at a flight master can take off: not when it lands in a locked zone.
        bool CanActivateTaxi(const WorldPacket& packet);
        /// Whether the seed keeps the character out of the dungeon on this map until its zone item arrives.
        bool IsDungeonLocked(uint32 mapId) const;
        /// Recomputes the dungeons the Dungeon Finder keeps the character out of.
        void RefreshDungeonFinderLocks();
        /// The zone's name in the session's locale, or nullptr when it has none.
        const char* GetZoneName(uint32 zoneId) const;
        void SavePosition();
        void InitExperience();
        void LoadXPForLevel();
        void CheckLocations(const std::list<int64>& locationIds);
        MailSender GetMailSender(int sender);
        void RelayChatToArchipelago(const std::string& text);
        void SendCommandToArchipelago(const std::string& command);
        std::vector<int64> GetUnhintedLocations() const;
        std::string GetHintsKey() const;

        // AP Handlers
        void APSlotConnectedHandler(const nlohmann::json& data);
        void APSocketErrorHandler(const std::string& error);
        void APSocketDisconnectedHandler();
        void APBouncedHandler(const nlohmann::json& packet);
        void APRoomInfoHandler();
        void APDataPackageHandler(const nlohmann::json& data);
        void APReceivedItemsHandler(const std::list<Network::Client::NetworkItem>& items);
        void APPrintJsonHandler(const Network::Client::PrintJson& msg);
        void APSlotRefusedHandler(const std::list<std::string>& errors);
        void APMessageErrorHandler(const std::string& error);
        void APDataStorageHandler(const std::string& key, const nlohmann::json& value);

        static std::string ConvertANSIColoredString(const std::string& str);
        static std::string GenerateUUID();
    };
}

#endif
