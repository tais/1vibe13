# Optimization and modernization menu

Statuses checked on 2026-12-12 against commit a92d153f5 on `architecture/multiplayer-first-repair`.

## Where this list came from

On 2 June 2026 a read-only survey looked for speed and cleanup work in the hot parts of the engine. 15 analysts each took a group of subsystems, and a second agent triaged every finding. They found 95 ideas and kept 57, grouped into the 44 numbered items below. The survey was proposed as PR #78, which was closed without being merged.

Most of the quick wins shipped the same day as PRs #79 to #104. Later PRs finished or advanced more items. This version keeps the open and partly done work in the main body. Finished items are under "Already done" and dead ones under "Obsolete", so every survey item is still accounted for.

The item numbers (Q1, M-OP2, B3 and so on) are the survey's. They are kept so old commits and PRs still match.

- Tags: [per-frame], [per-tick] and [per-turn] mark hot paths. [load], [event/UI] and [rare] mark nice-to-have work. The tags are the survey's estimates. None has been profiled.
- Effort is S, M or L.
- Paths are relative to the repo root. Line numbers are from a92d153f5. On another branch, find the code by function name.

## Status at a glance

| Status | Count | Items |
|---|---|---|
| Open | 9 | Q17, M-AI2, M-OP1, M-OP3, M-PH1, M-IT1, B2, T-MOD7, T-MOD8 |
| Partly done | 12 | Q7, Q18, M-PF2, M-AI1, M-OP2, B1, B3, T-MOD2, T-MOD3, T-MOD4, T-MOD5, T-MOD6 |
| Done | 23 | Q1 to Q6, Q8 to Q16, Q19, M-PF1, M-SL1, M-SL2, M-PH2, M-RD1, M-AI3, T-MOD1 |

## Suggested next

1. **M-OP2 change 1b.** S. Same results, with one equipment scan fewer for each pair where the looker already knows the opponent, while ALLOW_TUNNEL_VISION is off (the default). The per-looker option in the entry saves more.
2. **Q17.** S. Stops 1284 file deletes on every sector entry and save load when there is no Logs folder.
3. **Q18.** S to M. Stops rebuilding six palettes every time a face-gear icon is drawn.
4. **M-OP3.** S to M. Check the order-dependent results listed in the entry first.
5. **M-AI2.** M. Removes most of the repeated threat work in the AI morale check.

After those: the rest of M-AI1, then M-PH1, M-IT1 and B3 tier 2. Small cleanups can go in at any time: the Q7 leftover, T-MOD3, T-MOD4, T-MOD7 and the two dead loops in T-MOD2. M-OP2 change 2 and B1 need a profile first. M-OP1 stays blocked until someone proves a safe bound.

## Open and partly done items

### Sight, opplist and AI

#### M-OP2: Hoist looker-only work out of the sight-distance code

Status: partly done. Tag: [per-tick]. Effort: S for change 1b, M for change 2.

Done:

- Change 1 shipped in ace49b126 (#86). The sight-distance code has since moved from opplist.cpp to `Tactical/TacticalActorVisibility.cpp` (61b3133d4, #720). The changed test is now at TacticalActorVisibility.cpp:345-346 (`gfAllowLimitedVision || tunnelVision > 0`).

Open, change 1b (new since the survey, same results):

- `TacticalActorVisibility::maximumDistance` (TacticalActorVisibility.cpp:228) stores `GetPercentTunnelVision(&actor)` in `tunnelVision` at :243.
- Unless the caller passes CALC_FROM_ALL_DIRS (:244), it then calls `hasLimitedVision(actor)` at :259. That function (:166-171) checks `validActorTableReferences`, then evaluates `gfAllowLimitedVision || GetPercentTunnelVision(&actor) > 0` (:169-170).
- `validWorldContext` (:67-81) already checked `validActorTableReferences` (:74) at :240, and the function returns 0 if that fails.
- So the call at :259 can become `gGameExternalOptions.gfAllowLimitedVision || tunnelVision > 0`. The result is the same.
- What it saves: one call to `GetPercentTunnelVision` (Tactical/Items.cpp:11899). That function loops over the worn and held equipment slots. With a raised gun and scope modes on, it also builds a std::map (:11962-11963).
- The saving exists only while ALLOW_TUNNEL_VISION is off, which is the default (Ja2/GameSettings.cpp:1520). When it is on, the `||` at TacticalActorVisibility.cpp:169 already skips the second call.
- In the sight scan, ManLooksForMan reaches this path only for opponents it already knows. The call at Tactical/opplist.cpp:1874 sits behind `*pPersOL || *pbPublOL` (:1864). Unknown opponents go straight to `distance()` at :1885, with a single `GetPercentTunnelVision` call.

Open, a larger option (same results if the looker does not change during the scan):

- `GetPercentTunnelVision` depends only on the looker: its items, weapon-ready state, scope mode and traits. Yet it runs once per pair on both branches: at TacticalActorVisibility.cpp:243 (reached from opplist.cpp:1874) and at opplist.cpp:1885.
- Computing it once per looker per scan and passing it down would save more than change 1b. Check first that nothing in the scan changes the looker's items, ready state or scope mode between pairs.

Open, change 2 (profile first):

- `GetTotalVisionRangeBonus` (Tactical/Items.cpp:11843) still runs once per pair, from TacticalActorVisibility.cpp:412.
- Part of it does not depend on light: `GetVisionRangeBonus`, the trait bonus and the scouting check. Compute that once per looker. The night, cave, bright-light and day bonuses depend on the light level, so keep those per pair, or cache them per looker and light level.

#### M-OP3: Walk active slots in RadioSightings(EVERYBODY), not all 1284

Status: open. Tag: [per-turn]. Effort: S to M. Risk: medium.

- RadioSightings (Tactical/opplist.cpp:3471) sets `start = 0` and `end = MAXMERCS` for EVERYBODY (:3496-3500). The loop at :3515 visits every slot. Each step asks the soldier repository for the slot, then skips soldiers that are missing, inactive, out of sector or dead.
- The pointers into the personal and public opplists (:3509, :3512) move in step with the loop index.
- Calls with EVERYBODY:
  - HandleSight (:869), in its SIGHT_RADIO block (:960-993) and at :1040;
  - VerifyAndDecayOpplist (:6729) at :6769 and :6841;
  - the AI radio action at TacticalAI/AIMain.cpp:2428. AI_ACTION_RED_ALERT (:2399) falls through to AI_ACTION_YELLOW_ALERT (:2418) and reaches it.
- Change: for EVERYBODY only, walk `Ja2ActiveTacticalActorSlotCount()` and `ResolveJa2ActiveTacticalActorSlot(i)` (Ja2/TacticalEntityHost.h:46-49), and index both opplists by the opponent's id. Leave the single-opponent case alone. BetweenTurnsVisibilityAdjustments already does this (opplist.cpp:3201-3203). The `MercSlots[]` and `guiNumMercSlots` names in the survey no longer exist.
- Check the order first. The active roster keeps the legacy slot order (TacticalEntityHost.h:40-43), which is not ascending id. These results depend on the order:
  - On the enemy's turn, each newly seen enemy un-pauses the previous one and is paused itself (:3648-3668). The last one processed stays paused and is stored in `ubEnemySightingOnTheirTurnEnemyID` (:3664).
  - `gfPlayerTeamSawCreatures` is set to TRUE for a monster (:3674) and to 2 for a bloodcat (:3681). If both are seen in one pass, the last write wins.
  - UpdatePublic (call at :3713, body :2917-2985) makes every unaware teammate run ManLooksForMan (:2970) when the team first learns of an opponent (:2938-2939). So ManSeesMan's side effects happen in the order the opponents are processed. Two examples: the order of the entries added by AddToShouldBecomeHostileOrSayQuoteList (:2016, :2023, :2069, :2159, :2188) when the team being told is CIV_TEAM, and the bloodcat `Random(2)` draw (:2302) when it is CREATURE_TEAM.
- Not affected by the order:
  - The `revealedEnemies` and `unknownEnemies` counts passed to OurTeamSeesSomeone (:3738) are sums.
  - ManSeesMan's ReevaluateBestSightingPosition calls (:2471, :2478) are not reached from this path. UpdatePublic passes UPDATEPUBLIC (:117) as the caller, and the check at :2459 only lets MANLOOKSFOROTHERTEAMS, OTHERTEAMSLOOKFORMAN and CALLER_UNKNOWN through.

#### M-AI2: Compute each friend's base threat once in CalcMoraleNew

Status: open. Tag: [per-turn]. Effort: M. Risk: low.

- CalcMoraleNew (TacticalAI/AIUtils.cpp:3722) is the version that runs. CalcMorale (:2438) hands off to it at :2451-2454 when AI_NEW_MORALE is on, and that is the default (Ja2/GameSettings.cpp:2569).
- Its friend loop calls `CalcManThreatValue` for every opponent and friend pair (:3869). The opponent's own threat is computed at :3813.
- CalcManThreatValue (:2690) is called here with `ubReduceForCover` FALSE (:3869). In that case only two parts depend on the position:
  - the creature branch, which divides by distance (:2710-2719). It runs only when the AI soldier `pMe` is a creature or bloodcat (:2693);
  - the +10% or +5% bonus for an enemy who is already shooting at or facing the position (:2760-2775).
- The bonus is applied before the health step (:2778-2797) and the clamp to 1 (:2800). So cache each friend's value from just before the bonus. Then, per opponent, apply the bonus, the health step and the clamp. All three are cheap when `ubReduceForCover` is FALSE. (With it TRUE, the health step runs a chance-to-get-through test, :2781-2787.) Keep the early -999 returns (:2696-2708) as they are.
- Keep the full call when the AI soldier is a creature or bloodcat.
- The legacy CalcMorale repeats the pattern (:2515, :2571). Fix it the same way, or remove it if AI_NEW_MORALE=FALSE no longer needs support. See T-MOD6.
- Callers: TacticalAI/DecideAction.cpp:2382, :3562, :5102, :8383, :9630 and TacticalAI/ZombieDecideAction.cpp:606, :947.

#### M-AI1: Per-target sight adjustment cache in the sight scan

Status: partly done. Tag: [per-turn]. Effort: M. Risk: medium.

Done:

- The three duplicated lines are now one local, in 0d03507dd (#101): Tactical/LOS.cpp:2346, inside SoldierToSoldierLineOfSightTest (:2219).

Open:

- `GetSightAdjustment` (LOS.cpp:851), `GetStealth` (:447) and `GetSightAdjustmentBasedOnLBE` (:736) depend only on the target. The scan still recomputes them for every looker. ManLooksForMan (Tactical/opplist.cpp:1710) calls SoldierToSoldierLineOfSightTest at :1902 for each pair within sight distance (`sDistAway <= sDistVisible`, :1898).
- Pass a value computed once per target down from the scan, or keep a per-scan array keyed by target id.
- SoldierToSoldierLineOfSightTest has 25 calls in 11 files (weapons chance-to-hit, AI, UI and others). Their results must not change. Do not use a global cache.

#### M-OP1: Distance prefilter in AllTeamsLookForAll

Status: open, blocked. Tag: [per-turn]. Effort: M. Risk: medium.

- The pair loop is AllTeamsLookForAll (Tactical/opplist.cpp:1438) to ManLooksForOtherTeams (:1555) to ManLooksForMan (:1710).
- 1209dbb07 (#233) did the safe part. ManLooksForMan passes the opponent it already holds into the sight-distance code (opplist.cpp:1874, :1885), so that code skips the tile lookup (Tactical/TacticalActorVisibility.cpp:286-288).
- The same commit left out the distance gate on purpose. Its message says the visible distance "can exceed MaxNormalDistanceVisible() via scope/binocular/night/roof/tank bonuses". The equipment bonus is added at TacticalActorVisibility.cpp:412.
- Leave it blocked until someone writes down an upper bound that covers every bonus. If it ships, add a debug assert that compares the gate with the full calculation.

#### T-MOD2: Loops over every soldier slot

Status: partly done. Tag: [per-turn]. Effort: S each. Risk: low.

Done:

- BetweenTurnsVisibilityAdjustments walks only active slots, in f215a5c72 (#96) (Tactical/opplist.cpp:3201-3203).

Open:

- RadioSightings: see M-OP3.
- 37 `for` loops in Tactical/ and TacticalAI/ still use MAX_NUM_SOLDIERS, TOTAL_SOLDIERS or MAXMERCS as a bound. All three are 1284 (Tactical/Overhead Types.h:30, :299, :302).
  - 34 count up. 3 count down from TOTAL_SOLDIERS-1 (Overhead.cpp:8004, :8157, :8186).
  - The most are in Overhead.cpp (10), TeamTurns.cpp (5), opplist.cpp (3) and Handle UI Plan.cpp (3).
  - This is a grep count that leaves out commented code.
  - Not all of them touch soldier records, and some need the full range. Check each one before converting it.
- Two of them never run. Handle UI Plan.cpp:300 and Interface Control.cpp:840 loop from MAX_NUM_SOLDIERS to TOTAL_SOLDIERS, and TOTAL_SOLDIERS is defined as MAX_NUM_SOLDIERS (Tactical/Overhead Types.h:302). Delete them rather than convert them.

#### T-MOD6: Near-duplicate functions

Status: partly done. Clarity, not speed. Effort: S to M.

Done:

- The repeated LOS adjustment block is one local (see M-AI1, #101).

Open:

- ClosestSeenOpponent (TacticalAI/AIUtils.cpp:1540) and ClosestSeenOpponentWithRoof (:1638) are about 95 lines each. They differ in one check: the SameBuilding test is live at :1601 and commented out at :1701. Make one function with a flag and two thin wrappers. Do not re-enable the commented zombie clause.
- CalcMorale (:2438) and CalcMoraleNew (:3722) both still exist. See M-AI2.

### Rendering, lighting and UI

#### Q18: Build the face-gear shade palettes once

Status: partly done. Tag: [per-frame] while face gear is drawn. Effort: S to M. Risk: low.

Done:

- The leak. 392659b77 (#82) made SetPalettes (Tactical/Faces.cpp:197) free the six old palettes before it builds new ones (:207-219). 7c84cd3be (#549) later added the removal of their render-palette registry entries (:214-215).

Open:

- The palettes are still rebuilt on every face-gear icon draw. HandleRenderFaceAdjustments (:1660) calls DoRightIcon_FaceGear (:1587) from many places, the first at :1736. That calls GetXYForRightIconPlacement_FaceGear (:1561) at :1594 or :1599, and that calls SetPalettes at :1571 with no guard.
- Each call frees six palettes and builds six new 256-entry ones (:229-233, :241). Each new palette goes through Create16BPPPaletteShaded (sgp/himage.cpp:812) to Create32BPPPaletteShaded (:916), which allocates it (:924) and registers it (:947-949). The registry is a hash map (sgp/render_palette_registry.cpp:22; register at :25, unregister at :65). So each draw does 6 allocations, 6 frees, 6 registry inserts and 6 registry removals.
- Fix: build the palettes once per video object, for example behind a per-object flag.

#### M-IT1: Cache the item-description slot vector

Status: open. Tag: [event/UI], new attachment system only. Effort: M. Risk: medium.

- RenderItemDescriptionBox (Tactical/Interface Items.cpp:6912) calls GetItemSlots at :6940 on every render while the box is open.
- GetItemSlots (Tactical/Items.cpp:5748) calls SetAttachmentSlotsFlag (:5710) at :5767. That function uses AttachmentBackmap (:5719, already a fast lookup), scans the launchables table (from :5727), then tests every item up to gMAXITEMS_READ (:5738-5742). MAXITEMS is 16001 (Tactical/Item Types.h:1757).
- GetItemSlots then loops over 64 attachment classes (:5778), scans the slot table for each class the item has (:5787), and recurses into attachments (:5842).
- Memoize on {usItem, status index, attachment list, magazine size}.
- The survey said to do T-MOD3 at the same time. That no longer applies: the two T-MOD3 sites inside GetItemSlots (:5781, :5804) are done, and the three left are in other functions.

#### B1: LEVELNODE slab allocator

Status: partly done. Tag: [per-frame] for the render walk. Effort: M to L. Risk: medium.

Done:

- A free-list pool, in 3ab5cc102 (#234). The pool and its hit and miss counters are at TileEngine/worldman.cpp:46-54. CreateLevelNode (:57) takes a node from the pool and falls back to MemAlloc (:68). FreeLevelNode (:93-100) puts it back.

Open:

- Nodes are still separate heap allocations, so the per-frame walk in RenderTiles reads memory as scattered as before. Nodes in the pool are never handed back to the heap.
- Most nodes never pass through the pool. FreeLevelNode is static to worldman.cpp (:93). TrashWorld (TileEngine/worlddef.cpp:3572) frees every node with MemFree (:3662-3718), and TrashStaticPresentationWorld (:3509) does the same (:3546). So a sector change hands the whole map's nodes back to the heap, and the next LoadWorld refills mostly through MemAlloc.
- Not every world node comes from CreateLevelNode:
  - The co-op ground drop MemAllocs one and links it into pStructHead (Tactical/Handle Items.cpp:3592-3593, :3650).
  - The editor's undo copies nodes with MemAlloc (Editor/Editor Undo.cpp:878) and later swaps the copy into the world (:579, :978-997).
  - A slab design has to cover all of these.
- A normal build never prints the pool counters. worlddef.cpp:3393 logs them with DebugMsg, which compiles to nothing unless SGP_DEBUG is defined (sgp/DEBUG.H:170, :231). Nothing defines SGP_DEBUG; it is only commented out (Ja2/builddefines.h:41, :63). Log the counters another way before using them in a profile.
- Profile RenderTiles before going further. If locality matters, allocate nodes in slabs (for example 4K nodes each), still linked through pNext.
- Slabs must reset cleanly on TrashWorld. Keep the memset and the ambient shade defaults (worldman.cpp:74-82). Do not turn the lists into std::vector; code depends on the intrusive list.

#### Q7: Duplicate tile-number computation in LightTileBlocked

Status: partly done. Tag: [per-tick]. Effort: S. Clarity only.

Done:

- LightAddTile and LightSubtractTile compute LightTileHasWall once per tile (TileEngine/lighting.cpp:845, :993), in 724f00b56 (#85).

Open:

- LightTileBlocked (:473) computes `uiTileNo` at :479. An inner block then declares a second `UINT32 uiTileNo` (:495) and computes the same value again (:498). Delete the inner declaration and the recompute.
- The survey said this runs on every step because of SOLDIER_RECHECKLIGHT. bfdb846e7 (#177) found that flag is never set. The function is still on a per-step path, though:
  - LightDraw (:2236) and LightErase (:2870) call it.
  - LightSpritePosition erases and redraws a light each time it changes tile (:3474-3502).
  - Merc personal lights are moved on every soldier position update (Tactical/TacticalActorWorldPlacement.cpp:170). They need TOPTION_MERC_CASTS_LIGHT, which is off by default (Ja2/GameSettings.cpp:274).
- The fix is clarity only because the duplicate is a single MAPROWCOLTOPOS (TileEngine/Isometric Utils.h:41).

#### T-MOD3: pow(2, x) used as a bit shift

Status: partly done. Clarity, not speed. Effort: S.

Done:

- Five sites in Tactical/Items.cpp, in 954f0e7f1 (#91). Items.cpp:1528, :5804, :6569 and :6677 now use `(UINT16)(1u << ...)`, and :5781 uses `(1ULL << (int)sClass)`.

Open:

- Three are left in Tactical/Interface Items.cpp. All are `(UINT16)pow((double)2, icPocket[...])`:
  - :2626, in INVRenderINVPanelItem (:2574);
  - :8316, in RenderLBENODEItems (:8183);
  - :14906, in CheckPocketEmpty (:14871).
- Use the same shift form. None of them is inside GetItemSlots, so this is not part of M-IT1.

#### T-MOD8: Linear scans that do not stop early

Status: open. Low value each. Effort: S.

- GetFaceRelativeCoordinates (Tactical/Faces.cpp:645) scans the whole small-face table (200 entries, :77-78) at :691-702 with no break, so the last match wins. It is called at :725 and :2805. A `break` makes the first match win instead. That only gives the same result if no profile has two usable entries in the table. Check that, or scan from the end and break.
- LightSpriteGetFree (TileEngine/lighting.cpp:3276-3287) looks for a free slot among 4096. It already returns at the first free slot, so it only walks far when many lights are active. A search-hint index would help only then.

### Pathfinding and physics

#### M-PH1: Memoize the throw and launch force

Status: open. Tag: [per-frame] while aiming a grenade, mortar or launcher. Effort: M. Risk: medium.

- CalculateForceFromRange (TileEngine/physics.cpp:2276) creates a proxy item (:2304 or :2307) and runs a full force search, FindBestForceForTrajectory (:2309), on every call. The search simulates the trajectory several times.
- Callers in physics.cpp: CalculateLaunchItemBasicParams (:1918) calls it directly at :2065 (mortar and grenade launcher minimum force) and through CalculateSoldierMaxForce (:2318, call at :2329) at :2049 and :2082. GetArtilleryLaunchParams calls it at :3034 and :3039.
- It runs every aim frame through CalculateLaunchItemChanceToGetThrough (:2209), which is called from Tactical/UI Cursors.cpp:2114 and :2140, Tactical/Interface Items.cpp:9191 and Tactical/Turn Based Input.cpp:2368. The AI calls it too: TacticalAI/Attacks.cpp:1572, :1600, :4077 and :4095.
- Cache key: the proxy item (MORTAR_SHELL or HAND_GRENADE, picked at :2300-2307 from the item class and Water() at the target), the exact sRange (do not bucket it), dDegrees (every current caller passes PI/4) and the start grid sSrcGridNo (:2286-2292). Clear the cache on sector load.
- The search uses test objects with structure collisions turned off (created at :1795; the collision check is skipped at :862-868). So the walls and objects on the map should not change the result.

#### M-PF2: Hoist per-search soldier facts out of the A* cost helper

Status: partly done. Tag: [per-frame], but only with A* turned on. Effort: M. Risk: medium.

Done:

- Q2 (#80).
- The backpack lookup cache, in 24f114f6b (#103). BeginPathingBackpackCache and EndPathingBackpackCache (Tactical/Points.cpp:85, :98) bracket the search at Tactical/PATHAI.cpp:835-838. PathingFindBackpackOnSoldier (Points.cpp:106) returns the cached slot.

Open:

- ActionPointCostFromTileCost (Points.cpp:469) still works out these soldier facts again for every neighbour tile:
  - the ATHLETICS_NT trait (:602);
  - the riot shield check (:621);
  - isDragging (:625);
  - SCUBA_FINS on the legs (:629);
  - the BG_SWIMMING background (:643);
  - the STEALTHY_NT trait (:654);
  - GetBackbackAPPenaltyFromBackpack (:673).
- isDragging is called with its default `cancelIfInvalid = false` (Tactical/TacticalActorDragging.h:23-25), so caching it skips no side effect.
- The default path finder already hoists the same facts before its loop (FindBestPath, PATHAI.cpp:2639-2676, from 78cdbe806, #175). Copy that pattern.
- Scope: the per-neighbour caller is the A* search (PATHAI.cpp:1137). A* runs only when TOPTION_ALT_PATHFINDING is on (PATHAI.cpp:2225), and it is off by default (Ja2/GameSettings.cpp:323, :837). So the gain reaches only players who turn A* on. The same is true of M-PF1: the heap it changed belongs to the A* class (Tactical/PATHAI.H:76).
- Q2 reaches further. EstimateActionPointCost also runs with A* off, from TacticalAI/Movement.cpp:689 (once per path step) and :835. Only its per-neighbour use (PATHAI.cpp:1137) is A*-only.

### Load time and cleanup

#### Q17: Skip the 1284 log-file deletes in InitAI

Status: open. Tag: [load]. Effort: S. Risk: low.

- InitAI (TacticalAI/AIMain.cpp:387) deletes Logs/AI_Decisions.txt (:417). Then it runs `sprintf` and `remove()` for each of the 1284 soldier slots (:422-426).
- InitAI runs on every sector entry (Strategic/strategicmap.cpp:2268), every save load (Ja2/SaveLoadGame.cpp:5877) and at engine start (Tactical/Overhead.cpp:554).
- Checking gfLogsEnabled alone does not help the first time. The flag starts TRUE (AIMain.cpp:239). It is cleared only when DebugAI_ fails to open Logs/AI_Decisions.txt (:318, :331), or when DebugQuestInfo (:349) fails to open Logs/QuestInfo.txt (:366, :381). Check once whether the Logs folder exists, and skip the loop if it does not.
- Do the open part of M-AI3 here too: make AI decision logging an ini opt-in. Today it runs whenever a Logs folder exists (see the comment at :313-317), and DebugAI_ (:241) opens and closes two files for every logged line (:318, :337).

#### B2: Hash dispatch instead of strcmp chains in the Items.xml parser

Status: open. Tag: [load] only. Effort: L. Risk: medium.

- The start handler, itemStartElementHandleImpl (Utils/XML_Items.cpp:293-630), compares the tag name in up to 244 strcmp calls. The end handler, itemEndElementHandleImpl (:649-2098), has 242 more. Commented-out code is not counted. (The end handler writes some calls as `strcmp( name` with a space, so a plain search for `strcmp(name` finds only 198.)
- Some end-handler branches are plain `if` instead of `else if` because of an old compiler limit: :1284, :1427 (with the comment), :1432, :1438 and :1444.
- b44b0b70a (#156) added a final `else` (:2084-2092) that restores curElement for tags with no end case. The same commit fixed the misplaced parenthesis that let some tags match outside the `curElement == ELEMENT` check. The survey called that the "line-327 precedence quirk".
- Plan: map the tag name to an enum with a function-local static `std::unordered_map<std::string_view, int>`, switch on it, and keep each branch body as it is. Before merging, compare the final Item[] array, old against new, on a real Items.xml after the staging step (`stage()` calls at :669 and :686).
- Cheaper option: reorder the chain so the common tags come first.
- This only shortens the one-time parse at startup. Rank it below anything that runs per frame or per turn.

#### B3: Structure-file database cleanup, in tiers

Status: partly done. Tag: [load]. Safety and clarity, not speed.

Done:

- Tier 1, the wrong-index double free, in 06ddd4b2c (#92). The cleanup loops now free `ppZStripInfo[ubLoop2]`.

Open, tier 2 (M, medium risk):

- AddZStripInfoToVObject (TileEngine/structure.cpp:2252) still has three hand-written cleanup ladders (:2388-2396, :2540-2548, :2584-2592). One shared cleanup would also fix three latent problems. All are on the out-of-memory path:
  - The counter is `UINT8 ubLoop2` (:2255), compared with the UINT32 index `uiLoop`. If the failure comes at an index past 255 (usNumberOfObjects is UINT16, sgp/vobject.h:138), the counter wraps. The loop never ends and frees the same entries again.
  - The ladders free each ZStripInfo but not its pbZChange buffer.
  - Ladders 2 and 3 (:2540, :2584) run after the current entry was allocated (:2384) and filled in through pCurr (:2401). They free only indices below uiLoop. Without fFromAnimation the entry sits at uiLoop (:2371), so it always leaks. With fFromAnimation it sits at sStructIndex (:2367). sStructIndex starts at 0 (:2338) and goes up by at most 1 per pass (:2348-2352), so it never gets past uiLoop (except with a zero sSTIStep from bad data). The entry leaks only when the two are equal.
- A correct teardown already exists in sgp/vobject.cpp:2929-2941. It frees pbZChange and the entry for every object, including the current one. The array is zeroed at structure.cpp:2316, so unused slots are NULL. Reuse it.

Open, tier 3 (L, medium risk):

- Move the owned arrays to unique_ptr or vector, and the list (gpStructureFileRefs, structure.cpp:68; teardown in FreeAllStructureFiles and FreeStructureFile, :220-262) to `vector<unique_ptr<STRUCTURE_FILE_REF>>`.
- Addresses must stay stable. Raw STRUCTURE_FILE_REF pointers are kept in TileEngine/Tile Cache.h:22, TileEngine/tiledef.h:78 and Tactical/Animation Data.h:698 (gAnimStructureDatabase, :704). Keep pubStructureData a raw byte buffer. Update CStructureDataReader (TileEngine/XML_StructureData.hpp:69, used at structure.cpp:517) at the same time.

#### T-MOD4: Read-only containers passed by value

Status: partly done. Mostly cold paths. Effort: S.

Done:

- Q19 (#83). bfdb846e7 (#177) removed some MERCPROFILESTRUCT copies.

Open:

- GetNumberOfMovableItems (Tactical/Tactical Save.cpp:762) copies a whole `std::vector<WORLDITEM>` (:773, :778, :786) just to count items. Strategic/Assignments.cpp:18736 calls it to fill a per-sector cache. Read the source vector through a const reference or pointer instead.
- SaveRottingCorpsesToTempCorpseFile takes its vector by value. It is defined at Tactical Save.cpp:1683, declared again at :114, and declared a third time as an extern at Strategic/Assignments.cpp:6531. Tactical/Tactical Save.h does not declare it. Make the parameter const& and move the one declaration into the header.
- OBJECTTYPE::AttachObject and AttachObjectNAS take `std::vector<UINT16> usAttachmentSlotIndexVector` by value (Tactical/Item Types.h:638, :640; Tactical/Items.cpp:4795, :4805) but only read it. Make it const&.

#### T-MOD5: Whole-file buffers with hand-written cleanup

Status: partly done. Load and save only. Effort: S.

Done:

- ReadInItemStats (Utils/XML_Items.cpp:2219), in 590437d89 (#530), and ReadInSoundArray (Tactical/XML_Sounds.cpp:93), in 1c3940d35 (#527). Both now call ParseLegacyXmlFile (XML_Items.cpp:2243, XML_Sounds.cpp:105; defined in Engine/Adapters/Legacy/LegacyXmlDocument.cpp:260).
- The hSrcFile leak in SaveFilesToSavedGame, in 550f63369 (#100).

Open:

- SaveFilesToSavedGame (Ja2/SaveLoadGame.cpp:6643) and LoadFilesFromSavedGame (:6734) still MemAlloc a buffer (:6690, :6781) and free it by hand on each exit (:6704, :6715, :6721 and :6797, :6809, :6815), next to matching FileClose calls. Use a `std::vector<UINT8>` and a small guard that closes the file.
- The memset at :6696 does nothing useful. The FileRead right after it fills the buffer, and a short read returns early. The load side already has it commented out (:6788).

#### T-MOD7: C lookup tables to constexpr std::array

Status: open. Clarity, no behaviour change. Effort: S.

- `gubKnowledgeValue[10][10]` is at Tactical/opplist.cpp:152 (extern in Tactical/opplist.h:88).
- `gbSmellStrength[3]` at opplist.cpp:191 is not used anywhere. Delete it.
- The look-distance table moved to Tactical/TacticalActorVisibility.cpp:40 (`lookDistance`, 8 by 8, #720). initializeRanges (:116) still fills a 15 by 15 scratch table (`expanded`, :129) and copies it across (:152). Fill lookDistance directly and drop the scratch table.
- Keep `operator[]`, not `.at()`, on these hot reads.

## Already done

| Item | What changed | Commit | PR |
|---|---|---|---|
| Q1 | LineOfSightTest computes the wall angle (atan2) only when a ray reaches a wall. | ec99b46d1 | #79 |
| Q2 | EstimateActionPointCost passes its tile cost to ActionPointCostFromTileCost instead of recomputing it. | 865607c35 | #80 |
| Q3, Q4 | FindBestNearbyCover computes RangeChangeDesire once and skips prone-cover raycasts whose result is unused. 78cdbe806 (#175) later passed the value into CalcCoverValue too. | b044e5b10 | #81 |
| Q5 | FindFlankingSpot checks bounds first and does the edge-point scan last. | 69ae1676c | #97 |
| Q6 | LightDraw and LightErase read the sprite flags and the on-roof test once. | aba9a5282 | #95 |
| Q8, Q9 | DrawCTHIndicator stops after the first affordable autofire count and computes each circle angle once. | 8977ec633 | #87 |
| Q10 | DoesSamCoverSector caches each SAM's maximum distance (g_samMaxDistCache, reset in PrepareSamSitesDocument). | 33484f014 | #88 |
| Q11 | LogDecideInfo returns at once when logs are off. | 7a2a8d3c8 | #104 |
| Q12 | Dead GetMouseXY call removed from RenderTiles. | 2dff442b7 | #98 |
| Q13 | MovementNoise scratch struct moved into the branch that uses it. | 56302d8cf | #99 |
| Q14 | A* timing log removed from FindBestPath. | 062515cea | #89 |
| Q15 | CBinaryHeap frees with delete[]. The dead __asm block went in ed9ef1a21 (#93). Swapping the raw array for std::vector was optional and is not done. | 7df2673b5 | #90 |
| Q16 | A* node data is a heap array sized to WORLD_MAX instead of a fixed array sized for the largest possible map. The commit message reports about 96 MB saved. | f16ef9ace | #232 |
| Q19 | The attachment-slot vector is passed by const reference. | a5e54b010 | #83 |
| M-PF1 | The binary heap tracks each node's position, so decrease-key no longer scans the heap. | ed9ef1a21 | #93 |
| M-SL1 | SaveWriter buffers 8 KB and flushes in flush() and its destructor. Reads go through FileMan's 8 KB per-handle read cache, which keeps the zero-fill on short reads. | fc2bcc343, 7f3d30c9e | #84, #612 |
| M-SL2 | The s_mapFiles map is gone. File handles live in a generation-tagged slot table. | a979d97ab | #611 |
| M-PH2 | CreatePhysicalObject copies only usItem for test objects. | 925b60721 | #94 |
| M-RD1 | RenderTiles caches the logical BodyType lookup per frame. The dead static numLayers is gone. | 4f45bd99a | #102 |
| M-AI3 | DebugAI is a macro that checks gfLogsEnabled before it evaluates its arguments (TacticalAI/ai.h:189-190). The ini opt-in is still open; see Q17. | 7a2a8d3c8 | #104 |
| T-MOD1 | The same macro covers every DebugAI call (about 400 today). | 7a2a8d3c8 | #104 |

## Obsolete

- **Starter set and "graduate to" list.** Everything in them is done: Q1, Q2, Q3 and Q4, the Q18 leak fix, Q19, M-AI3, M-SL1 and M-PF1. "Suggested next" replaces them.
- **The branch convention line** ("each item on its own branch; no pushing until reviewed"). It was a process note for the June 2026 batch, which is finished.
- **M-PF2's UsingNewInventorySystem sub-point.** It is now an inline flag read (Ja2/GameSettings.h:2758, 4f209c93c, #172).
- **M-AI3's AILOG macro and the sweep of SearchForItems.** Not needed. The guarded DebugAI macro (#104) already skips the argument work at every call site.
- **M-SL2's precondition** (check that no VFS file class is both readable and writable). Moot: #611 removed the s_mapFiles lookup it was protecting.
- **Q9's hoisted division and the switch to cosf/sinf.** Left out on purpose in #87 to keep the output bit-identical.
- **T-MOD8's third bullet** (FindLocations.cpp:1867 "likely repeats the cover/RangeChangeDesire pattern"). That line was in SearchForItems, which never called RangeChangeDesire. The real repeat was the per-call RangeChangeDesire in CalcCoverValue, which 78cdbe806 (#175) removed by passing the value in.
- **The survey's line numbers.** All replaced with lines checked in a92d153f5.

## How the statuses were checked

- Read only. git log and git grep found the commits. Each PR number comes from the merge that brought the commit in: the merge's second parent contains the commit and its first parent does not. Each file:line in this document was opened at a92d153f5.
- This history also holds upstream merges whose PR numbers overlap with this fork's. For example, upstream #78 is 76d5c8560, and the upstream commit 8d49e74df carries "#232". A plain search for a PR number can land on the wrong one. PR #78's closed, unmerged state was read from GitHub.
- Counts such as the 37 loops, the strcmp calls and the 25 SoldierToSoldierLineOfSightTest calls come from searches that skip commented code. They could miss unusual forms.
- Nothing was built or profiled. The hot and cold tags are still the survey's estimates.

## Survey method (June 2026)

15 analysts, one per subsystem group: render core, blitters, LOS, pathfinding, AI decisions, AI utilities, opplist, world structures, lighting, items and weapons, soldiers and faces, strategic, save and load, sgp core, and XML loaders. A second agent triaged each finding for how hot the code is, the gain and the risk. 95 candidates went in and 57 were kept. The 38 dropped were cold-path micro-optimizations, premature optimizations, or rewrites whose risk of changing behaviour outweighed the gain.
