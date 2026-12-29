#include "DedicatedCoopScenes.h"

#include "Assignments.h"
#include "Boxing.h"
#include "Dialogue Control.h"
#include "FileMan.h"
#include "Game Clock.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Isometric Utils.h"
#include "Meanwhile.h"
#include "NPC.h"
#include "Overhead.h"
#include "Quests.h"
#include "SkillCheck.h"
#include "Soldier Create.h"
#include "Soldier Init List.h"
#include "Soldier Palette.h"
#include "Soldier Profile Constants.h"
#include "Soldier Profile.h"
#include "Soldier macros.h"
#include "SoldierRepository.h"
#include "Strategic Town Loyalty.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "environment.h"
#include "interface Dialogue.h"
#include "lighting.h"
#include "random.h"
#include "strategicmap.h"

#include "CampaignMercenaryPolicy.h"
#include "DedicatedCoopMeanwhile.h"
#include "DedicatedCoopSpeech.h"
#include "DedicatedServerOptions.h"
#include "TacticalWorldAdapter.h"
#include "FullEngineCoopClientPresentationMapPlan.h"

#include <Multiplayer/CoopSceneScript.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

// Stock's own check of a script record, and the scenes' tables (all external linkage).
UINT8 NPCConsiderQuote( UINT8 ubNPC, UINT8 ubMerc, UINT8 ubApproach, UINT8 ubQuoteNum, UINT8 ubTalkDesire, NPCQuoteInfo * pNPCQuoteInfoArray );
extern INT32 gusMeanWhileGridNo[];
extern UINT8 gubAlternateNPCFileNumsForQueenMeanwhiles[];
extern UINT8 gubAlternateNPCFileNumsForElliotMeanwhiles[];

namespace
{
using namespace CoopSession;

// The two townsmen in the last scene begin with this one, and go on with the other while
// the creatures still have their queen.
constexpr UINT8 DerekRecord = 6, DerekWarns = 8;
// The letter of Elliot's face with the hole in it (Faces.cpp), and what the game notes then.
constexpr std::uint8_t ElliotShot = 'e';
constexpr INT8 ElliotShotData = 17;
// Stock's NO_FACT, which TacticalAI/NPC.cpp keeps to itself.
constexpr UINT16 NoFact = MAX_FACTS - 1;
constexpr std::uint64_t EndingNumber = 0xFFFFF, CheeringNumber = 0xFFFFE;
constexpr std::uint64_t NoticeMask = 0xFFFFF;
// Somebody whose pages were written this lately is here.
constexpr std::uint64_t HereMilliseconds = 5000;
// Longer than any scene; past it the campaign goes on, whoever still looks.
constexpr std::uint64_t LongestSceneMilliseconds = 15u * 60u * 1000u;
// Counted from when the question went out: the lines before it take a minute or two.
constexpr std::uint64_t LongestQuestionMilliseconds = 5u * 60u * 1000u;

std::uint64_t Now() noexcept
{
	return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count());
}

bool Coop() noexcept
{
	const DedicatedServerOptions& options = GetDedicatedServerOptions();
	return options.enabled && options.mode == DedicatedServerMode::Coop;
}

// Every server process counts from another start, so that a client that stayed open
// takes the first scene of the next one for a new one.
std::uint64_t NumberBase() noexcept
{
	static const std::uint64_t base = static_cast<std::uint64_t>(std::time(nullptr)) << 20;
	return base;
}

using Records = std::array<NPCQuoteInfo, NUM_NPC_QUOTE_RECORDS>;

// LoadQuoteFile without its state: a script file by its number. Both formats it knows,
// and the Russian one four bytes further on.
std::unique_ptr<Records> LoadScript(unsigned number)
{
	CHAR8 name[32];
	std::snprintf(name, sizeof(name), "NPCData\\%03u.npc", number);
	if (!FileExists(name)) return nullptr;
	const HWFILE file = FileOpen(name, FILE_ACCESS_READ, FALSE);
	if (!file) return nullptr;
	std::vector<UINT8> bytes(FileGetSize(file));
	UINT32 read = 0;
	const BOOLEAN whole = !bytes.empty() && FileRead(file, bytes.data(), static_cast<UINT32>(bytes.size()), &read);
	FileClose(file);
	if (!whole || read != bytes.size() || bytes.size() < 4) return nullptr;
	auto records = std::make_unique<Records>();
	if (bytes[0] == 'B' && bytes[1] == '1' && bytes[2] == '1' && bytes[3] == '3')
	{
		if (bytes.size() < 4 + sizeof(Records)) return nullptr;
		std::memcpy(static_cast<void*>(records->data()), bytes.data() + 4, sizeof(Records));
		return records;
	}
	constexpr std::size_t Old = sizeof(_old_NPCQuoteInfo);
	const std::size_t offset = bytes[0] == 0x39 && bytes[1] == 0 && bytes[2] == 0x35 && bytes[3] == 0 ? 4 : 0;
	if (bytes.size() < Old * records->size()) return nullptr;
	bytes.resize(bytes.size() + offset, 0);
	for (std::size_t i = 0; i < records->size(); ++i)
	{
		_old_NPCQuoteInfo old;
		std::memcpy(&old, bytes.data() + offset + i * Old, Old);
		(*records)[i] = old;
	}
	return records;
}

