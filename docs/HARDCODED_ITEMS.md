# Item IDs the engine assumes

Checked against the code on 2026-12-12 (commit `a92d153f5`, branch `architecture/multiplayer-first-repair`).

## What this list is for

Every item in `Items.xml` has a number, its `uiIndex`. The engine gives names to some of these numbers in the `ITEMDEFINE` enum in `Tactical/Item Types.h:1352-1758`. A name is only a number. `HAND_GRENADE` is 135, so code that uses `HAND_GRENADE` means "item 135", whatever item 135 is in the loaded `Items.xml`.

This list shows where the engine uses fixed item numbers, what it does with them, and what goes wrong when a mod puts a different item at one of these numbers or moves the item to a new number.

For mods:

- Keep the listed items at their numbers.
- Add new items at unused numbers.
- Do not reuse a listed number for a different item.
- Keep item numbers below 16001 (`MAXITEMS`, `Tactical/Item Types.h:1757`).

A lot of code reads item flags or classes from the XML instead, for example `ItemIsFlare()`, `HasItemFlag()` or `GetFirstItemWithFlag()`. That code follows the XML. It is not listed here unless it tries a fixed number first.

## How the list was made

- All engine source files were searched for every `ITEMDEFINE` name, with comments and string literals removed. `ext/` and `tests/` were left out.
- Item numbers without an `ITEMDEFINE` name were searched for separately: plain digits in item comparisons, default values and the item arguments of common calls (including the weapon argument of `applyHit`), and `#define` names that stand for item numbers.
- Each hit was read in place. A location has a tag when it does not run in every normal game:
  - **UB**: only in the Unfinished Business campaign. The check happens at run time, so the code is in every build.
  - **Co-op**: the co-op command and inventory authority code.
  - **Cheat**: needs cheat mode.
  - **Debug**: only in Debug builds (`JA2TESTVERSION`, set at `CMakeLists.txt:392`) or behind a debug define.
  - **Editor**: only in map editor builds (`JA2EDITOR`, set at `CMakeLists.txt:443` and `CMakeLists.txt:445`).
  - No tag: normal play.
- **[made]** means the engine puts the item into the game at that line. It creates the object on a soldier or the ground, adds it to a dealer or a shipment, or writes the number into a profile or an inventory slot. **[temp]** means it only creates a short-lived object for a calculation.
- Code that never runs is collected at the end, not in the main tables.
- Not covered: the Lua scripts in the game data folder. The switches at `Strategic/Luaglobal.h:16-26` move several quest and event handlers into Lua, and those scripts use item numbers too. They are not in this repository. The switches also mean that some C++ code runs only when a script calls it. The hospital supplies check in section 1 is one case. Its references are counted as normal play, because the game data scripts call it. XML and INI files are not covered either.

Line numbers belong to the commit named at the top. They move when the code changes.

## Summary

| Kind of reference | Items | References |
|---|---|---|
| Normal play (no tag) | 121 | 380 |
| UB only | 11 | 14 |
| Co-op code | 4 | 12 |
| Cheat (cheat keys and the soldier debug screen) | 7 | 7 |
| Debug builds only | 2 | 4 |
| Map editor only | 16 | 80 |
| Never runs, or has no effect | 58 | 72 |

One item can count in several rows. 127 named items are used in normal play, UB or co-op code. The engine itself puts 71 of them into the game (the **[made]** rows). Another 16 references in normal play use an item number that has no `ITEMDEFINE` name; see section 10.

## 1. Story, quests and NPCs

