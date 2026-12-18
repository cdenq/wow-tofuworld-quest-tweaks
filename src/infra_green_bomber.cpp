/*
 * wow-tofuworld-quest-tweaks (Tofu Worldview): Icecrown Infra-green Bombers
 *
 * Quests (Fringe Engineer Tezzla, Horde; Chief Engineer Galpen Rolltie's crew, Alliance): Horde 13373 Fringe Science Benefits and daily 13406 Riding the Wavelength: The Bombardment (the Bombardment), 13374 Amped for Revolt! and daily 13376 Total Ohmage: The Valley of Lost Hope! (the Valley of Lost Hope); Alliance 13380 Leading the Charge and daily 13404 Static Shock Troops: the Bombardment, 13381 Watts My Target and daily 13382 Putting the Hertz: The Valley of Lost Hope.
 * Stock: Rizzy Ratchwiggle (31839, Horde) and Karen No (31648, Alliance) summon a short-route bomber (31838 Horde, 31406 Alliance) or a long-route bomber (32513, 32512) through SmartAI on their gossip menus 10120 and 10119; the bombers run the core's npc_infra_green_bomber_generic (zone_icecrown.cpp), which flies waypoints path = entry at flight speed rate 1.2.
 *
 * npc_tofu_infra_green_bomber_gossip (Rizzy and Karen No) offers up to three bombers, each only to a player with a quest it serves:
 *   "Give me a bomber for the Bombardment."         a Bombardment quest      short-route summon spell
 *   "Give me a bomber for the Valley of Lost Hope."  a Valley quest           long-route summon spell
 *   "Give me a bomber for both."                     one quest of each kind   long-route summon spell
 * npc_tofu_infra_green_bomber (all four bombers) is the stock bomber script, plus, with TofuQuestTweaks.Bomber.Enable = 1:
 *   - the raised routes (waypoints paths 900000 to 900005, written by the internal repo's custom SQL; each point at least 70 yd above the ground troops near it and at the height of the flying ambushers near it): Bombardment flies 900000 (Horde) or 900002 (Alliance), both flies the long route 900001 or 900003, and the Valley of Lost Hope flies 900004 or 900005 (a straight leg to the Valley, the long route's Valley loop, a straight leg back);
 *   - flight speed rate 1.2 x SpeedMultiplier, and 1.2 x TransitSpeedMultiplier on the Valley route's straight legs (points 1 to 13 and 49 to its end). MovePath sends the whole route as one spline (EscortMovementGenerator), which reports no waypoints, so the bomber tracks which point it has passed from its position every 200 ms and changes speed when it enters or leaves the loop; the escort mover then relaunches the rest of the path at the new speed;
 *   - its health shown on the three station seats (their maximum and current health set to the bomber's every 200 ms), so a rider's vehicle frame shows how much damage the bomber can still take, with the shield, fire, and regeneration in it; damage that lands on a station is moved to the bomber;
 *   - its self-heal when no banner burns (stock 2,000 every 4 s) times TofuQuestTweaks.Bomber.RegenMultiplier; fire damage (3,000 every 4 s per burning banner) unchanged;
 *   - with TofuQuestTweaks.Bomber.Parachute = 1, Parachute (45472) on a rider who leaves the bomber, other than by switching stations: the exit button, the bomber dying, or the bomber despawning. The aura waits until the player falls, then gives the slow fall (spell_gen_parachute).
 * With Enable = 0 the bombers fly the stock paths at the stock speed with no parachute, and Valley and both summon the stock long-route bomber.
 *
 * Written against mod-playerbots/azerothcore-wotlk 020e207 (stock bomber script identical at 03fe795).
 */