// Answers the scripts with stock's own rules and today's campaign.
class SceneHost final : public CoopSceneHost
{
public:
	bool add(UINT8 profile, unsigned file)
	{
		// The scenes' maps are stock's; nothing (NOWHERE) is below zero, and in a file that
		// was made by hand it may be anything.
		constexpr INT32 grids = CoopSceneMapSide * CoopSceneMapSide;
		Script script;
		script.stock = LoadScript(file);
		if (!script.stock) return false;
		for (const NPCQuoteInfo& from : *script.stock)
		{
			CoopSceneRecord to;
			to.quote = from.ubQuoteNum;
			to.quotes = from.ubNumQuotes;
			to.triggers = from.ubTriggerNPC;
			to.triggerRecord = from.ubTriggerNPCRec;
			to.setsFact = from.usSetFactTrue == NoFact ? 0xFFFF : from.usSetFactTrue;
			to.neededGrid = from.sRequiredGridNo > 0 && from.sRequiredGridNo < grids ? from.sRequiredGridNo : -1;
			to.walksTo = from.usGoToGridNo >= 0 && from.usGoToGridNo < grids ? from.usGoToGridNo : -1;
			to.action = from.sActionData;
			to.once = (from.fFlags & (QUOTE_FLAG_ERASE_ONCE_SAID | QUOTE_FLAG_SAY_ONCE_PER_CONVO)) != 0;
			script.records.push_back(to);
		}
		scripts_[profile] = std::move(script);
		return true;
	}
	const CoopSceneRecord* record(std::uint8_t profile, std::uint8_t index) override
	{
		const auto found = scripts_.find(profile);
		return found != scripts_.end() && index < found->second.records.size() ? &found->second.records[index] : nullptr;
	}
	bool allows(std::uint8_t profile, std::uint8_t index, std::uint8_t approach, const std::set<std::uint16_t>& facts) override
	{
		const auto found = scripts_.find(profile);
		if (found == scripts_.end() || index >= found->second.stock->size()) return false;
		// The scene's own facts count, but the campaign does not learn them here.
		NPCQuoteInfo asked = (*found->second.stock)[index];
		if (asked.usFactMustBeFalse != NoFact && facts.count(asked.usFactMustBeFalse)) return false;
		if (facts.count(asked.usFactMustBeTrue)) asked.usFactMustBeTrue = NoFact;
		return NPCConsiderQuote(profile, 0, approach, 0, 0, &asked) != FALSE;
	}
	CoopSceneDecision decide(std::uint8_t, std::uint16_t action) override
	{
		using Action = CoopSceneAction;
		const auto next = [](UINT8 profile, unsigned record) {
			CoopSceneDecision decision;
			decision.action = Action::Trigger;
			decision.profile = profile;
			decision.record = static_cast<std::uint8_t>(record);
			return decision;
		};
		CoopSceneDecision decision;
		if (action >= NPC_ACTION_FACE_NORTH && action <= NPC_ACTION_FACE_NORTH_WEST)
		{
			decision.action = Action::Turn;
			decision.value = static_cast<std::uint8_t>(action - NPC_ACTION_FACE_NORTH);
			return decision;
		}
		switch (action)
		{
			case NPC_ACTION_CLOSE_DIALOGUE_PANEL: decision.action = Action::ClosePanel; break;
			case NPC_ACTION_START_RUNNING:
			case NPC_ACTION_STOP_RUNNING:
				decision.action = Action::Pace;
				decision.value = action == NPC_ACTION_START_RUNNING ? 1 : 0;
				break;
			case NPC_ACTION_SLAP:
			case NPC_ACTION_FRUSTRATED_SLAP: decision.action = Action::Slap; break;
			case NPC_ACTION_SHOOT_ELLIOT: decision.action = Action::Shoot; break;
			case NPC_ACTION_PUNCH_PC_SLOT_0:
			case NPC_ACTION_PUNCH_PC_SLOT_1:
			case NPC_ACTION_PUNCH_PC_SLOT_2:
				decision.action = Action::Punch;
				decision.value = static_cast<std::uint8_t>(action - NPC_ACTION_PUNCH_PC_SLOT_0);
				break;
			case NPC_ACTION_PUNCH_FIRST_LIVING_PC: decision.action = Action::PunchFirst; break;
			case NPC_ACTION_PROMPT_PLAYER_TO_LIE: decision.action = Action::Ask; break;
			case NPC_ACTION_REMOVE_JOE_QUEEN: decision.action = Action::QueenAndJoeLeave; break;
			case NPC_ACTION_REMOVE_ELLIOT_END_MEANWHILE: decision.action = Action::ElliotLeavesAndEnds; break;
			case NPC_ACTION_ENDGAME_STATE_1:
				if (gubQuest[QUEST_CREATURES] == QUESTINPROGRESS) return next(DEREK, DerekWarns);
				decision.action = Action::End;
				break;
			case NPC_ACTION_END_MEANWHILE:
			case NPC_ACTION_ENDGAME_STATE_2: decision.action = Action::End; break;
			case NPC_ACTION_NO_SCI_FI_END_MEANWHILE:
				if (gGameOptions.ubGameStyle == STYLE_REALISTIC || !gGameExternalOptions.fEnableCrepitus)
					decision.action = Action::End;
				else return next(QUEEN, 8);
				break;
			case NPC_ACTION_TRIGGER_QUEEN_BY_CITIES_CONTROLLED:
			{
				const INT32 towns = GetNumberOfWholeTownsUnderControlButExcludeCity(OMERTA);
				return next(QUEEN, towns >= 2 && towns <= 5 ? 5 + towns : 11);
			}
			case NPC_ACTION_TRIGGER_QUEEN_BY_SAM_SITES_CONTROLLED:
			{
				const INT32 sites = GetNumberOfSAMSitesUnderPlayerControl();
				if (sites >= 0 && sites <= 3) return next(QUEEN, sites <= 1 ? 7 : 6 + sites);
				break;
			}
			case NPC_ACTION_TRIGGER_ELLIOT_BY_BATTLE_RESULT:
				return next(ELLIOT, gTacticalStatus.fLastBattleWon ? 6 : 8);
			case NPC_ACTION_TRIGGER_ELLIOT_BY_SAM_DISABLED:
				return IsThereAFunctionalSAMSiteInSector(gTacticalStatus.ubLastBattleSectorX,
					gTacticalStatus.ubLastBattleSectorY, 0) ? next(QUEEN, 6) : next(ELLIOT, 2);
			case NPC_ACTION_ELLIOT_DECIDE_WHICH_QUOTE_FOR_PLAYER_ATTACK:
				return next(ELLIOT, DidFirstBattleTakePlaceInThisTown(DRASSEN) ? 2 :
					DidFirstBattleTakePlaceInThisTown(CAMBRIA) ? 3 : 1);
			case NPC_ACTION_QUEEN_DECIDE_WHICH_QUOTE_FOR_PLAYER_ATTACK:
				return next(QUEEN, DidFirstBattleTakePlaceInThisTown(DRASSEN) ? 8 : 9);
			default: break;
		}
		return decision;
	}

private:
	struct Script { std::unique_ptr<Records> stock; std::vector<CoopSceneRecord> records; };
	std::map<std::uint8_t, Script> scripts_;
};

