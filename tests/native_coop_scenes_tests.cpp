// The shared book's chapter Scenes on the real engine: stock's own rules for who says
// what, over scripts and maps written here, no installed game and no client.
#include "DedicatedCoopMeanwhile.h"
#include "DedicatedCoopScenes.h"
#include "DedicatedServerOptions.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Animation Data.h"
#include "Assignments.h"
#include "CampaignClockAdapter.h"
#include "Dialogue Control.h"
#include "FileMan.h"
#include "Game Clock.h"
#include "Interface.h"
#include "interface Dialogue.h"
#include "lighting.h"
#include "Meanwhile.h"
#include "MemMan.h"
#include "NPC.h"
#include "Overhead.h"
#include "Quests.h"
#include "random.h"
#include "screenids.h"
#include "Soldier Create.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "connect.h"
#include "gameloop.h"
#include "strategicmap.h"
#include <Engine/Core/SimulationRandom.h>
#include <Multiplayer/CoopScenes.h>
#include <vfs/Core/vfs.h>
#include <vfs/Core/Location/vfs_directory_tree.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "unexpected shutdown: %s\n", message ? message : ""); std::exit(1); }
extern UINT8 gubAlternateNPCFileNumsForQueenMeanwhiles[];
extern UINT8 gubAlternateNPCFileNumsForElliotMeanwhiles[];

using namespace CoopSession;
namespace
{
int failures = 0;
void Check(int line, bool passed, const char* what)
{
	if (passed) return;
	++failures;
	std::printf("FAIL %d: %s\n", line, what);
}
#define CHECK(...) Check(__LINE__, __VA_ARGS__)

constexpr UINT8 Merc = 5;

// What a script's record says when it says nothing.
constexpr UINT16 NoFact = MAX_FACTS - 1;
constexpr UINT8 Nobody = 255;

struct Script
{
	std::vector<NPCQuoteInfo> records;