#include "Config.h"
#include "Creature.h"
#include "CreatureScript.h"
#include "EventMap.h"
#include "Log.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "PassiveAI.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "ScriptedGossip.h"
#include "SmartScriptMgr.h"
#include "TemporarySummon.h"
#include "UnitScript.h"
#include "Vehicle.h"
#include "WorldScript.h"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <set>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{
    constexpr uint32 NpcRizzyRatchwiggle = 31839;
    constexpr uint32 NpcKarenNo = 31648;

    constexpr uint32 BomberAllianceShort = 31406;
    constexpr uint32 BomberAllianceLong = 32512;
    constexpr uint32 BomberHordeShort = 31838;
    constexpr uint32 BomberHordeLong = 32513;

    constexpr uint32 SpellSummonAllianceShort = 59552;
    constexpr uint32 SpellSummonAllianceLong = 61151;
    constexpr uint32 SpellSummonHordeShort = 59780;
    constexpr uint32 SpellSummonHordeLong = 61152;

    // Raised routes (registry kind waypoint_path 900000 to 900003, custom SQL in wow-tofuworld-internal). Each ends at its faction's pad, as the stock paths do.
    constexpr uint32 PathHordeBombardment = 900000;
    constexpr uint32 PathHordeLong = 900001;
    constexpr uint32 PathAllianceBombardment = 900002;
    constexpr uint32 PathAllianceLong = 900003;

    // On the long route the Valley of Lost Hope runs from point 36 to point 82; the Valley bomber flies the legs before and after it at transit speed.
    constexpr uint32 PathHordeValley = 900004;
    constexpr uint32 PathAllianceValley = 900005;

    // The Valley loop on paths 900004 and 900005 (the long route's points 43 to 79); the straight legs before and after it fly at the transit speed.
    constexpr uint32 ValleyLoopFirstNode = 13;
    constexpr uint32 ValleyLoopLastNode = 49;

    // Station seats 0 to 2 (bomb, turret, engineering), Alliance and Horde.
    constexpr uint32 StationEntries[] = { 31408, 31407, 31409, 31856, 31840, 32152 };

    constexpr uint32 QuestFringeScienceBenefits = 13373;
    constexpr uint32 QuestAmpedForRevolt = 13374;
    constexpr uint32 QuestTotalOhmage = 13376;
    constexpr uint32 QuestRidingTheWavelength = 13406;
    constexpr uint32 QuestLeadingTheCharge = 13380;
    constexpr uint32 QuestWattsMyTarget = 13381;
    constexpr uint32 QuestPuttingTheHertz = 13382;
    constexpr uint32 QuestStaticShockTroops = 13404;

    // Stock spell IDs and events of npc_infra_green_bomber_generic (zone_icecrown.cpp, core 03fe795).
    constexpr uint32 SpellInfraGreenShield = 59288;
    constexpr uint32 SpellBurning = 61171;
    constexpr uint32 SpellCosmeticFire = 51195;
    constexpr uint32 SpellWaitingForABomber = 59563;
    constexpr uint32 SpellFlightOrders = 61281;
    constexpr uint32 SpellParachute = 45472;

    constexpr uint8 SeatBomber = 0;
    constexpr uint8 SeatTurret = 1;
    constexpr uint8 SeatEngineering = 2;

    constexpr float StockFlightSpeedRate = 1.2f;
    constexpr float BoardingFlightSpeedRate = 0.1f;

    enum BomberEvents
    {
        EVENT_TAKE_PASSENGER = 1,
        EVENT_START_FLIGHT = 2,
        EVENT_CHECK_PATH_REGEN_HEALTH_BURN_DAMAGE = 3,
        EVENT_SYNCHRONIZE_SHIELDS = 4,
        EVENT_TRACK = 5,
    };

    constexpr float PassedNodeDistance = 5.0f;

    enum class Route : uint8
    {
        Bombardment = 0,
        Valley = 1,
        Both = 2,
    };

    enum GossipActions : uint32
    {
        ActionBombardment = GOSSIP_ACTION_INFO_DEF + 1,
        ActionValley = GOSSIP_ACTION_INFO_DEF + 2,
        ActionBoth = GOSSIP_ACTION_INFO_DEF + 3,
    };

    struct BomberSettings
    {
        bool enable = false;
        float speedMultiplier = 1.0f;
        float transitSpeedMultiplier = 1.0f;
        bool parachute = false;
        float regenMultiplier = 1.0f;
    };

    BomberSettings bomberSettings;

    void LoadBomberSettings()
    {
        BomberSettings s;
        s.enable = sConfigMgr->GetOption<bool>("TofuQuestTweaks.Bomber.Enable", false);
        s.speedMultiplier = std::clamp(sConfigMgr->GetOption<float>("TofuQuestTweaks.Bomber.SpeedMultiplier", 1.0f), 0.1f, 10.0f);
        s.transitSpeedMultiplier = std::clamp(sConfigMgr->GetOption<float>("TofuQuestTweaks.Bomber.TransitSpeedMultiplier", 1.0f), 0.1f, 10.0f);
        s.parachute = sConfigMgr->GetOption<bool>("TofuQuestTweaks.Bomber.Parachute", false);
        s.regenMultiplier = std::clamp(sConfigMgr->GetOption<float>("TofuQuestTweaks.Bomber.RegenMultiplier", 1.0f), 0.0f, 10.0f);
        bomberSettings = s;
    }

    // The route a player picked at the bomber NPC, read by the bomber his summon spell creates. Gossip and the summon run in the same map update, but the lock keeps it safe across map threads.
    std::mutex pendingRoutesLock;
    std::unordered_map<ObjectGuid, Route> pendingRoutes;

    void SetPendingRoute(ObjectGuid player, Route route)
    {
        std::lock_guard<std::mutex> guard(pendingRoutesLock);
        pendingRoutes[player] = route;
    }

    Route TakePendingRoute(ObjectGuid player, Route fallback)
    {
        std::lock_guard<std::mutex> guard(pendingRoutesLock);
        auto itr = pendingRoutes.find(player);
        if (itr == pendingRoutes.end())
            return fallback;

        Route route = itr->second;
        pendingRoutes.erase(itr);
        return route;
    }

    bool IsAllianceBomber(uint32 entry)
    {
        return entry == BomberAllianceShort || entry == BomberAllianceLong;
    }

    bool IsShortBomber(uint32 entry)
    {
        return entry == BomberAllianceShort || entry == BomberHordeShort;
    }

    bool IsStation(uint32 entry)
    {
        return std::find(std::begin(StationEntries), std::end(StationEntries), entry) != std::end(StationEntries);
    }

    bool HasQuestActive(Player* player, uint32 questId)
    {
        QuestStatus const status = player->GetQuestStatus(questId);
        return status == QUEST_STATUS_INCOMPLETE || status == QUEST_STATUS_COMPLETE;
    }
}