| Item | No. | Where | What the engine does, and what breaks |
|---|---|---|---|
| `HEAD_1` to `HEAD_7` | 248-254 | `Tactical/Rotting Corpses.cpp:1926, 1965-1985, 1998` [made]; `Strategic/Quests.cpp:572`; `TacticalAI/NPC.cpp:1187-1194` | Cutting the head off a corpse makes `HEAD_1`. Six profiles give their own head: 83 gives `HEAD_2`, 111 `HEAD_3`, 64 `HEAD_4`, 112 `HEAD_5`, 82 `HEAD_6`, 110 `HEAD_7`. `CheckPlayerHasHead` accepts any item numbered from `HEAD_2` to `HEAD_7`, so these six must stay next to each other. NPCs treat `HEAD_2`, `HEAD_3`, `HEAD_5`, `HEAD_6` and `HEAD_7` as one item when they are given one; `HEAD_4` is handled apart. The profile numbers are fixed in the code too. |
| `GAS_CAN` | 327 | `Strategic/Quests.cpp:88` [made]; `Tactical/Arms Dealer Init.cpp:659` [made] | When `FACT_ESTONI_REFUELLING_POSSIBLE` becomes true, and again in each `AdjustCertainDealersInventory` pass, Jake gets at least 4 to 6 of item 327. `Strategic/Quests.cpp:89` only prints the number in a debug message. |
| `ADRENALINE_BOOSTER`, `REGEN_BOOSTER` | 222, 235 | `Strategic/Strategic Event Handler.cpp:1342` | `CheckForMissingHospitalSupplies` counts these two items, plus first aid and medical kits, on tiles owned by the doctors' group. Only objects with more than 60% status count. If the count is below 18 (21 in sci-fi mode, set at `Strategic/Quests.cpp:1689-1697`), the player has stolen the hospital's supplies. The check runs only when a Lua script calls it (the binding is at `Strategic/LuaInitNPCs.cpp:10115-10117`). Its two C++ callers are in the `#else` branch of Lua switches that are defined (`Strategic/Strategic Event Handler.cpp:1211`, `Strategic/strategicmap.cpp:2836`; switches at `Strategic/Luaglobal.h:19, 24`). The Lua scripts in the game data (`StrategicEventHandler.lua`, `strategicmap.lua`) call it each morning while the hospital sector is loaded, and when the team leaves that sector. |
| `DESERTEAGLE` | 7 | `Strategic/Strategic Event Handler.cpp:448` [made]; `Tactical/Interface Dialogue.cpp:3772` [made] | Pablo's returned goods: each of two rolls has a 2 in 10 chance of a worn item 7. In `NPC_ACTION_SHOOT_ELLIOT` the shooter gets item 7 in hand and shoots Elliot in the head, so the scene needs item 7 to be a gun. |
| `GASMASK`, `STUN_GRENADE`, `SW38` | 213, 131, 5 | `Strategic/Strategic Event Handler.cpp:443, 454, 461` [made] | Pablo's returned goods (`HandleDelayedItemsArrival`): 1 in 10 a badly damaged item 213, 3 in 10 an item 131, 4 in 10 two of item 5. |
| `LETTER` | 227 | `Tactical/Merc Hiring.cpp:220` [made]; `Tactical/Interface Dialogue.cpp:2224` | At game start the first hired merc gets item 227, in every campaign except UB (`givesInitialArulcoLetter()`, `Tactical/Merc Hiring.cpp:213`, `Ja2/CampaignMercenaryPolicy.h:68-71`). `NPC_ACTION_FATIMA_GIVE_LETTER` looks for item 227 on Fatima (profile 101) and gives it to Miguel (profile 57). If Fatima does not carry it, the `AssertMsg` at `Tactical/Interface Dialogue.cpp:2226` fails and the game stops on the error screen. Assertions are on in every build (`FORCE_ASSERTS_ON`, `Ja2/builddefines.h:45`). |
| `AUTOMAG_III`, `CLIP762N_5_AP` | 56, 100 | `Laptop/BobbyRMailOrder.cpp:2515, 2523` [made] | `AddJohnsGunShipment` (run by `NPC_ACTION_ADD_JOHNS_GUN_SHIPMENT`, `Tactical/Interface Dialogue.cpp:4382`) sends two of item 56 and two boxes of ammo. The ammo is item 557 when the `v1.13` data profile is loaded (`Laptop/BobbyRMailOrder.cpp:2521`), otherwise item 100. |
| `ROCKET_RIFLE`, `AUTO_ROCKET_RIFLE` | 55, 65 | `Strategic/Quests.cpp:1283`; `Tactical/World Items.cpp:1010-1015` [made] | `FACT_ROCKET_RIFLE_EXISTS` is true while item 55 lies at `gModSettings.sRocketRifleGridNo`. When the items the Queen owns are cleared from the Queen's tile (`DeleteWorldItemsBelongingToQueenIfThere`), an item 65 found there replaces the item 55 in the Queen's profile. |
| `DEED` | 226 | `Tactical/Interface Dialogue.cpp:3137, 3142` | `NPC_ACTION_ANGEL_LEAVES_DEED`: Angel's item 226 is dropped at grid 12541 and removed from Angel's profile. |
| `SILVER`, `GOLD` | 325, 326 | `TacticalAI/NPC.cpp:1197-1198` | Given to an NPC, these count as money, like `MONEY` (section 8). The amount sets `FACT_SMALL_AMOUNT_OF_MONEY` or `FACT_LARGE_AMOUNT_OF_MONEY` and the helicopter repair facts. |
| `LEATHER_JACKET_W_KEVLAR` | 189 | `Tactical/Interface Dialogue.cpp:4956-4957`; `TacticalAI/NPC.cpp:1330, 1337` | Angel's vest sale: the yes/no box shows the name and price of item 189. Cash given to Angel is compared with that price; too little and too much get different answers. |
| `LEATHER_JACKET`, `COMPOUND18`, `JAR_QUEEN_CREATURE_BLOOD` | 188, 216, 217 | `Tactical/Soldier Create.cpp:875` [made]; `Tactical/Interface Panels.cpp:3476-3477` | Nails (profile 34) always gets item 188 in the vest slot when the profile items are not copied over. Nails refuses to take the vest off; the player may only drop a leather jacket (`ItemIsLeatherJacket`), item 216 or item 217 on that slot (`HandleNailsVestFetish`). |
| `MINI_GRENADE`, `HAND_GRENADE`, `MUSTARD_GRENADE`, `ROCKET_LAUNCHER` | 134, 135, 133, 51 | `Tactical/Soldier Profile.cpp:1231-1258` [made]; `Tactical/Soldier Profile.cpp:1365-1392` [made] | When a terrorist or an assassin dies (`Tactical/Overhead.cpp:3778, 3797`), the remaining ones get better gear, by remaining difficulty: item 134, then 135, then 133, then 51, and at the top an extra 135. Each step removes the previous item from their profiles. |
| `HAND_GRENADE` | 135 | `Tactical/Interface Dialogue.cpp:6047` (UB) | When Raul blows up, the blast is an explosion of item 135. |
| `CHALICE` | 229 | `Strategic/Map Screen Interface.cpp:6849`; `Strategic/strategicmap.cpp:2689`; `Tactical/opplist.cpp:2066`; `Tactical/Tactical Save.cpp:1217` | The museum chalice. A merc in museum rooms 22-41 cannot leave on the map while anyone on the team carries item 229 (error 34). Entering a sector while a merc carries it sets `FACT_CHALICE_STOLEN`. Eldin raises the museum alarm on seeing someone carrying it (the `case ELDIN:` at `Tactical/opplist.cpp:2056`). `HandleAllReachAbleItemsInTheSector` never marks it reachable. |
| `REMOTETRIGGER` | 263 | `Tactical/Handle Items.cpp:6034` | Using item 263 in sector O3, room 4, opens the statue (`ChangeO3SectorStatue`). |
| `WIRECUTTERS` | 243 | `Tactical/Ja25_Tactical.cpp:991` (UB) | At the tunnel gate, the "cannot open it" quote is skipped when a merc in the sector carries item 243. |
| `ALCOHOL`, `WINE`, `BEER` | 245, 255, 256 | `TacticalAI/NPC.cpp:1218-1220`; `Strategic/Hourly Update.cpp:440, 444, 446`; `Strategic/Facilities.cpp:1821` [temp] | NPCs treat items 255 and 256 as item 245 when given one. When a facility's "drunk" risk has no drug item list, item 245 is the drink in two places. One is the hourly relapse check, which runs for Larry and for any merc with the drug-use background (`Strategic/Hourly Update.cpp:384`) and uses item 245's price and drug type. The other is the facility risk itself, which applies a portion of item 245. Bartenders keep a stock of all three (section 2). |

## 2. Dealers and shops

