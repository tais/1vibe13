#include "CampaignAimHire.h"
#include "CampaignAimArrival.h"
#include "DedicatedCoopArrival.h"
#include "DedicatedCoopRuntime.h"
#include "DedicatedServerOptions.h"
#include "CampaignSimulationHost.h"
#include "gameloop.h"
#include "Strategic Movement.h"
#include "StrategicGroupHost.h"
#include "StrategicSquadHost.h"
#include "Squads.h"
#include "Soldier Create.h"
#include "opplist.h"
#include "strategicmap.h"
#include "jascreens.h"
#include "screenids.h"
#include "GameContext.h"
#include "Game Clock.h"
#include "CampaignClockAdapter.h"
#include "CampaignEventAdapter.h"
#include "CampaignEventScheduling.h"
#include "Game Event Hook.h"
#include "Game Events.h"
#include "strategic.h"
#include "Items.h"
#include "SoldierRepository.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "TacticalActor.h"
#include "TacticalEntityHost.h"
#include "Overhead.h"
#include "Animation Data.h"
#include "Merc Hiring.h"
#include "TacticalWorldAdapter.h"
#include "TacticalActorStateFlags.h"
#include "LaptopSave.h"
#include "Assignments.h"
#include "Dialogue Control.h"
#include "connect.h"
#include "MemMan.h"
#include "FileMan.h"
#include "vobject.h"
#include "himage.h"
#include "imgfmt.h"
#include "TacticalActorLifecycle.h"
#include "worlddef.h"
#include "World Tile Map.h"
#include <vfs/Core/vfs.h>
#include <vfs/Core/vfs_init.h>
#include <vfs/Core/vfs_profile.h>
#include <array>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <random>
#include <string>