struct npc_tofu_infra_green_bomber : public NullCreatureAI
{
    explicit npc_tofu_infra_green_bomber(Creature* creature) : NullCreatureAI(creature) { }

    Unit* GetSummoner()
    {
        if (TempSummon* tempSummon = me->ToTempSummon())
            return tempSummon->GetSummonerUnit();
        return nullptr;
    }

    void IsSummonedBy(WorldObject* summoner) override
    {
        if (!summoner || !summoner->IsPlayer())
            return;

        Player* player = summoner->ToPlayer();
        if (!player)
            return;

        _tofu = bomberSettings.enable;
        _parachute = _tofu && bomberSettings.parachute;
        _route = TakePendingRoute(player->GetGUID(), IsShortBomber(me->GetEntry()) ? Route::Bombardment : Route::Both);
        if (IsShortBomber(me->GetEntry()))
            _route = Route::Bombardment; // the short bomber only flies the Bombardment
        else if (_route == Route::Bombardment)
            _route = Route::Both;

        player->CastSpell(player, SpellWaitingForABomber, true);
        player->CastSpell(player, SpellFlightOrders, true);
        _events.ScheduleEvent(EVENT_START_FLIGHT, 0ms);
        _events.ScheduleEvent(EVENT_TAKE_PASSENGER, 3s);
        me->SetCanFly(true);
        me->AddUnitMovementFlag(MOVEMENTFLAG_FLYING);
        me->SetSpeed(MOVE_FLIGHT, BoardingFlightSpeedRate);
        me->SetFaction(player->GetFaction());
    }

