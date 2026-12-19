/*
 * wow-tofuworld-quest-tweaks (Tofu Worldview): pet bar for player-controlled guardians
 *
 * Some quest summons are controllable guardians, not real pets: SummonProperties category pet (for example 1721, which the core forces on spell 59565 Abomination Reanimation Kit, quest That's Abominable!, Reanimated Abomination 31692). The owner should get a pet bar with Attack, Follow, Stay, and the creature's spells.
 * Stock problems at mod-playerbots/azerothcore-wotlk 020e207:
 * - Guardian::InitSummon sends the bar (Player::CharmSpellInitialize) right after the summon is added to the map, before the client has the creature's create packet, so the client never shows the bar.
 * - WorldSession::HandleRequestPetInfo (CMSG_REQUEST_PET_INFO, sent by the client after a UI reload) answers only for a real Pet or a charm, so a controllable guardian's bar comes back empty after /reload.
 * This file, with TofuQuestTweaks.GuardianPetBar.Enable = 1:
 * - sends the bar again 1 second after a player-owned controllable guardian (not a real Pet) enters the world, while it is still the player's active minion and the player has no charm and no real Pet;
 * - answers CMSG_REQUEST_PET_INFO for such a guardian the same way (the stock handler still runs after it and does nothing in that case).
 * Enable = 0 (the default): stock behavior.
 *
 * Written against mod-playerbots/azerothcore-wotlk 020e207.
 */

#include "AllCreatureScript.h"
#include "Config.h"
#include "Creature.h"
#include "ObjectAccessor.h"
#include "Opcodes.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "ServerScript.h"
#include "WorldPacket.h"
#include "WorldScript.h"
#include "WorldSession.h"

namespace
{
    constexpr Milliseconds ResendDelay = 1000ms;

    bool guardianPetBarEnable = false;

    void LoadGuardianPetBarSettings()
    {
        guardianPetBarEnable = sConfigMgr->GetOption<bool>("TofuQuestTweaks.GuardianPetBar.Enable", false);
    }

    // The player's active controllable guardian that is not a real Pet, when the player has no charm and no real Pet; else nullptr.
    Creature* GetBarlessGuardian(Player* player)
    {
        if (!player || !player->IsInWorld() || player->GetCharmGUID() || player->GetPet())
            return nullptr;

        ObjectGuid const minionGuid = player->GetMinionGUID();
        if (!minionGuid)
            return nullptr;

        Creature* minion = ObjectAccessor::GetCreature(*player, minionGuid);
        if (!minion || !minion->IsInWorld() || !minion->IsAlive() || minion->IsPet() || !minion->IsControllableGuardian())
            return nullptr;

        if (minion->GetOwnerGUID() != player->GetGUID())
            return nullptr;

        return minion;
    }
}

class TofuQuestTweaksGuardianPetBarCreature : public AllCreatureScript
{
public:
    TofuQuestTweaksGuardianPetBarCreature() : AllCreatureScript("TofuQuestTweaksGuardianPetBarCreature") { }

    void OnCreatureAddWorld(Creature* creature) override
    {
        if (!guardianPetBarEnable || !creature || creature->IsPet() || !creature->IsControllableGuardian())
            return;

        if (!creature->GetOwnerGUID().IsPlayer())
            return;

        // Runs in the creature's own update, so it is dropped if the creature leaves the world first.
        creature->m_Events.AddEventAtOffset([creature]()
        {
            Player* owner = ObjectAccessor::GetPlayer(*creature, creature->GetOwnerGUID());
            if (GetBarlessGuardian(owner) == creature)
                owner->CharmSpellInitialize();
        }, ResendDelay);
    }
};

class TofuQuestTweaksGuardianPetBarServer : public ServerScript
{
public:
    TofuQuestTweaksGuardianPetBarServer() : ServerScript("TofuQuestTweaksGuardianPetBarServer", { SERVERHOOK_CAN_PACKET_RECEIVE }) { }

    bool CanPacketReceive(WorldSession* session, WorldPacket const& packet) override
    {
        if (!guardianPetBarEnable || packet.GetOpcode() != CMSG_REQUEST_PET_INFO || !session)
            return true;

        Player* player = session->GetPlayer();
        if (GetBarlessGuardian(player))
            player->CharmSpellInitialize();

        return true;
    }
};

class TofuQuestTweaksGuardianPetBarWorldScript : public WorldScript
{
public:
    TofuQuestTweaksGuardianPetBarWorldScript() : WorldScript("TofuQuestTweaksGuardianPetBarWorldScript", { WORLDHOOK_ON_AFTER_CONFIG_LOAD, WORLDHOOK_ON_STARTUP }) { }

    void OnAfterConfigLoad(bool /*reload*/) override
    {
        LoadGuardianPetBarSettings();
    }

    void OnStartup() override
    {
        LoadGuardianPetBarSettings();
    }
};

void AddSC_tofu_guardian_pet_bar()
{
    new TofuQuestTweaksGuardianPetBarCreature();
    new TofuQuestTweaksGuardianPetBarServer();
    new TofuQuestTweaksGuardianPetBarWorldScript();
}