extern BOOLEAN gfProcessingGameEvents;
extern BOOLEAN gfPreventDeletionOfAnyEvent;
extern BOOLEAN fInMapMode;
extern UINT8 gubEnvLightValue;
extern UINT32 guiTimeStampOfCurrentlyExecutingEvent;
int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{
	std::fprintf(stderr, "ShutdownWithErrorBox: %s\n", message ? message : "");
	std::exit(1);
}
extern BOOLEAN gfFirstHeliRun;
namespace
{
bool RejectNativeAllocations = false, InjectStaleSquad = false, StaleSquadInjected = false;
TacticalActor* StaleSquadActor = nullptr;
TacticalEntityId StaleSquadIdentity{};
void InjectNativeStaleSquad()
{
	InjectStaleSquad = false;
	if (!StaleSquadActor) return;
	auto& actor = *StaleSquadActor;
	const auto original = GetJa2TacticalEntityId(actor);
	bool ok = ReleaseJa2TacticalEntity(actor);
	actor.identity().incarnation() = IssueJa2TacticalEntityIncarnation();
	ok = AdoptJa2TacticalEntity(actor) && ok;
	StaleSquadIdentity = GetJa2TacticalEntityId(actor);
	ok = AddJa2StrategicSquadActor(39, StaleSquadIdentity) == 0 && ok;
	ok = ReleaseJa2TacticalEntity(actor) && ok;
	actor.identity().incarnation() = original.incarnation;
	ok = AdoptJa2TacticalEntity(actor) && ok;
	StaleSquadInjected = ok;
}
}
void* operator new(std::size_t size)
{
	if (InjectStaleSquad) InjectNativeStaleSquad();
	if (RejectNativeAllocations) throw std::bad_alloc();
	if (void* memory = std::malloc(size ? size : 1)) return memory;
	throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { ::operator delete(memory); }
void* operator new(std::size_t size, const std::nothrow_t&) noexcept
{
	try { return ::operator new(size); } catch (...) { return nullptr; }
}
void operator delete(void* memory, const std::nothrow_t&) noexcept { ::operator delete(memory); }
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete[](void* memory) noexcept { ::operator delete(memory); }
void operator delete[](void* memory, std::size_t) noexcept { ::operator delete(memory); }
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept
{
	try { return ::operator new[](size); } catch (...) { return nullptr; }
}
void operator delete[](void* memory, const std::nothrow_t&) noexcept { ::operator delete[](memory); }

namespace
{
using Error = CampaignAimArrivalError;
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)
void WriteFixtureImage(const std::filesystem::path& path, std::uint16_t frames)
{
	std::filesystem::create_directories(path.parent_path());
	STCIHeader header{};
	std::memcpy(header.cID, "STCI", 4);
	header.uiOriginalSize = frames; header.uiStoredSize = frames * 3;
	header.fFlags = STCI_INDEXED | STCI_ETRLE_COMPRESSED;
	header.usWidth = header.usHeight = 1;
	header.Indexed.uiNumberOfColours = 256;
	header.Indexed.usNumberOfSubImages = frames;
	header.Indexed.ubRedDepth = header.Indexed.ubGreenDepth = header.Indexed.ubBlueDepth = 8;
	header.ubDepth = 8; header.uiAppDataSize = frames * sizeof(AuxObjectData);
	std::ofstream file(path, std::ios::binary);
	file.write(reinterpret_cast<const char*>(&header), sizeof(header));
	std::array<STCIPaletteElement, 256> palette{}; palette[1] = {64, 96, 128};
	file.write(reinterpret_cast<const char*>(palette.data()), sizeof(palette));
	for (unsigned i = 0; i < frames; ++i)
	{
		STCISubImage image{};
		image.uiDataOffset = i * 3; image.uiDataLength = 3;
		image.usHeight = image.usWidth = 1;
		file.write(reinterpret_cast<const char*>(&image), sizeof(image));
	}
	const char pixel[3] = {1, 1, 0};
	for (unsigned i = 0; i < frames; ++i) file.write(pixel, sizeof(pixel));
	AuxObjectData aux{}; aux.ubNumberOfFrames = 1;
	for (unsigned i = 0; i < frames; ++i)
		file.write(reinterpret_cast<const char*>(&aux), sizeof(aux));
	CHECK(file.good(), "write native content fixture");
}

void TestNativeDispatch(const CampaignAimHireResult& hire, std::uint32_t days, bool malformed)
{
	[[maybe_unused]] auto screen = OverrideCurrentScreen(MAP_SCREEN);
	auto& queue = GetJa2CampaignEventQueue();
	auto* actor = ResolveJa2TacticalEntity(hire.actor);
	auto* event = queue.head();
	CHECK(actor && event && event->ubCallbackID == EVENT_DELAYED_HIRING_OF_MERC,
		"dispatch owns the actual constructor's exact delayed-hire event and live actor");
	if (!actor || !event) return;
	const CampaignAimArrivalRequest request{event->id, hire.actor};
	const auto arrivalSeconds = hire.arrivalMinute * NUM_SEC_IN_MIN;
	const auto originalEnd = actor->employment().endTime();
	const auto balance = LaptopSaveInfo.iCurrentBalance;
	const auto originalEvent = event->snapshot();
	for (unsigned context = 0; context < 2; ++context)
	{
		if (context == 0) gTacticalStatus.fDidGameJustStart = TRUE;
		else { SetJa2TacticalWorldSector(9, 1, 0); NotifyJa2TacticalWorldLoaded(1); }
		CHECK(UsesCheckedDedicatedCoopAimArrivals(),
			"promoted ownership stays checked when transient starter/world flags contradict it");
		const auto rejected = ArriveAimMercChecked(request);
		CHECK(!rejected && rejected.error == Error::UnsupportedCampaignState && !rejected.mutationMayHaveStarted &&
			actor->assignment().current() == IN_TRANSIT && !actor->deployment().groupId() &&
			event->snapshot() == originalEvent && queue.size() == 1,
			"checked established arrival rejects unsupported starter/loaded context before effects, without selecting legacy fallback");
		gTacticalStatus.fDidGameJustStart = FALSE;
		NotifyJa2TacticalWorldUnloaded(); ClearJa2TacticalWorldSector();
	}
	const auto later = AddStrategicEventUsingSecondsChecked(EVENT_CHANGELIGHTVAL, arrivalSeconds + 1u, 9);
	CHECK(later, "a real later native event follows the pending arrival");
	if (!later) return;
	const auto laterId = later.event->id;
	const auto laterSnapshot = later.event->snapshot();
	if (malformed) event->uiParam += 65536u;
	const auto executing = event->snapshot();
	InitializeJa2CampaignClock(arrivalSeconds - 1u);
	auto& game = GetGameContext();
	game.runtime().campaignClockScheduler().reset();
	UnLockPauseState(); UnPauseGame(); SetGameSecondsPerSecond(1);
	gubEnvLightValue = 2;
	auto& host = game.campaignSimulation();
	const auto ticks = host.diagnostics().ticks;
	bool threw = false;
	try { host.simulate({ticks + 1, 1000000, 1000000}); }
	catch (...) { threw = true; }
	CHECK(GetWorldTotalSeconds() == arrivalSeconds, "real fixed-step clock reaches the exact delayed-hire timestamp");
	if (malformed)
	{
		CHECK(threw && host.failed() && gfDedicatedServerProcessFailed && !gfProgramIsRunning &&
			queue.size() == 2 && queue.head() == event && event->next == later.event &&
			event->id == request.event && event->snapshot() == executing &&
			actor->assignment().current() == IN_TRANSIT && !actor->deployment().groupId() &&
			actor->employment().endTime() == originalEnd && gMercProfiles[0].bMercStatus == MERC_HIRED_BUT_NOT_ARRIVED_YET,
			"full-width alias cannot narrow to the real pending actor; dispatcher retains its event and terminally latches the native host");
	}
	else
	{
		unsigned retired = 0;
		for (const auto* current = queue.head(); current; current = current->next)
			if (current->id == request.event) ++retired;
		const auto groupId = GetJa2StrategicGroupId(actor->deployment().groupId());
		const auto* group = ResolveJa2StrategicGroup(groupId);
		CHECK(!threw && !host.failed() && !retired && queue.size() == 1 && queue.head() == later.event &&
			!gfProcessingGameEvents && !gfPreventDeletionOfAnyEvent &&
			CaptureJa2CampaignClock().previousTotalSeconds == arrivalSeconds,
			"native dispatcher retires the successful exact event once and commits only its actual one-second clock slice");
		CHECK(GetJa2TacticalEntityId(*actor) == hire.actor && actor->assignment().current() < ON_DUTY &&
			!actor->roster().inSector() && !actor->deployment().isBetweenSectors() &&
			actor->deployment().strategicInsertionCode() == INSERTION_CODE_CENTER &&
			group && group->usGroupTeam == OUR_TEAM && group->ubGroupSize == 1 &&
			group->ubSectorX == 9 && group->ubSectorY == 1 && !group->fBetweenSectors &&
			group->pPlayerList && !group->pPlayerList->next && GetPlayerGroupMemberActor(group->pPlayerList) == hire.actor &&
			Ja2StrategicSquadSize(actor->assignment().current()) == 1 &&
			GetJa2StrategicSquadActor(actor->assignment().current(), 0) == hire.actor &&
			actor->employment().endTime() == originalEnd - 1440 &&
			actor->employment().lastContractUpdateTime() == hire.arrivalMinute && gMercProfiles[0].bMercStatus == days,
			"real dispatch completes 1/7/14-day native arrival, exact actor/squad/group binding and recalculated contract");
	}
	CHECK(queue.validate() && later.event->id == laterId && later.event->snapshot() == laterSnapshot &&
		gubEnvLightValue == 2 && LaptopSaveInfo.iCurrentBalance == balance && !IsJa2TacticalWorldLoaded(),
		"arrival dispatch preserves the later native event, funds and worldless state");
	PauseGame();
	const auto committedClock = CaptureJa2CampaignClock();
	const auto committedEnd = actor->employment().endTime();
	const auto committedGroup = actor->deployment().groupId();
	std::vector<CampaignEventSnapshot> retained;
	CHECK(queue.capture(retained), "capture remaining native event cohort");
	for (unsigned repeat = 0; repeat < 32; ++repeat)
	{
		std::vector<CampaignEventSnapshot> current;
		host.simulate({ticks + 2 + repeat, 1000000, 2000000 + repeat * 1000000u});
		CHECK(queue.capture(current) && current == retained && CaptureJa2CampaignClock() == committedClock &&
			actor->employment().endTime() == committedEnd && actor->deployment().groupId() == committedGroup &&
			GetJa2TacticalEntityId(*actor) == hire.actor && gubEnvLightValue == 2 && LaptopSaveInfo.iCurrentBalance == balance,
			"later ticks cannot repeat a retired arrival or replay a terminal malformed event");
	}
	// This is test-process teardown, never authority recovery after a failed
	// event. The native host's failure latch remains set through destruction.
	if (malformed) { gfProcessingGameEvents = FALSE; gfPreventDeletionOfAnyEvent = FALSE; }
}

// A live merc of ours standing in the loaded sector, as the players' mercs
// do. Without one, stock's squad placement unloads the world (wall 4).
TacticalActor& AddLoadedSectorResident(std::int16_t x, std::int16_t y)
{
	auto& resident = *GetJa2SoldierRepository().resolve(50);
	resident.identity().id() = SoldierID{50};
	resident.identity().incarnation() = IssueJa2TacticalEntityIncarnation();
	resident.identity().profile() = NO_PROFILE; resident.identity().bodyType() = REGMALE;
	resident.roster().active() = TRUE; resident.roster().team() = OUR_TEAM; resident.roster().inSector() = TRUE;
	resident.assignment().current() = ON_DUTY;
	resident.vitals().health() = resident.vitals().maximumHealth() = 80;
	resident.deployment().sectorX() = x; resident.deployment().sectorY() = y; resident.deployment().sectorZ() = 0;
	CHECK(AdoptJa2TacticalEntity(resident), "adopt a live merc of ours standing in the loaded sector");
	return resident;
}

void RemoveLoadedSectorResident(TacticalActor& resident)
{
	ReleaseJa2TacticalEntity(resident);
	resident.roster().active() = FALSE; resident.roster().inSector() = FALSE;
}

// Wall 4: which path a due landing takes, and how far the pending contract
// end moves when the landing is booked later.
void TestLandingPolicy()
{
	using Path = CampaignAimLandingPath;
	// The expected path of each fact combination, written out (bit 0 world
	// loaded, 1 battle, 2 landing is the loaded sector, 3 reroute, 4 held):
	// Arrive, Battle, Map, beSide. Only a held quiet world elsewhere lands beside.
	constexpr char expected[] = "AMABAMABAMABAMAB" "ASABAMABAMABAMAB";
	for (unsigned bits = 0; bits < 32; ++bits)
	{
		CampaignAimLandingState state;
		state.worldLoaded = bits & 1; state.battle = bits & 2;
		state.landingIsLoadedSector = bits & 4; state.landingNeedsReroute = bits & 8; state.loadedSectorHeld = bits & 16;
		const auto path = ClassifyCampaignAimLanding(state);
		const char letter = path == Path::Arrive ? 'A' : path == Path::WaitForBattle ? 'B' :
			path == Path::WaitForMap ? 'M' : 'S';
		CHECK(letter == expected[bits],
			"no world arrives; a battle waits; the loaded, a rerouted or an unheld landing waits for the map; else lands beside");
	}
	static_assert(ClassifyCampaignAimLanding({true, false, false, false, true}) == Path::ArriveBesideLoadedWorld, "rule 1");
	static_assert(ClassifyCampaignAimLanding({true, false, true, false, true}) == Path::WaitForMap, "rule 2");
	static_assert(ClassifyCampaignAimLanding({true, false, false, false, false}) == Path::WaitForMap, "unheld world");
	static_assert(ClassifyCampaignAimLanding({true, true, false, false, true}) == Path::WaitForBattle, "rule 3");
	static_assert(ClassifyCampaignAimLanding({false, true, true, true, false}) == Path::Arrive, "worldless");
	const std::uint64_t end = 13740; // a 7-day hire at 07:00 on day 1 landing at 13:30
	CHECK(ShiftedPendingAimContractEnd(end, 2250, 2251) == end && ShiftedPendingAimContractEnd(end, 2250, 2279) == end,
		"a landing booked later within its hour keeps the pending contract end");
	CHECK(ShiftedPendingAimContractEnd(end, 2279, 2280) == end + 60 && ShiftedPendingAimContractEnd(end, 2250, 2316) == end + 60,
		"each hour the landing moves moves the contract end with stock's formula");
	CHECK(ShiftedPendingAimContractEnd(end, 2879, 2880) == end + 60 && ShiftedPendingAimContractEnd(end, 2610, 3301) == end + 720,
		"midnight is one more hour; 19:30 to 07:01 next day is twelve hours");
	CHECK(ShiftedPendingAimContractEnd(end, 2251, 2250) == end, "a landing never moves earlier");
	// Against stock's own formula, from a day 1 landing at every minute to a later one.
	for (std::uint64_t from = 1440; from < 2880; from += 7)
		for (std::uint64_t to = from + 1; to < from + 1500; to += 61)
		{
			const auto stock = [](std::uint64_t m) { return m - m % 1440 + 7 * 1440 + ((m % 1440) / 60) * 60; };
			CHECK(ShiftedPendingAimContractEnd(stock(from) + 1440, from, to) == stock(to) + 1440,
				"the shifted pending end is stock's pending end for the later landing");
		}
}

// Wall 4, direct: a landing due with a world loaded is refused by the arrival
// and booked again for the next minute by the postponement, exactly once per
// executing event (rules 2 and 3), then arrives.
void TestPostponedLanding(const CampaignAimHireResult& hire, std::uint32_t days)
{
	auto& queue = GetJa2CampaignEventQueue();
	auto* actor = ResolveJa2TacticalEntity(hire.actor);
	CHECK(actor && queue.head() && queue.head()->ubCallbackID == EVENT_DELAYED_HIRING_OF_MERC,
		"postponement fixture owns the real pending hire and its event");
	if (!actor || !queue.head()) return;
	const auto slot = actor->identity().id().i;
	const auto balance = LaptopSaveInfo.iCurrentBalance;
	const auto status = gMercProfiles[0].bMercStatus;
	auto pendingEnd = actor->employment().endTime();
	const auto delayed = [&]() {
		std::size_t count = 0;
		for (const auto* event = queue.head(); event; event = event->next)
			if (event->ubCallbackID == EVENT_DELAYED_HIRING_OF_MERC && static_cast<std::uint16_t>(event->uiParam) == slot) ++count;
		return count;
	};
	const auto pending = [&](std::uint32_t minute) {
		return actor->assignment().current() == IN_TRANSIT && !actor->roster().inSector() &&
			!actor->deployment().groupId() && actor->deployment().arrivalTime() == minute &&
			gMercProfiles[0].bMercStatus == status && LaptopSaveInfo.iCurrentBalance == balance;
	};
	// The native dispatcher retires the executing event after its callback.
	const auto retire = [&](CampaignEventId id) {
		for (auto* event = queue.head(); event; event = event->next)
			if (event->id == id) return queue.erase(event) == CampaignEventQueueError::None;
		return false;
	};
	const auto refused = [&](bool arrival, const CampaignAimArrivalRequest& request, Error error) {
		std::vector<CampaignEventSnapshot> before, after;
		const bool captured = queue.capture(before);
		const auto end = actor->employment().endTime();
		bool ok = false;
		if (arrival)
		{
			const auto result = ArriveAimMercChecked(request);
			ok = !result && result.error == error && !result.mutationMayHaveStarted;
		}
		else
		{
			const auto result = PostponeAimMercArrivalChecked(request);
			ok = !result && result.error == error && !result.mutationMayHaveStarted;
		}
		return ok && captured && queue.capture(after) && before == after && actor->employment().endTime() == end;
	};
	CampaignAimArrivalRequest request{queue.head()->id, hire.actor};
	std::uint32_t minute = hire.arrivalMinute;
	InitializeJa2CampaignClock(minute * NUM_SEC_IN_MIN);
	CHECK(refused(false, request, Error::UnsupportedCampaignState) && pending(minute),
		"a worldless landing never waits");
	// Rule 2: the landing sector is loaded and quiet.
	SetJa2TacticalWorldSector(9, 1, 0); NotifyJa2TacticalWorldLoaded(1);
	CHECK(ClassifyCampaignAimLanding(CaptureCampaignAimLandingState()) == CampaignAimLandingPath::WaitForMap,
		"the loaded landing sector waits for the map");
	CHECK(refused(true, request, Error::UnsupportedCampaignState) && pending(minute),
		"the arrival refuses the loaded landing sector before any effect");
	auto postponed = PostponeAimMercArrivalChecked(request);
	CHECK(postponed && postponed.path == CampaignAimLandingPath::WaitForMap && postponed.mutationMayHaveStarted &&
		postponed.actor == hire.actor && postponed.fromMinute == minute && postponed.toMinute == minute + 1 &&
		postponed.event != request.event && postponed.contractEndMinute == pendingEnd &&
		actor->employment().endTime() == pendingEnd && delayed() == 2 && pending(minute + 1) && queue.validate(),
		"rule 2 books the same landing for the next minute; within the hour the contract end stays");
	CHECK(refused(false, request, Error::InvalidEvent) && pending(minute + 1),
		"no second booking while the dispatcher still owns the first event");
	CHECK(retire(request.event) && delayed() == 1, "the dispatcher retires the executing event; one landing is left");
	request.event = postponed.event; ++minute;
	CHECK(refused(true, request, Error::UnsupportedCampaignState) && pending(minute),
		"the rebooked landing is not due yet and still cannot arrive into the loaded sector");
	// A quiet world elsewhere that no merc of ours holds: the squad placement
	// would unload it from inside the arrival, so the landing waits as well.
	InitializeJa2CampaignClock(minute * NUM_SEC_IN_MIN);
	SetJa2TacticalWorldSector(10, 1, 0);
	CHECK(ClassifyCampaignAimLanding(CaptureCampaignAimLandingState()) == CampaignAimLandingPath::WaitForMap &&
		refused(true, request, Error::UnsupportedCampaignState) && pending(minute),
		"an unheld loaded world never lands a merc beside it");
	postponed = PostponeAimMercArrivalChecked(request);
	CHECK(postponed && postponed.path == CampaignAimLandingPath::WaitForMap && postponed.toMinute == minute + 1 &&
		pending(minute + 1) && retire(request.event) && delayed() == 1,
		"an unheld loaded world books the landing for the next minute");
	request.event = postponed.event; ++minute;
	// Held now, and the landing zone enemy-held: stock would move it, maybe
	// into the loaded sector, so the captured reroute fact makes it wait.
	auto& resident = AddLoadedSectorResident(10, 1);
	InitializeJa2CampaignClock(minute * NUM_SEC_IN_MIN);
	auto& landingZone = StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)];
	landingZone.fEnemyControlled = TRUE;
	auto facts = CaptureCampaignAimLandingState();
	CHECK(facts.worldLoaded && !facts.battle && !facts.landingIsLoadedSector && facts.landingNeedsReroute &&
		facts.loadedSectorHeld && ClassifyCampaignAimLanding(facts) == CampaignAimLandingPath::WaitForMap &&
		refused(true, request, Error::UnsupportedCampaignState) && pending(minute),
		"the real enemy-held landing zone is captured as a reroute and never lands beside the loaded world");
	postponed = PostponeAimMercArrivalChecked(request);
	CHECK(postponed && postponed.path == CampaignAimLandingPath::WaitForMap && !postponed.overdue &&
		postponed.toMinute == minute + 1 && pending(minute + 1) && retire(request.event) && delayed() == 1,
		"a rerouted landing books the landing for the next minute");
	request.event = postponed.event; ++minute;
	landingZone.fEnemyControlled = FALSE;
	// An invalid landing zone counts as the loaded sector: it never arrives,
	// and the postponement's own landing-zone proof refuses it untouched.
	InitializeJa2CampaignClock(minute * NUM_SEC_IN_MIN);
	gsMercArriveSectorX = 0;
	facts = CaptureCampaignAimLandingState();
	CHECK(facts.landingIsLoadedSector && !facts.landingNeedsReroute &&
		ClassifyCampaignAimLanding(facts) == CampaignAimLandingPath::WaitForMap &&
		refused(true, request, Error::UnsupportedCampaignState) &&
		refused(false, request, Error::InvalidLandingZone) && pending(minute),
		"an invalid landing zone waits as the loaded sector and the postponement refuses it before any effect");
	gsMercArriveSectorX = 9;
	// Rule 3: a battle in a loaded world elsewhere, first enemies in sector,
	// then turn-based combat.
	InitializeJa2CampaignClock(minute * NUM_SEC_IN_MIN);
	for (const bool enemies : {true, false})
	{
		gTacticalStatus.fEnemyInSector = enemies;
		SetJa2TacticalCombatMode(!enemies);
		CHECK(ClassifyCampaignAimLanding(CaptureCampaignAimLandingState()) == CampaignAimLandingPath::WaitForBattle,
			"enemies or combat in the loaded world make the landing wait for the battle");
		CHECK(refused(true, request, Error::UnsupportedCampaignState) && pending(minute),
			"no landing during a battle");
		postponed = PostponeAimMercArrivalChecked(request);
		CHECK(postponed && postponed.path == CampaignAimLandingPath::WaitForBattle && postponed.toMinute == minute + 1 &&
			actor->employment().endTime() == pendingEnd && pending(minute + 1) && retire(request.event) && delayed() == 1,
			"rule 3 keeps the landing pending, one event at a time");
		request.event = postponed.event; ++minute;
		InitializeJa2CampaignClock(minute * NUM_SEC_IN_MIN);
	}
	SetJa2TacticalCombatMode(false);
	// Overdue past the hour, as after a warp that skips events (auto-bandage).
	gTacticalStatus.fEnemyInSector = TRUE;
	const std::uint32_t late = minute * NUM_SEC_IN_MIN + 31 * NUM_SEC_IN_MIN + 17;
	InitializeJa2CampaignClock(late);
	CHECK(CampaignAimArrivalOverdue(request) && refused(true, request, Error::UnsupportedCampaignState),
		"an overdue landing during a battle still cannot arrive");
	postponed = PostponeAimMercArrivalChecked(request);
	std::uint32_t booked = late / NUM_SEC_IN_MIN + 1;
	auto shifted = static_cast<std::int32_t>(ShiftedPendingAimContractEnd(
		static_cast<std::uint64_t>(pendingEnd), minute, booked));
	CHECK(postponed && postponed.path == CampaignAimLandingPath::WaitForBattle && postponed.overdue &&
		postponed.fromMinute == minute && postponed.toMinute == booked && shifted == pendingEnd + 60 &&
		postponed.contractEndMinute == shifted && actor->employment().endTime() == shifted &&
		(days != 14 || actor->employment().timeCanSignElsewhere() == shifted) &&
		pending(booked) && retire(request.event) && delayed() == 1,
		"an overdue landing is booked for the next minute and its contract end moves with the hour");
	request.event = postponed.event; minute = booked; pendingEnd = shifted;
	gTacticalStatus.fEnemyInSector = FALSE;
	// Overdue with no battle (wall 4, B2): beside a held world elsewhere and
	// with no world at all, the arrival keeps its exact-time proof, so the
	// postponement books an overdue landing again whatever its path.
	for (const bool worldless : {false, true})
	{
		if (worldless) { NotifyJa2TacticalWorldUnloaded(); ClearJa2TacticalWorldSector(); }
		const std::uint32_t overdueAt = minute * NUM_SEC_IN_MIN + (worldless ? 75u : 3u) * NUM_SEC_IN_MIN + 9;
		InitializeJa2CampaignClock(overdueAt);
		const auto path = ClassifyCampaignAimLanding(CaptureCampaignAimLandingState());
		CHECK(path == (worldless ? CampaignAimLandingPath::Arrive : CampaignAimLandingPath::ArriveBesideLoadedWorld) &&
			CampaignAimArrivalOverdue(request) && refused(true, request, Error::InvalidEvent) && pending(minute),
			"an overdue landing that could arrive keeps failing the arrival's exact-time proof before any effect");
		postponed = PostponeAimMercArrivalChecked(request);
		booked = overdueAt / NUM_SEC_IN_MIN + 1;
		shifted = static_cast<std::int32_t>(ShiftedPendingAimContractEnd(static_cast<std::uint64_t>(pendingEnd), minute, booked));
		CHECK(postponed && postponed.path == path && postponed.overdue && postponed.fromMinute == minute &&
			postponed.toMinute == booked && postponed.contractEndMinute == shifted && actor->employment().endTime() == shifted &&
			(days != 14 || actor->employment().timeCanSignElsewhere() == shifted) &&
			pending(booked) && retire(request.event) && delayed() == 1,
			"an overdue landing beside a loaded world or with none is booked for the next minute, one event");
		request.event = postponed.event; minute = booked; pendingEnd = shifted;
		CHECK(!CampaignAimArrivalOverdue(request) && refused(false, request, Error::UnsupportedCampaignState),
			"the booked landing is no longer overdue and never waits again by itself");
	}
	RemoveLoadedSectorResident(resident);
	// The players are on the map at the booked minute: it lands, once.
	InitializeJa2CampaignClock(minute * NUM_SEC_IN_MIN);
	const auto arrived = ArriveAimMercChecked(request);
	const auto stockEnd = (minute / 1440 + days) * 1440 + ((minute % 1440) / 60) * 60;
	CHECK(arrived && arrived.landingX == 9 && arrived.landingY == 1 && arrived.contractEndMinute == stockEnd &&
		static_cast<std::int32_t>(stockEnd) == pendingEnd - 1440 && actor->employment().endTime() == static_cast<std::int32_t>(stockEnd) &&
		actor->employment().lastContractUpdateTime() == minute && actor->assignment().current() < ON_DUTY &&
		actor->deployment().strategicInsertionCode() == INSERTION_CODE_CENTER && gMercProfiles[0].bMercStatus == days &&
		LaptopSaveInfo.iCurrentBalance == balance,
		"the postponed landing arrives with stock's contract for its actual minute and no charge");
	CHECK(refused(true, request, Error::InvalidPendingState) && retire(request.event) && delayed() == 0,
		"the landing cannot happen twice; the dispatcher retires its event");
}