| Item | No. | Where | What the engine does, and what breaks |
|---|---|---|---|
| `FIRSTAIDKIT`, `MEDICKIT` | 201, 202 | `Tactical/Arms Dealer Init.cpp:495` (UB); `Tactical/Arms Dealer Init.cpp:702-703` (UB) | Betty: when the shop's stock is filled at once, it gets 1.5 times its normal maximum of these two. Betty sells none of them until `QUEST_GET_RID_BLOODCATS_AT_BETTYS` is done. |
| `COMPOUND18`, `CERAMIC_PLATES`, `LAME_BOY` | 216, 183, 315 | `Tactical/Arms Dealer Init.cpp:704-706` (UB) | Betty sells none of these either until the same quest is done. |
| `PORNOS` | 257 | `Tactical/Arms Dealer Init.cpp:710` (UB) [made]; `Tactical/ShopKeeper Interface.cpp:4133` (UB) | Betty always has at least one. Buying item 257 from Betty plays Betty's porno quote (the dealer check is at `Tactical/ShopKeeper Interface.cpp:4118-4119`). |
| `VIDEO_CAMERA` | 258 | `Tactical/Arms Dealer Init.cpp:665` [made]; `Tactical/ShopKeeper Interface.cpp:4164` | Franz always has one until the player buys item 258; the purchase sets Franz's "sold the camera" flag. |
| `GAS_CAN` | 327 | see section 1 | Jake's fuel stock. |
| `JAR` | 220 | `Tactical/Arms Dealer Init.cpp:654` [made] | Sam always has at least one empty jar. |
| `BEER`, `WINE`, `ALCOHOL` | 256, 255, 245 | `Tactical/Arms Dealer Init.cpp:2221-2223` [made] | `GuaranteeMinimumAlcohol`, called for seven bartenders at `Tactical/Arms Dealer Init.cpp:645-651`, keeps at least a third of each bartender's maximum of all three. |
| `JAR_CREATURE_BLOOD`, `JAR_ELIXIR` | 221, 218 | `Tactical/Arms Dealer Init.cpp:581, 593, 595` [made]; `Tactical/Arms Dealer Init.cpp:369` | Gabby turns every item 221 in the shop's stock into item 218. Simulated customers buy at most 3 new elixirs at a time, so the ones made from the player's blood stay for sale. |

## 3. Creatures, bloodcats and corpses

`AssignCreatureInventory` (`Tactical/Inventory Choosing.cpp:3040`) gives each creature its built-in weapons. All creatures except bloodcats also get three pieces of hide armour (helmet, vest and leg slots). Larvae get nothing (`Tactical/Inventory Choosing.cpp:3089-3091`). All of these are **[made]**. If one of these numbers holds another item, that creature fights with it or wears it.

| Item | No. | Where | What the engine does, and what breaks |
|---|---|---|---|
| `CREATURE_OLD_FEMALE_CLAWS`, `CREATURE_OLD_FEMALE_HIDE` | 46, 193 | `Tactical/Inventory Choosing.cpp:3051-3054` [made] | Adult female creature. |
| `CREATURE_OLD_MALE_CLAWS`, `CREATURE_OLD_MALE_SPIT`, `CREATURE_OLD_MALE_HIDE` | 44, 59, 186 | `Tactical/Inventory Choosing.cpp:3058-3062` [made] | Adult male creature. |
| `CREATURE_YOUNG_FEMALE_CLAWS`, `CREATURE_YOUNG_FEMALE_HIDE` | 45, 192 | `Tactical/Inventory Choosing.cpp:3067-3070` [made] | Young female creature. |
| `CREATURE_YOUNG_MALE_CLAWS`, `CREATURE_YOUNG_MALE_SPIT`, `CREATURE_YOUNG_MALE_HIDE` | 43, 58, 185 | `Tactical/Inventory Choosing.cpp:3074-3078` [made] | Young male creature. |
| `CREATURE_INFANT_SPIT`, `CREATURE_INFANT_HIDE` | 57, 184 | `Tactical/Inventory Choosing.cpp:3083-3086` [made] | Infant creature. |
| `CREATURE_QUEEN_SPIT`, `CREATURE_QUEEN_TENTACLES`, `CREATURE_QUEEN_HIDE` | 48, 47, 187 | `Tactical/Inventory Choosing.cpp:3093-3097` [made] | Creature queen. |
| `BLOODCAT_CLAW_ATTACK`, `BLOODCAT_BITE` | 52, 53 | `Tactical/Inventory Choosing.cpp:3102-3103` [made]; `TacticalAI/CreatureDecideAction.cpp:1229, 1233`; `Tactical/TacticalActorCombatActions.cpp:575` | Bloodcat attacks. The AI picks item 52 two times in three, else item 53. With item 52 in hand the bloodcat plays the swipe animation, otherwise the bite. |
| `BLOODCAT_CLAWS`, `BLOODCAT_TEETH`, `BLOODCAT_PELT` | 230, 231, 232 | `Tactical/Inventory Choosing.cpp:3116, 3121, 3133` [made] | Bloodcat loot, each with a 30% chance. |
| `CREATURE_PART_CLAWS`, `CREATURE_PART_FLESH`, `CREATURE_PART_ORGAN` | 260, 261, 262 | `Tactical/Inventory Choosing.cpp:3116, 3121, 3133` [made] | The same loot slots for the other creatures: 30% for adults, 15% for young ones, 5% for infants, none for larvae and the queen. Males are more likely to drop the organ. |
| `CREATURE_QUEEN_TENTACLES` | 47 | `Tactical/Weapons.cpp:9142, 9452, 9460`; `Tactical/Weapons.cpp:11020, 11046`; `TacticalAI/Attacks.cpp:2021` | Hit chance rules for the tentacles: they can miss a target that is down, they almost never hit larvae or infants, and they have their own rule for low targets. The queen's swipe uses item 47's range and is dealt as item 47 damage. The AI uses the same range. Water snakes also bite as item 47 (section 10). |
| `CREATURE_YOUNG_MALE_SPIT`, `CREATURE_INFANT_SPIT`, `CREATURE_OLD_MALE_SPIT`, `CREATURE_QUEEN_SPIT` | 58, 57, 59, 48 | `Tactical/Weapons.cpp:5351-5361`; `TacticalAI/Attacks.cpp:2294-2301` | A spit that misses leaves gas: 58 and 57 leave `VERY_SMALL_CREATURE_GAS` (270), 59 leaves `SMALL_CREATURE_GAS` (158), 48 leaves `LARGE_CREATURE_GAS` (159). The AI estimates spit damage from the explosive stats of the same three gas items. |
| `BLOODCAT_PELT` | 232 | `Tactical/Items.cpp:9093` | Item 232 takes double damage. |
| `JAR`, `JAR_CREATURE_BLOOD`, `JAR_QUEEN_CREATURE_BLOOD`, `JAR_HUMAN_BLOOD` | 220, 221, 217, 239 | `Tactical/Rotting Corpses.cpp:2553, 2561, 2565, 2569` [made] | Taking blood from a corpse needs an empty item 220. It gives item 221 from a creature, 217 from the queen and 239 from a human. |
| `JAR_QUEEN_CREATURE_BLOOD` | 217 | `Tactical/Rotting Corpses.cpp:1093` [made] | A dead queen drops 3 to 6 of item 217, fewer on higher difficulty. |
| `JAR`, `JAR_CREATURE_BLOOD`, `JAR_HUMAN_BLOOD`, `JAR_ELIXIR` | 220, 221, 239, 218 | `Tactical/Items.cpp:9193-9196, 9372-9375` | These four count as glass and can break when damaged or when the carrier falls. |

