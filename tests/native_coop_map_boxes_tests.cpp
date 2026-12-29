// The co-op server's boxes on the strategic map (Ja2/DedicatedCoopMapBoxes.h) with real
// mercs, groups and the real clock: what each player's pages say, who may answer, and what
// an answer does. --dismiss sends real mercs home, in its own process.
#include "DedicatedCoopMapBoxes.h"
#include "DedicatedCoopQuestions.h"

#include "Animation Data.h"
#include "Assignments.h"
#include "CampaignClockAdapter.h"
#include "CampaignEventAdapter.h"
#include "Campaign Types.h"
#include "DedicatedCoopBattleNotice.h"
#include "DedicatedCoopContract.h"
#include "DedicatedCoopMapOrders.h"
#include "DedicatedCoopSectorExit.h"
#include "DedicatedServerOptions.h"
#include "Dialogue Control.h"
#include "FileMan.h"
#include "Game Clock.h"
#include "Game Event Hook.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Isometric Utils.h"
#include "Map Screen Helicopter.h"
#include "Map Screen Interface.h"
#include "Map Screen Interface Map.h"
#include "MemMan.h"
#include "Merc Contract.h"
#include "Overhead.h"
#include "Quests.h"
#include "SoldierRepository.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "Squads.h"
#include "Strategic Status.h"
#include "Strategic Movement.h"
#include "TacticalActor.h"
#include "TacticalActorEmploymentTypes.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "World Tile Map.h"
#include "worlddef.h"
#include "gameloop.h"
#include "random.h"
#include "screenids.h"
#include "strategic.h"
#include "strategicmap.h"
#include "connect.h"

#include <Engine/Core/SimulationRandom.h>
#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopMapBoxes.h>
#include <vfs/Core/vfs.h>
#include <vfs/Core/vfs_init.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <string>
#include <system_error>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "ShutdownWithErrorBox: %s\n", message ? message : ""); std::exit(1); }
extern BOOLEAN fInMapMode;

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
using Outcome = CoopBookOutcome;
using Bytes = std::vector<std::uint8_t>;

template<std::size_t N> void SetProfileName(CHAR16 (&name)[N], const CHAR16* text)
{
	std::size_t i = 0;
	for (; text[i] && i + 1 < N; ++i) name[i] = text[i];
	name[i] = 0;
}

TacticalActor& Merc(unsigned slot, const CHAR16* name, INT8 squad)
{
	auto& actor = *GetJa2SoldierRepository().resolve(slot);
	actor.identity().id() = SoldierID{static_cast<UINT16>(slot)}; actor.identity().incarnation() = 101 + slot;
	actor.identity().profile() = static_cast<UINT8>(21 + slot); actor.identity().bodyType() = REGMALE;
	actor.roster().active() = TRUE; actor.roster().team() = OUR_TEAM; actor.roster().inSector() = FALSE;
	actor.deployment().setSector(5, 3, 0); actor.deployment().groupId() = 0;
	actor.vitals().health() = 60; actor.vitals().maximumHealth() = 80;
	actor.vitals().breath() = actor.vitals().maximumBreath() = 100;
	actor.statistics().experienceLevel() = 6; actor.statistics().strength() = 100;
	actor.assignment().current() = actor.assignment().previous() = NO_ASSIGNMENT;
	auto& profile = gMercProfiles[actor.identity().profile()];
	SetProfileName(profile.zNickname, name);
	profile.bSex = MALE; profile.Type = PROFILETYPE_AIM; profile.ubFaceIndex = static_cast<UINT8>(21 + slot);
	profile.bLife = 60; profile.bLifeMax = 80;
	SetProfileName(actor.identity().name(), name);
	CHECK(AdoptJa2TacticalEntity(actor), "merc adopted");
	CHECK(AddCharacterToSquad(&actor, squad) && actor.assignment().current() == squad, "merc joins a real squad");
	return actor;
}

// The chapter as one player gets it on a new connection.
struct Pages
{
	std::map<std::uint8_t, Bytes> page;
	bool has(CoopMapBoxesPage number) const { return page.count(CoopMapBoxesPageNumber(number)) != 0; }
	const Bytes& of(CoopMapBoxesPage number) const
	{
		static const Bytes none;
		const auto found = page.find(CoopMapBoxesPageNumber(number));
		return found == page.end() ? none : found->second;
	}
	std::vector<CoopMapNotice> notices() const
	{
		std::vector<CoopMapNotice> value;
		CHECK(ReadCoopMapNotices(of(CoopMapBoxesPage::Notices), value), "the notices can be read");
		return value;
	}
	CoopMapUpdateBox update() const
	{
		CoopMapUpdateBox value;
		if (has(CoopMapBoxesPage::Update)) CHECK(ReadCoopMapUpdateBox(of(CoopMapBoxesPage::Update), value), "the update box can be read");
		return value;
	}
	CoopMapGearQuestion gear() const
	{
		CoopMapGearQuestion value;
		if (has(CoopMapBoxesPage::Gear)) CHECK(ReadCoopMapGearQuestion(of(CoopMapBoxesPage::Gear), value), "the gear question can be read");
		return value;
	}
	CoopMapState map() const
	{
		CoopMapState value;
		CHECK(ReadCoopMapState(of(CoopMapBoxesPage::Map), value), "the map's page can be read");
		return value;
	}
};
Pages PagesFor(const CoopBookView& view)
{
	CoopBookPublisher book;
	WriteDedicatedCoopMapBoxes(view, book);
	TransportPeer line;
	line.value = 8;
	Pages pages;
	std::size_t before = 0;
	do
	{
		before = pages.page.size();
		book.flush(line, 7, [&](const std::uint8_t* bytes, std::size_t size) {
			CoopBookPage page;
			CHECK(DecodeCoopBookPage(bytes, size, page) && page.chapter == CoopBookChapter::MapBoxes, "a page of this chapter");
			if (!page.bytes.empty()) pages.page[page.number] = page.bytes;
			return true;
		});
	} while (pages.page.size() != before);
	return pages;
}