// Wall 4 through the real dispatcher: the hook books the landing again while
// the landing sector is loaded (rule 2), during a battle elsewhere (rule 3)
// and once it is overdue, retiring each executing event, then lands beside the
// loaded world on the tactical screen, as the server does.
void TestNativeDispatchLoadedWorld(const CampaignAimHireResult& hire, std::uint32_t days)
{
	[[maybe_unused]] auto screen = OverrideCurrentScreen(MAP_SCREEN);
	CHECK(!DedicatedCoopArrivalWaitsForMap(), "each loaded-world dispatch run starts with no map wait");
	auto& queue = GetJa2CampaignEventQueue();
	auto* actor = ResolveJa2TacticalEntity(hire.actor);
	const auto* first = queue.head();
	CHECK(actor && first && first->ubCallbackID == EVENT_DELAYED_HIRING_OF_MERC,
		"loaded-world dispatch owns the real pending hire and its event");
	if (!actor || !first) return;
	const auto slot = actor->identity().id().i;
	const auto balance = LaptopSaveInfo.iCurrentBalance;
	auto pendingEnd = actor->employment().endTime();
	const auto later = AddStrategicEventUsingSecondsChecked(EVENT_CHANGELIGHTVAL,
		(hire.arrivalMinute + 10) * NUM_SEC_IN_MIN + 1u, 9);
	CHECK(later, "a real later native event stays behind the landing");
	if (!later) return;
	const auto laterSnapshot = later.event->snapshot();
	auto& game = GetGameContext();
	auto& host = game.campaignSimulation();
	gubEnvLightValue = 2;
	// One real clock second ending at `seconds`; an event before it runs overdue.
	const auto dispatchTo = [&](std::uint32_t seconds) {
		InitializeJa2CampaignClock(seconds - 1u);
		game.runtime().campaignClockScheduler().reset();
		UnLockPauseState(); UnPauseGame(); SetGameSecondsPerSecond(1);
		bool threw = false;
		try { host.simulate({host.diagnostics().ticks + 1, 1000000, 1000000}); }
		catch (...) { threw = true; }
		return !threw && !host.failed() && GetWorldTotalSeconds() == seconds;
	};
	const auto dispatchAt = [&](std::uint32_t minute) { return dispatchTo(minute * NUM_SEC_IN_MIN); };
	const auto landing = [&](CampaignEventId* id) {
		std::size_t count = 0;
		for (const auto* event = queue.head(); event; event = event->next)
			if (event->ubCallbackID == EVENT_DELAYED_HIRING_OF_MERC && static_cast<std::uint16_t>(event->uiParam) == slot)
			{
				++count;
				if (id) *id = event->id;
			}
		return count;
	};
	const auto pendingAt = [&](std::uint32_t minute, CampaignEventId retired) {
		CampaignEventId id{};
		const STRATEGICEVENT* booked = nullptr;
		if (landing(&id) != 1) return false;
		for (const auto* event = queue.head(); event; event = event->next) if (event->id == id) booked = event;
		return booked && id != retired && booked->uiTimeStamp == minute * NUM_SEC_IN_MIN &&
			booked->ubEventType == ONETIME_EVENT && booked->uiParam == slot && booked->ubFlags == 0 &&
			actor->deployment().arrivalTime() == minute && actor->assignment().current() == IN_TRANSIT &&
			!actor->deployment().groupId() && !actor->roster().inSector() &&
			actor->employment().endTime() == pendingEnd && gMercProfiles[0].bMercStatus == MERC_HIRED_BUT_NOT_ARRIVED_YET &&
			LaptopSaveInfo.iCurrentBalance == balance && queue.validate();
	};
	std::uint32_t minute = hire.arrivalMinute;
	CampaignEventId executing = first->id;
	SetJa2TacticalWorldSector(9, 1, 0); NotifyJa2TacticalWorldLoaded(1);
	CHECK(dispatchAt(minute) && pendingAt(minute + 1, executing) && DedicatedCoopArrivalWaitsForMap(),
		"the real dispatcher books a landing into the loaded sector for the next minute, retires its event and waits for the map");
	SettleDedicatedCoopArrivalMapWait();
	CHECK(DedicatedCoopArrivalWaitsForMap(), "the runtime's settle keeps the map wait while the world is loaded");
	++minute;
	landing(&executing);
	SetJa2TacticalWorldSector(10, 1, 0);
	auto& resident = AddLoadedSectorResident(10, 1);
	gTacticalStatus.fEnemyInSector = TRUE;
	CHECK(dispatchAt(minute) && pendingAt(minute + 1, executing),
		"a battle in the loaded world keeps the landing pending through the real dispatcher, one event at a time");
	++minute;
	gTacticalStatus.fEnemyInSector = FALSE;
	// Overdue beside the held world (B2): a warp that skips events left it
	// behind the clock; the hook books it again instead of failing the arrival.
	landing(&executing);
	const std::uint32_t overdueAt = minute * NUM_SEC_IN_MIN + 2 * NUM_SEC_IN_MIN + 7;
	const std::uint32_t booked = (overdueAt - 1) / NUM_SEC_IN_MIN + 1;
	pendingEnd = static_cast<std::int32_t>(ShiftedPendingAimContractEnd(static_cast<std::uint64_t>(pendingEnd), minute, booked));
	CHECK(dispatchTo(overdueAt) && pendingAt(booked, executing),
		"an overdue landing beside the loaded world is booked again by the real dispatcher, one event at a time");
	minute = booked;
	bool landed = false;
	{
		[[maybe_unused]] auto tactical = OverrideCurrentScreen(GAME_SCREEN);
		landed = dispatchAt(minute);
	}
	const auto groupId = GetJa2StrategicGroupId(actor->deployment().groupId());
	const auto* group = ResolveJa2StrategicGroup(groupId);
	const auto stockEnd = (minute / 1440 + days) * 1440 + ((minute % 1440) / 60) * 60;
	CHECK(landed && landing(nullptr) == 0 && IsJa2TacticalWorldLoaded() && gWorldSectorX == 10 &&
		resident.roster().inSector() && actor->assignment().current() < ON_DUTY &&
		!actor->roster().inSector() && actor->deployment().strategicInsertionCode() == INSERTION_CODE_CENTER &&
		group && group->ubSectorX == 9 && group->ubSectorY == 1 && group->ubGroupSize == 1 &&
		actor->employment().endTime() == static_cast<std::int32_t>(stockEnd) &&
		actor->employment().lastContractUpdateTime() == minute && gMercProfiles[0].bMercStatus == days,
		"after the battle the real dispatcher lands the merc beside the loaded world at its booked minute, on the strategic map");
	PauseGame();
	const auto committedClock = CaptureJa2CampaignClock();
	const auto committedGroup = actor->deployment().groupId();
	std::vector<CampaignEventSnapshot> retained;
	CHECK(queue.capture(retained), "capture the native events after the landing");
	for (unsigned repeat = 0; repeat < 8; ++repeat)
	{
		std::vector<CampaignEventSnapshot> current;
		host.simulate({host.diagnostics().ticks + 1, 1000000, 1000000});
		CHECK(queue.capture(current) && current == retained && CaptureJa2CampaignClock() == committedClock &&
			actor->deployment().groupId() == committedGroup && LaptopSaveInfo.iCurrentBalance == balance,
			"later ticks cannot land the merc again");
	}
	CHECK(queue.validate() && later.event->snapshot() == laterSnapshot && gubEnvLightValue == 2 &&
		LaptopSaveInfo.iCurrentBalance == balance,
		"the postponed landings keep the later native event and the funds");
	RemoveLoadedSectorResident(resident);
	// Back on the map: the runtime's per-frame settle clears the wait, so the
	// next sector entered is not sent back to the map (B1).
	NotifyJa2TacticalWorldUnloaded(); ClearJa2TacticalWorldSector();
	CHECK(DedicatedCoopArrivalWaitsForMap(), "the map wait is still marked until something settles it");
	fInMapMode = TRUE;
	SettleDedicatedCoopArrivalMapWait();
	fInMapMode = FALSE;
	CHECK(!DedicatedCoopArrivalWaitsForMap(), "once the map is up the runtime's settle clears the map wait");
}

