# mod-tofu-quest-tweaks

Tofu Worldview module (AzerothCore, mod-playerbots fork) for stock quests whose rates or credit rules are hardcoded in C++ scripts. Deploy folder: `mod-tofu-quest-tweaks`. Conf: `mod_tofu_quest_tweaks.conf`.

## Nerub'ar Victim (Borean Tundra, quest 11611 Taken by the Scourge)

Script `npc_tofu_nerubar_victim` replaces stock `npc_nerubar_victim` on creature 25284.

- Stock: a killed victim frees a Warsong Peon 1 time in 4 (credit to the killer only, and only if the killer has the quest), otherwise a random warrior, mage, or shaman soldier (at most 3 per player).
- Here: when the killer, or with `GroupCredit` any group member in reward range, has 11611 in progress, `PeonChance` percent frees a peon and the rest frees a soldier. With `GroupCredit`, every group member in range who has the quest gets the peon credit. Nobody on the quest: stock roll.
- `PeonChance = 25` and `GroupCredit = 0` (the defaults) reproduce stock exactly; `Enable = 0` forces stock.

The `ScriptName` switch is block 5 of the quest convenience tweaks file in `wow-tofuworld-internal` (`sql/db_world/tofu_2026_12_03_01_quest_convenience_tweaks.sql`, with its revert block). Apply it only on a worldserver that has this module built in, or the victims have no script.

## Forsaken Banner (Howling Fjord, quest 11282 A Lesson in Fear)

Spell script `spell_tofu_forsaken_banner` on spell 43178 Plant Forsaken Banner (item 33563).

- Stock: Ulf the Bloodletter (24016), Oric the Baleful (24161), and Gunnar Thorvardsson (24162) each give credit on the banner hit and their SmartAI then despawns the corpse, which resets the respawn to the full `spawntimesecs` (300 s), so dynamic respawn never applies after a banner.
- Here: the script does that despawn instead. With `Enable = 1` the NPC respawns after max(ceil(`spawntimesecs` x `Respawn.DynamicRateCreature` / players and bots in the zone), `MinRespawn`) seconds; with the rate at 1, nobody counted, or rate / N >= 1, after the full `spawntimesecs`. Kills without a banner keep stock dynamic respawn.
- `Enable = 0` (the default) respawns the bannered corpse after the full `spawntimesecs`, as stock.

The `spell_script_names` row and the removal of the three stock SmartAI despawn rows are a block of the quest convenience tweaks file in `wow-tofuworld-internal` (`sql/db_world/tofu_2026_12_03_01_quest_convenience_tweaks.sql`, with its revert block). Apply it only on a worldserver that has this module built in, or bannered corpses stay until they decay.

## Infra-green Bombers (Icecrown: Horde 13373, 13374, 13376, 13406; Alliance 13380, 13381, 13382, 13404)

Gossip script `npc_tofu_infra_green_bomber_gossip` on Rizzy Ratchwiggle (31839) and Karen No (31648), and bomber script `npc_tofu_infra_green_bomber` on the four bombers (31406, 31838 short route; 32512, 32513 long route), replacing stock `npc_infra_green_bomber_generic`.

- Menu: up to three options, each only for a player with a quest it serves: "Give me a bomber for the Bombardment." (a Bombardment quest; short-route bomber), "Give me a bomber for the Valley of Lost Hope." (a Valley quest; long-route bomber), "Give me a bomber for both." (one of each; long-route bomber).
- With `TofuQuestTweaks.Bomber.Enable = 1`: the bombers fly the raised routes (`waypoints` paths 900000 to 900005 from the internal repo's custom SQL: Bombardment 900000 or 900002, both 900001 or 900003, Valley of Lost Hope 900004 or 900005, a straight leg to the Valley, the Valley loop, and a straight leg back), at 1.2 x `SpeedMultiplier`; the Valley route's straight legs (points 1 to 13 and 49 to the end) fly at 1.2 x `TransitSpeedMultiplier`. The bomber tracks which point it has passed from its position every 200 ms (its path is one spline that reports no waypoints) and changes speed at the loop. The three station seats show the bomber's health (maximum and current, every 200 ms), so the rider's vehicle frame shows how much damage the bomber can still take; damage that lands on a station is moved to the bomber. While no banner burns, the bomber heals 2,000 every 4 s (stock) times `RegenMultiplier`; fire damage is unchanged. With `Parachute = 1`, a rider who leaves the bomber (exit button, the bomber dying or despawning; not switching stations) gets Parachute (45472).
- `Enable = 0` (the default): stock paths, stock speed (rate 1.2), no parachute; Valley and both summon the stock long-route bomber.

The `ScriptName` switches and the paths are block 22 of the quest convenience tweaks file in `wow-tofuworld-internal` (with its revert block). Apply it only on a worldserver that has this module built in, or the NPCs offer no bomber and the bombers fly without a script.

## Pet bar for player-controlled guardians (for example That's Abominable!, Icecrown)

Scripts `TofuQuestTweaksGuardianPetBarCreature` (creature enters the world) and `TofuQuestTweaksGuardianPetBarServer` (client packets) in `src/guardian_pet_bar.cpp`.

- Stock: a quest summon that is a controllable guardian but not a real pet (SummonProperties category pet; for example the Reanimated Abomination 31692 from the Abomination Reanimation Kit, spell 59565) gets its pet bar sent before the client knows the creature, so no bar shows, and the client's pet bar request after a UI reload (`CMSG_REQUEST_PET_INFO`) gets no answer, so the bar stays empty.
- Here, with `TofuQuestTweaks.GuardianPetBar.Enable = 1`: 1 second after such a guardian enters the world, while it is still the owner's active minion and the owner has no charm and no real pet, the bar is sent again (`Player::CharmSpellInitialize`); the reload request gets the same answer. Real pets, charms, possessed units, and vehicles are untouched.
- `Enable = 0` (the default): stock behavior. No SQL ships with it.

Nerub'ar Victim written against mod-playerbots/azerothcore-wotlk 32fd347; Forsaken Banner against 03fe795; Infra-green Bombers and the guardian pet bar against 020e207.

## Relief for the Fallen (The Storm Peaks, quest 12937)

Aura script `spell_tofu_relief_for_the_fallen` on spell 59557 Telluric Poultice Periodic Heal (item Telluric Poultice, spell 55797), replacing stock `spell_q12937_relief_for_the_fallen`.

- Stock: when the heal on a Fallen Earthen Defender (30035) ends, the healer alone gets the credit; the defender stands, talks, and despawns after 5 s, and the healer gets Aid of the Earthen (55809) 5 s later.
- Here, with `TofuQuestTweaks.ReliefForTheFallen.GroupCredit = 1`: the healer and every party or raid member within group reward distance of the defender who has the quest get the credit, bots included. Raid members get it only while worldserver.conf `Quests.IgnoreRaid = 1` (the core's rule for non-raid quests in a raid). Everything else is stock.
- `GroupCredit = 0` (the default): the healer alone, as stock.

The `spell_script_names` switch is a block of the quest convenience tweaks file in `wow-tofuworld-internal` (with its revert block). Apply it only on a worldserver that has this module built in, or the heal gives no credit at all.