CoopBookView Player(std::uint8_t number)
{
	CoopBookView view;
	view.player[0] = number;
	view.timeLeader = number == 1;
	view.strategic = true;
	return view;
}

template <class Write>
CoopBookOrder Order(std::uint16_t kind, Write write)
{
	CoopBookWriter bytes;
	write(bytes);
	CoopBookOrder order;
	order.kind = kind; order.sessionEpoch = 7; order.number = 1; order.bytes = bytes.bytes();
	return order;
}
Outcome AnswerUpdate(const CoopBookView& view, std::uint32_t number, bool goOn)
{
	return AnswerDedicatedCoopUpdateBox(view, Order(CoopMapBoxesAnswerUpdate, [&](CoopBookWriter& write) { write.u32(number); write.flag(goOn); })).outcome;
}
Outcome Dismiss(const CoopBookView& view, TacticalEntityId merc)
{
	return AskDedicatedCoopDismissal(view, Order(CoopMapBoxesAskToDismiss, [&](CoopBookWriter& write) { WriteCoopMapMerc(write, merc); })).outcome;
}
using Choice = CoopMapGearChoice;
Outcome AnswerGear(const CoopBookView& view, std::uint32_t question, Choice choice, const wchar_t* place)
{
	return AnswerDedicatedCoopLeavingGear(view, Order(CoopMapBoxesAnswerGear,
		[&](CoopBookWriter& write) { WriteCoopMapGearAnswer(write, {question, choice, place}); })).outcome;
}

bool Running(UINT32 mode) { return IsTimeBeingCompressed() && giTimeCompressMode == static_cast<INT32>(mode) && !GamePaused(); }

// Stock's update box: time stops, both players see it, and the first answer counts.
void TestUpdateBox(TacticalActor& ivan, TacticalActor& ice)
{
	const CoopBookView leader = Player(1), other = Player(2);
	const auto news = [&](std::int32_t reason) {
		AddDedicatedCoopUpdateMerc(ivan);
		AddDedicatedCoopUpdateMerc(ice);
		ShowDedicatedCoopUpdateBox(reason);
		StopTimeCompression();
	};
	CHECK(!PagesFor(leader).has(CoopMapBoxesPage::Update), "no box yet");
	ShowDedicatedCoopUpdateBox(2);
	CHECK(!PagesFor(leader).has(CoopMapBoxesPage::Update), "a box without mercs is none");
	CHECK(TrySetWorldlessStrategicTimeCompression(TIME_COMPRESS_30MINS), "time runs");
	news(2);
	CHECK(!IsTimeBeingCompressed(), "time stands still for the news");
	const CoopMapUpdateBox box = PagesFor(leader).update();
	CHECK(box.number && box.reason == 2 && box.mercs.size() == 2 && box.mercs[0].name == L"Ivan" && box.mercs[1].name == L"Ice" &&
		box.mercs[0].life == 60 && box.mercs[0].lifeMax == 80 && box.mercs[0].face == gMercProfiles[ivan.identity().profile()].ubFaceIndex,
		"stock's reason, faces, names and bars");
	CHECK(PagesFor(other).update().number == box.number && PagesFor(other).update().number == box.number,
		"the other player sees the same box, also after coming back");
	CoopBookView battlefield = Player(2);
	battlefield.strategic = false;
	CHECK(!PagesFor(battlefield).has(CoopMapBoxesPage::Update) && PagesFor(battlefield).has(CoopMapBoxesPage::Notices) &&
		AnswerUpdate(battlefield, box.number, true) == Outcome::NotNow, "the box belongs to the map");
	CHECK(AnswerDedicatedCoopUpdateBox(leader, Order(CoopMapBoxesAnswerUpdate, [](CoopBookWriter& write) { write.u8(1); })).outcome ==
		Outcome::Invalid && AnswerUpdate(leader, box.number + 1, true) == Outcome::Applied && PagesFor(leader).update().number == box.number,
		"an answer to nothing leaves the box");

	// Both click in the same moment, once each way round.
	CHECK(AnswerUpdate(other, box.number, true) == Outcome::Applied && Running(TIME_COMPRESS_30MINS), "Continue: time runs on as fast as before");
	CHECK(AnswerUpdate(leader, box.number, false) == Outcome::Applied && Running(TIME_COMPRESS_30MINS), "the second answer comes too late");
	CHECK(!PagesFor(leader).has(CoopMapBoxesPage::Update) && !PagesFor(other).has(CoopMapBoxesPage::Update), "and the box is gone for both");
	news(4);
	const std::uint32_t second = PagesFor(leader).update().number;
	CHECK(second > box.number && AnswerUpdate(leader, second, false) == Outcome::Applied && !IsTimeBeingCompressed() &&
		AnswerUpdate(other, second, true) == Outcome::Applied && !IsTimeBeingCompressed(), "Stop: time stays stopped, whatever comes after it");

	// Two boxes: time waits for the last answer and keeps the first speed.
	CHECK(TrySetWorldlessStrategicTimeCompression(TIME_COMPRESS_60MINS), "time runs again");
	news(1); news(3);
	const std::uint32_t first = PagesFor(leader).update().number;
	CHECK(AnswerUpdate(leader, first, true) == Outcome::Applied && !IsTimeBeingCompressed() && PagesFor(leader).update().number == first + 1 &&
		PagesFor(leader).update().reason == 3, "one box after the other");
	CHECK(AnswerUpdate(leader, first + 1, true) == Outcome::Applied && Running(TIME_COMPRESS_60MINS), "then time runs");

	news(2);
	CoopBookView paused = Player(2);
	paused.playerPaused = true;
	CHECK(AnswerUpdate(paused, PagesFor(other).update().number, true) == Outcome::Applied && !IsTimeBeingCompressed(),
		"Continue does not end the time leader's own pause");
	news(2);
	CHECK(TrySetWorldlessStrategicTimeCompression(TIME_COMPRESS_5MINS) && !PagesFor(leader).has(CoopMapBoxesPage::Update) &&
		!PagesFor(other).has(CoopMapBoxesPage::Update), "letting time run answers the box too");
	CHECK(TrySetWorldlessStrategicTimeCompression(TIME_COMPRESS_X0), "time stops");
}