// The landing zone can move under a merc on the way without a word to them:
// stock moves it when the enemy takes its airspace (UpdateAirspaceControl), and
// the campaign's scripts may. The real dispatcher then lands them where the
// zone is now, as MercArrivesCallback has it; bound for the old place, the
// checked landing would refuse them and end the campaign server.
void TestNativeDispatchMovedZone(const CampaignAimHireResult& hire)
{
	[[maybe_unused]] auto screen = OverrideCurrentScreen(MAP_SCREEN);
	auto& queue = GetJa2CampaignEventQueue();
	auto* actor = ResolveJa2TacticalEntity(hire.actor);
	CHECK(actor && actor->deployment().sectorX() == 9 && actor->deployment().sectorY() == 1 && queue.size() == 1,
		"a merc on the way to the first landing zone");
	if (!actor) return;
	auto& game = GetGameContext();
	auto& host = game.campaignSimulation();
	const auto dispatchAt = [&](std::uint32_t minute) {
		InitializeJa2CampaignClock(minute * NUM_SEC_IN_MIN - 1u);
		game.runtime().campaignClockScheduler().reset();
		UnLockPauseState(); UnPauseGame(); SetGameSecondsPerSecond(1);
		bool threw = false;
		try { host.simulate({host.diagnostics().ticks + 1, 1000000, 1000000}); }
		catch (...) { threw = true; }
		PauseGame();
		return !threw && !host.failed() && GetWorldTotalSeconds() == minute * NUM_SEC_IN_MIN;
	};
	// Moved into the loaded sector: the landing waits for the map there.
	gsMercArriveSectorX = 13; gsMercArriveSectorY = 2;
	SetJa2TacticalWorldSector(13, 2, 0); NotifyJa2TacticalWorldLoaded(1);
	CHECK(dispatchAt(hire.arrivalMinute) && queue.size() == 1 && actor->assignment().current() == IN_TRANSIT &&
		actor->deployment().arrivalTime() == hire.arrivalMinute + 1 && DedicatedCoopArrivalWaitsForMap(),
		"a landing whose zone moved into the loaded sector waits for the map instead of ending the server");
	NotifyJa2TacticalWorldUnloaded(); ClearJa2TacticalWorldSector();
	fInMapMode = TRUE;
	SettleDedicatedCoopArrivalMapWait();
	fInMapMode = FALSE;
	// Moved again while it waited: they land in the last place.
	gsMercArriveSectorX = 8; gsMercArriveSectorY = 3;
	CHECK(dispatchAt(hire.arrivalMinute + 1) && queue.size() == 0 && !DedicatedCoopArrivalWaitsForMap(),
		"the moved landing happens once and leaves no event");
	const auto* group = ResolveJa2StrategicGroup(GetJa2StrategicGroupId(actor->deployment().groupId()));
	CHECK(group && group->ubSectorX == 8 && group->ubSectorY == 3 && !group->fBetweenSectors && group->ubGroupSize == 1 &&
		actor->assignment().current() < ON_DUTY && actor->deployment().sectorX() == 8 && actor->deployment().sectorY() == 3 &&
		actor->deployment().sectorZ() == 0, "the merc and their squad stand where the landing zone is now");
}