Some corpse items use plain numbers with a flag fallback (bloodcat skin and pelt, meat). They are in section 10.

## 4. Explosives, traps and explosions

| Item | No. | Where | What the engine does, and what breaks |
|---|---|---|---|
| `HAND_GRENADE` | 135 | `Tactical/Keys.cpp:678`; `Tactical/Air Raid.cpp:1025`; `TileEngine/physics.cpp:2307` [temp] | An explosive door trap goes off as item 135. Air raid bombs are item 135 or `RDX` (136) at random. Throw-force estimates use a temporary item 135 for bouncing explosives. More uses in section 1. |
| `MORTAR_SHELL` | 140 | `TileEngine/physics.cpp:2304` [temp] | Throw-force estimates use a temporary item 140 for explosives that go off on impact. |
| `RDX` | 136 | `Tactical/Air Raid.cpp:1029`; `TileEngine/Explosion Control.cpp:1520` | Air raid bomb (see above). When a blast damages a multi-tile structure, matching structure parts next to it get a follow-up explosion of item 136. |
| `MINI_GRENADE` | 134 | `Tactical/Handle Items.cpp:6818`; `Tactical/Weapons.cpp:2833, 3675` | A booby-trapped item explodes as item 134 when the trap goes off. Firing a rocket launcher hits a standing or crouching soldier on the tile behind the shooter with item 134 damage (back-blast). |
| `C1` | 139 | `Tactical/Weapons.cpp:2587, 3549, 3553, 5423, 5604`; `TacticalAI/Attacks.cpp:982, 2341` | Single-shot rocket launchers explode as their `usBuddyItem` when it is an explosive, else as item 139. This covers a launcher that fails in the shooter's hands, a hit on a soldier and a hit on a structure. In `UseGun` both branches use item 139 (`Tactical/Weapons.cpp:3547-3553`). The AI judges these launchers by item 139's blast radius, and always by item 139 when it estimates damage. |
| `STRUCTURE_EXPLOSION` | 155 | `TileEngine/Explosion Control.cpp:1344`; `Tactical/TacticalActorDamageResolution.cpp:505` | A destroyed explosive structure sets off item 155. Damage from item 155 is reported as a structure explosion and starts the matching enemy taunt. |
| `STRUCTURE_IGNITE` | 153 | `TileEngine/structure.cpp:1911` | Gunfire or a vehicle that breaks into an explosive structure has a 1 in 2 chance to destroy it with an explosion of item 153. |
| `GREAT_BIG_EXPLOSION` | 156 | `Tactical/Vehicles.cpp:2260` | A vehicle destroyed by a critical hit explodes as item 156. |
| `TANK_SHELL` | 152 | `Tactical/Weapons.cpp:5455, 5648` | A cannon hit on a soldier or a structure explodes as item 152. |
| `SMOKE_GRENADE` | 151 | `TileEngine/Explosion Control.cpp:408`; `TacticalAI/DecideAction.cpp:9367-9369` | With `bAddSmokeAfterExplosion` on, strong normal explosions leave smoke: item 151 if it is a smoke hand grenade, else the first one found (`GetHandGrenadeOfType`, `Tactical/Items.cpp:13060`). An armed vehicle under fire that took a large hit sets off its item 151 on itself. |
| `TRIP_FLARE`, `TRIP_KLAXON` | 143, 144 | `Tactical/Items.cpp:8542`; `Tactical/World Items.cpp:906`; `TileEngine/Explosion Control.cpp:4054, 4060`; `TileEngine/Explosion Control.cpp:6062, 6067` | These two arm as pressure traps, like mines. Hidden trapped ones in a map are armed on load and marked as known to the enemy. When one goes off as a trap, item 144 sounds an alarm and calls nearby enemies, and item 143 (or any item with the flare flag) makes light. Attached to a bomb that goes off, they make no explosion. Item 144 sounds the alarm and makes a noise, but does not call enemies (that call is commented out at `TileEngine/Explosion Control.cpp:6065`). Only item 143 makes light there, not other flares. That light reads its radius from `Explosive[143]`, with the item number used as the explosive table index, instead of item 143's own entry (`TileEngine/Explosion Control.cpp:6069`). |
| `BREAK_LIGHT` | 146 | `Tactical/TacticalActorAnimationTransitions.cpp:472` | Throwing item 146 plays the break-light sound instead of the grenade sound. |
| `GAS_EXPLOSION`, `MOLOTOV_EXPLOSION`, `FRAG_EXPLOSION` | 1703, 979, 1704 | `TileEngine/Explosion Control.cpp:6081, 6086, 6091` | With `bAllowSpecialExplosiveAttachments` on, a bomb with a binder and a detonator-type explosive sets off item 1703 for an attached gas can, 979 for an attached item with alcohol and 1704 for attached marbles. These numbers are above the base range, so the explosion items must sit at exactly these numbers. |
| `ELASTIC`, `DUCT_TAPE` | 323, 304 | `TileEngine/Explosion Control.cpp:6165` | Only items 323 and 304 count as a binder for attached explosives (`FindBinderAttachment`). |
| `REMOTEBOMBTRIGGER`, `DETONATOR` | 242, 223 | `Tactical/Handle Items.cpp:7035, 7040` [made] | Disarming a buried switch gives item 242. Disarming another buried action item that is not a bomb gives item 223. |
| `REMDETONATOR`, `DETONATOR` | 224, 223 | `Tactical/Handle Items.cpp:7085, 7090` [made] | Only on a networked client (`is_networked && is_client`, `Tactical/Handle Items.cpp:7072`): a disarmed bomb comes back with item 224 attached if it was remote, else item 223. |

## 5. Vehicles, enemy gear and stand-in weapons