void TestNotices()
{
	const CoopBookView view = Player(1);
	CHECK(PagesFor(view).notices().empty() && PagesFor(view).has(CoopMapBoxesPage::Notices), "nothing told yet, and the page says so");
	TellDedicatedCoopMapBox(L"The militia have left.", 13, 4);
	TellDedicatedCoopMapBox(L"");
	PointDedicatedCoopMapAt(13, 4);
	PointDedicatedCoopMapAt(0, 0);
	NoteDedicatedCoopSectorLossWords(13, 4, L"Enemy forces have just taken over Drassen.");
	const auto notices = PagesFor(view).notices();
	CHECK(notices.size() == 3 && notices[0].kind == CoopMapNoticeKind::Box && notices[0].text == L"The militia have left." && notices[0].x == 13 &&
		notices[1].kind == CoopMapNoticeKind::Locator && notices[1].y == 4 && notices[2].kind == CoopMapNoticeKind::SectorLost &&
		notices[0].number < notices[1].number && notices[1].number < notices[2].number, "each told once, in order");
	CoopBookView battlefield = Player(2);
	battlefield.strategic = false;
	CHECK(PagesFor(battlefield).notices().size() == 3, "who fights is told as well");
	const std::uint32_t newest = notices.back().number;
	for (int i = 0; i < 20; ++i) TellDedicatedCoopMapBox(L"again");
	CHECK(PagesFor(view).notices().size() == MaximumCoopMapNotices, "the page holds the last few");
	ClearDedicatedCoopMapBoxes();
	CHECK(PagesFor(view).notices().empty(), "another campaign has told nothing");
	TellDedicatedCoopMapBox(L"new");
	CHECK(PagesFor(view).notices().size() == 1 && PagesFor(view).notices()[0].number > newest + 19, "and its numbers go on");

	DedicatedServerOptions single;
	InstallDedicatedServerOptions(single);
	TellDedicatedCoopMapBox(L"single player");
	DedicatedServerOptions coop; coop.enabled = true; coop.mode = DedicatedServerMode::Coop;
	InstallDedicatedServerOptions(coop);
	CHECK(PagesFor(view).notices().size() == 1, "single player keeps its own boxes");
	ClearDedicatedCoopMapBoxes();
}

// What the clicks on the map need, and where the squads came from.
void TestMapPages(TacticalActor& ivan, TacticalActor& ice)
{
	const TacticalEntityId ivanId = GetJa2TacticalEntityId(ivan), iceId = GetJa2TacticalEntityId(ice);
	CoopBookView view = Player(1);
	gGameExternalOptions.fSleepDisplayFailNotification = TRUE;
	CoopMapState map = PagesFor(view).map();
	CHECK(map.everHired && map.ended.empty() && map.sleeper(ivanId) && map.sleeper(ivanId)->why == CoopMapSleepRefusal::NotTired,
		"a fresh merc is not tired");
	ivan.vitals().breath() = ivan.vitals().maximumBreath() = 50;
	CHECK(!PagesFor(view).map().sleeper(ivanId) && PagesFor(view).map().sleeper(iceId), "a tired one may sleep");
	ivan.vitals().breath() = ivan.vitals().maximumBreath() = 100;
	gfAtLeastOneMercWasHired = FALSE;
	CHECK(!PagesFor(view).map().everHired, "nobody hired yet");
	gfAtLeastOneMercWasHired = TRUE;

	ivan.employment().mercenaryType() = MERC_TYPE__AIM_MERC;
	ivan.employment().endTime() = static_cast<INT32>(GetWorldTotalMin());
	CHECK(PagesFor(view).map().ended == std::vector<TacticalEntityId>{ivanId}, "the contract is over");
	view.owners = {{ivanId, Player(2).player}};
	CHECK(PagesFor(view).map().ended.empty(), "the other player's merc is theirs to ask");
	ivan.employment().endTime() = static_cast<INT32>(GetWorldTotalMin()) + 1440;
	view.owners.clear();
	CHECK(PagesFor(view).map().ended.empty(), "a contract that runs is not over");

	GROUP* const squad = GetGroup(ivan.deployment().groupId());
	CHECK(squad != nullptr, "the squad has its group");
	if (!squad) return;
	const auto ways = [&] {
		std::vector<CoopMapRetreat> value;
		CHECK(ReadCoopMapRetreats(PagesFor(view).of(CoopMapBoxesPage::Battle), value), "the ways back can be read");
		return value;
	};
	squad->ubSectorX = 5; squad->ubSectorY = 3; squad->ubSectorZ = 0; squad->ubPrevX = 5; squad->ubPrevY = 4;
	CHECK(ways() == std::vector<CoopMapRetreat>{CoopMapRetreat{5, 3, 5, 4}}, "the squad would go back the way it came");
	squad->fBetweenSectors = TRUE;
	CHECK(ways().empty(), "not a squad on the road");
	squad->fBetweenSectors = FALSE; squad->ubPrevX = squad->ubPrevY = 0;
	CHECK(ways().empty(), "whoever landed came from nowhere");
	squad->ubPrevX = 5; squad->ubPrevY = 4;
}