void TestNativeArrival(bool dispatch)
{
	// ctest starts both modes together, and their clocks can read the same
	// tick: the root names the mode and draws a random part, so one process's
	// cleanup can never delete the other's files.
	const auto root = std::filesystem::temp_directory_path() /
		("ja2-native-aim-arrival-" + std::string(dispatch ? "dispatch-" : "direct-") + std::to_string(
			std::chrono::steady_clock::now().time_since_epoch().count()) + "-" +
		 std::to_string(std::random_device{}()));
	WriteFixtureImage(root / "FACES/01.sti", 1);
	WriteFixtureImage(root / "IMPFACES/01.sti", 1);
	WriteFixtureImage(root / "ANIMS/S_MERC/S_WALK.STI", 8);
	CHECK(InitializeMemoryManager(), "initialize native memory");
	vfs_init::VfsConfig config;
	auto* profile = new vfs_init::Profile();
	profile->m_name = vfs::String("native-aim-arrival");
	profile->m_root = vfs::Path(root.generic_u8string()); profile->m_writable = true;
	config.addProfile(profile, true);
	CHECK(vfs_init::initVirtualFileSystem(config), "initialize private native content VFS");
	CHECK(InitializeFileManager(nullptr) && InitializeVideoObjectManager(), "initialize native image readers");
	CHECK(AllocateWorldTileMap(WORLD_MAX), "allocate native world storage without loading a tactical world");
	LoadGameAPBPConstants();
	gGameExternalOptions.fShowCamouflageFaces = FALSE;
	gGameExternalOptions.fDynamicOpinions = TRUE;
	gGameExternalOptions.autoSaveOnAssertionFailure = FALSE;
	gMercProfiles[0].ubFaceIndex = 1;
	gMercProfiles[0].uiBlinkFrequency = 3000;
	gMercProfiles[0].uiExpressionFrequency = 2000;
	gMercProfiles[0].bAgility = gMercProfiles[0].bDexterity = gMercProfiles[0].bStrength = 80;
	gMercProfiles[0].bExpLevel = 5;
	gMercProfiles[0].bWisdom = 80;

	gGameOptions.ubSquadSize = 6;
	gfFirstHeliRun = TRUE;
	std::fill(std::begin(gMercProfiles[0].bBuddy), std::end(gMercProfiles[0].bBuddy), -1);
	std::fill(std::begin(gMercProfiles[0].bHated), std::end(gMercProfiles[0].bHated), -1);
	gMercProfiles[0].bLearnToLike = gMercProfiles[0].bLearnToHate = 255;
	InitSquads();
	DedicatedCoopArrivalState owner;
	if (dispatch)
	{
		CHECK(BindDedicatedCoopArrivalState(owner) && !owner.establishedAimArrivals(), "runtime owner begins in explicit starter mode");
		for (const auto initial : {TRUE, FALSE})
		{
			gTacticalStatus.fDidGameJustStart = initial;
			CHECK(!UsesCheckedDedicatedCoopAimArrivals(), "bound starter cohort retains legacy dispatch even after DidGameJustStart clears");
		}
		owner.enableEstablishedAimArrivals();
		CHECK(owner.establishedAimArrivals() && UsesCheckedDedicatedCoopAimArrivals(), "explicit established promotion enables checked dispatch");
	}
	const auto run = [&](std::uint32_t days, int mode) {
		InitializeJa2CampaignClock(86400 + 8 * 3600);
		NotifyJa2TacticalWorldUnloaded(); ClearJa2TacticalWorldSector();
		gsMercArriveSectorX = 9; gsMercArriveSectorY = 1;
		gMercProfiles[0].bMercStatus = 0;
		gMercProfiles[0].sMedicalDepositAmount = 321;
		const auto hire = HireAimMercChecked({0, days, false});
		CHECK(hire, "arrival fixture uses the actual checked native constructor and delayed event");
		if (!hire) return;
		auto* actor = ResolveJa2TacticalEntity(hire.actor);
		STRATEGICEVENT* event = GetStrategicEventListHead();
		CHECK(actor && event, "native pending actor and event exist");
		if (!actor || !event) return;
		const CampaignAimArrivalRequest request{event->id, hire.actor};
		TacticalActor* resident = nullptr;
		if (dispatch || mode == 8)
		{
			if (mode == 8) TestPostponedLanding(hire, days);
			else if (mode == 2) TestNativeDispatchLoadedWorld(hire, days);
			else if (mode == 9) TestNativeDispatchMovedZone(hire);
			else TestNativeDispatch(hire, days, mode != 0);
			if (actor->assignment().current() < ON_DUTY)
				CHECK(RemoveCharacterFromSquads(actor), "remove dispatched actor from its real squad during teardown");
			CHECK(TacticalActorLifecycle::destroy(*actor), "destroy actual dispatched native actor");
			EmptyDialogueQueue(); GetJa2CampaignEventQueue().clear();
			NotifyJa2TacticalWorldUnloaded(); ClearJa2TacticalWorldSector();
			gTacticalStatus.fEnemyInSector = FALSE; SetJa2TacticalCombatMode(false);
			return;
		}
		const auto reject = [&](CampaignAimArrivalRequest rejected, Error error) {
			const auto clock = CaptureJa2CampaignClock();
			const auto status = gMercProfiles[0].bMercStatus;
			const auto assignment = actor->assignment().current();
			const auto group = actor->deployment().groupId();
			std::vector<CampaignEventSnapshot> before, after;
			CHECK(GetJa2CampaignEventQueue().capture(before), "capture native queue before rejected arrival");
			const auto result = ArriveAimMercChecked(rejected);
			CHECK(!result && result.error == error && !result.mutationMayHaveStarted &&
				!result.actor.valid() && !result.group.valid(), "checked arrival rejects before native effects");
			CHECK(GetJa2CampaignEventQueue().capture(after) && before == after &&
				clock == CaptureJa2CampaignClock() && status == gMercProfiles[0].bMercStatus &&
				assignment == actor->assignment().current() && group == actor->deployment().groupId(),
				"rejected arrival preserves actor, queue, clock and profile state");
		};
		reject(request, Error::InvalidEvent);
		InitializeJa2CampaignClock(hire.arrivalMinute * NUM_SEC_IN_MIN);
		auto wrong = request; ++wrong.actor.incarnation;
		reject(wrong, Error::InvalidActor);
		wrong = request; ++wrong.event.value;
		reject(wrong, Error::InvalidEvent);
		for (int change = 0; change < 4; ++change)
		{
			if (change == 0) event->uiParam += 65536;
			if (change == 1) event->ubEventType = QUEUED_EVENT;
			if (change == 2) event->uiTimeOffset = 1;
			if (change == 3) event->ubFlags = SEF_DELETION_PENDING;
			reject(request, Error::InvalidEvent);
			event->uiParam = actor->identity().id().i; event->ubEventType = ONETIME_EVENT;
			event->uiTimeOffset = 0; event->ubFlags = 0;
		}
		const auto duplicate = AddStrategicEventChecked(EVENT_DELAYED_HIRING_OF_MERC,
			hire.arrivalMinute, actor->identity().id().i + 65536u);
		CHECK(duplicate, "add a real duplicate alias event to the native queue");
		reject(request, Error::InvalidEvent);
		for (auto* node = GetStrategicEventListHead(); node; node = node->next)
			if (node->id != event->id && node->ubCallbackID == EVENT_DELAYED_HIRING_OF_MERC)
			{ GetJa2CampaignEventQueue().erase(node); break; }
		if (days == 7 && mode == 0)
		{
			actor->identity().profile() = JOHN_MERC;
			reject(request, Error::UnsupportedProfile);
			actor->identity().profile() = 0;
			CHECK(AddJa2StrategicSquadActor(39, hire.actor) == 0, "seed real hidden squad membership");
			reject(request, Error::InvalidPendingState);
			RemoveJa2StrategicSquadActor(39, hire.actor);
			GROUP hidden{}; PLAYERGROUP hiddenMember{};
			hidden.ubGroupID = 201; hidden.usGroupTeam = OUR_TEAM; hidden.ubGroupSize = 1;
			hiddenMember.actor = hire.actor; hidden.pPlayerList = &hiddenMember;
			hidden.next = gpGroupList; gpGroupList = &hidden;
			CHECK(AdoptJa2StrategicGroup(hidden), "adopt actual unrelated group with hidden pending membership");
			reject(request, Error::InvalidPendingState);
			++hiddenMember.actor.incarnation;
			reject(request, Error::InvalidPendingState);
			hiddenMember.actor = {63, 400}; hiddenMember.next = &hiddenMember;
			reject(request, Error::InvalidPendingState);
			hiddenMember.next = nullptr; hidden.pPlayerList = nullptr;
			GROUP* following = hidden.next; hidden.next = &hidden;
			reject(request, Error::InvalidPendingState);
			hidden.next = following; ReleaseJa2StrategicGroup(hidden); gpGroupList = following;
			// Stock insures a merc who is still on the way, and that landing once stopped the
			// server. What stock never writes is still refused; the last terms stay for the landing.
			auto& terms = actor->employment();
			const INT32 today = static_cast<INT32>(CaptureJa2CampaignClock().day);
			terms.insuranceLengthDays() = 6;
			reject(request, Error::InvalidPendingState);
			terms.lifeInsurance() = 1;
			reject(request, Error::InvalidPendingState);
			terms.insuranceStartDay() = today + 1;
			reject(request, Error::InvalidPendingState);
			terms.insuranceStartDay() = today; terms.insuranceLengthDays() = 8;
			reject(request, Error::InvalidPendingState);
			terms.insuranceLengthDays() = 6;
		}
		if (mode == 2)
		{
			gGameOptions.ubSquadSize = 1;
			for (std::size_t squad = 0; squad < NUMBER_OF_SQUADS; ++squad)
			{
				auto& other = *GetJa2SoldierRepository().resolve(squad + 1);
				other.identity().id() = SoldierID{static_cast<UINT16>(squad + 1)};
				other.identity().incarnation() = IssueJa2TacticalEntityIncarnation();
				other.identity().profile() = NO_PROFILE; other.identity().bodyType() = REGMALE;
				other.roster().active() = TRUE; other.roster().team() = OUR_TEAM;
				other.assignment().current() = ON_DUTY;
				other.vitals().health() = other.vitals().maximumHealth() = 80;
				other.deployment().sectorX() = 9; other.deployment().sectorY() = 1; other.deployment().sectorZ() = 0;
				CHECK(AdoptJa2TacticalEntity(other) && AddCharacterToSquad(&other, squad),
					"fill every real native squad to capacity without replacing the arrival implementation");
			}
		}
		if (mode == 3 || mode == 4)
		{
			for (auto& sector : StrategicMap) { sector.fEnemyControlled = TRUE; sector.usAirType = 0; }
			if (mode == 4)
			{
				auto& landing = StrategicMap[CALCULATE_STRATEGIC_INDEX(8, 1)];
				landing.fEnemyControlled = FALSE;
				// One as near that their missiles reach is no place to fly to.
				auto& covered = StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 2)];
				covered.fEnemyControlled = FALSE; covered.usAirType = AIRSPACE_ENEMY_ACTIVE;
			}
		}
		if (mode == 5 || mode == 6)
		{
			// Fill the real native dialogue deque to its next allocation boundary.
			// A failed push leaves it there, so the retained arrival/Lua dialogue
			// enqueue must exercise the callback's actual allocation-exception path.
			bool allocationBoundary = false;
			RejectNativeAllocations = true;
			try
			{
				for (unsigned i = 0; i < 512; ++i)
					AdditionalTacticalCharacterDialogue_CallsLua(actor, 0, 0, 0);
			}
			catch (const std::bad_alloc&) { allocationBoundary = true; }
			RejectNativeAllocations = false;
			CHECK(allocationBoundary, "prime an actual native dialogue allocation failure without shipping hooks");
		}
		if (mode == 1)
		{
			// Deliberately retain matching coordinates without loading a world.
			// The legacy callback's coordinate-only test would enter tactical insertion.
			SetJa2TacticalWorldSector(9, 1, 0);
		}
		if (mode == 7)
		{
			// Wall 4, rule 1: players in a loaded world elsewhere, no battle.
			SetJa2TacticalWorldSector(10, 1, 0); NotifyJa2TacticalWorldLoaded(1);
			resident = &AddLoadedSectorResident(10, 1);
			CHECK(ClassifyCampaignAimLanding(CaptureCampaignAimLandingState()) ==
				CampaignAimLandingPath::ArriveBesideLoadedWorld, "a quiet world elsewhere lands beside it");
			std::vector<CampaignEventSnapshot> before, after;
			CHECK(GetJa2CampaignEventQueue().capture(before), "capture before the refused postponement");
			const auto waited = PostponeAimMercArrivalChecked(request);
			CHECK(!waited && waited.error == Error::UnsupportedCampaignState && !waited.mutationMayHaveStarted &&
				GetJa2CampaignEventQueue().capture(after) && before == after &&
				actor->deployment().arrivalTime() == hire.arrivalMinute,
				"a landing that can arrive beside the loaded world never waits");
		}
		const auto originalEnd = actor->employment().endTime();
		RejectNativeAllocations = mode == 5;
		StaleSquadActor = actor; InjectStaleSquad = mode == 6; StaleSquadInjected = false;
		const auto result = ArriveAimMercChecked(request);
		RejectNativeAllocations = false; InjectStaleSquad = false; StaleSquadActor = nullptr;
		if (mode == 6)
		{
			CHECK(StaleSquadInjected && GetJa2StrategicSquadActor(39, 0) == StaleSquadIdentity &&
				!ResolveJa2TacticalEntity(StaleSquadIdentity) && ResolveJa2TacticalEntity(hire.actor) == actor,
				"native callback-time mutation leaves a stale same-slot squad entry while original actor remains exact");
			CHECK(RemoveJa2StrategicSquadActor(39, StaleSquadIdentity), "remove injected stale native squad during fixture teardown");
		}
		// Mode 3: the enemy holds every sector around, as after a defeat that left
		// nobody alive. Stock lands the merc in the landing sector all the same.
		const bool expectedSuccess = mode != 2 && mode != 5 && mode != 6;
		if (expectedSuccess)
		{
			CHECK(result && result.mutationMayHaveStarted && result.actor == hire.actor &&
				result.landingX == (mode == 4 ? 8 : 9) && result.landingY == 1 && result.group.valid(),
				"actual offscreen arrival assigns exactly the hired native actor to a real squad/group");
			CHECK(IsJa2TacticalWorldLoaded() == (mode == 7) && (!resident || (resident->roster().inSector() &&
				gWorldSectorX == 10 && gWorldSectorY == 1 && !gbWorldSectorZ)) && actor->roster().inSector() == FALSE &&
				actor->assignment().current() < ON_DUTY && actor->deployment().groupId() == result.group.slot &&
				actor->deployment().strategicInsertionCode() == INSERTION_CODE_CENTER,
				"worldless arrival does not load or tactically insert even with stale matching coordinates");
			CHECK(result.contractEndMinute == originalEnd - 1440 &&
				actor->employment().endTime() == result.contractEndMinute && gMercProfiles[0].bMercStatus == days &&
				actor->employment().lastContractUpdateTime() == hire.arrivalMinute,
				"same-day arrival preserves the native recalculated contract endpoint");
			reject(request, Error::InvalidPendingState);
		}
		else
		{
			const auto expected = mode == 2 ? Error::SquadAssignmentFailed :
				mode == 6 ? Error::PostconditionFailed : Error::NativeFailure;
			CHECK(!result && result.error == expected && result.mutationMayHaveStarted && result.actor == hire.actor,
				"actual native capacity or allocation failure requires fail-stop without claiming rollback");
			if (mode == 5 || mode == 6)
				CHECK(actor->assignment().current() < ON_DUTY && actor->deployment().groupId() != 0 &&
					actor->employment().endTime() == originalEnd - 1440,
					"a native dialogue allocation exception retains already committed group and contract effects");
		}
		CHECK(GetJa2CampaignEventQueue().size() == 1 && GetStrategicEventListHead() == event,
			"the executing delayed event remains owned by its dispatcher until callback success");
		if (mode == 0)
		{
			// Stock's removal marks the record inactive before it deletes it. The
			// people of every sector leave this way: a slot that stays behind is
			// never used again, and the list of slots grows with every sector.
			const std::size_t slots = Ja2ActiveTacticalActorSlotCount();
			CHECK(AddJa2ActiveTacticalActor(hire.actor) >= 0 && Ja2ActiveTacticalActorSlotCount() == slots + 1,
				"the landed merc takes a slot in the sector");
			CHECK(TacticalRemoveSoldier(actor->identity().id()) && !actor->roster().active(), "stock removes the landed merc");
			CHECK(Ja2ActiveTacticalActorSlotCount() == slots && !RemoveJa2ActiveTacticalActor(hire.actor) &&
				!RemoveJa2AwayTacticalActor(hire.actor) && GetJa2TacticalRecordId(*actor) == hire.actor,
				"a removed merc leaves no slot behind");
		}
		else
		{
			if (actor->assignment().current() < ON_DUTY)
				CHECK(RemoveCharacterFromSquads(actor), "remove native squad membership during fixture teardown");
			CHECK(TacticalActorLifecycle::destroy(*actor), "destroy actual native arrived actor");
		}
		if (resident) RemoveLoadedSectorResident(*resident);
		if (mode == 2)
		{
			for (std::size_t squad = 0; squad < NUMBER_OF_SQUADS; ++squad)
			{
				auto& other = *GetJa2SoldierRepository().resolve(squad + 1);
				CHECK(RemoveCharacterFromSquads(&other), "remove native capacity fixture member");
				ReleaseJa2TacticalEntity(other); other.roster().active() = FALSE;
			}
			gGameOptions.ubSquadSize = 6;
		}
		EmptyDialogueQueue();
		for (auto& sector : StrategicMap) { sector.fEnemyControlled = FALSE; sector.usAirType = 0; }
		GetJa2CampaignEventQueue().clear();
		NotifyJa2TacticalWorldUnloaded(); ClearJa2TacticalWorldSector();
	};
	for (auto days : {1u, 7u, 14u}) run(days, 0);
	if (dispatch)
	{
		for (auto days : {7u, 14u}) run(days, 2); // Wall 4 through the real dispatcher.
		run(7, 9); // The landing zone moved while they were on the way.
		run(7, 1); // Terminal malformed dispatch is deliberately last.
	}
	else
	{
		for (int mode : {1, 2, 3, 4, 5, 6, 7}) run(7, mode);
		for (auto days : {1u, 7u, 14u}) run(days, 8); // Wall 4: booked again, then lands once.
		// The laptop hires at M.E.R.C. and I.M.P. too: a landing that is not from A.I.M. once
		// stopped the server.
		for (const UINT32 type : {UINT32{PROFILETYPE_MERC}, UINT32{PROFILETYPE_IMP}})
		{
			const INT32 contract = type == PROFILETYPE_MERC ? 1 : -1;
			InitializeJa2CampaignClock(86400 + 8 * 3600);
			NotifyJa2TacticalWorldUnloaded(); ClearJa2TacticalWorldSector();
			gMercProfiles[0].Type = type; gMercProfiles[0].bMercStatus = 0;
			MERC_HIRE_STRUCT order{};
			order.iTotalContractLength = contract; order.fUseLandingZoneForArrival = TRUE;
			order.sSectorX = gsMercArriveSectorX; order.sSectorY = gsMercArriveSectorY;
			if (type == PROFILETYPE_IMP) order.ubInsertionCode = INSERTION_CODE_ARRIVING_GAME;
			order.uiTimeTillMercArrives = GetMercArrivalTimeOfDay();
			CHECK(HireMerc(&order) == MERC_HIRE_OK, "stock's own hire for the other sites");
			auto* const actor = FindSoldierByProfileID(0, TRUE);
			const STRATEGICEVENT* const event = GetStrategicEventListHead();
			CHECK(actor && event, "a merc is on the way");
			if (!actor || !event) break;
			const CampaignAimArrivalRequest request{event->id, GetJa2TacticalEntityId(*actor)};
			InitializeJa2CampaignClock(order.uiTimeTillMercArrives * NUM_SEC_IN_MIN);
			const auto result = ArriveAimMercChecked(request);
			CHECK(result && result.landingX == 9 && result.landingY == 1 && result.group.valid() &&
				actor->assignment().current() < ON_DUTY && actor->employment().totalLength() == contract,
				"who was not hired at A.I.M. lands the same way");
			if (!result) std::printf("landing error %u\n", static_cast<unsigned>(result.error));
			if (actor->assignment().current() < ON_DUTY) CHECK(RemoveCharacterFromSquads(actor), "and leaves the squad again");
			CHECK(TacticalActorLifecycle::destroy(*actor), "destroy the landed merc");
			EmptyDialogueQueue(); GetJa2CampaignEventQueue().clear();
		}
		gMercProfiles[0].Type = PROFILETYPE_AIM;
	}
	if (dispatch)
	{
		UnbindDedicatedCoopArrivalState(owner);
		CHECK(!UsesCheckedDedicatedCoopAimArrivals(), "campaign owner teardown clears the checked dispatcher binding");
	}
	RemoveAllGroups(); ResetJa2StrategicSquadRosters();
	ReleaseWorldTileMap();
	ShutdownVideoObjectManager(); ShutdownFileManager();
	getVFS()->getProfileStack()->removeProfile(vfs::String("native-aim-arrival"));
	ShutdownMemoryManager(); std::error_code ignored; std::filesystem::remove_all(root, ignored);
}
}