	Script()
	{
		NPCQuoteInfo empty{};
		empty.usFactMustBeTrue = empty.usFactMustBeFalse = empty.usSetFactTrue = NoFact;
		empty.ubQuest = empty.ubStartQuest = empty.ubEndQuest = Nobody;
		empty.ubLastDay = empty.ubOpinionRequired = Nobody;
		empty.ubQuoteNum = empty.ubTriggerNPC = empty.ubTriggerNPCRec = Nobody;
		empty.sRequiredGridNo = empty.usGoToGridNo = -1;
		records.assign(NUM_NPC_QUOTE_RECORDS, empty);
	}
	NPCQuoteInfo& line(std::size_t record, UINT8 quote)
	{
		records[record].ubQuoteNum = quote;
		records[record].ubNumQuotes = 1;
		return records[record];
	}
	void save(const std::filesystem::path& folder, unsigned number) const
	{
		char name[16];
		std::snprintf(name, sizeof(name), "%03u.npc", number);
		std::ofstream file(folder / name, std::ios::binary);
		file.write("B113", 4);
		file.write(reinterpret_cast<const char*>(records.data()), static_cast<std::streamsize>(records.size() * sizeof(NPCQuoteInfo)));
		CHECK(file.good(), "a script is written");
	}
};

struct Standing { UINT8 profile; INT32 grid; UINT8 direction; };

// An empty sector of today's format with these people and three lamps in it: one that
// always burns, one for the night, one for the evening.
void SaveMap(const std::filesystem::path& file, const std::vector<Standing>& people)
{
	static_assert(sizeof(BASIC_SOLDIERCREATE_STRUCT) == 64, "a map's placement");
	constexpr std::size_t Cells = 160 * 160, DetailedBytes = 263;
	std::vector<char> bytes;
	const auto add = [&](const auto& value) {
		const char* const from = reinterpret_cast<const char*>(&value);
		bytes.insert(bytes.end(), from, from + sizeof(value));
	};
	const auto skip = [&](std::size_t count) { bytes.resize(bytes.size() + count, 0); };
	add(8.0f); add(UINT8{31}); add(INT32{160}); add(INT32{160});
	add(UINT32{0x1fd}); add(INT32{0}); add(UINT32{0});
	skip(Cells * 2);      // heights
	skip(Cells * 4);      // how many pictures lie on a tile: none
	skip(Cells * 2);      // rooms
	add(UINT32{0});       // items
	skip(3);              // basement, caves, light
	add(UINT8{0});        // light colours
	add(UINT16{3});
	INT16 column = 70;
	for (const UINT32 burns : {UINT32{0}, UINT32{LIGHT_NIGHTTIME}, UINT32{LIGHT_PRIMETIME}})
	{
		LIGHT_SPRITE lamp{};
		lamp.iX = column++;
		lamp.iY = 76;
		lamp.uiFlags = burns;
		add(lamp);
		add(UINT8{10});
		bytes.insert(bytes.end(), {'L', '-', 'R', '0', '3', '.', 'L', 'H', 'T', '\0'});
	}
	for (int place = 0; place < 6; ++place) add(INT32{-1});
	add(static_cast<UINT16>(people.size())); add(UINT8{31}); skip(5);
	for (const Standing& person : people)
	{
		BASIC_SOLDIERCREATE_STRUCT basic{};
		basic.fDetailedPlacement = TRUE;
		basic.usStartingGridNo = person.grid;
		basic.bTeam = CIV_TEAM;
		basic.ubDirection = person.direction;
		add(basic);
		const std::size_t detailed = bytes.size();
		skip(DetailedBytes);
		bytes[detailed + 1] = static_cast<char>(person.profile);
		add(INT32{0});    // nothing carried
	}
	add(UINT16{0});       // ways out
	add(UINT8{0});        // doors
	skip(8 * 4);          // edges
	add(UINT8{0});        // schedules
	std::ofstream out(file, std::ios::binary);
	out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
	CHECK(out.good(), "a map is written");
}

CoopBookView ViewOf(std::uint8_t number)
{
	CoopBookView view;
	view.player[0] = number;
	view.strategic = true;
	return view;
}

std::vector<std::uint8_t> PageOf(const CoopBookView& view, std::uint8_t number)
{
	CoopBookPublisher book;
	WriteDedicatedCoopScenes(view, book);
	std::vector<std::uint8_t> bytes;
	book.flush({}, 1, [&](const std::uint8_t* data, std::size_t size) {
		CoopBookPage page;
		if (DecodeCoopBookPage(data, size, page) && page.chapter == CoopBookChapter::Scenes && page.number == number) bytes = page.bytes;
		return true;
	});
	return bytes;
}

// What this player's screen gets; number 0 = no scene.
CoopScene SceneOf(const CoopBookView& view)
{
	const auto bytes = PageOf(view, CoopScenePage);
	CoopScene scene;
	if (bytes.empty()) return scene;
	CoopBookReader reader(bytes);
	CHECK(ReadCoopScene(reader, scene) && scene.number, "every scene the server writes can be read");
	return scene;
}

CoopBookOutcome Send(const CoopBookView& view, std::uint16_t kind, std::uint64_t number)
{
	CoopBookWriter out;
	WriteCoopSceneNumber(out, number);
	CoopBookOrder order;
	order.kind = kind;
	order.bytes = out.bytes();
	return (kind == CoopScenePlayOrder ? PlayDedicatedCoopScene(view, order) : SeenDedicatedCoopScene(view, order)).outcome;
}
CoopBookOutcome Answer(const CoopBookView& view, const CoopSceneAnswer& answer)
{
	CoopBookWriter out;
	WriteCoopSceneAnswer(out, answer);
	CoopBookOrder order;
	order.kind = CoopSceneAnswerOrder;
	order.bytes = out.bytes();
	return AnswerDedicatedCoopScene(view, order).outcome;
}

std::string Told(const CoopScene& scene)
{
	std::string told;
	for (const CoopSceneBeat& beat : scene.beats)
	{
		if (!told.empty()) told += ' ';
		told += std::to_string(int(scene.people[beat.person].profile));
		if (beat.kind == CoopSceneBeatKind::Say) told += ":" + std::to_string(beat.quote);
		else if (beat.kind == CoopSceneBeatKind::Walk) told += ">" + std::to_string(beat.grid);
		else if (beat.kind == CoopSceneBeatKind::Ask) told += "?";
		else if (beat.kind == CoopSceneBeatKind::Slap) told += "!";
		else told += "#";
	}
	return told;
}

void Prepare(const std::filesystem::path& root)
{
	const auto scripts = root / "NPCData", maps = root / "MAPS";
	std::filesystem::create_directories(scripts);
	std::filesystem::create_directories(maps);
	std::filesystem::create_directories(root / "TEMP");
	{
		// Like stock's: she walks up to him first and says her first line there; he answers
		// and comes, she slaps him; what he says where he arrived, and her last word, end it.
		Script queen, elliot;
		queen.records[0].usGoToGridNo = 12240;
		NPCQuoteInfo& first = queen.line(4, 4);
		first.sRequiredGridNo = 12240;
		first.ubTriggerNPC = ELLIOT;
		first.ubTriggerNPCRec = 0;
		NPCQuoteInfo& comes = elliot.line(0, 2);
		comes.usGoToGridNo = 12250;
		comes.ubTriggerNPC = QUEEN;
		comes.ubTriggerNPCRec = 1;
		elliot.line(1, 3).sRequiredGridNo = 12250;
		queen.line(1, 5).sActionData = -NPC_ACTION_SLAP;
		// Stock takes the first record that fits: this one waits for something else.
		NPCQuoteInfo& notNow = queen.line(2, 9);
		notNow.ubApproachRequired = APPROACH_DONE_SLAPPED;
		notNow.usFactMustBeTrue = FACT_QUEEN_DEAD;
		NPCQuoteInfo& after = queen.line(3, 6);
		after.ubApproachRequired = APPROACH_DONE_SLAPPED;
		after.sActionData = -NPC_ACTION_END_MEANWHILE;
		queen.save(scripts, gubAlternateNPCFileNumsForQueenMeanwhiles[FLOWERS]);
		elliot.save(scripts, gubAlternateNPCFileNumsForElliotMeanwhiles[FLOWERS]);
	}
	{
		Script queen, elliot, joe;
		queen.line(0, 10).sActionData = -NPC_ACTION_PROMPT_PLAYER_TO_LIE;
		queen.line(1, 11).sActionData = -NPC_ACTION_END_MEANWHILE;
		queen.line(2, 12).sActionData = -NPC_ACTION_END_MEANWHILE;
		queen.line(3, 13).sActionData = -NPC_ACTION_END_MEANWHILE;
		queen.save(scripts, gubAlternateNPCFileNumsForQueenMeanwhiles[INTERROGATION]);
		elliot.save(scripts, gubAlternateNPCFileNumsForElliotMeanwhiles[INTERROGATION]);
		joe.save(scripts, JOE);
	}
	{
		Script derek, oliver;
		NPCQuoteInfo& cheers = derek.line(6, 1);
		cheers.ubTriggerNPC = OLIVER;
		cheers.ubTriggerNPCRec = 6;
		oliver.line(6, 2).sActionData = -NPC_ACTION_ENDGAME_STATE_1;
		derek.line(8, 3).sActionData = -NPC_ACTION_ENDGAME_STATE_2;
		derek.save(scripts, DEREK);
		oliver.save(scripts, OLIVER);
	}
	SaveMap(maps / "p3_m.dat", {{QUEEN, 12239, 3}, {ELLIOT, 12249, 7}});
	SaveMap(maps / "n7.dat", {{QUEEN, 8000, 3}, {ELLIOT, 8003, 7}, {JOE, 8006, 7}});
	SaveMap(maps / "p3.dat", {{DEREK, 12000, 3}, {OLIVER, 12002, 3}});
}

bool Begin(UINT8 scene, DedicatedCoopMeanwhileState& state)
{
	if (!BeginMeanwhile(scene)) return false;
	CheckForMeanwhileOKStart();
	return state.pending() != nullptr && !state.failure();
}

// The campaign goes on, as the runtime lets it once the players have been told.
bool GoesOn(DedicatedCoopMeanwhileState& state)
{
	return state.acknowledged() && state.pending() &&
		CompleteDedicatedCoopMeanwhile(state.pending()->id) == DedicatedCoopMeanwhileResult::Applied && !state.pending();
}

void Meanwhiles(DedicatedCoopMeanwhileState& state)
{
	const CoopBookView one = ViewOf(1), two = ViewOf(2), late = ViewOf(3);
	CHECK(!SceneOf(one).number && !SceneOf(two).number, "no scene, no page");
	CHECK(Send(one, CoopScenePlayOrder, 1) == CoopBookOutcome::Stale, "nobody plays what is not there");

	gMeanwhileDef[FLOWERS] = {3, 16, 0, FLOWERS, QUEEN};
	CHECK(Begin(FLOWERS, state), "stock's scene waits for the players");
	const CoopScene asked = SceneOf(one);
	CHECK(asked.number && asked.kind == CoopSceneKind::Meanwhile && asked.stage == CoopSceneStage::Asked && asked.mayLeave &&
		asked.scene == FLOWERS && asked.map == "p3_m.dat" && asked.people.size() == 2 && asked.people[0].grid == 12239 &&
		asked.people[0].direction == 3 && asked.people[1].grid == 12249 && asked.people[1].shotVariant == 'e',
		"the room, who is in it and where");
	CHECK(Told(asked) == std::to_string(QUEEN) + ">12240 " + std::to_string(QUEEN) + ":4 " + std::to_string(ELLIOT) + ":2 " +
		std::to_string(ELLIOT) + ">12250 " +
		std::to_string(QUEEN) + ":5 " + std::to_string(QUEEN) + "! " + std::to_string(ELLIOT) + ":3 " + std::to_string(QUEEN) + ":6",
		"what they do and say, by stock's own rules");
	CHECK(asked.lamps.size() == 1 && asked.lampShapes.size() == 1 && asked.lamps[0].column == 70 && asked.lamps[0].row == 76 &&
		std::strcmp(asked.lampShapes[0].data(), "L-R03.LHT") == 0, "by day only the lamp that always burns");
	CHECK(PageOf(one, CoopScenePage) == PageOf(one, CoopScenePage) && SceneOf(two).number == asked.number,
		"both get the same, and nothing changes by itself");
	CHECK(Send(one, CoopScenePlayOrder, asked.number + 1) == CoopBookOutcome::Stale, "an order for another scene does nothing");
	CHECK(Send(one, CoopSceneSeenOrder, asked.number) == CoopBookOutcome::Applied && SceneOf(one).stage == CoopSceneStage::Asked &&
		!state.acknowledged(), "nobody has seen what does not play yet");
	CHECK(Send(one, CoopScenePlayOrder, asked.number) == CoopBookOutcome::Applied &&
		Send(two, CoopScenePlayOrder, asked.number) == CoopBookOutcome::Applied && SceneOf(one).stage == CoopSceneStage::Playing &&
		SceneOf(two).stage == CoopSceneStage::Playing && !state.acknowledged(), "both may say OK, and it plays for both");
	CHECK(Send(one, CoopSceneSeenOrder, asked.number) == CoopBookOutcome::Applied && SceneOf(one).othersWatch &&
		!SceneOf(two).othersWatch && !state.acknowledged(), "who is through waits for the other");
	const CoopScene joined = SceneOf(late);
	CHECK(joined.number == asked.number && joined.beats.size() == asked.beats.size(), "who comes in the middle sees it from its beginning");
	CHECK(Send(two, CoopSceneSeenOrder, asked.number) == CoopBookOutcome::Applied, "the second one is through");
	(void)SceneOf(two);
	CHECK(!state.acknowledged(), "the newcomer still looks");
	CHECK(Send(late, CoopSceneSeenOrder, asked.number) == CoopBookOutcome::Applied, "so is the newcomer");
	(void)SceneOf(one);
	CHECK(GoesOn(state), "then the campaign goes on");
	CHECK(!SceneOf(one).number && !SceneOf(two).number, "and the page is empty again");
	CHECK(Send(two, CoopSceneSeenOrder, asked.number) == CoopBookOutcome::Applied && !state.acknowledged() &&
		Send(two, CoopScenePlayOrder, asked.number) == CoopBookOutcome::Stale, "what comes late changes nothing");

	// Skip is the campaign's shared answer; the scene goes away with it.
	CHECK(Begin(FLOWERS, state), "another time");
	const CoopScene again = SceneOf(one);
	CHECK(again.number > asked.number, "a new scene has a new number");
	CHECK(AcknowledgeDedicatedCoopMeanwhile(state.pending()->id) == DedicatedCoopMeanwhileResult::Applied && GoesOn(state) &&
		!SceneOf(one).number, "skipped");

	// No script for this one: the players read the box as before, and nobody waits.
	gMeanwhileDef[CREATURES] = {3, 16, 0, CREATURES, QUEEN};
	CHECK(Begin(CREATURES, state) && !SceneOf(one).number && !SceneOf(one).number && state.pending() && !state.failure(),
		"what cannot be shown is told");
	UnbindDedicatedCoopMeanwhileState(state);
}

void Interrogation(DedicatedCoopMeanwhileState& state)
{
	const CoopBookView one = ViewOf(1), two = ViewOf(2);
	gModSettings.ubMeanwhileInterrogatePOWSectorX = 7;
	gModSettings.ubMeanwhileInterrogatePOWSectorY = 14;
	gModSettings.iMeanwhileInterrogatePOWGridNo[0] = 8010;
	gModSettings.iMeanwhileInterrogatePOWGridNo[1] = 8012;
	gModSettings.iMeanwhileInterrogatePOWGridNo[2] = 8014;
	gMeanwhileDef[INTERROGATION] = {7, 14, 0, INTERROGATION, QUEEN};
	TacticalActor& prisoner = *GetJa2SoldierRepository().resolve(0);
	prisoner.assignment().current() = ASSIGNMENT_POW;
	prisoner.deployment().sectorX() = 7;
	prisoner.deployment().sectorY() = 14;
	prisoner.deployment().sectorZ() = 0;
	prisoner.deployment().strategicInsertionData() = 8012;

	CHECK(Begin(INTERROGATION, state), "a prisoner is there");
	const CoopScene asked = SceneOf(one);
	CHECK(asked.stage == CoopSceneStage::Asked && !asked.mayLeave && asked.people.size() == 4 && asked.people[3].profile == Merc &&
		asked.people[3].files == CoopSceneVoice::Merc && asked.people[3].grid == 8012 && !asked.complete,
		"stock's box asks first; the prisoner stands on their place");
	CHECK(Told(asked) == std::to_string(QUEEN) + ":10 " + std::to_string(QUEEN) + "?", "what follows depends on the answer");
	CoopSceneAnswer answer;
	answer.number = asked.number;
	answer.beat = 1;
	answer.choice = CoopSceneChoice::No;
	CHECK(Answer(one, answer) == CoopBookOutcome::Stale, "nobody answers what was not asked yet");
	CHECK(Send(one, CoopScenePlayOrder, asked.number) == CoopBookOutcome::Applied, "it plays");
	answer.beat = 0;
	CHECK(Answer(one, answer) == CoopBookOutcome::Stale, "an answer to another beat is none");
	answer.beat = 1;
	CHECK(Answer(two, answer) == CoopBookOutcome::Applied, "either player answers");
	answer.choice = CoopSceneChoice::Yes;
	CHECK(Answer(one, answer) == CoopBookOutcome::Stale, "but only the first");
	const CoopScene goesOn = SceneOf(one);
	CHECK(goesOn.complete && Told(goesOn) == Told(asked) + " " + std::to_string(QUEEN) + ":12", "and she goes on with it");
	(void)SceneOf(two);
	CHECK(Send(one, CoopSceneSeenOrder, asked.number) == CoopBookOutcome::Applied &&
		Send(two, CoopSceneSeenOrder, asked.number) == CoopBookOutcome::Applied, "both saw it");
	(void)SceneOf(one);
	CHECK(GoesOn(state) && prisoner.assignment().current() == ASSIGNMENT_POW, "the campaign goes on, and they are still prisoners");
}

void Wait(int milliseconds) { std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds)); }

