/*
 * wow-tofuworld-quest-tweaks (Tofu Worldview): Relief for the Fallen (quest 12937), The Storm Peaks
 *
 * Quest 12937 asks the player to heal 8 Fallen Earthen Defenders (30035) with the Telluric Poultice (spell 55797, which triggers the periodic heal 59557).
 * Stock: spell_q12937_relief_for_the_fallen (core spell_quest.cpp), bound to 59557, gives the credit when the heal aura is removed with Player::KilledMonsterCredit(30035) on the healer alone, then stands the defender up, has it talk, despawns it after 5 s, and casts Aid of the Earthen (55809) on the healer 5 s later.
 * This aura script, spell_tofu_relief_for_the_fallen, is the stock script with one change: with GroupCredit on, the credit goes through Player::RewardPlayerAndGroupAtEvent(30035, defender), so the healer and every party or raid member within group reward distance of the defender get it, bots included. Each member's Player::KilledMonsterCredit still applies the core's raid rule: a raid member gets credit for this non-raid quest only while Quests.IgnoreRaid = 1 (Quest::IsAllowedInRaid).
 * With GroupCredit off the credit goes to the healer alone, exactly as stock. Aid of the Earthen stays on the healer alone either way.
 * The custom SQL that ships with this module (a block of the quest convenience tweaks file in wow-tofuworld-internal) moves spell_script_names 59557 from the stock script to this one.
 *
 * Written against mod-playerbots/azerothcore-wotlk 020e207.
 */

#include "Config.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "Log.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "WorldScript.h"

namespace
{
    constexpr uint32 SpellAidOfTheEarthen = 55809;
    constexpr uint32 NpcFallenEarthenDefender = 30035;
    constexpr uint8 TalkFallenEarthenHealed = 0;

    bool reliefGroupCredit = false;

    void LoadReliefSettings()
    {
        reliefGroupCredit = sConfigMgr->GetOption<bool>("TofuQuestTweaks.ReliefForTheFallen.GroupCredit", false);
    }
}

class spell_tofu_relief_for_the_fallen : public AuraScript
{
    PrepareAuraScript(spell_tofu_relief_for_the_fallen);

    bool Load() override
    {
        return GetCaster() && GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SpellAidOfTheEarthen });
    }

    void OnRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (!GetCaster() || !GetCaster()->IsPlayer())
            return;

        Player* caster = GetCaster()->ToPlayer();
        Unit* target = GetUnitOwner();
        if (!target || !target->ToCreature())
            return;

        if (reliefGroupCredit)
            caster->RewardPlayerAndGroupAtEvent(NpcFallenEarthenDefender, target);
        else
            caster->KilledMonsterCredit(NpcFallenEarthenDefender);

        target->ToCreature()->DespawnOrUnsummon(5s);
        target->SetStandState(UNIT_STAND_STATE_STAND);
        target->ToCreature()->AI()->Talk(TalkFallenEarthenHealed);

        ObjectGuid casterGUID = caster->GetGUID();
        caster->m_Events.AddEventAtOffset([casterGUID]
        {
            if (Player* healer = ObjectAccessor::FindPlayer(casterGUID))
                healer->CastSpell(healer, SpellAidOfTheEarthen, true);
        }, 5s);
    }

    void Register() override
    {
        OnEffectRemove += AuraEffectRemoveFn(spell_tofu_relief_for_the_fallen::OnRemove, EFFECT_0, SPELL_AURA_PERIODIC_HEAL, AURA_EFFECT_HANDLE_REAL);
    }
};

class TofuQuestTweaksReliefWorldScript : public WorldScript
{
public:
    TofuQuestTweaksReliefWorldScript() : WorldScript("TofuQuestTweaksReliefWorldScript", { WORLDHOOK_ON_AFTER_CONFIG_LOAD, WORLDHOOK_ON_STARTUP }) { }

    void OnAfterConfigLoad(bool /*reload*/) override
    {
        LoadReliefSettings();
    }

    void OnStartup() override
    {
        LOG_INFO("module", "TofuQuestTweaks: Relief for the Fallen group credit {}.", reliefGroupCredit ? "on (party and raid members in range, raid by Quests.IgnoreRaid)" : "off (stock, healer only)");
    }
};

void AddSC_tofu_relief_for_the_fallen()
{
    RegisterSpellScript(spell_tofu_relief_for_the_fallen);
    new TofuQuestTweaksReliefWorldScript();
}