// Where the gear of a leaving merc goes: stock's words, asked of the right player.
void TestGear(TacticalActor& ivan, TacticalActor& ice)
{
	const TacticalEntityId ivanId = GetJa2TacticalEntityId(ivan), iceId = GetJa2TacticalEntityId(ice);
	auto& airport = StrategicMap[CALCULATE_STRATEGIC_INDEX(AIRPORT_X, AIRPORT_Y)];
	CHAR16 drassen[50] = {}, omerta[50] = {}, here[50] = {};
	GetShortSectorString(AIRPORT_X, AIRPORT_Y, drassen);
	GetShortSectorString(OMERTA_LEAVE_EQUIP_SECTOR_X, OMERTA_LEAVE_EQUIP_SECTOR_Y, omerta);
	GetShortSectorString(5, 3, here);
	airport.fEnemyControlled = FALSE;
	// Ivan is the second player's.
	CoopBookView stranger = Player(1), owner = Player(2);
	stranger.owners = owner.owners = {{ivanId, owner.player}};

	LockPauseState(12); PauseGame();
	CHECK(AskDedicatedCoopLeavingGear(&ivan, false) && !PauseStateLocked() && !IsTimeBeingCompressed() && ivan.roster().active(),
		"stock waits for nothing: the merc stays and the clock is free");
	CHECK(AskDedicatedCoopLeavingGear(&ivan, false), "asked again, it is one question");
	const CoopMapGearQuestion asked = PagesFor(owner).gear();
	CHECK(asked.question && asked.merc == ivanId && asked.choice() && asked.here == here && asked.dropOff == drassen && !asked.rehire &&
		asked.text.find(L"Ivan") != std::wstring::npos, "stock's words and its two places");
	CHECK(!PagesFor(stranger).has(CoopMapBoxesPage::Gear) && AnswerGear(stranger, asked.question, Choice::Here, here) == Outcome::Stale &&
		ivan.roster().active(), "not the other player's business");
	CHECK(PagesFor(Player(1)).gear().question == asked.question, "unless the owner is away: then whoever is here answers");
	CHECK(AnswerGear(owner, asked.question + 1, Choice::Here, here) == Outcome::Stale &&
		AnswerGear(owner, asked.question, Choice::DropOff, omerta) == Outcome::Stale &&
		AnswerGear(owner, asked.question, Choice::Rehire, L"") == Outcome::Stale && ivan.roster().active(),
		"another question, or a place or a button that is not there");
	airport.fEnemyControlled = TRUE;
	CHECK(PagesFor(owner).gear().dropOff == omerta && AnswerGear(owner, asked.question, Choice::DropOff, drassen) == Outcome::Stale &&
		ivan.roster().active(), "the army took the airfield meanwhile: the button now says Omerta, and the old click does not count");
	airport.fEnemyControlled = FALSE;
	ivan.deployment().setSector(5, 4, 0);
	CHECK(PagesFor(owner).gear().here != here && AnswerGear(owner, asked.question, Choice::Here, here) == Outcome::Stale && ivan.roster().active(),
		"the merc walked on meanwhile: the gear does not land in a sector the button did not name");
	ivan.deployment().setSector(5, 3, 0);
	ivan.employment().mercenaryType() = MERC_TYPE__AIM_MERC;
	CHECK(AskDedicatedCoopLeavingGear(&ivan, true) && PagesFor(owner).gear().rehire, "stock would offer to keep them");
	ivan.employment().markSignedAnotherContract();
	CHECK(!PagesFor(owner).gear().rehire, "but not somebody who has signed elsewhere");
	ivan.employment().clearSignedAnotherContract();
	CHECK(Dismiss(stranger, ivanId) == Outcome::Refused && Dismiss(owner, ivanId) == Outcome::Applied, "leaving already");
	CoopBookView between = owner;
	between.strategic = false;
	CHECK(AnswerGear(between, asked.question, Choice::Here, here) == Outcome::NotNow && !PagesFor(between).has(CoopMapBoxesPage::Gear),
		"not while a sector is made ready or left");

	// A server that stops over the question asks it again; a player asks for a dismissal again.
	{
		CHECK(Dismiss(Player(1), iceId) == Outcome::Applied, "a dismissal beside it");
		std::optional<DedicatedCoopQuestionSaveState> open, none;
		std::vector<std::uint8_t> section;
		DedicatedCoopQuestionSaveState loaded;
		CHECK(CaptureDedicatedCoopQuestions(open) && open && open->leaving.size() == 1 && open->leaving[0].rehire &&
			EncodeDedicatedCoopQuestionSaveState(*open, section) && DecodeDedicatedCoopQuestionSaveState(section, loaded),
			"the save has whoever goes unasked");
		for (std::size_t size = 0; size < section.size(); ++size)
			CHECK(!DecodeDedicatedCoopQuestionSaveState(std::vector<std::uint8_t>(section.begin(), section.begin() +
				static_cast<std::ptrdiff_t>(size)), loaded), "a cut section is refused");
		section.push_back(0);
		CHECK(!DecodeDedicatedCoopQuestionSaveState(section, loaded), "and one with something behind it");
		loaded.leaving.at(0).settled = 4;
		CHECK(!EncodeDedicatedCoopQuestionSaveState(loaded, section), "there is no fourth way to leave the gear");
		BeginDedicatedCoopQuestions();
		CHECK(!PagesFor(owner).has(CoopMapBoxesPage::Gear) && CaptureDedicatedCoopQuestions(none) && !none, "another campaign asks nothing");
		StageDedicatedCoopQuestions(std::optional<DedicatedCoopQuestionSaveState>(open));
		CHECK(CaptureDedicatedCoopQuestions(none) && none && none->leaving.size() == 1, "a save before the session begins keeps it");
		BeginDedicatedCoopQuestions();
		const CoopMapGearQuestion again = PagesFor(owner).gear();
		CHECK(again.question > asked.question && again.merc == ivanId && again.rehire && again.here == here &&
			AnswerGear(owner, asked.question, Choice::Here, here) == Outcome::Stale && ivan.roster().active(),
			"after the stop the owner is asked again, and an old click does not count");
		BeginDedicatedCoopQuestions();
		CHECK(!PagesFor(owner).has(CoopMapBoxesPage::Gear), "one load asks once");
		CHECK(AskDedicatedCoopLeavingGear(&ivan, true), "asked anew for what follows");
	}

	// A dismissal: whoever asked last gets the box.
	const CoopBookView first = Player(1), second = Player(2);
	CHECK(Dismiss(first, iceId) == Outcome::Applied && PagesFor(first).gear().merc == ivanId, "one box at a time");
	ClearDedicatedCoopMapBoxes();
	CHECK(Dismiss(first, iceId) == Outcome::Applied && PagesFor(first).gear().merc == iceId && !PagesFor(second).has(CoopMapBoxesPage::Gear),
		"who asked is asked");
	CHECK(Dismiss(second, iceId) == Outcome::Applied && !PagesFor(first).has(CoopMapBoxesPage::Gear) && PagesFor(second).gear().merc == iceId,
		"the other player asks for the same merc");
	CHECK(Dismiss(first, TacticalEntityId{40, 3}) == Outcome::Stale, "nobody there");
	const auto type = ice.employment().mercenaryType();
	ice.employment().mercenaryType() = MERC_TYPE__MERC;
	CHECK(!PagesFor(second).gear().rehire, "stock's Rehire is for A.I.M.");
	ice.employment().mercenaryType() = MERC_TYPE__AIM_MERC;
	const std::uint32_t keep = PagesFor(second).gear().question;
	CHECK(PagesFor(second).gear().rehire && AnswerGear(first, keep, Choice::Rehire, L"") == Outcome::Stale &&
		AnswerGear(second, keep, Choice::Rehire, L"") == Outcome::Applied && ice.roster().active() &&
		!PagesFor(second).has(CoopMapBoxesPage::Gear), "Rehire: they stay, and nothing is asked any more");
	CHECK(AnswerGear(second, keep, Choice::Here, here) == Outcome::Stale && ice.roster().active(), "a late click sends nobody home");
	CHECK(Dismiss(second, iceId) == Outcome::Applied && PagesFor(second).gear().question > keep, "and they can still be dismissed");
	ice.employment().mercenaryType() = type;

	// A battle's news stands: nobody goes home in the middle of it.
	{
		DedicatedCoopBattleNoticeState notice;
		CHECK(BindDedicatedCoopBattleNoticeState(notice) &&
			PublishDedicatedCoopMilitiaBattleNotice(8, 9, DedicatedCoopBattleNoticeKind::MilitiaHeld, 1, 2) && DedicatedCoopBattleNoticePending(),
			"the militia fought");
		CHECK(Dismiss(second, ivanId) == Outcome::NotNow && AnswerGear(second, PagesFor(second).gear().question, Choice::Here, here) == Outcome::NotNow &&
			ice.roster().active(), "wait for it");
		CHECK(HoldDedicatedCoopDeparture(&ice), "nor somebody unpaid, whom the battle counts");
		SettleDedicatedCoopDepartures();
		CHECK(ice.roster().active() && !PagesFor(second).has(CoopMapBoxesPage::Gear), "they wait, and nobody is asked");
		UnbindDedicatedCoopBattleNoticeState(notice);
		ClearDedicatedCoopMapBoxes();
		CHECK(Dismiss(second, iceId) == Outcome::Applied && PagesFor(second).has(CoopMapBoxesPage::Gear), "the question of before stands again");
	}
	// Whoever dies or is captured meanwhile is no question any more.
	const INT8 squad = ice.assignment().current();
	ice.assignment().current() = ASSIGNMENT_POW;
	CHECK(!PagesFor(second).has(CoopMapBoxesPage::Gear) && Dismiss(second, iceId) == Outcome::Stale, "the question goes with the merc");
	ice.assignment().current() = squad;
	CHECK(!PagesFor(second).has(CoopMapBoxesPage::Gear), "and does not come back");

	// In a sector stock asks over the battlefield as well.
	ClearDedicatedCoopMapBoxes();
	CHECK(Dismiss(first, iceId) == Outcome::Applied, "somebody was about to be dismissed on the map");
	SetJa2TacticalWorldSector(5, 3, 0); NotifyJa2TacticalWorldLoaded(41);
	ivan.roster().inSector() = ice.roster().inSector() = TRUE;
	CoopBookView field = owner, across = stranger;
	field.strategic = across.strategic = false; field.tactical = across.tactical = true;
	CHECK(AskDedicatedCoopLeavingGear(&ivan, false) && ivan.roster().active() && !PauseStateLocked(), "the fight goes on until the answer");
	const CoopMapGearQuestion there = PagesFor(field).gear();
	CHECK(there.question && there.merc == ivanId && there.here == here && there.dropOff == drassen, "the same box");
	CHECK(PagesFor(field).has(CoopMapBoxesPage::Map) && !PagesFor(field).has(CoopMapBoxesPage::Update) && !PagesFor(field).has(CoopMapBoxesPage::Battle) &&
		!PagesFor(across).has(CoopMapBoxesPage::Gear) && AnswerGear(across, there.question, Choice::Here, here) == Outcome::Stale, "and no other box; the map may open over the sector");
	CHECK(across.player == first.player && PagesFor(first).gear().merc == iceId, "a dismissal waits until the battle is over");
	ice.roster().inSector() = FALSE;
	CHECK(DedicatedCoopDepartureWaitsForMap() && !PagesFor(field).has(CoopMapBoxesPage::Gear) &&
		AnswerGear(field, there.question, Choice::Here, here) == Outcome::NotNow, "the last one in the sector leaves from the map: the players still look at it");
	ice.roster().inSector() = TRUE;
	CHECK(!DedicatedCoopDepartureWaitsForMap() && AnswerGear(field, there.question, Choice::DropOff, omerta) == Outcome::Stale &&
		AnswerGear(field, there.question, Choice::Here, here) == Outcome::Applied && ivan.roster().active(), "nobody leaves in the middle of an order");
	CHECK(AnswerGear(field, there.question, Choice::DropOff, drassen) == Outcome::Stale && !PagesFor(field).has(CoopMapBoxesPage::Gear), "one answer");
	CHECK(!HoldDedicatedCoopDeparture(&ivan) && !HoldDedicatedCoopDeparture(nullptr), "somebody unpaid goes as in stock while others stay");
	ivan.roster().inSector() = ice.roster().inSector() = FALSE;
	NotifyJa2TacticalWorldUnloaded(); SetJa2TacticalWorldSector(0, 0, -1);
	ClearDedicatedCoopMapBoxes();
	UnPauseGame();
}

