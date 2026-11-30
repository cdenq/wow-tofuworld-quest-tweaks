# mod-tofu-quest-tweaks

Tofu Worldview module (AzerothCore, mod-playerbots fork) for stock quests whose rates or credit rules are hardcoded in C++ scripts. Deploy folder: `mod-tofu-quest-tweaks`. Conf: `mod_tofu_quest_tweaks.conf`.

## Nerub'ar Victim (Borean Tundra, quest 11611 Taken by the Scourge)

Script `npc_tofu_nerubar_victim` replaces stock `npc_nerubar_victim` on creature 25284.

- Stock: a killed victim frees a Warsong Peon 1 time in 4 (credit to the killer only, and only if the killer has the quest), otherwise a random warrior, mage, or shaman soldier (at most 3 per player).
- Here: when the killer, or with `GroupCredit` any group member in reward range, has 11611 in progress, `PeonChance` percent frees a peon and the rest frees a soldier. With `GroupCredit`, every group member in range who has the quest gets the peon credit. Nobody on the quest: stock roll.
- `PeonChance = 25` and `GroupCredit = 0` (the defaults) reproduce stock exactly; `Enable = 0` forces stock.

The `ScriptName` switch is a custom SQL file in `wow-tofuworld-internal` (`sql/db_world/tofu_2026_11_30_<nn>_nerubar_victim_script.sql`, with its revert). Apply it only on a worldserver that has this module built in, or the victims have no script.

Written against mod-playerbots/azerothcore-wotlk 32fd347.
