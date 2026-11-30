/*
 * wow-tofuworld-quest-tweaks (Tofu Worldview): Nerub'ar Victim (creature 25284), Borean Tundra
 *
 * Quest 11611 Taken by the Scourge asks for 5 freed Warsong Peons (credit 25270). Stock script npc_nerubar_victim (zone_borean_tundra.cpp) frees a peon on 1 kill in 4 and gives credit to the killer only.
 * This script, npc_tofu_nerubar_victim, replaces it (creature_template.ScriptName of 25284 is set by the custom SQL file that ships with this module):
 * - If the killer (the owner, for a pet) or, with GroupCredit, any group member within reward range has 11611 in progress: PeonChance percent frees a peon, the rest frees one random soldier (warrior, mage, or shaman; stock cap of 3 per player through debuff 45523).
 * - With GroupCredit, a freed peon credits every group member within reward range (Player::RewardPlayerAndGroupAtEvent); otherwise only the killer, as stock.
 * - If nobody nearby has the quest, or the script is disabled: the stock roll (1 in 4 nothing, 3 in 4 a soldier).
 * With PeonChance 25 and GroupCredit 0 the behavior is identical to stock.
 *
 * Written against mod-playerbots/azerothcore-wotlk 32fd347 (the stock script is unchanged up to be923cb).
 */

#include "Config.h"
#include "CreatureScript.h"
#include "Group.h"
#include "Log.h"
#include "PassiveAI.h"
#include "Player.h"
#include "Random.h"
#include "ScriptMgr.h"
#include "SpellAuras.h"
#include "WorldScript.h"

#include <algorithm>

namespace
{
    constexpr uint32 NpcWarsongPeon = 25270;
    constexpr uint32 QuestTakenByTheScourge = 11611;
    constexpr uint32 SpellFreedWarsongPeon = 45532;
    constexpr uint32 SpellFreedSoldierDebuff = 45523;
    constexpr uint8 MaxFreedSoldiers = 3;
    constexpr uint32 SoldierSpells[3] = { 45514, 45526, 45527 }; // freed Warsong warrior, mage, shaman

    struct Settings
    {
        bool enable = true;
        uint32 peonChance = 25;
        bool groupCredit = false;
    };

    Settings settings;

    void LoadSettings()
    {
        Settings s;
        s.enable = sConfigMgr->GetOption<bool>("TofuQuestTweaks.NerubarVictim.Enable", true);
        s.peonChance = std::min<uint32>(sConfigMgr->GetOption<uint32>("TofuQuestTweaks.NerubarVictim.PeonChance", 25), 100);
        s.groupCredit = sConfigMgr->GetOption<bool>("TofuQuestTweaks.NerubarVictim.GroupCredit", false);
        settings = s;
    }

    bool HasQuestInProgress(Player const* player)
    {
        return player->GetQuestStatus(QuestTakenByTheScourge) == QUEST_STATUS_INCOMPLETE;
    }

    // True if the killer has the quest in progress or, when groupCredit is set, any group member within reward range of the victim does.
    bool QuestNearby(Player* killer, Creature const* victim, bool groupCredit)
    {
        if (HasQuestInProgress(killer))
            return true;

        if (!groupCredit)
            return false;

        Group* group = killer->GetGroup();
        if (!group)
            return false;

        for (GroupReference* itr = group->GetFirstMember(); itr != nullptr; itr = itr->next())
        {
            Player* member = itr->GetSource();
            if (member && member->IsAtGroupRewardDistance(victim) && HasQuestInProgress(member))
                return true;
        }

        return false;
    }
}

struct npc_tofu_nerubar_victim : public NullCreatureAI
{
    npc_tofu_nerubar_victim(Creature* creature) : NullCreatureAI(creature) { }

    void JustDied(Unit* killer) override
    {
        if (!killer)
            return;

        Player* player = killer->GetCharmerOrOwnerPlayerOrPlayerItself();
        if (!player)
            return;

        uint32 const peonChance = settings.enable ? settings.peonChance : 25;
        bool const groupCredit = settings.enable && settings.groupCredit;

        if (QuestNearby(player, me, groupCredit))
        {
            if (roll_chance_i(int(peonChance)))
            {
                FreePeon(player, groupCredit);
                return;
            }
        }
        else if (urand(0, 3) == 0)
            return; // stock: the peon outcome frees nothing for a killer without the quest

        FreeSoldier(player);
    }

private:
    void FreePeon(Player* player, bool groupCredit)
    {
        player->CastSpell(me, SpellFreedWarsongPeon, true);

        if (groupCredit)
            player->RewardPlayerAndGroupAtEvent(NpcWarsongPeon, me); // also credits the killer; without a group, the killer only
        else
            player->KilledMonsterCredit(NpcWarsongPeon);
    }

    void FreeSoldier(Player* player)
    {
        // freeing a soldier stacks a hidden debuff on the player, one stack per soldier (stock cap of 3)
        if (Aura const* freedSoldiers = player->GetAura(SpellFreedSoldierDebuff))
            if (freedSoldiers->GetStackAmount() >= MaxFreedSoldiers)
                return;

        player->CastSpell(me, SoldierSpells[urand(0, 2)], true);
    }
};

class TofuQuestTweaksNerubarWorldScript : public WorldScript
{
public:
    TofuQuestTweaksNerubarWorldScript() : WorldScript("TofuQuestTweaksNerubarWorldScript", { WORLDHOOK_ON_AFTER_CONFIG_LOAD, WORLDHOOK_ON_STARTUP }) { }

    void OnAfterConfigLoad(bool /*reload*/) override
    {
        LoadSettings();
    }

    void OnStartup() override
    {
        LOG_INFO("module", "TofuQuestTweaks: Nerub'ar Victim {}, peon chance {}%, group credit {}.", settings.enable ? "enabled" : "disabled (stock behavior)", settings.enable ? settings.peonChance : 25, (settings.enable && settings.groupCredit) ? "on" : "off");
    }
};

void AddSC_tofu_nerubar_victim()
{
    RegisterCreatureAI(npc_tofu_nerubar_victim);
    new TofuQuestTweaksNerubarWorldScript();
}