void Ending()
{
	const CoopBookView one = ViewOf(1), two = ViewOf(2), three = ViewOf(3);
	GetJa2SoldierRepository().resolve(0)->assignment().current() = 0;
	gubQuest[QUEST_CREATURES] = QUESTINPROGRESS;
	CHECK(!SceneOf(one).number && !DedicatedCoopCampaignWon(), "the queen lives");
	gMercProfiles[QUEEN].bMercStatus = MERC_IS_DEAD;
	CHECK(!DedicatedCoopCampaignWon() && !SceneOf(one).number && !DedicatedCoopSceneHoldsClock(),
		"the creatures still have theirs, and her last words come first");
	Wait(2100);
	gTacticalStatus.fEnemyInSector = TRUE;
	CHECK(!SceneOf(one).number, "nobody cheers in a fight");
	gTacticalStatus.fEnemyInSector = FALSE;
	const CoopScene cheers = SceneOf(one);
	CHECK(cheers.kind == CoopSceneKind::Ending && cheers.stage == CoopSceneStage::Playing && !cheers.film && cheers.map == "p3.dat" &&
		Told(cheers) == std::to_string(DEREK) + ":1 " + std::to_string(OLIVER) + ":2 " + std::to_string(DEREK) + ":3" &&
		cheers.people.size() == 3, "the people cheer and ask the squad to go on; nobody says goodbye");
	CHECK(DedicatedCoopSceneHoldsClock() && SceneOf(two).number == cheers.number, "the clock waits for it");
	CHECK(Send(one, CoopSceneSeenOrder, cheers.number) == CoopBookOutcome::Applied && !SceneOf(one).number &&
		SceneOf(two).number == cheers.number && SceneOf(three).number == cheers.number && DedicatedCoopSceneHoldsClock(),
		"one is through");
	CHECK(Send(two, CoopSceneSeenOrder, cheers.number) == CoopBookOutcome::Applied &&
		Send(three, CoopSceneSeenOrder, cheers.number) == CoopBookOutcome::Applied, "and the others");
	(void)SceneOf(two);
	CHECK(!DedicatedCoopSceneHoldsClock() && !SceneOf(one).number && !SceneOf(ViewOf(4)).number, "the campaign goes on, and it was once");

	gubQuest[QUEST_CREATURES] = QUESTDONE;
	CHECK(DedicatedCoopCampaignWon() && !SceneOf(one).number, "now it is won");
	Wait(2100);
	const CoopScene ending = SceneOf(one);
	CHECK(ending.film && ending.number > cheers.number && Told(ending) == std::to_string(DEREK) + ":1 " + std::to_string(OLIVER) + ":2 " +
		std::to_string(Merc) + ":" + std::to_string(QUOTE_END_GAME_COMMENT), "the end, with everybody's goodbye");
	CHECK(!DedicatedCoopSceneHoldsClock(), "the won campaign stops the clock by itself");
	CHECK(Send(one, CoopSceneSeenOrder, ending.number) == CoopBookOutcome::Applied && !SceneOf(one).number &&
		SceneOf(two).number == ending.number && SceneOf(ViewOf(5)).number == ending.number, "everybody sees it once, whenever they come");
}