| Item | No. | Where | What the engine does, and what breaks |
|---|---|---|---|
| `TANK_CANNON`, `TANK_SHELL`, `MINIMI`, `SMOKE_GRENADE` | 60, 152, 34, 151 | `Tactical/Inventory Choosing.cpp:3302, 3306, 3311, 3316` [made]; `Tactical/Inventory Choosing.cpp:3323, 3329` [made] | `EquipArmouredVehicle`: a tank gets item 60 in hand plus items 152, 34 and 151. Jeeps and enemy robots get item 34 in hand. All of it is undroppable. |
| `SPECTRA_VEST`, `SPECTRA_HELMET`, `SPECTRA_LEGGINGS` | 167, 180, 173 | `Tactical/Inventory Choosing.cpp:3334, 3336, 3338` [made] | The same vehicles wear items 167, 180 and 173 as undroppable armour. |
| `GLOCK_17` | 1 | `Tactical/Inventory Choosing.cpp:915, 3281` [made] | Fallback gun for enemies: used when the chosen gun is still a random item, and when no standard army gun is found. Either way the gun is then created in the soldier's hand (`Tactical/Inventory Choosing.cpp:951`). Item 1 is also the weapon in some scripted and cheat hits (sections 10 and 11). |
| `SW38` | 5 | `Tactical/Inventory Choosing.cpp:147` | `InitArmyGunTypes` marks the whole gun class of item 5 as already dropped, so the army never drops guns of that class on its own. |
| `HK21E` | 36 | `Tactical/Air Raid.cpp:158-159` [made] | The stand-in soldier used for air raid strafing carries item 36. |
| `MINIMI` | 34 | `Tactical/LOS.cpp:6987` [temp] | `ChanceToGetThrough` borrows a temporary item 34 (made at `Tactical/LOS.cpp:6991`) when the shooter holds no usable gun, so line-of-fire chances follow item 34's ballistics. |
| `UNDER_GLAUNCHER` | 50 | `Tactical/Points.cpp:2367` [temp]; `Tactical/Weapons.cpp:5100` | AP cost for a grenade launcher falls back to a temporary item 50 when no launcher is found. A grenade fired from a gun's attached launcher plays item 50's weapon sound. |

## 6. Armour

| Item | No. | Where | What the engine does, and what breaks |
|---|---|---|---|
| `SPECTRA_HELMET_18`, `SPECTRA_VEST_18`, `CERAMIC_PLATES`, `SPECTRA_LEGGINGS_18` | 181, 168, 183, 174 | `Tactical/Weapons.cpp:944, 954, 965, 975, 986, 996, 1009, 1019`; `Tactical/Weapons.cpp:1071, 1082, 1093, 1106`; `Laptop/BobbyRGuns.cpp:2238-2250, 4389-4401`; `Tactical/Interface Items.cpp:12915-12927` | These are the 100% reference for armour. `ArmourPercent` and `ArmourVersusExplosivesPercent` scale worn armour against item 181 (helmet, 15%), items 168 plus 183 (vest, 65%) and item 174 (legs, 25%). The first gives the armour number in the merc panel, the map screen and tooltips, and feeds the AI's threat values (`Tactical/Interface Panels.cpp:2937`, `Strategic/mapscreen.cpp:9760`, `Tactical/SoldierTooltips.cpp:478`, `TacticalAI/AIUtils.cpp:2737, 3452`). The second reduces explosion damage and the AI's estimate of it (`TileEngine/Explosion Control.cpp:1648`, `TacticalAI/Attacks.cpp:2413`). Bobby Ray's pages and the item help text use the same scale. If these items change, every armour percentage changes. Zero values in these items can divide by zero (see below the table). |
| `SPECTRA_VEST`, `SPECTRA_VEST_18`, `SPECTRA_HELMET_18`, `SPECTRA_LEGGINGS_18` | 167, 168, 181, 174 | `Ja2/SaveLoadGame.cpp:6532-6545` [made] | Loading a save of version 87 or older: if the robot's vest is item 167, the robot gets items 168, 181 and 174. |
| `SPECTRA_HELMET_18`, `SPECTRA_VEST_18`, `SPECTRA_LEGGINGS_18` | 181, 168, 174 | `Tactical/World Items.cpp:1018-1025` [made] | When the items the Queen owns are cleared from the Queen's tile, any of these items found there goes into the Queen's profile. See `ROCKET_RIFLE` in section 1. |

Zero values in the four reference items can divide by zero:

- `ArmourPercent` checks its divisor and then falls back to dividing by protection alone (`Tactical/Weapons.cpp:947, 968, 989, 1012`). It divides by zero only when item 181 or item 174 has zero protection, or when items 168 and 183 both do.
- `ArmourVersusExplosivesPercent` has no check (`Tactical/Weapons.cpp:1071, 1082, 1093, 1106`). Zero protection or zero coverage on item 181 or item 174 is enough. For the vest, items 168 and 183 must both have zero protection or zero coverage.
- The Bobby Ray and item help copies divide by protection alone. They divide by zero when item 181 or item 174 has zero protection, when items 168 and 183 both do, and, for plates, when item 183 does (`Laptop/BobbyRGuns.cpp:2250, 4401`, `Tactical/Interface Items.cpp:12927`).

## 7. Keys

| Item | No. | Where | What the engine does, and what breaks |
|---|---|---|---|
| `KEY_1` to `KEY_10` | 271-280 | `Tactical/Keys.cpp:62-71` | Default entries of `KeyTable`. When `Items/Keys.xml` exists, its `usItem` values replace them (`Tactical/Overhead.cpp:539-546`, `Tactical/XML_Keys.cpp:122`). Without that file these numbers are used. |
| `KEY_1`, `KEY_8`, `KEY_32` | 271, 278, 302 | `Tactical/Soldier Create.cpp:4428, 4433, 4438`; `Tactical/Soldier Create.cpp:4413` (UB) | A key item in an NPC profile becomes the key with a fixed key ID: 19 for Brewster, 11 for Skipper, 32 for Doreen and, in UB, 32 for Morris. The profile item must lie in 271-278 (271-302 for Morris). Other profiles get no key at all. `CreateKeyObject` then takes the key's item from `KeyTable` through `LockTable` (`Tactical/Items.cpp:7825`). Daryl's key is made the same way, with the fixed key ID 38 and no profile item, when the player answers yes to the marriage prompt (`Tactical/Interface Dialogue.cpp:5296`). |
| `KEY_1` | 271 | `Tactical/Interface Items.cpp:10443` | The key ring popup puts item 271 in a temporary object. It is used only when the first key's status bar is drawn, and that bar checks the item's class (`DrawItemUIBarEx`, `Tactical/Interface Utils.cpp:378, 392`). Each key is then drawn with its own item from `KeyTable` (`Tactical/Interface Items.cpp:10477`). The popup's size comes from its box graphic (`Tactical/Interface Items.cpp:10447-10450`), not from item 271. |

## 8. Map markers and money

These four are used all over the engine. Moving any of them breaks maps, saves and the item handling around them.