// Who is here and what each of them saw.
struct Watcher
{
	PeerIdentity player{};
	std::uint64_t here = 0;
	std::uint64_t seen = 0;
};

struct State
{
	CoopScene scene;
	std::unique_ptr<SceneHost> host;
	std::unique_ptr<CoopSceneScript> script;
	// The number that could not be shown: the players read the box as before.
	std::uint64_t refused = 0;
	std::uint64_t playingSince = 0, askedSince = 0;
	// Since when the queen is dead, and the campaign won.
	std::uint64_t deadSince = 0, wonSince = 0;
	// This server process has seen the queen alive, and the campaign not won: one won long
	// ago and opened again does not end once more.
	bool queenLived = false, wentOn = false;
	// The people have cheered, and the campaign goes on.
	bool cheered = false;
	std::vector<Watcher> watchers;
	CoopLanding landing;
	CoopPicture picture;
	CoopBoxing boxing;
};
State& Stage()
{
	static State state;
	return state;
}

Watcher* WatcherOf(State& state, const PeerIdentity& player)
{
	const auto found = std::find_if(state.watchers.begin(), state.watchers.end(),
		[&](const Watcher& watcher) { return watcher.player == player; });
	return found == state.watchers.end() ? nullptr : &*found;
}

std::uint8_t Palette(const PaletteRepID& name) noexcept
{
	UINT8 index = 0;
	return GetPaletteRepIndexFromID(name, &index) ? index : std::uint8_t{255};
}

CoopScenePerson PersonFromProfile(UINT8 profile)
{
	const MERCPROFILESTRUCT& from = gMercProfiles[profile];
	CoopScenePerson person;
	person.profile = profile;
	person.body = from.ubBodyType;
	person.voice = static_cast<std::uint16_t>(from.usVoiceIndex);
	person.face = DedicatedCoopFaceOf(profile, nullptr);
	if (profile == ELLIOT) person.shotVariant = ElliotShot;
	person.palettes = {Palette(from.HAIR), Palette(from.SKIN), Palette(from.VEST), Palette(from.PANTS)};
	for (std::size_t i = 0; i < NICKNAME_LENGTH && from.zNickname[i] && person.name.size() < MaximumCoopSceneName; ++i)
		person.name.push_back(static_cast<wchar_t>(from.zNickname[i]));
	return person;
}

CoopScenePerson PersonFromActor(const TacticalActor& actor)
{
	CoopScenePerson person = PersonFromProfile(actor.identity().profile());
	person.files = CoopSceneVoice::Merc;
	person.body = actor.identity().bodyType();
	person.face = DedicatedCoopFaceOf(actor.identity().profile(), &actor);
	return person;
}

// The map's file, as MAPS holds it; empty when the installation has none.
std::string MapFile(INT16 x, INT16 y, bool meanwhile)
{
	if (x < 1 || x > 16 || y < 1 || y > 16) return {};
	char name[32];
	std::snprintf(name, sizeof(name), "%c%d", 'a' + y - 1, int(x));
	for (const char* const end : {"_m.dat", ".dat"})
	{
		if (!meanwhile && end[0] == '_') continue;
		const std::string file = std::string(name) + end;
		std::string path = "MAPS\\" + file;
		if (FileExists(path.data())) return file;
	}
	return {};
}