    uint32 PathId() const
    {
        if (!_tofu)
            return me->GetEntry();

        bool const alliance = IsAllianceBomber(me->GetEntry());
        if (_route == Route::Bombardment)
            return alliance ? PathAllianceBombardment : PathHordeBombardment;
        if (_route == Route::Valley)
            return alliance ? PathAllianceValley : PathHordeValley;
        return alliance ? PathAllianceLong : PathHordeLong;
    }

    // Flight speed rate for the leg that starts at the last point reached (0 before the first point).
    float LegSpeedRate() const
    {
        if (!_tofu)
            return StockFlightSpeedRate;

        if (_route == Route::Valley && (_lastNode < ValleyLoopFirstNode || _lastNode >= ValleyLoopLastNode))
            return StockFlightSpeedRate * bomberSettings.transitSpeedMultiplier;

        return StockFlightSpeedRate * bomberSettings.speedMultiplier;
    }

    bool IsTofu() const { return _tofu; }

    // Damage that landed on one of this bomber's stations (TofuQuestTweaksBomberStationDamage), dealt to the bomber at the next track tick.
    void AddRedirectedDamage(uint32 damage) { _redirectedDamage += damage; }

    // Advances _lastNode (the point id last passed) from the bomber's position: a point counts as passed within PassedNodeDistance, or once the bomber is past the line through the point that bisects the turn there.
    void TrackProgress()
    {
        uint32 const before = _lastNode;
        while (_nextIndex < _nodes.size())
        {
            Position const& node = _nodes[_nextIndex];
            bool passed = me->GetExactDist(&node) < PassedNodeDistance;
            if (!passed && _nextIndex + 1 < _nodes.size())
            {
                Position const& prev = _nodes[_nextIndex - 1];
                Position const& next = _nodes[_nextIndex + 1];
                float inX = node.GetPositionX() - prev.GetPositionX(), inY = node.GetPositionY() - prev.GetPositionY();
                float outX = next.GetPositionX() - node.GetPositionX(), outY = next.GetPositionY() - node.GetPositionY();
                float const inLen = std::hypot(inX, inY), outLen = std::hypot(outX, outY);
                if (inLen > 0.0f && outLen > 0.0f)
                {
                    float const dirX = inX / inLen + outX / outLen, dirY = inY / inLen + outY / outLen;
                    passed = (me->GetPositionX() - node.GetPositionX()) * dirX + (me->GetPositionY() - node.GetPositionY()) * dirY > 0.0f;
                }
            }

            if (!passed)
                break;

            ++_nextIndex;
            _lastNode = _nextIndex; // point ids start at 1, so the point at index i has id i + 1
        }

        if (_lastNode != before && _flying)
            me->SetSpeed(MOVE_FLIGHT, LegSpeedRate());
    }

    // The station seats show the bomber's health on the rider's vehicle frame.
    void SyncStationHealth()
    {
        if (!me->IsAlive() || !me->GetHealth())
            return;

        if (Vehicle* kit = me->GetVehicleKit())
            for (uint8 seat = SeatBomber; seat <= SeatEngineering; ++seat)
                if (Unit* station = kit->GetPassenger(seat))
                    if (station->IsAlive())
                    {
                        if (station->GetMaxHealth() != me->GetMaxHealth())
                            station->SetMaxHealth(me->GetMaxHealth());
                        if (station->GetHealth() != me->GetHealth())
                            station->SetHealth(me->GetHealth());
                    }
    }

    void DamageTaken(Unit* who, uint32& /*damage*/, DamageEffectType /*damagetype*/, SpellSchoolMask /*damageSchoolMask*/) override
    {
        if (who != me)
            if (me->HealthBelowPct(80) && urand(0, 1))
                SpreadFire(true);
    }

    void JustDied(Unit* /*killer*/) override
    {
        GiveParachutes(true);
    }