| Item | No. | Where | What the engine does, and what breaks |
|---|---|---|---|
| `ACTION_ITEM` | 234 | `Strategic/Map Screen Interface Map Inventory.cpp:3715, 4179`; `Tactical/Handle Items.cpp:3846, 3957, 4434, 4753, 7037, 7048`; `Tactical/Item Types.cpp:1353, 1494, 1582, 1790`; `Tactical/Items.cpp:8520, 8538, 8542, 9153, 9266`; `Tactical/World Items.cpp:896`; `TileEngine/Explosion Control.cpp:3869, 4050, 4220, 4660, 4784, 5004`; `TileEngine/overhead map.cpp:1777`; `TileEngine/pits.cpp:186, 201`; Co-op: `Tactical/Handle Items.cpp:3479`, `Tactical/Simulation Commands.cpp:843, 1372` | The hidden trigger placed by map makers: pits, alarms, door actions and bombs. It is never made visible or moved, it is left out of the map inventory and, unless it is a bomb, out of the overhead map's item hints, it arms as a pressure or remote trigger, and its bomb settings get special save and load handling. The co-op commands refuse to move it. |
| `OWNERSHIP` | 240 | `Strategic/Map Screen Interface Map Inventory.cpp:4179`; `Strategic/Strategic Event Handler.cpp:1326`; `Tactical/Handle Items.cpp:3846, 4262, 4442, 7803`; `Tactical/Item Types.cpp:1366, 1861`; `Tactical/Tactical Save.cpp:1213`; `Tactical/World Items.cpp:834, 950, 994`; `TileEngine/Interactive Tiles.cpp:273`; Co-op: `Ja2/CoopInventoryAuthority.cpp:100`, `Tactical/Handle Items.cpp:3479`, `Tactical/Simulation Commands.cpp:843, 1373, 1391` | A hidden marker that says who owns the items on its tile. It drives theft reactions, the hospital supplies check (which runs only through Lua, see section 1), and clearing the Queen's and the terrorists' gear. It always loads from the map, stays hidden and keeps its owner in saves. The co-op code uses it to keep the stock theft reaction. |
| `SWITCH` | 233 | `Strategic/Map Screen Interface Map Inventory.cpp:3714, 4179`; `Tactical/Handle Items.cpp:2977, 3126, 3935, 7032`; `Tactical/Items.cpp:8546`; `Tactical/World Items.cpp:513`; `TileEngine/Explosion Control.cpp:4997, 5085`; UB: `Tactical/Ja25_Tactical.cpp:2019`; Co-op: `Tactical/Handle Items.cpp:3479`, `Tactical/Simulation Commands.cpp:843, 1372` | A trigger that sets off bombs by frequency, including the panic triggers found at map load. Picking it up asks to activate it. It is left out of the map inventory. In UB, the switch in Morris's area is found by this number. |
| `MONEY` | 219 | `Strategic/Strategic Event Handler.cpp:576, 629`; `Strategic/mapscreen.cpp:5922`; `Tactical/Handle Items.cpp:5881, 10603`; `Tactical/Interface Items.cpp:5173, 5272, 5449, 6047, 7038, 7989, 8578, 8683, 10666, 10715, 12308, 12325, 12495`; `Tactical/Items.cpp:6504, 6515, 8431, 8499, 8906, 8930, 9021`; `Tactical/ShopKeeper Interface.cpp:5525`; `TacticalAI/NPC.cpp:1196, 1248, 1328, 1354, 1437, 1443, 1452, 1498, 1508` | The money item. Splitting and taking money, the item description box, paying NPCs (Darren, Angel, Madame, Joe, Kingpin, Skyrider and others), money given to a profile, the Kingpin's missing-money check and `CreateMoney` [made] all compare with item 219. |

## 9. Other single uses

| Item | No. | Where | What the engine does, and what breaks |
|---|---|---|---|
| `JAR_ELIXIR` | 218 | `Tactical/Items.cpp:10055`; `Tactical/Interface Items.cpp:2861`; `Tactical/TacticalActorConsumables.cpp:156`; `Tactical/Items.cpp:3159`; Co-op: `Tactical/Simulation Commands.cpp:2457` | `ApplyElixir` works only for item 218. It can be used on a merc like food or a camo kit, it has its own AP cost, and its weight follows its status with dynamic ammo weight on. See also sections 2 and 3. |
| `JAR_ELIXIR`, `CROWBAR` | 218, 64 | `Tactical/Map Information.cpp:214-216` [made] | Maps saved before map version 18 have every item 218 turned into item 64 on load. |
| `SUNGOGGLES` | 212 | `TileEngine/Explosion Control.cpp:5498` | Item 212 in a head slot protects against a flashbang's blinding. |
| `EXTENDEDEAR` | 210 | `Tactical/Items.cpp:14608, 14613` | Item 210 in a head slot, or any electronic item with a hearing bonus, counts as an extended ear. That extends the squad leader radius (`Tactical/TacticalActorSkills.cpp:198-202`). |
| `XRAY_DEVICE` | 324 | `Tactical/Turn Based Input.cpp:9411` | The quick-item keys can ask for an item type instead of a number. The X-ray type matches item 324 only. |
| `THROWING_KNIFE` | 38 | `Tactical/Soldier Ani.cpp:2871` | A thrown knife without its own weapon sound plays item 38's sound. |
| `MONEY_FOR_PLAYERS_ACCOUNT` | 268 | `Tactical/Interface Items.cpp:6049` | When money is taken from the player's account, the description box shows the name and text of item 268. |
| `DEFAULT_THIGH`, `DEFAULT_VEST`, `DEFAULT_CPACK`, `DEFAULT_BPACK` | 428, 434, 442, 448 | `Tactical/Item Types.h:1812-1821` | The `icDefault` table: in the new inventory system, a merc without a rig, vest or pack still has pockets, laid out by these four LBE items. Used at `Tactical/Items.cpp:1519-1523, 6567, 6673`, `Tactical/Interface Items.cpp:1819, 2621, 14901`, `Tactical/Soldier Create.cpp:644`, `Laptop/IMP Confirm.cpp:1283` and `Tactical/Simulation Commands.cpp:948-954`. If these numbers are not LBE items, the pocket layout is read from the wrong data. |

## 10. Item numbers without an `ITEMDEFINE` name

These places use an item number that has no `ITEMDEFINE` name: a plain number, a local constant, a `#define`, or a name from another list. Some try the number first and then search the XML for an item with the right flag; for those, a mod only needs the flag. The ones without a fallback need the item at that exact number.