// The same two orders from the map one player opened over a loaded sector.
void TestGearOverASector(TacticalActor& ivan, TacticalActor& ice)
{
	const TacticalEntityId ivanId = GetJa2TacticalEntityId(ivan);
	CHAR16 here[50] = {};
	GetShortSectorString(5, 3, here);
	const auto over = [&](std::uint8_t number, std::uint32_t secured) {
		CoopBookView view = Player(number);
		view.strategic = false; view.tactical = true; view.securedSector = secured;
		view.owners = {{ivanId, Player(2).player}};
		if (number == 2) view.mercs = {ivanId};
		return view;
	};
	NotifyJa2TacticalWorldLoaded(42);
	SetJa2TacticalWorldSector(9, 1, 0);
	CHECK(Dismiss(over(2, 0), ivanId) == Outcome::Applied && PagesFor(over(2, 0)).gear().merc == ivanId, "somebody elsewhere is asked about in a battle too");
	SetJa2TacticalWorldSector(5, 3, 0);
	ivan.roster().inSector() = ice.roster().inSector() = TRUE;
	ivan.roster().side() = ice.roster().side() = gbPlayerNum;
	const std::uint32_t question = PagesFor(over(2, 4)).gear().question;
	CHECK(question && !PagesFor(over(2, 0)).has(CoopMapBoxesPage::Gear) && Dismiss(over(2, 0), ivanId) == Outcome::Refused &&
		AnswerGear(over(2, 0), question, Choice::Here, here) == Outcome::Refused && !DedicatedCoopMapDepartureWaits(), "nobody goes home out of a battle");
	CHECK(Dismiss(over(1, 4), ivanId) == Outcome::Refused, "nor by another player's word");
	SetDedicatedCoopSectorExitBusy(true);
	CHECK(AnswerGear(over(2, 4), question, Choice::Here, here) == Outcome::NotNow, "nor while others are on the way out");
	SetDedicatedCoopSectorExitBusy(false);
	CHECK(AnswerGear(over(2, 4), question, Choice::Here, here) == Outcome::Applied && DedicatedCoopMapDepartureWaits() &&
		ivan.roster().active() && ivan.roster().inSector() && !PagesFor(over(2, 4)).has(CoopMapBoxesPage::Gear), "out of a won sector they go in a moment");
	CHECK(!DedicatedCoopMapDepartureNeedsMap(), "Ice holds it");
	ice.roster().inSector() = FALSE;
	CHECK(DedicatedCoopMapDepartureNeedsMap() && RunDedicatedCoopMapDeparture() != nullptr && ivan.roster().active(), "the last one goes from the map only");
	CHECK(RunDedicatedCoopMapDeparture() != nullptr && ivan.roster().active(), "and is not taken later unasked");
	ivan.roster().inSector() = FALSE;
	NotifyJa2TacticalWorldUnloaded();
	SetJa2TacticalWorldSector(0, 0, -1);
	ClearDedicatedCoopMapBoxes();
}

