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

Nerub'ar Victim written against mod-playerbots/azerothcore-wotlk 32fd347; Forsaken Banner against 03fe795.