| No. | Where | What it is | Fallback |
|---|---|---|---|
| 136 | `Tactical/TacticalActorCombatActions.cpp:301` | With `ZOMBIE_EXPLODING_CIVS` on (`Ja2/GameSettings.cpp:1964`), a zombie whose body has no punch animation blows itself up as item 136 (`RDX` in the base list). The number is a local constant, `zombieExplosionItem`. | None. |
| 1740 | `Tactical/Handle Items.cpp:10533` | Soda machine drink. | First item with the `SODA` flag (`Tactical/Handle Items.cpp:10541`). |
| 1757 | `Tactical/TacticalActorInteractions.cpp:1273` | Blood bag from a blood donation. | First item with the `BLOOD_BAG` flag; prints an error if there is none (`Tactical/TacticalActorInteractions.cpp:1274-1288`). |
| 1700, 140 | `Tactical/TacticalActorRadio.cpp:332-333` | Signal shell and HE shell for radio artillery strikes. | First item with the `SIGNAL_SHELL` flag; for the HE shell, a normal shell that fits the same launcher. |
| 1727 | `TileEngine/Explosion Control.cpp:6463` | Explosion shown when a roof collapses. | First item with the `ROOF_COLLAPSE_ITEM` flag; none means no explosion. |
| 232 | `Tactical/Rotting Corpses.cpp:1927` | Bloodcat skin from cutting the head off a bloodcat corpse. | First item with the `SKIN_BLOODCAT` flag (`Tactical/Rotting Corpses.cpp:1992`). |
| 1566, 1565 | `Tactical/Rotting Corpses.cpp:2060-2061` | Bloodcat meat and cow meat from gutting a corpse. | First item with the `MEAT_BLOODCAT` or `MEAT_COW` flag. |
| 232 | `Tactical/Rotting Corpses.cpp:2121` | Pelt from stripping a bloodcat corpse. | First item with the `SKIN_BLOODCAT` flag. If there is none, item 232 is created anyway (`Tactical/Rotting Corpses.cpp:2134`). |
| 557 | `Laptop/BobbyRMailOrder.cpp:2521` | Ammo in John's gun shipment when the `v1.13` data profile is loaded. | None. |
| 47 | `TileEngine/environment.cpp:1160` | Water snake bite. With `ALLOW_SNAKES` on (the default, `Ja2/GameSettings.cpp:1949`), a soldier standing in water can be bitten for 10 to 20 damage, dealt as a hit with item 47 (`CREATURE_QUEEN_TENTACLES` in the base list). `applyHit` picks the damage type from the item's class (`Tactical/TacticalActorDamageResolution.cpp:230`), so another item at 47 changes what kind of damage the bite does. | None. |
| 2 | `Tactical/Soldier Ani.cpp:3260` | Animation event 761, used by the creatures' eating animation, deals 25 damage to the soldier being eaten. The code passes the damage reason `TAKE_DAMAGE_BLADE` (2, `Tactical/TacticalActorDamageResolution.h:11`) where the weapon item belongs, so the hit is dealt as item 2 (`GLOCK_18` in the base list), and its damage type follows item 2's class. | None. |
| 1 | `Tactical/Interface Dialogue.cpp:2797` | `NPC_ACTION_MARTHA_DIES`: Martha is killed by a 100-damage hit with item 1 and no attacker. Such a hit counts as gunfire only while item 1 is a gun or a throwing knife (`Tactical/TacticalActorDamageResolution.cpp:254`). | None. |
| 1001, 1000 | `TacticalAI/NPC.cpp:1182, 1240` | Stand-ins in NPC quote matching, named `ANY_RIFLE` (1001) and `ACCEPT_ANY_ITEM` (1000) at `TacticalAI/NPC.h:35-36`. Any rifle or machine gun given to an NPC is treated as item 1001, and a quote that requires item 1000 accepts any item. The 1.13 data has real items at both numbers (1000 is the PSO-3 Scope, 1001 the 5.56mm C-Mag Adapter). So giving item 1001 to an NPC counts as giving a rifle, and no quote can ask for item 1000 itself. | None. |

Two Lua functions also hit with item 1: `DeadSoldier` and `DeadMercPtrs` (`Strategic/LuaInitNPCs.cpp:7168, 8682`). No script in the installed game data calls them, so they are not counted above.

## 11. Cheat, debug and editor references

These do not run in a normal game. They still break the matching tool if the numbers change.

| Item or number | Where | Tag | What it does |
|---|---|---|---|
| `FLAMETHROWER` (63) | `Tactical/Turn Based Input.cpp:4589-4590` [made] | Cheat | Puts item 63 in the selected merc's hand. |
| `G41` (21) | `Tactical/Turn Based Input.cpp:4720` [made] | Cheat | Recruits Maria and gives Maria item 21. |
| `CREATURE_YOUNG_MALE_SPIT` (58) | `Tactical/Turn Based Input.cpp:5256` [made] | Cheat | Turning a merc into a creature puts item 58 in hand. |
| `SILENCER`, `SNIPERSCOPE`, `BIPOD`, `LASERSCOPE` (207, 208, 209, 241) | `Tactical/opplist.cpp:4535-4544` | Cheat | Short attachment names on the soldier debug screen. |
| 1580, 257, 1006, 1026, 1183 | `Tactical/Turn Based Input.cpp:3815` | Cheat | The Ctrl+Alt+I (capital I) cheat drops one of every item. It skips item 1580 and items that weigh nothing, except 257, 1006, 1026 and 1183. |
| 1623 | `Tactical/Turn Based Input.cpp:1636` | Cheat | Default number in the create-item prompt. |
| 1 | `Tactical/Handle UI.cpp:1599` | Cheat | The Ctrl+H test hit (`UIHandleTestHit`) hits the soldier under the cursor with item 1. |
| 1 | `Tactical/Turn Based Input.cpp:5465` | Cheat | The Alt+O cheat (`ObliterateSector`) gives every non-neutral soldier who is not on the player's side a 400-damage hit with item 1. |
| `GUN_BARREL_EXTENDER` (310) | `Strategic/mapscreen.cpp:7404` | Debug | A map screen debug key (with Ctrl) turns the selected merc's item in hand into item 310. |
| `ROCKET_LAUNCHER` (51) | `Laptop/BobbyR.cpp:628, 789, 844` | Debug | Bobby Ray stock debug output (`BR_INVENTORY_TURNOVER_DEBUG`, defined only in Debug builds at `Laptop/BobbyR.cpp:27-29`). |
| `ACTION_ITEM`, `SWITCH`, `OWNERSHIP`, `MONEY`, `GOLD`, `SILVER`, `MINE`, `ROCKET_LAUNCHER`, `DETONATOR`, `CERAMIC_PLATES`, `SILENCER`, `SNIPERSCOPE`, `LASERSCOPE`, `BIPOD`, `DUCKBILL`, `UNDER_GLAUNCHER` | `Editor/EditorItems.cpp`, `Editor/Item Statistics.cpp`, `Editor/Editor Taskbar Utils.cpp`, `Editor/Sector Summary.cpp` | Editor | Placing and editing triggers, owners, money, mines and bombs, and the attachment and armour toggles in the item stats panel. 80 references to these 16 items. `MINE` and `DUCKBILL` are used nowhere else. |
| 1632 | `Editor/editscreen.cpp:242` | Editor | Default item for creating items from the keyboard. |

## 12. Index ranges