// Out of the loaded sector itself, with stock's real departure behind it.
void TestDepartureOutOfASector()
{
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{6};
	TacticalActor& magic = Merc(5, L"Magic", FIRST_SQUAD);
	TacticalActor& buzz = Merc(6, L"Buzz", FIRST_SQUAD);
	if (failures) return;
	const TacticalEntityId magicId = GetJa2TacticalEntityId(magic), buzzId = GetJa2TacticalEntityId(buzz);
	INT32 tile = 12010;
	for (TacticalActor* const merc : {&magic, &buzz})
	{
		merc->employment().mercenaryType() = MERC_TYPE__MERC;
		merc->roster().inSector() = TRUE; merc->roster().side() = gbPlayerNum;
		merc->position().gridNo() = tile++; merc->position().level() = 0;
	}
	NotifyJa2TacticalWorldLoaded(43);
	SetJa2TacticalWorldSector(5, 3, 0);
	[[maybe_unused]] auto screen = OverrideCurrentScreen(GAME_SCREEN);
	CHECK(AcceptDedicatedCoopMapDeparture(magicId, DedicatedCoopLeavingGear::Here, false) && !DedicatedCoopMapDepartureNeedsMap() &&
		RunDedicatedCoopMapDeparture() == nullptr && !ResolveJa2TacticalEntity(magicId), "one leaves the team");
	CHECK(IsJa2TacticalWorldLoaded() && ResolveJa2TacticalEntity(buzzId) == &buzz && buzz.roster().inSector() &&
		buzz.assignment().current() == FIRST_SQUAD, "and the other goes on in the same sector");
	CHECK(AcceptDedicatedCoopMapDeparture(buzzId, DedicatedCoopLeavingGear::Here, false) && DedicatedCoopMapDepartureNeedsMap() &&
		RunDedicatedCoopMapDeparture() != nullptr && buzz.roster().active() && IsJa2TacticalWorldLoaded(), "who may not leave it empty");
	CHECK(DialogueQueueIsEmpty() && !PauseStateLocked(), "nothing waits for a screen the server does not run");
	buzz.roster().inSector() = FALSE;
	NotifyJa2TacticalWorldUnloaded();
	SetJa2TacticalWorldSector(0, 0, -1);
}