    void SpreadFire(bool init)
    {
        Vehicle* kit = me->GetVehicleKit();
        if (!kit)
            return;

        if (Unit* passenger = kit->GetPassenger(SeatEngineering))
            if (init && !passenger->HasAura(SpellBurning))
            {
                me->TextEmote("Your Vehicle is burning!", GetSummoner(), true);
                passenger->AddAura(SpellBurning, passenger);
            }

        for (uint8 seat = 3; seat <= 5; ++seat)
            if (Unit* banner = kit->GetPassenger(seat))
                if (!banner->HasAura(SpellCosmeticFire))
                {
                    banner->AddAura(SpellCosmeticFire, banner);
                    break;
                }
    }

    // Players riding a station (seats 0 to 2 hold the station creatures; the player rides seat 0 of a station).
    void TrackRiders()
    {
        Vehicle* kit = me->GetVehicleKit();
        if (!kit)
            return;

        for (uint8 seat = SeatBomber; seat <= SeatEngineering; ++seat)
            if (Unit* station = kit->GetPassenger(seat))
                if (Vehicle* stationKit = station->GetVehicleKit())
                    if (Unit* rider = stationKit->GetPassenger(0))
                        if (rider->IsPlayer())
                            _riders.insert(rider->GetGUID());
    }

    // Parachute for every tracked rider who is no longer on a vehicle (or all of them when the bomber goes away). Switching stations keeps the rider on a vehicle.
    void GiveParachutes(bool all)
    {
        if (!_parachute)
        {
            _riders.clear();
            return;
        }

        for (auto itr = _riders.begin(); itr != _riders.end();)
        {
            Player* rider = ObjectAccessor::GetPlayer(*me, *itr);
            if (!rider)
            {
                itr = _riders.erase(itr);
                continue;
            }

            bool const stillAboard = rider->GetVehicle() && rider->GetVehicleBase() && rider->GetVehicleBase()->GetVehicleBase() == me;
            if (all || !rider->GetVehicle() || !stillAboard)
            {
                if (rider->IsAlive() && !rider->HasAura(SpellParachute))
                    rider->CastSpell(rider, SpellParachute, true);
                itr = _riders.erase(itr);
                continue;
            }

            ++itr;
        }
    }

    void Despawn()
    {
        GiveParachutes(true);
        me->DespawnOrUnsummon(1ms);
    }