// The map, read without loading it; null when it cannot be.
std::unique_ptr<FullEngineCoopClientPresentationMapPlan> ReadMap(const std::string& map, INT16 x, INT16 y)
{
	TacticalSectorSnapshot sector;
	sector.x = x;
	sector.y = y;
	sector.z = 0;
	sector.loaded = true;
	if (!AssignTacticalMapAssetKey(sector.mapAssetKey, map.c_str(), map.size() + 1)) return nullptr;
	TacticalWorldDimensions size;
	size.columns = size.rows = CoopSceneMapSide;
	auto plan = std::make_unique<FullEngineCoopClientPresentationMapPlan>();
	const auto read = ReadFullEngineCoopClientPresentationMapAsset(sector, size, *plan);
	if (read != FullEngineCoopClientPresentationMapPlanResult::Success)
	{
		std::printf("[dedicated] scene map %s cannot be read: %s\n", map.c_str(),
			FullEngineCoopClientPresentationMapPlanResultName(read));
		return nullptr;
	}
	return plan;
}

// The daylight of this hour (not that of the desert the players may be in, which stock
// makes brighter), and the lamps LoadMapLights would switch on.
void LightScene(const FullEngineCoopClientPresentationMapPlan& plan, CoopScene& scene)
{
	static_assert(sizeof(LIGHT_SPRITE) == 24 && sizeof(SGPPaletteEntry) == 4, "a map's lamps are written as they were in 1999");
	scene.light = (std::max<UINT8>)((std::min<UINT8>)(gubEnvLightValue, TacticalWorldLightingSnapshot::Darkest),
		TacticalWorldLightingSnapshot::Brightest);
	const auto& section = plan.section(FullEngineCoopClientPresentationMapSection::WorldLights);
	if (!section.present || !section.validFor(plan.bytes().size())) return;
	const std::uint8_t* at = plan.bytes().data() + section.offset;
	const std::uint8_t* const end = at + section.size;
	const auto left = [&] { return static_cast<std::size_t>(end - at); };
	if (!left() || left() < 1 + *at * sizeof(SGPPaletteEntry) + 2) return;
	at += 1 + *at * sizeof(SGPPaletteEntry);
	const unsigned count = at[0] | at[1] << 8;
	at += 2;
	const UINT32 hour = GetWorldHour();
	const bool night = hour >= NIGHT_TIME_LIGHT_START_HOUR || hour < NIGHT_TIME_LIGHT_END_HOUR;
	const bool evening = hour >= PRIME_TIME_LIGHT_START_HOUR;
	for (unsigned i = 0; i < count && left() > sizeof(LIGHT_SPRITE); ++i)
	{
		LIGHT_SPRITE lamp;
		std::memcpy(&lamp, at, sizeof(lamp));
		at += sizeof(lamp);
		const std::size_t letters = *at++;
		if (left() < letters) return;
		CoopLampShapeName name{};
		std::memcpy(name.data(), at, (std::min)(letters, name.size() - 1));
		at += letters;
		const bool burns = (lamp.uiFlags & LIGHT_PRIMETIME && evening) || (lamp.uiFlags & LIGHT_NIGHTTIME && night) ||
			!(lamp.uiFlags & (LIGHT_PRIMETIME | LIGHT_NIGHTTIME));
		if (!burns || lamp.iX < 0 || lamp.iX >= CoopSceneMapSide || lamp.iY < 0 || lamp.iY >= CoopSceneMapSide ||
			!ValidCoopLampShapeName(name)) continue;
		const auto known = std::find(scene.lampShapes.begin(), scene.lampShapes.end(), name);
		const std::size_t shape = static_cast<std::size_t>(known - scene.lampShapes.begin());
		if (known == scene.lampShapes.end())
		{
			if (shape == MaximumCoopLampShapes) continue;
			scene.lampShapes.push_back(name);
		}
		const CoopLamp one{static_cast<std::uint16_t>(lamp.iX), static_cast<std::uint16_t>(lamp.iY), static_cast<std::uint8_t>(shape), false};
		// Two equal lamps on one tile give no more light than one.
		if (scene.lamps.size() < MaximumCoopSceneLamps && std::find(scene.lamps.begin(), scene.lamps.end(), one) == scene.lamps.end())
			scene.lamps.push_back(one);
	}
}