// The answers with stock's real departure behind them.
void TestDepartures(TacticalActor& ivan, TacticalActor& ice)
{
	const TacticalEntityId ivanId = GetJa2TacticalEntityId(ivan), iceId = GetJa2TacticalEntityId(ice);
	auto& queue = GetJa2CampaignEventQueue();
	StrategicMap[CALCULATE_STRATEGIC_INDEX(AIRPORT_X, AIRPORT_Y)].fEnemyControlled = FALSE;
	CHAR16 drassen[50] = {}, here[50] = {};
	GetShortSectorString(AIRPORT_X, AIRPORT_Y, drassen);
	GetShortSectorString(5, 3, here);
	const CoopBookView first = Player(1), second = Player(2);
	const auto drops = [&] {
		unsigned count = 0;
		for (const auto* event = queue.head(); event; event = event->next)
			if (event->callbackId == EVENT_MERC_LEAVE_EQUIP_IN_DRASSEN) ++count;
		return count;
	};
	// Hired an hour ago: he holds it against the player, and A.I.M. hears of it.
	ivan.employment().mercenaryType() = MERC_TYPE__AIM_MERC;
	ivan.employment().lastContractUpdateTime() = GetWorldTotalMin() - 60;
	gReputationSettings.bValues[REPUTATION_EARLY_FIRING] = -3;
	gStrategicStatus.ubBadReputation = 10;
	gMercProfiles[21].ubDaysOfMoraleHangover = gMercProfiles[22].ubDaysOfMoraleHangover = 0;
	// Neither of them leaves for bad morale, which stock counts as well.
	gMercProfiles[21].bReputationTolerance = gMercProfiles[22].bReputationTolerance = 101;
	CHECK(Dismiss(first, ivanId) == Outcome::Applied, "the player dismisses Ivan");
	const std::uint32_t question = PagesFor(first).gear().question;
	CHECK(question && ivan.roster().active() && gStrategicStatus.ubBadReputation == 10 &&
		AnswerGear(first, question, Choice::DropOff, drassen) == Outcome::Applied, "his gear goes to the airfield");
	CHECK(gMercProfiles[21].ubDaysOfMoraleHangover >= 3 && gMercProfiles[21].ubDaysOfMoraleHangover <= 6 && gStrategicStatus.ubBadReputation == 13,
		"fired so soon, he does not come back for a while");
	CHECK(!ResolveJa2TacticalEntity(ivanId) && gMercProfiles[21].bMercStatus == MERC_RETURNING_HOME && drops() == 1,
		"he is gone, and the gear arrives there later");
	CHECK(AnswerGear(first, question, Choice::DropOff, drassen) == Outcome::Stale && Dismiss(second, ivanId) == Outcome::Stale && drops() == 1, "once");
	CHECK(!PagesFor(first).has(CoopMapBoxesPage::Gear), "nothing more to ask");

	ice.deployment().leaveHistoryCode() = 0;
	ice.employment().mercenaryType() = MERC_TYPE__AIM_MERC;
	ice.employment().lastContractUpdateTime() = GetWorldTotalMin() - 60;
	CHECK(AskDedicatedCoopLeavingGear(&ice, false) &&
		AnswerGear(second, PagesFor(second).gear().question, Choice::Here, here) == Outcome::Applied &&
		!ResolveJa2TacticalEntity(iceId) && drops() == 1, "Ice goes unasked, and the gear stays where he was");
	CHECK(gStrategicStatus.ubBadReputation == 13 && gMercProfiles[22].ubDaysOfMoraleHangover == 0, "nobody blames the player for that");
	CHECK(DialogueQueueIsEmpty() && !PauseStateLocked(), "nothing waits for a screen the server does not run");

	// In a sector: between two orders, and never the last one there.
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{4};
	TacticalActor& fox = Merc(2, L"Fox", FIRST_SQUAD);
	TacticalActor& raven = Merc(3, L"Raven", FIRST_SQUAD);
	TacticalActor& tex = Merc(4, L"Tex", FIRST_SQUAD);
	const TacticalEntityId foxId = GetJa2TacticalEntityId(fox), ravenId = GetJa2TacticalEntityId(raven), texId = GetJa2TacticalEntityId(tex);
	for (TacticalActor* const merc : {&fox, &raven, &tex})
	{
		merc->roster().inSector() = TRUE;
		merc->position().gridNo() = NOWHERE;
		merc->deployment().leaveHistoryCode() = 0;
	}
	SetJa2TacticalWorldSector(5, 3, 0); NotifyJa2TacticalWorldLoaded(42);
	CoopBookView field = second;
	field.strategic = false; field.tactical = true;
	CHECK(AskDedicatedCoopLeavingGear(&fox, false) &&
		AnswerGear(field, PagesFor(field).gear().question, Choice::DropOff, drassen) == Outcome::Applied, "Fox's gear is settled");
	CHECK(DismissDedicatedCoopMerc(foxId, DedicatedCoopLeavingGear::Here) == DedicatedCoopContractCode::WorldLoaded,
		"nobody is taken out of the sector at once");
	RestoreJa2TacticalTurnState(0, OUR_TEAM, 1);
	SettleDedicatedCoopDepartures();
	CHECK(ResolveJa2TacticalEntity(foxId) == &fox, "a shot is under way");
	RestoreJa2TacticalTurnState(TURNBASED | INCOMBAT, ENEMY_TEAM, 0);
	SettleDedicatedCoopDepartures();
	CHECK(ResolveJa2TacticalEntity(foxId) == &fox, "the enemy's turn");
	RestoreJa2TacticalTurnState(0, OUR_TEAM, 0);
	SettleDedicatedCoopDepartures();
	CHECK(!ResolveJa2TacticalEntity(foxId) && IsJa2TacticalWorldLoaded() && drops() == 2 && gMercProfiles[23].bMercStatus == MERC_RETURNING_HOME,
		"now they go, the gear to the airfield, and the sector stays");
	SettleDedicatedCoopDepartures();
	CHECK(drops() == 2 && ResolveJa2TacticalEntity(ravenId) == &raven, "once");
	CHECK(AskDedicatedCoopLeavingGear(&raven, false) &&
		AnswerGear(field, PagesFor(field).gear().question, Choice::Here, PagesFor(field).gear().here.c_str()) == Outcome::Applied, "Raven leaves the gear here");
	tex.roster().inSector() = FALSE;
	SettleDedicatedCoopDepartures();
	CHECK(ResolveJa2TacticalEntity(ravenId) == &raven && IsJa2TacticalWorldLoaded() && DedicatedCoopDepartureWaitsForMap(),
		"the last one there does not take the sector from under the players");
	std::optional<DedicatedCoopQuestionSaveState> said;
	CHECK(CaptureDedicatedCoopQuestions(said) && said && said->leaving.size() == 1 && said->leaving[0].settled == 1, "a save has what was settled");
	StageDedicatedCoopQuestions(std::move(said));
	BeginDedicatedCoopQuestions();
	CHECK(!PagesFor(field).has(CoopMapBoxesPage::Gear) && DedicatedCoopDepartureWaitsForMap(),
		"a server that stopped then does not ask again, and Raven still goes");
	tex.roster().inSector() = TRUE; raven.roster().inSector() = FALSE;
	CHECK(HoldDedicatedCoopDeparture(&tex) && !PagesFor(field).has(CoopMapBoxesPage::Gear), "nor somebody unpaid, and nobody is asked");
	SettleDedicatedCoopDepartures();
	CHECK(ResolveJa2TacticalEntity(texId) == &tex, "Tex waits");
	tex.roster().inSector() = FALSE;
	NotifyJa2TacticalWorldUnloaded(); SetJa2TacticalWorldSector(0, 0, -1);
	SettleDedicatedCoopDepartures(); SettleDedicatedCoopDepartures(); SettleDedicatedCoopDepartures();
	CHECK(!ResolveJa2TacticalEntity(ravenId) && !ResolveJa2TacticalEntity(texId) && drops() == 2 && !DedicatedCoopDepartureWaitsForMap(),
		"back on the map both go");
}
}