    void UpdateAI(uint32 diff) override
    {
        _events.Update(diff);
        switch (_events.ExecuteEvent())
        {
            case EVENT_TAKE_PASSENGER:
                if (Unit* owner = GetSummoner())
                    if (Vehicle* kit = me->GetVehicleKit())
                        if (Unit* turret = kit->GetPassenger(SeatTurret))
                        {
                            _flying = true;
                            me->SetSpeed(MOVE_FLIGHT, LegSpeedRate());
                            owner->RemoveAurasDueToSpell(SpellWaitingForABomber);
                            turret->HandleSpellClick(owner, 0);
                            return;
                        }
                me->DespawnOrUnsummon(1ms);
                break;
            case EVENT_START_FLIGHT:
                me->GetMotionMaster()->MovePath(PathId(), FORCED_MOVEMENT_NONE, PathSource::SMART_WAYPOINT_MGR);
                if (_tofu)
                {
                    if (WaypointPath const* path = sSmartWaypointMgr->GetPath(PathId()))
                        for (WaypointNode const& node : path->Nodes)
                            _nodes.emplace_back(node.X, node.Y, node.Z);
                    _nextIndex = 1; // the spline starts at the bomber's position in place of point 1
                    _lastNode = 1;
                    _events.ScheduleEvent(EVENT_TRACK, 200ms);
                }
                _events.ScheduleEvent(EVENT_CHECK_PATH_REGEN_HEALTH_BURN_DAMAGE, 1min);
                _events.ScheduleEvent(EVENT_SYNCHRONIZE_SHIELDS, 5s);
                break;
            case EVENT_CHECK_PATH_REGEN_HEALTH_BURN_DAMAGE:
            {
                // Path finished
                if (me->GetMotionMaster()->GetCurrentMovementGeneratorType() != ESCORT_MOTION_TYPE)
                {
                    Despawn();
                    return;
                }

                uint8 fireCount = 0;
                if (Vehicle* kit = me->GetVehicleKit())
                    for (uint8 seat = 3; seat <= 5; ++seat)
                        if (Unit* banner = kit->GetPassenger(seat))
                            if (banner->HasAura(SpellCosmeticFire))
                                fireCount++;

                if (fireCount)
                    Unit::DealDamage(me, me, 3000 * fireCount, nullptr, DIRECT_DAMAGE, SPELL_SCHOOL_MASK_FIRE);
                else // Heal: stock 2,000 every 4 s, times RegenMultiplier on a Tofu bomber
                    me->ModifyHealth(IsTofu() ? int32(std::lround(2000.0f * bomberSettings.regenMultiplier)) : 2000);

                _events.ScheduleEvent(EVENT_CHECK_PATH_REGEN_HEALTH_BURN_DAMAGE, 4s);
                break;
            }
            case EVENT_SYNCHRONIZE_SHIELDS:
                if (Vehicle* kit = me->GetVehicleKit())
                {
                    TrackRiders();
                    GiveParachutes(false);

                    bool playerPresent = false;
                    uint32 stackAmount = me->GetAuraCount(SpellInfraGreenShield);
                    for (uint8 i = SeatBomber; i <= SeatEngineering; ++i)
                        if (Unit* station = kit->GetPassenger(i))
                        {
                            if (Vehicle* stationKit = station->GetVehicleKit())
                                if (stationKit->GetPassenger(0))
                                    playerPresent = true;

                            if (stackAmount)
                                station->SetAuraStack(SpellInfraGreenShield, station, stackAmount);
                            else
                                station->RemoveAurasDueToSpell(SpellInfraGreenShield);
                        }

                    if (!playerPresent)
                    {
                        Despawn();
                        return;
                    }
                }
                _events.ScheduleEvent(EVENT_SYNCHRONIZE_SHIELDS, 1s);
                break;
            case EVENT_TRACK:
                if (_redirectedDamage)
                {
                    Unit::DealDamage(me, me, std::exchange(_redirectedDamage, 0u), nullptr, DIRECT_DAMAGE, SPELL_SCHOOL_MASK_NORMAL);
                    if (!me->IsAlive())
                        return;
                }
                TrackProgress();
                SyncStationHealth();
                _events.ScheduleEvent(EVENT_TRACK, 200ms);
                break;
            default:
                break;
        }
    }

private:
    EventMap _events;
    std::set<ObjectGuid> _riders;
    Route _route = Route::Both;
    uint32 _lastNode = 0;
    std::vector<Position> _nodes;
    std::size_t _nextIndex = 1;
    uint32 _redirectedDamage = 0;
    bool _tofu = false;
    bool _parachute = false;
    bool _flying = false;
};

class npc_tofu_infra_green_bomber_gossip : public CreatureScript
{
public:
    npc_tofu_infra_green_bomber_gossip() : CreatureScript("npc_tofu_infra_green_bomber_gossip") { }

    static bool HasBombardmentQuest(Player* player, bool alliance)
    {
        if (alliance)
            return HasQuestActive(player, QuestLeadingTheCharge) || HasQuestActive(player, QuestStaticShockTroops);
        return HasQuestActive(player, QuestFringeScienceBenefits) || HasQuestActive(player, QuestRidingTheWavelength);
    }

    static bool HasValleyQuest(Player* player, bool alliance)
    {
        if (alliance)
            return HasQuestActive(player, QuestWattsMyTarget) || HasQuestActive(player, QuestPuttingTheHertz);
        return HasQuestActive(player, QuestAmpedForRevolt) || HasQuestActive(player, QuestTotalOhmage);
    }