// Where the map's maker put these people; whoever has no place there keeps -1.
bool PlacePeople(const FullEngineCoopClientPresentationMapPlan& plan, std::vector<CoopScenePerson>& people)
{
	const auto& section = plan.section(FullEngineCoopClientPresentationMapSection::Placements);
	if (!section.present || !section.validFor(plan.bytes().size())) return true;
	std::vector<std::uint8_t> bytes(plan.bytes().begin() + section.offset,
		plan.bytes().begin() + section.offset + section.size);
	INT8* at = reinterpret_cast<INT8*>(bytes.data());
	const FLOAT major = plan.header().majorVersion;
	for (unsigned i = 0; i < plan.placementCount(); ++i)
	{
		BASIC_SOLDIERCREATE_STRUCT basic;
		if (!basic.Load(&at, major)) return false;
		if (!basic.fDetailedPlacement) continue;
		auto detailed = std::make_unique<SOLDIERCREATE_STRUCT>();
		if (!detailed->Load(&at, major, plan.header().minorVersion)) return false;
		for (CoopScenePerson& person : people)
			if (person.files == CoopSceneVoice::Npc && person.profile == detailed->ubProfile)
			{
				person.grid = basic.usStartingGridNo;
				person.direction = basic.ubDirection & 7u;
			}
	}
	return true;
}

// Stock's Meanwhile that waits for an answer, read from its people's scripts.
bool BuildMeanwhile(const DedicatedCoopMeanwhileNotice& notice, State& state)
{
	CoopScene scene;
	scene.number = NumberBase() | (notice.id & NoticeMask);
	scene.kind = CoopSceneKind::Meanwhile;
	scene.scene = notice.scene;
	if (notice.scene >= NUM_MEANWHILES) return false;
	const bool prison = notice.scene == INTERROGATION;
	// Stock's box asks before every scene; nobody walks out of the interrogation.
	scene.stage = CoopSceneStage::Asked;
	scene.mayLeave = !prison;
	const INT16 x = prison ? gModSettings.ubMeanwhileInterrogatePOWSectorX : gModSettings.ubMeanwhilePalaceSectorX;
	const INT16 y = prison ? gModSettings.ubMeanwhileInterrogatePOWSectorY : gModSettings.ubMeanwhilePalaceSectorY;
	scene.map = MapFile(x, y, !prison);
	scene.camera = gusMeanWhileGridNo[notice.scene];

	auto host = std::make_unique<SceneHost>();
	const bool joe = prison || notice.scene == OUTSKIRTS_MEDUNA;
	if (scene.map.empty() || !host->add(QUEEN, gubAlternateNPCFileNumsForQueenMeanwhiles[notice.scene]) ||
		!host->add(ELLIOT, gubAlternateNPCFileNumsForElliotMeanwhiles[notice.scene]) || (joe && !host->add(JOE, JOE)))
		return false;
	scene.people = {PersonFromProfile(QUEEN), PersonFromProfile(ELLIOT)};
	if (joe) scene.people.push_back(PersonFromProfile(JOE));
	const auto plan = ReadMap(scene.map, x, y);
	if (!plan || !PlacePeople(*plan, scene.people)) return false;
	LightScene(*plan, scene);
	for (const CoopScenePerson& person : scene.people)
		if (person.grid < 0) return false;
	CoopSceneRoles roles;
	roles.queen = QUEEN;
	roles.elliot = ELLIOT;
	roles.joe = JOE;
	if (prison)
		for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
		{
			const TacticalActor* const actor = GetJa2SoldierRepository().resolve(id.i);
			if (!actor || !actor->roster().active() || actor->assignment().current() != ASSIGNMENT_POW ||
				actor->vitals().health() <= 0 || actor->identity().profile() == NO_PROFILE ||
				actor->deployment().sectorX() != x || actor->deployment().sectorY() != y) continue;
			for (std::size_t place = 0; place < roles.prisoners.size(); ++place)
				if (actor->deployment().strategicInsertionData() == gModSettings.iMeanwhileInterrogatePOWGridNo[place] &&
					roles.prisoners[place] == CoopSceneNobody)
				{
					CoopScenePerson prisoner = PersonFromActor(*actor);
					prisoner.grid = gModSettings.iMeanwhileInterrogatePOWGridNo[place];
					prisoner.direction = SOUTHWEST;
					roles.prisoners[place] = static_cast<std::uint8_t>(scene.people.size());
					roles.awake[place] = actor->vitals().health() >= OKLIFE;
					scene.people.push_back(std::move(prisoner));
					break;
				}
		}
	auto script = std::make_unique<CoopSceneScript>(*host, scene.people, roles, NPC_ACTION_TURN_TO_FACE_NEAREST_MERC);
	if (!script->run(notice.npc, static_cast<std::uint8_t>(notice.triggerEvent))) return false;
	scene.beats = script->beats();
	scene.complete = !script->asking();
	if (!ValidCoopScene(scene)) return false;
	state.scene = std::move(scene);
	state.host = std::move(host);
	state.script = std::move(script);
	return true;
}