int main(int argc, char** argv)
{
	const bool dismiss = argc == 2 && std::strcmp(argv[1], "--dismiss") == 0;
	if (argc > 2 || (argc == 2 && !dismiss)) return 2;
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	CHECK(InstallGameSimulationRandom(20261225) == GameSimulationRandomInstallError::None, "native RNG installed");
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
		"actual native fixture starts");
	CHECK(InitializeMemoryManager(), "native allocator starts");
	vfs_init::VfsConfig config;
	auto* profile = new vfs_init::Profile();
	profile->m_name = L"native-coop-map-boxes-fixture";
	profile->m_root = vfs::Path(NATIVE_COOP_TRAVEL_FIXTURE_ROOT); profile->m_writable = false;
	auto* location = new vfs_init::Location(); location->m_type = L"DIRECTORY";
	profile->addLocation(location, true); config.addProfile(profile, true);
	// A real departure writes the history page and the books.
	const std::filesystem::path books = std::filesystem::temp_directory_path() /
		("ja2-native-coop-map-boxes-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	if (dismiss)
	{
		std::filesystem::create_directories(books / "TEMP");
		auto* own = new vfs_init::Profile();
		own->m_name = L"native-coop-map-boxes-books";
		own->m_root = vfs::Path(books.generic_u8string()); own->m_writable = true;
		config.addProfile(own, true);
	}
	CHECK(vfs_init::initVirtualFileSystem(config, false) && InitializeFileManager(nullptr), "test-owned Lua mounted without installed assets");
	// A server on the map has no sector loaded, but always the room for one.
	CHECK(AllocateWorldTileMap(WORLD_MAX), "allocate native world storage without loading a tactical world");
	if (failures) return 1;
	DedicatedServerOptions options; options.enabled = true; options.mode = DedicatedServerMode::Coop;
	InstallDedicatedServerOptions(options);
	GetJa2SoldierRepository().initializeSlots(); ResetJa2TacticalActorRosters();
	is_networked = is_client = is_server = false;
	[[maybe_unused]] auto screen = OverrideCurrentScreen(MAP_SCREEN);
	fInMapMode = TRUE; gTacticalStatus.fDidGameJustStart = FALSE; gTacticalStatus.fEnemyInSector = FALSE;
	gbPlayerNum = OUR_TEAM; gfAtLeastOneMercWasHired = TRUE;
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0}; gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{1};
	gGameOptions.fNewTraitSystem = FALSE; gGameExternalOptions.fDisease = FALSE; gGameOptions.ubSquadSize = 6;
	gGameExternalOptions.gfAllowReinforcements = FALSE;
	gModSettings.ubAirportX = 13; gModSettings.ubAirportY = 2;
	gModSettings.ubOmertaDropOffX = 9; gModSettings.ubOmertaDropOffY = 1; gModSettings.ubOmertaDropOffZ = 0;
	RestoreJa2TacticalTurnState(0, OUR_TEAM, 0); RestoreJa2CampaignClock(111600, 111600);
	SetJa2TacticalWorldSector(0, 0, -1); SetPendingNewScreen(NO_PENDING_SCREEN); gusSelectedSoldier = NOBODY;
	SetSelectedDestChar(-1); UnLockPauseState(); PauseGame();
	InitSquads();
	TacticalActor& ivan = Merc(0, L"Ivan", FIRST_SQUAD);
	TacticalActor& ice = Merc(1, L"Ice", FIRST_SQUAD);
	if (failures) return 1;
	if (dismiss)
	{
		TestDepartures(ivan, ice);
		if (!failures) TestDepartureOutOfASector();
	}
	else
	{
		TestNotices();
		TestUpdateBox(ivan, ice);
		TestMapPages(ivan, ice);
		TestGear(ivan, ice);
		TestGearOverASector(ivan, ice);
	}
	RemoveAllGroups(); GetJa2CampaignEventQueue().clear();
	if (dismiss)
	{
		CHECK(std::filesystem::exists(books / "TEMP" / "History.dat"), "the history page tells of both");
		vfs::CVirtualFileSystem::shutdownVFS();
		std::error_code ignored;
		std::filesystem::remove_all(books, ignored);
	}
	std::puts(failures ? "native co-op map boxes: FAIL" : "native co-op map boxes: PASS");
	return failures ? 1 : 0;
}