void Others()
{
	CoopBookView view = ViewOf(1);
	view.strategic = false;
	view.tactical = true;
	view.worldGeneration = 7;
	const auto landingOf = [](const CoopBookView& from) {
		CoopLanding landing;
		const auto bytes = PageOf(from, CoopLandingPage);
		if (bytes.empty()) return landing;
		CoopBookReader reader(bytes);
		CHECK(ReadCoopLanding(reader, landing), "a landing can be read");
		return landing;
	};
	CHECK(!landingOf(view).number, "nobody lands");
	const SoldierID merc{0};
	NoteDedicatedCoopLanding(8000, 4, &merc, 1);
	CHECK(!landingOf(ViewOf(1)).number, "on the map nobody sees a landing");
	const CoopLanding landing = landingOf(view);
	CHECK(landing.number && landing.worldGeneration == 7 && landing.grid == 8000 && landing.direction == 4 && landing.mercs.size() == 1,
		"the players of this sector see who came");
	view.worldGeneration = 8;
	CHECK(!landingOf(view).number, "and those of the next one do not");

	const auto bells = [&] {
		CoopBoxing match;
		const auto bytes = PageOf(view, CoopBoxingPage);
		if (bytes.empty()) return 0;
		CoopBookReader reader(bytes);
		CHECK(ReadCoopBoxing(reader, match), "a match can be read");
		return int(match.bells);
	};
	CHECK(bells() == 0, "no match, no bell");
	gTacticalStatus.bBoxingState = BOXING_WAITING_FOR_PLAYER;
	CHECK(bells() == 1 && bells() == 1, "the bell calls the fighters, once");
	gTacticalStatus.bBoxingState = BOXING;
	CHECK(bells() == 1, "the fight itself rings none");
	gTacticalStatus.bBoxingState = NOT_BOXING;
	CHECK(bells() == 1, "nor its end");
	gTacticalStatus.bBoxingState = BOXING_WAITING_FOR_PLAYER;
	CHECK(bells() == 2, "the next match does");
	gTacticalStatus.bBoxingState = NOT_BOXING;

	CHECK(PageOf(view, CoopPicturePage).empty(), "no smile");
	NoteDedicatedCoopSmile();
	const auto smile = PageOf(view, CoopPicturePage);
	CHECK(!smile.empty() && PageOf(ViewOf(2), CoopPicturePage) == smile, "every player sees the smile");
	NoteDedicatedCoopSmile();
	CHECK(PageOf(view, CoopPicturePage) != smile, "and the next visit is another one");
}
}