// The last scene: the people cheer, every merc says goodbye, then the film. While the
// creatures still have their queen the people cheer, and ask the squad to go on.
bool BuildEnding(State& state, bool won)
{
	CoopScene scene;
	scene.number = NumberBase() | (won ? EndingNumber : CheeringNumber);
	scene.kind = CoopSceneKind::Ending;
	scene.stage = CoopSceneStage::Playing;
	scene.film = won;
	const UINT8 miguel = CampaignMercenaryPolicy(GetGameContext().capabilities()).profile(CampaignProfileCode::Role::Miguel);
	scene.miguelDead = gMercProfiles[miguel].bMercStatus == MERC_IS_DEAD;
	scene.skyriderDead = gMercProfiles[SKYRIDER].bMercStatus == MERC_IS_DEAD;
	const INT16 x = gModSettings.ubEndGameVictorySectorX, y = gModSettings.ubEndGameVictorySectorY;
	scene.map = MapFile(x, y, false);
	scene.camera = gModSettings.iEndGameVictoryGridNo;
	if (scene.map.empty() || scene.camera <= 0 || scene.camera >= CoopSceneMapSide * CoopSceneMapSide) return false;

	const auto plan = ReadMap(scene.map, x, y);
	if (!plan) return false;
	LightScene(*plan, scene);
	auto host = std::make_unique<SceneHost>();
	if (host->add(DEREK, DEREK) && host->add(OLIVER, OLIVER))
	{
		scene.people = {PersonFromProfile(DEREK), PersonFromProfile(OLIVER)};
		if (!PlacePeople(*plan, scene.people)) return false;
		CoopSceneScript script(*host, scene.people, {}, NPC_ACTION_TURN_TO_FACE_NEAREST_MERC);
		if (script.run(DEREK, DerekRecord)) scene.beats = script.beats();
	}
	// The squad stands before them as stock puts it there, the others are only heard.
	static constexpr std::array<std::int32_t, 6> Places{0, CoopSceneMapSide, 1, CoopSceneMapSide + 1,
		2 * CoopSceneMapSide, 2};
	std::vector<const TacticalActor*> mercs;
	for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
	{
		const TacticalActor* const actor = GetJa2SoldierRepository().resolve(id.i);
		if (!actor || !actor->roster().active() || actor->vitals().health() < OKLIFE ||
			actor->identity().profile() == NO_PROFILE || AM_AN_EPC(actor) ||
			(actor->status().flags() & SOLDIER_VEHICLE)) continue;
		mercs.push_back(actor);
	}
	std::stable_sort(mercs.begin(), mercs.end(), [](const TacticalActor* left, const TacticalActor* right) {
		return left->roster().inSector() && !right->roster().inSector();
	});
	std::size_t place = 0;
	for (const TacticalActor* const actor : mercs)
	{
		if (scene.people.size() == MaximumCoopScenePeople) break;
		CoopScenePerson person = PersonFromActor(*actor);
		if (place < Places.size())
		{
			person.grid = scene.camera + Places[place++];
			person.direction = NORTHWEST;
		}
		else if (!won) break;
		CoopSceneBeat goodbye;
		goodbye.kind = CoopSceneBeatKind::Say;
		goodbye.person = static_cast<std::uint8_t>(scene.people.size());
		goodbye.quote = QUOTE_END_GAME_COMMENT;
		scene.people.push_back(std::move(person));
		if (won) scene.beats.push_back(goodbye);
	}
	if (!ValidCoopScene(scene)) return false;
	state.scene = std::move(scene);
	return true;
}

void Forget(State& state)
{
	state.scene = {};
	state.script.reset();
	state.host.reset();
	state.playingSince = state.askedSince = 0;
}

bool Seen(const Watcher& watcher, const State& state) noexcept { return watcher.seen == state.scene.number; }

// What stands now. Called whenever a player's pages are written, so with the players who
// are here; a scene nobody looks at any more, or that takes too long, is over.
void Advance(State& state, std::uint64_t now)
{
	const DedicatedCoopMeanwhileNotice* const notice = PendingDedicatedCoopMeanwhile();
	const std::uint64_t meanwhile = notice ? NumberBase() | (notice->id & NoticeMask) : 0;
	const bool dead = CheckFact(FACT_QUEEN_DEAD, 0) != FALSE, won = DedicatedCoopCampaignWon();
	if (!dead) { state.deadSince = 0; state.queenLived = true; }
	else if (!state.deadSince) state.deadSince = now;
	if (!won) { state.wonSince = 0; state.wentOn = true; }
	else if (!state.wonSince) state.wonSince = now;
	// The last words over her body come first.
	const auto quietAfter = [&](std::uint64_t since) {
		return !notice && now - since >= 2000 && ((!DialogueActive() && DialogueQueueIsEmpty()) || now - since >= 60000);
	};
	const bool endingDue = won && state.wentOn && quietAfter(state.wonSince);
	const std::uint64_t cheering = NumberBase() | CheeringNumber;
	// Her men may still be in the sector: nobody cheers in a fight.
	const bool cheeringDue = dead && !won && state.queenLived && !state.cheered && quietAfter(state.deadSince) &&
		(state.scene.number == cheering || (!IsJa2TacticalCombatActive() && !gTacticalStatus.fEnemyInSector));
	const std::uint64_t due = meanwhile ? meanwhile : endingDue ? NumberBase() | EndingNumber : cheeringDue ? cheering : 0;
	if (state.scene.number && state.scene.number != due) Forget(state);
	if (!due || due == state.refused) return;
	if (!state.scene.number)
	{
		if (!(meanwhile ? BuildMeanwhile(*notice, state) : BuildEnding(state, won)))
		{
			Forget(state);
			state.refused = due;
			std::printf("[dedicated] scene %u cannot be shown; the players read about it instead\n",
				notice ? unsigned(notice->scene) : 255u);
		}
		else
		{
			if (state.scene.stage == CoopSceneStage::Playing) state.playingSince = now;
			std::printf("[dedicated] scene ready: number=%llu; scene=%u; people=%u; beats=%u; map=%s\n",
				static_cast<unsigned long long>(state.scene.number), unsigned(state.scene.scene),
				unsigned(state.scene.people.size()), unsigned(state.scene.beats.size()), state.scene.map.c_str());
		}
		std::fflush(stdout);
		return;
	}
	if (state.scene.stage != CoopSceneStage::Playing || state.scene.number == (NumberBase() | EndingNumber)) return;
	// Nobody answers the queen: they say nothing, and she goes on.
	if (state.script && state.script->asking() && state.askedSince && now - state.askedSince >= LongestQuestionMilliseconds)
	{
		state.askedSince = 0;
		(void)state.script->answer(CoopSceneChoice::No, false);
		CoopScene next = state.scene;
		next.beats = state.script->beats();
		next.complete = !state.script->asking();
		if (ValidCoopScene(next)) state.scene = std::move(next);
		if (state.script->asking()) state.askedSince = now;
	}
	bool anybody = false, watching = false;
	for (const Watcher& watcher : state.watchers)
		if (now - watcher.here <= HereMilliseconds)
		{
			anybody = true;
			watching = watching || !Seen(watcher, state);
		}
	if ((!anybody || watching) && now - state.playingSince < LongestSceneMilliseconds) return;
	if (state.scene.kind == CoopSceneKind::Ending)
	{
		state.cheered = true;
		return;
	}
	if (AcknowledgeDedicatedCoopMeanwhile(notice->id) == DedicatedCoopMeanwhileResult::Applied)
	{
		(void)SetMeanwhileSceneSeen(notice->scene);
		// Stock's NPC_ACTION_SHOOT_ELLIOT: his face stays like that.
		if (std::any_of(state.scene.beats.begin(), state.scene.beats.end(),
			[](const CoopSceneBeat& beat) { return beat.kind == CoopSceneBeatKind::Shoot; }))
			gMercProfiles[ELLIOT].bNPCData = ElliotShotData;
		std::printf("[dedicated] scene seen: id=%llu; scene=%u\n", static_cast<unsigned long long>(notice->id),
			unsigned(notice->scene));
		std::fflush(stdout);
	}
}