// A big battle can have more than 255 people. Forgetting one of them as a
// target once counted the slots in 8 bits and never came to an end.
void TestTargetRemovalWithManySlots()
{
	constexpr std::size_t people = 300;
	auto& repository = GetJa2SoldierRepository();
	CHECK(repository.capacity() > people && Ja2ActiveTacticalActorSlotCount() == 0, "the fixture starts with an empty sector");
	for (std::size_t slot = 0; slot < people; ++slot)
	{
		auto& actor = *repository.resolve(slot);
		actor.identity().id() = SoldierID{static_cast<UINT16>(slot)};
		actor.identity().incarnation() = IssueJa2TacticalEntityIncarnation();
		actor.roster().active() = TRUE; actor.roster().inSector() = TRUE;
		actor.roster().team() = slot % 2 ? CIV_TEAM : OUR_TEAM; actor.aiBehavior().neutral() = TRUE;
		if (!AdoptJa2TacticalEntity(actor) || AddJa2ActiveTacticalActor(GetJa2TacticalEntityId(actor)) != static_cast<int>(slot))
			{ CHECK(false, "every person gets the next slot"); return; }
		gbSeenOpponents[slot][1] = TRUE;
		actor.awareness().opponentKnowledge()[1] = HEARD_THIS_TURN;
	}
	RemoveManAsTarget(repository.resolve(1));
	bool forgotten = true;
	for (std::size_t slot = 0; slot < people; ++slot)
		forgotten = forgotten && !gbSeenOpponents[slot][1] &&
			repository.resolve(slot)->awareness().opponentKnowledge()[1] == NOT_HEARD_OR_SEEN;
	CHECK(Ja2ActiveTacticalActorSlotCount() == people && forgotten, "all three hundred forget the dead one");
	for (std::size_t slot = 0; slot < people; ++slot)
	{
		auto& actor = *repository.resolve(slot);
		RemoveJa2ActiveTacticalActor(GetJa2TacticalRecordId(actor));
		ReleaseJa2TacticalEntity(actor); actor.roster().active() = FALSE; actor.roster().inSector() = FALSE;
	}
	CHECK(Ja2ActiveTacticalActorSlotCount() == 0, "and leave no slot behind");
}