int main()
{
	std::setbuf(stdout, nullptr);
	DedicatedServerOptions options;
	options.enabled = true;
	options.mode = DedicatedServerMode::Coop;
	InstallDedicatedServerOptions(options);
	CHECK(InstallGameSimulationRandom(20261226) == GameSimulationRandomInstallError::None, "native RNG installed");
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning() &&
		InitializeMemoryManager(), "native runtime starts");
	if (failures) return 1;
	const auto root = std::filesystem::temp_directory_path() /
		("ja2-scenes-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	Prepare(root);
	auto* profile = new vfs::CVirtualProfile(L"_SCENES_TEST", vfs::Path(root.c_str()), true);
	getVFS()->getProfileStack()->pushProfile(profile);
	auto* tree = new vfs::CDirectoryTree(vfs::Path(""), vfs::Path(root.c_str()));
	CHECK(tree->init(), "private native VFS initialized");
	profile->addLocation(tree);
	CHECK(getVFS()->addLocation(tree, profile) && InitializeFileManager(nullptr), "private native file service mounted");
	if (failures) return 1;

	GetJa2SoldierRepository().initializeSlots();
	ResetJa2TacticalActorRosters();
	gbPlayerNum = OUR_TEAM;
	for (auto& team : gTacticalStatus.Team) team.bFirstID = team.bLastID = SoldierID{0};
	TacticalActor& merc = *GetJa2SoldierRepository().resolve(0);
	merc.identity().id() = SoldierID{0};
	merc.identity().incarnation() = 101;
	merc.identity().profile() = Merc;
	merc.identity().bodyType() = REGMALE;
	merc.roster().team() = OUR_TEAM;
	merc.roster().active() = TRUE;
	merc.roster().inSector() = FALSE;
	merc.deployment().setSector(9, 1, 0);
	merc.vitals().health() = merc.vitals().maximumHealth() = 60;
	merc.vitals().breath() = merc.vitals().maximumBreath() = 100;
	merc.statistics().experienceLevel() = 6;
	merc.statistics().strength() = 80;
	merc.assignment().current() = merc.assignment().previous() = NO_ASSIGNMENT;
	CHECK(AdoptJa2TacticalEntity(merc), "the merc has a number");
	NotifyJa2TacticalWorldUnloaded();
	ClearJa2TacticalWorldSector();
	RestoreJa2TacticalTurnState(0, OUR_TEAM, 0);
	// A quarter past seven on the second day: neither night nor evening.
	InitializeJa2CampaignClock(112560);
	[[maybe_unused]] auto screen = OverrideCurrentScreen(MAP_SCREEN);
	gModSettings.ubMeanwhilePalaceSectorX = gModSettings.ubEndGameVictorySectorX = 3;
	gModSettings.ubMeanwhilePalaceSectorY = gModSettings.ubEndGameVictorySectorY = 16;
	gModSettings.iEndGameVictoryGridNo = 12005;

	{
		auto state = std::make_unique<DedicatedCoopMeanwhileState>();
		CHECK(BindDedicatedCoopMeanwhileState(*state), "one runtime owns the scenes");
		Interrogation(*state);
		Meanwhiles(*state);
	}
	Ending();
	Others();

	ShutdownFileManager();
	vfs::CVirtualFileSystem::shutdownVFS();
	std::error_code ignored;
	std::filesystem::remove_all(root, ignored);
	std::printf("native co-op scenes: %d failures\n", failures);
	return failures ? 1 : 0;
}