bool Watched(const State& state, const PeerIdentity& except, std::uint64_t now)
{
	return std::any_of(state.watchers.begin(), state.watchers.end(), [&](const Watcher& watcher) {
		return watcher.player != except && now - watcher.here <= HereMilliseconds && !Seen(watcher, state);
	});
}

template <class Value, class Write>
void Page(CoopBookPublisher& book, std::uint8_t number, bool shown, const Value& value, Write write)
{
	CoopBookWriter writer;
	if (shown) write(writer, value);
	(void)book.write(CoopBookChapter::Scenes, number, writer.bytes());
}

// The one a click was for, or nothing any more.
CoopBookAnswer Late() { return MakeCoopBookAnswer(CoopBookOutcome::Stale, L"The scene is over."); }
}

void WriteDedicatedCoopScenes(const CoopBookView& view, CoopBookPublisher& book)
{
	State& state = Stage();
	const std::uint64_t now = Now();
	Watcher* watcher = WatcherOf(state, view.player);
	if (!watcher)
	{
		// Players who left for good make room for others.
		state.watchers.erase(std::remove_if(state.watchers.begin(), state.watchers.end(), [&](const Watcher& old) {
			return now - old.here > 60u * 60u * 1000u; }), state.watchers.end());
		state.watchers.push_back({view.player, now, 0});
		watcher = &state.watchers.back();
	}
	watcher->here = now;
	Advance(state, now);
	watcher = WatcherOf(state, view.player);

	const bool seen = watcher && Seen(*watcher, state);
	const bool shown = state.scene.number && !(seen && state.scene.kind == CoopSceneKind::Ending);
	if (shown)
	{
		CoopScene scene = state.scene;
		scene.othersWatch = scene.stage == CoopSceneStage::Playing && Watched(state, view.player, now);
		Page(book, CoopScenePage, true, scene, WriteCoopScene);
	}
	else Page(book, CoopScenePage, false, state.scene, WriteCoopScene);

	if (view.tactical && state.landing.number && !state.landing.worldGeneration) state.landing.worldGeneration = view.worldGeneration;
	Page(book, CoopLandingPage, view.tactical && state.landing.worldGeneration == view.worldGeneration &&
		ValidCoopLanding(state.landing), state.landing, WriteCoopLanding);
	Page(book, CoopPicturePage, state.picture.number != 0, state.picture, WriteCoopPicture);

	const std::uint8_t boxing = view.tactical ? static_cast<std::uint8_t>(gTacticalStatus.bBoxingState) : std::uint8_t{0};
	if (view.tactical && (state.boxing.worldGeneration != view.worldGeneration || state.boxing.state != boxing))
	{
		if (state.boxing.worldGeneration != view.worldGeneration) state.boxing = {view.worldGeneration, 0, 0};
		// Stock's NPC_ACTION_START_BOXING_MATCH rings the bell and calls the fighters to the ring.
		if (boxing != state.boxing.state && boxing == BOXING_WAITING_FOR_PLAYER) ++state.boxing.bells;
		state.boxing.state = boxing;
	}
	Page(book, CoopBoxingPage, view.tactical && (state.boxing.state || state.boxing.bells), state.boxing, WriteCoopBoxing);
}