int main(int argc, char** argv)
{
	std::setbuf(stdout, nullptr);
	const bool dispatch = argc == 2 && std::strcmp(argv[1], "--dispatch") == 0;
	if (argc > 2 || (argc == 2 && !dispatch)) return 2;
	if (dispatch)
	{
		DedicatedServerOptions options; options.enabled = true; options.mode = DedicatedServerMode::Coop;
		InstallDedicatedServerOptions(options);
	}
	auto& game = GetGameContext();
	if (!game.beginInitialization() || !game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) || !game.markRunning()) return 1;
	auto& repository = GetJa2SoldierRepository();
	repository.initializeSlots(); ResetJa2TacticalActorRosters();
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0};
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{63};
	gTacticalStatus.fDidGameJustStart = FALSE;
	gGameExternalOptions.ubGameMaximumNumberOfPlayerVehicles = 2;
	gGameExternalOptions.autoSaveOnAssertionFailure = FALSE;
	gGameExternalOptions.ubDefaultArrivalSectorX = 9; gGameExternalOptions.ubDefaultArrivalSectorY = 1;
	game.screenController().transitionTo(MAP_SCREEN, [](UINT32) { return false; });
	auto& profile = gMercProfiles[0];
	profile.Type = PROFILETYPE_AIM; profile.bMercStatus = 0;
	profile.ubBodyType = REGMALE; profile.bLife = profile.bLifeMax = 80;
	TestLandingPolicy();
	TestNativeArrival(dispatch);
	if (!dispatch) TestTargetRemovalWithManySlots();
	std::printf("native AIM arrival: %d failures\n", failures);
	return failures ? 1 : 0;
}
