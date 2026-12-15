#ifndef _MOD_ARCHIPELAWOW_ARCHIPELAWOW_H_
#define _MOD_ARCHIPELAWOW_ARCHIPELAWOW_H_

#include "AP_Config.h"
#include "Creature.h"
#include "DBCStructure.h"
#include "Define.h"
#include "IoContext.h"
#include "Item.h"
#include "items/AP_GearPool.h"
#include "items/AP_StartingGear.h"
#include "Map.h"
#include "network/AP_WebSocketService.h"
#include "NPCPackets.h"
#include "ObjectGuid.h"
#include "ObjectMgr.h"
#include "Optional.h"
#include "Player.h"
#include "QuestDef.h"
#include "Trainer.h"
#include "Unit.h"
#include "WorldPacket.h"
#include "WorldSession.h"

#include <memory>
#include <string>
#include <unordered_map>

namespace lfg
{
    struct LFGDungeonData;
}

namespace ModArchipelaWoW
{
    class AP_Character;

    class ArchipelaWoW
    {
    public:
        ArchipelaWoW();
        static ArchipelaWoW* Instance();

        uint32 GetCreatureTemplateForPlayer(std::string name);
        Network::WebSocketService& GetWebSocketService();
        const Items::GearPool& GetGearPool() const;
        const Items::StartingGear& GetStartingGear() const;
        /// The level a class trainer asks for the spell, if one sells it
        Optional<uint8> GetClassTrainerLevel(uint32 spellId) const;
        /// Every spell the class's trainers sell, with the level they ask for it
        const std::unordered_map<uint32, uint8>& GetClassTrainerSpells(uint8 playerClass) const;
        const std::unordered_map<ObjectGuid::LowType, AP_Character*>& GetCharacters() const;

        // Config methods
        const Config& GetConfig();

        // DatabaseScripts methods
        bool OnModuleDatabasesLoading();

        // WorldScripts methods
        void OnBeforeConfigLoad(bool reload);
        void OnStartup();
        void OnWorldUpdate();
        void OnShutdown();

        // PlayerScripts methods
        void OnPlayerLogin(Player* player);
        void OnPlayerBeforeLogout(Player* player);
        void OnPlayerAchievementComplete(Player* player, const AchievementEntry* achievement);
        void OnPlayerCriteriaProgress(Player* player, const AchievementCriteriaEntry* criteria);
        void OnPlayerCompleteQuest(Player* player, const Quest* quest);
        void OnPlayerDied(Player* player, const std::string& cause);
        void OnPlayerDeleteFromDB(ObjectGuid::LowType guid);
        void OnPlayerGiveXP(Player* player, uint32& amount, Unit* victim, uint8 xpSource);
        void OnPlayerBeforeGetLevelForXPGain(const Player* player, uint8& level);
        void OnPlayerLevelChanged(Player* player);
        void OnPlayerSendInitialPacketsBeforeAddToMap(Player* player);
        void OnPlayerLearnTaxiNode(const Player* player, uint32 nodeId);
        void OnPlayerTextEmote(Player* player, uint32 textEmote, ObjectGuid target);
        void OnPlayerAfterTakeItemFromMail(Player* player, Item* item, uint32 count);
        bool OnPlayerCanLearnSpell(Player* player, uint32 spellId);
        void OnPlayerGetTrainerSpellState(const Player* player, uint32 spellId, Trainer::SpellState& state);
        void OnPlayerBeforeReceiveSpellListFromTrainer(Player* player, WorldPackets::NPC::TrainerList& trainerList);
        void OnPlayerAfterTrainSpell(Player* player, Creature* trainer, uint32 spellId);
        void OnPlayerLearnTalents(Player* player);
        void OnPlayerUpdateSkill(Player* player, uint32 skillId, uint32 newValue);
        void OnPlayerCreateItem(Player* player, Item* item, uint32 count);
        /// Relays what the character typed to its Archipelago slot. Returns false when the
        /// message was an Archipelago command and must not also reach the game world.
        bool OnPlayerCanUseChat(Player* player, uint32 type, const std::string& msg, const std::string& channelName = "");
        void OnPlayerSpellCast(Player* player, const Spell* spell);
        void OnPlayerResurrect(Player* player);
        void OnPlayerCreatureKillCredit(Player* player, Creature* killed);

        // GlobalScripts methods
        void OnAfterUpdateEncounterState(Map* map, EncounterCreditType type, uint32 creditEntry, const DungeonEncounterList* encounters);
        void OnInitializeLockedDungeons(Player* player, uint32& lockData, const lfg::LFGDungeonData* dungeon);

        // CommandScripts methods
        bool HandleAPConnectCommand(Player* player, std::string slot);
        bool HandleAPLevelCommand(Player* player);
        bool HandleAPSayCommand(Player* player, const std::string& text);

        // ItemScripts methods
        bool OnUseArchipelagoStone(Player* player, Item* item);
        void OnSelectArchipelagoStoneGossip(Player* player, Item* item, uint32 sender, uint32 action);
        bool CanUseArchipelagoConsumable(Player* player, Item* item);
#ifdef MOD_ARCHIPELAWOW_TRANSMOG
        void OnSelectArchipelagoStoneGossipCode(Player* player, uint32 sender, uint32 action, const char* code);
#endif

        // ServerScripts methods
        void OnNetworkStart(Acore::Asio::IoContext& ioContext);
#ifdef MOD_ARCHIPELAWOW_TRANSMOG
        bool CanPacketSend(WorldSession* session, const WorldPacket& packet);
#endif
        bool CanPacketReceive(WorldSession* session, const WorldPacket& packet);

    private:
        Config config;
        std::unordered_map<ObjectGuid::LowType, AP_Character*> apCharacters;
        std::unordered_map<std::string, uint32> playerCreatureTemplates;
        std::unique_ptr<Network::WebSocketService> wsService;
        Items::GearPool gearPool;
        Items::StartingGear startingGear;
        bool gearPoolBuilt;
        std::unordered_map<uint32, uint8> classTrainerLevels;
        std::unordered_map<uint8, std::unordered_map<uint32, uint8>> classTrainerSpells;

        void InitializeConfig(bool reload);
        void BuildGearPool();
        void LoadClassTrainerLevels();
        void LoadPlayerCreatureTemplates();
        void CreditDungeonEncounter(Map* map, uint32 encounterId);
        /// Unbinds the character from its slot and forgets its checks and preferences.
        void ReleaseBinding(ObjectGuid::LowType guid);
    };
}

#define sArchipelaWoW ModArchipelaWoW::ArchipelaWoW::Instance()

#endif