CoopBookAnswer PlayDedicatedCoopScene(const CoopBookView&, const CoopBookOrder& order)
{
	std::uint64_t number = 0;
	CoopBookReader reader(order.bytes);
	if (!ReadCoopSceneNumber(reader, number)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	State& state = Stage();
	if (!state.scene.number || state.scene.number != number) return Late();
	// Both may press OK at the same moment.
	if (state.scene.stage == CoopSceneStage::Playing) return MakeCoopBookAnswer(CoopBookOutcome::Applied);
	state.scene.stage = CoopSceneStage::Playing;
	state.playingSince = Now();
	state.askedSince = state.script && state.script->asking() ? state.playingSince : 0;
	return MakeCoopBookAnswer(CoopBookOutcome::Applied);
}

CoopBookAnswer SeenDedicatedCoopScene(const CoopBookView& view, const CoopBookOrder& order)
{
	std::uint64_t number = 0;
	CoopBookReader reader(order.bytes);
	if (!ReadCoopSceneNumber(reader, number)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	State& state = Stage();
	Watcher* const watcher = WatcherOf(state, view.player);
	// Over already is what this player asks for.
	if (!watcher || !state.scene.number || state.scene.number != number || state.scene.stage != CoopSceneStage::Playing)
		return MakeCoopBookAnswer(CoopBookOutcome::Applied);
	watcher->seen = number;
	return MakeCoopBookAnswer(CoopBookOutcome::Applied);
}

CoopBookAnswer AnswerDedicatedCoopScene(const CoopBookView&, const CoopBookOrder& order)
{
	CoopSceneAnswer answer;
	CoopBookReader reader(order.bytes);
	if (!ReadCoopSceneAnswer(reader, answer)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	State& state = Stage();
	if (!state.scene.number || state.scene.number != answer.number || state.scene.stage != CoopSceneStage::Playing ||
		!state.script) return Late();
	if (!state.script->asking() || answer.beat + 1u != state.scene.beats.size())
		return MakeCoopBookAnswer(CoopBookOutcome::Stale, L"The other player has answered already.");
	bool believed = false;
	if (answer.choice == CoopSceneChoice::Lie)
	{
		// Stock lets the best talker among the prisoners try it.
		TacticalActor* liar = nullptr;
		INT32 best = -1;
		for (const CoopScenePerson& person : state.scene.people)
		{
			if (person.files != CoopSceneVoice::Merc) continue;
			TacticalActor* const actor = FindSoldierByProfileID(person.profile, TRUE);
			if (!actor || actor->vitals().health() < OKLIFE || actor->vitals().breath() < OKBREATH) continue;
			const INT32 skill = EffectiveWisdom(actor) + EffectiveLeadership(actor);
			if (skill > best) { best = skill; liar = actor; }
		}
		believed = liar && SkillCheck(liar, LIE_TO_QUEEN_CHECK, 0) >= 0;
	}
	if (!state.script->answer(answer.choice, believed)) return Late();
	CoopScene next = state.scene;
	next.beats = state.script->beats();
	next.complete = !state.script->asking();
	if (!ValidCoopScene(next)) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	state.scene = std::move(next);
	state.askedSince = state.script->asking() ? Now() : 0;
	return MakeCoopBookAnswer(CoopBookOutcome::Applied);
}

bool DedicatedCoopCampaignWon() noexcept
{
	return CheckFact(FACT_QUEEN_DEAD, 0) != FALSE && gubQuest[QUEST_CREATURES] != QUESTINPROGRESS;
}

bool DedicatedCoopSceneHoldsClock() noexcept
{
	const State& state = Stage();
	return state.scene.number == (NumberBase() | CheeringNumber) && !state.cheered;
}

void NoteDedicatedCoopLanding(INT32 grid, UINT8 direction, const SoldierID* mercs, INT32 count) noexcept
{
	if (!Coop() || !mercs || count <= 0) return;
	try
	{
		CoopLanding landing;
		landing.number = (std::max)(Stage().landing.number, NumberBase()) + 1;
		landing.grid = grid;
		landing.direction = direction & 7u;
		for (INT32 i = 0; i < count && landing.mercs.size() < MaximumCoopLandingMercs; ++i)
		{
			const TacticalActor* const actor = GetJa2SoldierRepository().resolve(mercs[i].i);
			if (!actor || !actor->roster().active()) continue;
			// Without a number nobody could find them; the others still land.
			if (const TacticalEntityId id = GetJa2TacticalEntityId(*actor); id.valid()) landing.mercs.push_back(id);
		}
		// The world they land in has just been loaded; the first page that shows it knows its number.
		if (!landing.mercs.empty()) Stage().landing = std::move(landing);
	}
	catch (...) {}
}

void NoteDedicatedCoopSmile() noexcept
{
	if (!Coop()) return;
	try
	{
		CoopPicture& picture = Stage().picture;
		picture.number = (std::max)(picture.number, NumberBase()) + 1;
		picture.kind = CoopPictureKind::Brothel;
	}
	catch (...) {}
}
