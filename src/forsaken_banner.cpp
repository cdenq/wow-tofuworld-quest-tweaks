/*
 * wow-tofuworld-quest-tweaks (Tofu Worldview): Forsaken Banner (spell 43178 Plant Forsaken Banner), Howling Fjord
 *
 * Horde quest 11282 A Lesson in Fear asks the player to kill Ulf the Bloodletter (24016), Oric the Baleful (24161), and Gunnar Thorvardsson (24162) and plant the Forsaken Banner (item 33563, spell 43178) on each corpse.
 * Stock: each NPC's SmartAI gives the credit on the banner hit and then despawns the corpse with action 41. That despawn resets the respawn to the full spawntimesecs (300 s), so the core's dynamic respawn scaling never applies after a banner.
 * This spell script, spell_tofu_forsaken_banner, takes over that despawn (the custom SQL that ships with this module adds the spell_script_names row and removes the three stock despawn rows; the SmartAI still gives the credit):
 * - Enabled: the bannered corpse despawns and respawns after max(ceil(spawntimesecs x Respawn.DynamicRateCreature / N), MinRespawn) seconds, N = players and bots in the zone, the same rule as Map::ApplyDynamicModeRespawnScaling but with this module's own minimum. With the rate at 1, no players counted, or rate / N >= 1, the full spawntimesecs.
 * - Disabled: the corpse despawns with the full spawntimesecs, exactly as stock.
 * Kills without a banner are not touched (stock dynamic respawn).
 *
 * Written against mod-playerbots/azerothcore-wotlk 03fe795.
 */

#include "Config.h"
#include "Creature.h"
#include "Log.h"
#include "Map.h"
#include "ScriptMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "World.h"
#include "WorldScript.h"

#include <algorithm>
#include <cmath>

namespace
{
    constexpr uint32 NpcUlfTheBloodletter = 24016;
    constexpr uint32 NpcOricTheBaleful = 24161;
    constexpr uint32 NpcGunnarThorvardsson = 24162;

    struct BannerSettings
    {
        bool enable = false;
        uint32 minRespawn = 1;
    };

    BannerSettings bannerSettings;

    void LoadBannerSettings()
    {
        BannerSettings s;
        s.enable = sConfigMgr->GetOption<bool>("TofuQuestTweaks.ForsakenBanner.Enable", false);
        s.minRespawn = std::max<uint32>(sConfigMgr->GetOption<uint32>("TofuQuestTweaks.ForsakenBanner.MinRespawn", 1), 1);
        bannerSettings = s;
    }

    bool IsBannerTarget(Creature const* creature)
    {
        switch (creature->GetEntry())
        {
            case NpcUlfTheBloodletter:
            case NpcOricTheBaleful:
            case NpcGunnarThorvardsson:
                return true;
            default:
                return false;
        }
    }

    // Respawn delay in seconds after a banner: the core's dynamic respawn rule applied to the spawn's own delay, with this module's minimum.
    uint32 ScaledRespawnDelay(Creature const* creature)
    {
        uint32 const baseDelay = creature->GetRespawnDelay();
        float const rate = sWorld->getFloatConfig(CONFIG_RESPAWN_DYNAMICRATE_CREATURE);
        uint32 const playerCount = creature->GetMap()->GetPlayerCountInZone(creature->GetZoneId());

        uint32 delay = baseDelay;
        if (rate != 1.0f && playerCount)
        {
            double const adjustFactor = double(rate) / playerCount;
            if (adjustFactor < 1.0)
                delay = uint32(std::ceil(baseDelay * adjustFactor));
        }

        return std::max(delay, bannerSettings.minRespawn);
    }
}

class spell_tofu_forsaken_banner : public SpellScript
{
    PrepareSpellScript(spell_tofu_forsaken_banner);

    void HandleAfterHit()
    {
        Creature* target = GetHitCreature();
        if (!target || target->IsAlive() || !target->GetSpawnId() || !IsBannerTarget(target))
            return;

        // Despawn one tick later, as the stock SmartAI action did, so nothing is removed while the spell is still being handled.
        if (!bannerSettings.enable)
        {
            target->DespawnOrUnsummon(1ms);
            return;
        }

        target->DespawnOrUnsummon(1ms, Seconds(ScaledRespawnDelay(target)));
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_tofu_forsaken_banner::HandleAfterHit);
    }
};

class TofuQuestTweaksBannerWorldScript : public WorldScript
{
public:
    TofuQuestTweaksBannerWorldScript() : WorldScript("TofuQuestTweaksBannerWorldScript", { WORLDHOOK_ON_AFTER_CONFIG_LOAD, WORLDHOOK_ON_STARTUP }) { }

    void OnAfterConfigLoad(bool /*reload*/) override
    {
        LoadBannerSettings();
    }

    void OnStartup() override
    {
        LOG_INFO("module", "TofuQuestTweaks: Forsaken Banner {}, minimum respawn {} s.", bannerSettings.enable ? "enabled (dynamic respawn after the banner)" : "disabled (stock full respawn after the banner)", bannerSettings.minRespawn);
    }
};

void AddSC_tofu_forsaken_banner()
{
    RegisterSpellScript(spell_tofu_forsaken_banner);
    new TofuQuestTweaksBannerWorldScript();
}