    bool OnGossipHello(Player* player, Creature* creature) override
    {
        bool const alliance = creature->GetEntry() == NpcKarenNo;
        bool const bombardment = HasBombardmentQuest(player, alliance);
        bool const valley = HasValleyQuest(player, alliance);

        ClearGossipMenuFor(player);
        if (bombardment)
            AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Give me a bomber for the Bombardment.", GOSSIP_SENDER_MAIN, ActionBombardment);
        if (valley)
            AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Give me a bomber for the Valley of Lost Hope.", GOSSIP_SENDER_MAIN, ActionValley);
        if (bombardment && valley)
            AddGossipItemFor(player, GOSSIP_ICON_CHAT, "Give me a bomber for both.", GOSSIP_SENDER_MAIN, ActionBoth);

        SendGossipMenuFor(player, player->GetGossipTextId(creature), creature);
        return true;
    }

    bool OnGossipSelect(Player* player, Creature* creature, uint32 /*sender*/, uint32 action) override
    {
        CloseGossipMenuFor(player);

        bool const alliance = creature->GetEntry() == NpcKarenNo;
        bool const bombardment = HasBombardmentQuest(player, alliance);
        bool const valley = HasValleyQuest(player, alliance);

        Route route;
        switch (action)
        {
            case ActionBombardment:
                if (!bombardment)
                    return true;
                route = Route::Bombardment;
                break;
            case ActionValley:
                if (!valley)
                    return true;
                route = Route::Valley;
                break;
            case ActionBoth:
                if (!bombardment || !valley)
                    return true;
                route = Route::Both;
                break;
            default:
                return true;
        }

        uint32 spellId;
        if (route == Route::Bombardment)
            spellId = alliance ? SpellSummonAllianceShort : SpellSummonHordeShort;
        else
            spellId = alliance ? SpellSummonAllianceLong : SpellSummonHordeLong;

        // As the stock SmartAI (31839 and 31648, action 134): the player casts the summon spell on the NPC.
        SetPendingRoute(player->GetGUID(), route);
        player->CastSpell(creature, spellId, false);
        return true;
    }
};

class TofuQuestTweaksBomberWorldScript : public WorldScript
{
public:
    TofuQuestTweaksBomberWorldScript() : WorldScript("TofuQuestTweaksBomberWorldScript") { }

    void OnAfterConfigLoad(bool /*reload*/) override
    {
        LoadBomberSettings();
    }

    void OnStartup() override
    {
        LOG_INFO("module", "TofuQuestTweaks: Infra-green Bomber {}, speed x{:.2f}, Valley transit x{:.2f}, parachute {}.",
            bomberSettings.enable ? "enabled (raised routes)" : "disabled (stock routes and speed)",
            bomberSettings.enable ? bomberSettings.speedMultiplier : 1.0f,
            bomberSettings.enable ? bomberSettings.transitSpeedMultiplier : 1.0f,
            bomberSettings.enable && bomberSettings.parachute ? "on" : "off");
    }
};

// Damage that lands on a station seat of a bomber with this script goes to the bomber, whose health the stations show.
class TofuQuestTweaksBomberStationDamage : public UnitScript
{
public:
    TofuQuestTweaksBomberStationDamage() : UnitScript("TofuQuestTweaksBomberStationDamage", true, { UNITHOOK_ON_DAMAGE }) { }

    void OnDamage(Unit* /*attacker*/, Unit* victim, uint32& damage) override
    {
        if (!damage || !bomberSettings.enable || !victim || !victim->IsCreature() || !IsStation(victim->GetEntry()))
            return;

        Unit* base = victim->GetVehicleBase();
        if (!base || !base->IsCreature() || !base->IsAIEnabled)
            return;

        auto* bomberAI = dynamic_cast<npc_tofu_infra_green_bomber*>(base->ToCreature()->AI());
        if (!bomberAI || !bomberAI->IsTofu())
            return;

        bomberAI->AddRedirectedDamage(damage);
        damage = 0;
    }
};

void AddSC_tofu_infra_green_bomber()
{
    RegisterCreatureAI(npc_tofu_infra_green_bomber);
    new npc_tofu_infra_green_bomber_gossip();
    new TofuQuestTweaksBomberWorldScript();
    new TofuQuestTweaksBomberStationDamage();
}