- `FIRST_WEAPON` 1, `FIRST_AMMO` 71, `FIRST_EXPLOSIVE` 131, `FIRST_ARMOUR` 161, `FIRST_MISC` 201 and `FIRST_KEY` 271 (`Tactical/Item Types.h:1340-1345`) only shape the enum. The only live use is the cheat loop at `Tactical/Turn Based Input.cpp:3813`.
- `OLD_MAXITEMS` is 351 in editor builds and `MAXITEMS` otherwise (`Tactical/Item Types.h:1346-1350`). When the editor saves a map in the old vanilla format, items from 351 up are left out or made undroppable (`Tactical/World Items.cpp:774, 786`, `Tactical/Item Types.cpp:1281, 1375`).
- `HEAD_2` to `HEAD_7` are read as a range (section 1).
- `KEY_1` to `KEY_8` and `KEY_1` to `KEY_32` are read as ranges (section 7).
- `VERY_SMALL_CREATURE_GAS` (270), `SMALL_SMOKE` (1702, not used anywhere), `MOLOTOV_EXPLOSION` (979), `GAS_EXPLOSION` (1703) and `FRAG_EXPLOSION` (1704) have fixed values outside the base order (`Tactical/Item Types.h:1536-1540`).

## 13. Already configurable

These look like fixed numbers but can be changed without code changes:

- Unfinished Business items: `UB_Options.ini`, section `[Unfinished Business Items]`, read at `Ja2/ub_config.cpp:650-671`. The values are copied into the item globals at `Tactical/Ja25_Tactical.cpp:359-380`. The keys are `TEX_MOVIE_ATTACK_CLYDESDALES` (1356), `TEX_MOVIE_WILD_EAST` (1357), `TEX_MOVIE_HAVE_HONDA` (1358), `LAPTOP_TRANSMITTER` (1355), `CHE_GUEVARA_CANTEEN` (1359), `MERC_WRISTWATCH` (1360), `SAM_GARVER_COMBAT_KNIFE` (1353), `MERC_UMBRELLA_OLD` (1361), `MORRIS_INSTRUCTION_NOTE` (1362), `HAND_CANNON` (1352), `HARTFORD_6_SHOOTER` (66), `MERC_UMBRELLA` (1361), `CLIP_CANNON_BALL` (1354), `BARRETT_UB` (335), `CALICO_960_UB` (69), `PSG1_UB` (334), `L85_UB` (331), `TAR21_UB` (332), `VAL_SILENT_UB` (333), `MICRO_UZI_UB` (330), `CALICO_950_UB` (67) and `CALICO_900_UB` (68). The numbers in brackets are the defaults.
- Quick-item keys: `QUICK_ITEM_1` to `QUICK_ITEM_0` in `[Tactical Interface Settings]`, read at `Ja2/GameSettings.cpp:1301-1310`.
- The rocket rifle's grid number is a mod setting (`gModSettings.sRocketRifleGridNo`); the item number is not.
- Keys come from `Items/Keys.xml` when the file exists (section 7).

## 14. Code that never runs, or has no effect

These references are in the code but do not affect the game. Most of them were counted in the June 2026 version of this list.

| Where | Items named | Why it does not count |
|---|---|---|
| `Strategic/Game Init.cpp:874-993` (`QuickSetupOfMercProfileItems`) | `C7`, `CAWS`, `KEY_1`, `KEY_2`, `LOCKSMITHKIT`, `MEDICKIT`, `SHAPED_CHARGE`, `GLOCK_17`, `SILENCER`, `SNIPERSCOPE`, `LASERSCOPE`, `BIPOD`, `KEVLAR_HELMET`, `KEVLAR_VEST`, `RDX`, `HAND_GRENADE` | Only `QuickStartGame` calls it (`Strategic/Game Init.cpp:831`), and the only call to that is commented out (`Laptop/laptop.cpp:6327`). |
| `Tactical/Items.cpp:1197-1218` (`ReplacementGuns`) | 30 guns, from `BARRACUDA` to `HK21E` | Only `StandardGunListReplacement` reads it. Its callers are `ReplaceExtendedGuns`, whose only call is commented out (`Tactical/Soldier Create.cpp:2963`), and a line inside a block comment (`Tactical/World Items.cpp:860`). |
| `Tactical/Item Types.h:1823-1833` | `STEEL_HELMET`, `SPECTRA_HELMET_Y`, `FLAK_JACKET`, `KEVLAR2_VEST_Y`, `KEVLAR_LEGGINGS`, `SPECTRA_LEGGINGS_Y`, `EXTENDEDEAR`, `SUNGOGGLES` | The `FIRST_`/`LAST_` helmet, vest, leggings and head-item macros are not used. |
| `Strategic/Strategic Event Handler.cpp:1164` | `HEAD_1`, `HEAD_7` | In the `#else` of `LUA_STRATEGY_EVENT_HANDLER`, which is defined (`Strategic/Luaglobal.h:24`). |
| `Strategic/Strategic Event Handler.cpp:1336` | `ADRENALINE_BOOSTER`, `REGEN_BOOSTER` | Inside `#ifdef obsoleteCode`, which is never defined. Line 1342 is the compiled copy; it runs only through Lua (section 1). |
| `Tactical/Turn Based Input.cpp:5056` | `TNT` | `MakeSelectedSoldierTired` is never called. |
| `Tactical/Turn Based Input.cpp:5267` | `MINIMI` | Vehicle branch of `ChangeSoldiersBodyType`; no caller passes a vehicle body type. |
| `Tactical/Handle Items.cpp:6792` | `TNT`, `RDX` | Both branches set the same damage (0), so the test has no effect. |
| `Tactical/Interface Items.cpp:10560, 10585` | `M900` | Only decides whether a debug message is printed. |
| `Tactical/Interface Panels.cpp:8118` | item 4520 | `HandleKlerykPistolet` is never called. |
| `Tactical/Soldier Init List.cpp:850-852` | items 97, 1346, 99, 1347, 584, 551, 129 | Inside a block comment (`Tactical/Soldier Init List.cpp:843-856`). |

Names that only appear in comments or text strings are not listed at all. Examples: `G11` and `C4` (sector names in a string table, `Ja2/Loading Screen.cpp:36-40`), `RPG7` (debug messages in `Tactical/Weapons.cpp`), `GLAUNCHER` and `MORTAR` (debug messages in `TacticalAI/Attacks.cpp:88, 100`), `SYRINGE_3` to `SYRINGE_5` (a comment in `Strategic/Map Screen Interface Map Inventory.cpp:4179`) and eleven ammo clips (the commented-out `ReplacementAmmo` table, `Tactical/Items.cpp:1220-1229`).
