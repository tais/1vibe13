#include "DedicatedCoopPlacement.h"

#include "types.h"
#include "CoopPlacementMap.h"
#include "DedicatedCoopPlayers.h"
#include "environment.h"
#include "Game Clock.h"
#include "GameSettings.h"
#include "PreBattle Interface.h"
#include "Rebel Command.h"
#include "Soldier Profile.h"
#include "strategic.h"
#include "strategicmap.h"
#include "TacticalActor.h"
#include "TacticalDeployment.h"
#include "TacticalEntityHost.h"

#include <Multiplayer/CoopPlacement.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <random>
#include <string>

using namespace CoopSession;

namespace
{
using Order = CoopPlacementOrder;
using Side = CoopPlacementSide;

static_assert(static_cast<int>(Side::North) == INSERTION_CODE_NORTH && static_cast<int>(Side::East) == INSERTION_CODE_EAST &&
	static_cast<int>(Side::South) == INSERTION_CODE_SOUTH && static_cast<int>(Side::West) == INSERTION_CODE_WEST);
constexpr Side SideOf(std::uint8_t insertion) noexcept
{
	return insertion == INSERTION_CODE_CENTER ? Side::Center : static_cast<Side>(insertion);
}

// After the first Done. Longer than a player may be away before their mercs are lent, so that
// whoever comes back in time still places them.
constexpr std::uint64_t WaitMilliseconds = 120000;

struct Placement
{
	std::uint64_t battle = 0;
	// What the two sides share, without the players' own marks.
	CoopPlacementSquad squad;
	CoopPlacementWorld world;
	// The entry points of the map, if it names them.
	std::array<std::vector<std::int32_t>, 4> edges;
	std::array<bool, 4> known{};
	std::vector<TacticalEntityId> mercs;
	std::vector<std::int32_t> tiles;
	std::vector<PeerIdentity> leaders;
	std::vector<PeerIdentity> done;
	std::uint64_t firstDone = 0, now = 0;
	bool entering = false;
};
Placement placement;
// The battle that may be placed now.
std::uint64_t offered = 0;
// Only for a place nobody chose: the campaign's own dice are not touched before the entry.
std::minstd_rand dice{std::random_device{}()};

CoopBookAnswer Answer(CoopBookOutcome outcome, const wchar_t* text = nullptr) { return MakeCoopBookAnswer(outcome, text); }

bool Leads(const PeerIdentity& player, std::size_t merc) noexcept
{
	return !IsZero(player) && merc < placement.leaders.size() && placement.leaders[merc] == player;
}
std::wstring OthersMerc(std::size_t merc)
{
	if (IsZero(placement.leaders[merc])) return L"That merc belongs to the other player.";
	return L"That merc belongs to " + DedicatedCoopPlayerName(placement.leaders[merc]) + L".";
}
bool IsDone(const PeerIdentity& player) noexcept
{
	return std::find(placement.done.begin(), placement.done.end(), player) != placement.done.end();
}
void NotDone(const PeerIdentity& player)
{
	placement.done.erase(std::remove(placement.done.begin(), placement.done.end(), player), placement.done.end());
}

// The sector's map as the entry will name it (EnterHeadlessPreBattle), with its entry points.
bool ReadMap()
{
	CHAR8 name[50] = {};
	const BOOLEAN alternateMap = gfUseAlternateMap;
	GetMapFileName(placement.squad.x, placement.squad.y, 0, name, FALSE, TRUE);
	gfUseAlternateMap = alternateMap;
	placement.squad.map = name;
	if (!ValidCoopPlacementMap(placement.squad.map)) return false;
	FullEngineCoopClientPresentationMapPlan plan;
	if (!ReadCoopPlacementMap(placement.squad.x, placement.squad.y, placement.squad.map, plan)) return false;
	placement.world = {plan.dimensions().columns, plan.dimensions().rows};
	for (std::uint8_t side = 0; side < 4; ++side)
	{
		placement.known[side] = plan.edgeTiles(side, placement.edges[side]);
		// Stock makes the points of a side that has a way in, but none of them saved.
		if (placement.edges[side].empty() && plan.entryPointOn(side)) placement.known[side] = false;
	}
	if (placement.squad.mercs.front().side == Side::Center)
	{
		placement.squad.center = plan.entryTile(4);
		if (!placement.world.contains(placement.squad.center)) return false;
	}
	for (CoopPlacementMerc& merc : placement.squad.mercs)
	{
		if (merc.side == Side::Center) continue;
		const auto side = static_cast<std::uint8_t>(merc.side);
		if (!placement.known[side] || !placement.edges[side].empty()) continue;
		// FindValidInsertionCode: nobody gets in there, so they come from another side.
		for (std::uint8_t other = 0; other < 4; ++other)
			if (plan.entryPointOn(other)) { merc.side = static_cast<Side>(other); break; }
	}
	return true;
}

CoopPlacementMerc MercOf(const TacticalActor& soldier, Side side)
{
	const auto part = [](int value) { return static_cast<std::uint8_t>((std::clamp)(value, 0, 255)); };
	const TacticalEntityId id = GetJa2TacticalEntityId(soldier);
	CoopPlacementMerc merc;
	merc.slot = id.slot; merc.incarnation = id.incarnation;
	merc.side = side;
	merc.group = soldier.deployment().groupId();
	const auto& profile = gMercProfiles[soldier.identity().profile()];
	merc.face = profile.ubFaceIndex;
	merc.imp = profile.Type == PROFILETYPE_IMP;
	merc.life = part(soldier.vitals().health()); merc.lifeMax = part(soldier.vitals().maximumHealth());
	merc.bleeding = part(soldier.vitals().bleeding()); merc.breathMax = part(soldier.vitals().maximumBreath());
	merc.morale = part(soldier.morale().morale());
	merc.name = soldier.identity().name();
	merc.name.resize((std::min)(merc.name.size(), MaximumCoopPlacementName));
	return merc;
}

CoopBookAnswer Begin(const CoopBookView& view, std::uint64_t battle)
{
	if (placement.battle == battle) return Answer(CoopBookOutcome::Applied); // the other player was first
	if (!view.strategic || placement.battle) return Answer(CoopBookOutcome::NotNow);
	if (!offered || battle != offered) return Answer(CoopBookOutcome::Stale);
	std::vector<NativePlacementMerc> mercs;
	// Whom nobody can place, stock's own entry spreads: then there is no screen.
	if (!ListHeadlessPreBattlePlacements(mercs) || mercs.size() > MaximumCoopPlacementMercs) mercs.clear();
	placement = {};
	placement.squad.battle = battle;
	placement.squad.x = gubPBSectorX; placement.squad.y = gubPBSectorY;
	placement.squad.night = NightTime() != FALSE;
	placement.squad.light = (std::clamp)(static_cast<std::uint8_t>(GetTimeOfDayAmbientLightLevel()), std::uint8_t(1), std::uint8_t(15));
	for (std::uint8_t side = 0; side < 4; ++side)
		placement.squad.deeper[side] = static_cast<std::uint16_t>((std::max)(0, static_cast<int>(RebelCommand::GetAdditionalDeployRange(side))));
	placement.squad.radius = gGameExternalOptions.usAmbushSpreadRadiusMercs; // only an ambush asks for it
	for (const NativePlacementMerc& listed : mercs)
	{
		const TacticalActor* const soldier = ResolveJa2TacticalEntity(listed.merc);
		if (!soldier) continue;
		placement.squad.mercs.push_back(MercOf(*soldier, SideOf(listed.side)));
		placement.mercs.push_back(listed.merc);
	}
	if (!placement.mercs.empty() && !ReadMap())
	{
		std::fprintf(stderr, "[dedicated] the map %s could not be read for the placement; the squad is spread\n", placement.squad.map.c_str());
		placement.squad.mercs.clear();
		placement.mercs.clear();
	}
	placement.battle = battle;
	placement.tiles.assign(placement.mercs.size(), NoCoopPlacement);
	placement.leaders.resize(placement.mercs.size());
	std::printf("[dedicated] placement began: id=%llu; sector=%u,%u; map=%s; mercs=%zu; ambush=%u\n",
		static_cast<unsigned long long>(battle), unsigned(placement.squad.x), unsigned(placement.squad.y), placement.squad.map.c_str(),
		placement.mercs.size(), placement.squad.center != NoCoopPlacement ? 1u : 0u);
	std::fflush(stdout);
	return Answer(CoopBookOutcome::Applied);
}

// Where everybody but these mercs stands.
std::vector<std::int32_t> TakenWithout(const std::vector<std::size_t>& mercs)
{
	std::vector<std::int32_t> taken;
	for (std::size_t i = 0; i < placement.tiles.size(); ++i)
		if (placement.tiles[i] != NoCoopPlacement && std::find(mercs.begin(), mercs.end(), i) == mercs.end())
			taken.push_back(placement.tiles[i]);
	return taken;
}
// The entry points of this merc's side, if only those are open to them.
const std::vector<std::int32_t>* PointsFor(std::size_t merc) noexcept
{
	const Side side = placement.squad.mercs[merc].side;
	if (side == Side::Center) return nullptr;
	const auto index = static_cast<std::size_t>(side);
	return placement.known[index] && !placement.squad.deeper[index] ? &placement.edges[index] : nullptr;
}

// Stock's click on the overhead map: everybody of these, or nobody.
CoopBookAnswer Place(const std::vector<std::size_t>& mercs, std::int32_t tile)
{
	std::vector<std::int32_t> taken = TakenWithout(mercs), chosen;
	for (const std::size_t merc : mercs)
	{
		if (!CoopPlacementAllowed(placement.world, placement.squad, placement.squad.mercs[merc].side, tile, CoopPlacementHill))
			return MakeCoopBookAnswer(CoopBookOutcome::Refused, nullptr, 1); // stock's box about a wrong place
		const auto* const points = PointsFor(merc);
		// Without points the entry finds the nearest place itself.
		const std::int32_t place = points ? NearestCoopPlacement(placement.world, *points, taken, tile) : tile;
		if (place == NoCoopPlacement) return MakeCoopBookAnswer(CoopBookOutcome::Refused, nullptr, 2); // and about no way in
		if (points) taken.push_back(place);
		chosen.push_back(place);
	}
	for (std::size_t i = 0; i < mercs.size(); ++i) placement.tiles[mercs[i]] = chosen[i];
	return Answer(CoopBookOutcome::Applied);
}

std::int32_t AnyPlace(std::size_t merc)
{
	const auto pick = [](std::int32_t below) { return static_cast<std::int32_t>(dice() % static_cast<unsigned>((std::max)(below, 1))); };
	const std::vector<std::int32_t> taken = TakenWithout({merc});
	if (const auto* const points = PointsFor(merc); points && !points->empty())
	{
		for (int attempt = 0; attempt < 20; ++attempt)
		{
			const std::int32_t tile = (*points)[static_cast<std::size_t>(pick(static_cast<std::int32_t>(points->size())))];
			if (std::find(taken.begin(), taken.end(), tile) == taken.end()) return tile;
		}
		return (*points)[static_cast<std::size_t>(pick(static_cast<std::int32_t>(points->size())))];
	}
	const auto& world = placement.world;
	const Side side = placement.squad.mercs[merc].side;
	for (int attempt = 0; attempt < 5000; ++attempt)
	{
		const std::int32_t tile = pick(world.columns * world.rows);
		const CoopPlacementPoint point = world.pointOf(tile % world.columns, tile / world.columns);
		if (point.x >= 0 && point.x <= world.width() && point.y >= 0 && point.y <= world.height() &&
			CoopPlacementAllowed(world, placement.squad, side, tile)) return tile;
	}
	return NoCoopPlacement;
}

CoopPlacementSquad SquadPage(const PeerIdentity& player)
{
	CoopPlacementSquad page = placement.squad;
	for (std::size_t i = 0; i < page.mercs.size(); ++i) page.mercs[i].mine = Leads(player, i);
	return page;
}
CoopPlacementPlaces PlacesPage(const PeerIdentity& player)
{
	CoopPlacementPlaces page;
	page.battle = placement.battle;
	page.done = IsDone(player);
	for (const PeerIdentity& leader : placement.leaders) page.waiting = page.waiting || (!IsZero(leader) && !IsDone(leader));
	if (placement.firstDone)
	{
		const std::uint64_t passed = placement.now - placement.firstDone;
		page.seconds = passed >= WaitMilliseconds ? std::uint16_t(0) : static_cast<std::uint16_t>((WaitMilliseconds - passed + 999) / 1000);
	}
	page.tiles = placement.tiles;
	return page;
}
}

bool DedicatedCoopPlacementActive() noexcept { return placement.battle != 0; }

void ResetDedicatedCoopPlacement() noexcept
{
	placement = {};
	offered = 0;
	WishHeadlessPreBattlePlacements({});
}

std::uint64_t UpdateDedicatedCoopPlacement(const DedicatedCoopPlacementFrame& frame) noexcept
{
	try
	{
		offered = frame.battle;
		if (!placement.battle) return 0;
		if (placement.battle != frame.battle)
		{
			// The battle was entered or left some other way.
			placement = {};
			return 0;
		}
		auto leaders = frame.leaders ? frame.leaders(placement.mercs) : std::vector<PeerIdentity>{};
		leaders.resize(placement.mercs.size());
		placement.leaders = std::move(leaders);
		placement.now = frame.nowMilliseconds;
		// Nobody is here: whoever comes back has the whole time again.
		if (frame.players.empty()) { placement.firstDone = 0; return 0; }
		// Without anybody to place the sector is entered at once.
		if (placement.done.empty() && !placement.mercs.empty()) { placement.firstDone = 0; return 0; }
		if (!placement.firstDone) placement.firstDone = frame.nowMilliseconds ? frame.nowMilliseconds : 1;
		bool everybody = true;
		for (const PeerIdentity& leader : placement.leaders) everybody = everybody && (IsZero(leader) || IsDone(leader));
		if (!frame.mayEnter || (!everybody && frame.nowMilliseconds - placement.firstDone < WaitMilliseconds)) return 0;
		std::vector<NativePlacementWish> wishes;
		for (std::size_t i = 0; i < placement.mercs.size(); ++i)
			if (placement.tiles[i] != NoCoopPlacement) wishes.push_back({placement.mercs[i], placement.tiles[i]});
		std::printf("[dedicated] placement ready: id=%llu; placed=%zu of %zu; everybody=%u\n",
			static_cast<unsigned long long>(placement.battle), wishes.size(), placement.mercs.size(), everybody ? 1u : 0u);
		std::fflush(stdout);
		WishHeadlessPreBattlePlacements(std::move(wishes));
		placement.entering = true;
		return placement.battle;
	}
	catch (...)
	{
		// Without this screen the players still have the panel, where the battle waits.
		ResetDedicatedCoopPlacement();
		return 0;
	}
}

void EndDedicatedCoopPlacement(bool entered) noexcept
{
	if (!placement.entering) return;
	if (!entered)
	{
		std::fprintf(stderr, "[dedicated] the placed squad could not enter the sector; the battle waits on the map again\n");
		std::fflush(stderr);
	}
	placement = {};
	WishHeadlessPreBattlePlacements({});
}

void WriteDedicatedCoopPlacement(const CoopBookView& view, CoopBookPublisher& book)
{
	if (!placement.battle || placement.mercs.empty())
	{
		book.truncate(CoopBookChapter::Placement, 0);
		return;
	}
	CoopBookWriter squad, places;
	WriteCoopPlacementSquad(squad, SquadPage(view.player));
	WriteCoopPlacementPlaces(places, PlacesPage(view.player));
	(void)book.write(CoopBookChapter::Placement, CoopPlacementSquadPage, squad.bytes());
	(void)book.write(CoopBookChapter::Placement, CoopPlacementPlacesPage, places.bytes());
}

CoopBookAnswer OrderDedicatedCoopPlacement(const CoopBookView& view, const CoopBookOrder& order)
{
	const unsigned number = order.kind & 15u;
	if (number > static_cast<unsigned>(Order::Last)) return Answer(CoopBookOutcome::Invalid);
	const Order wanted = static_cast<Order>(number);
	CoopBookReader from(order.bytes);
	CoopPlacementRequest request;
	if (!ReadCoopPlacementRequest(from, wanted, request)) return Answer(CoopBookOutcome::Invalid);
	if (wanted == Order::Begin) return Begin(view, request.battle);
	if (!placement.battle || request.battle != placement.battle) return Answer(CoopBookOutcome::Stale);
	std::vector<std::size_t> mine;
	for (std::size_t i = 0; i < placement.mercs.size(); ++i)
		if (Leads(view.player, i)) mine.push_back(i);
	if (mine.empty()) return Answer(CoopBookOutcome::Refused, L"None of your mercs is in this battle.");
	switch (wanted)
	{
		case Order::Place:
		case Order::PlaceGroup:
		{
			const auto at = std::find(placement.mercs.begin(), placement.mercs.end(), TacticalEntityId{request.slot, request.incarnation});
			if (at == placement.mercs.end()) return Answer(CoopBookOutcome::Stale);
			const auto merc = static_cast<std::size_t>(at - placement.mercs.begin());
			if (!Leads(view.player, merc)) return Answer(CoopBookOutcome::Refused, OthersMerc(merc).c_str());
			std::vector<std::size_t> placed;
			for (const std::size_t own : mine)
				if (own == merc || (wanted == Order::PlaceGroup && placement.squad.mercs[own].group == placement.squad.mercs[merc].group))
					placed.push_back(own);
			NotDone(view.player);
			return Place(placed, request.tile);
		}
		case Order::Spread:
			NotDone(view.player);
			for (const std::size_t merc : mine) placement.tiles[merc] = NoCoopPlacement;
			for (const std::size_t merc : mine) placement.tiles[merc] = AnyPlace(merc);
			return Answer(CoopBookOutcome::Applied);
		case Order::Clear:
			NotDone(view.player);
			for (const std::size_t merc : mine) placement.tiles[merc] = NoCoopPlacement;
			return Answer(CoopBookOutcome::Applied);
		case Order::Done:
			for (const std::size_t merc : mine)
				if (placement.tiles[merc] == NoCoopPlacement)
					return Answer(CoopBookOutcome::Refused, L"Place all your mercs before the battle begins.");
			if (!IsDone(view.player)) placement.done.push_back(view.player);
			return Answer(CoopBookOutcome::Applied);
		default: return Answer(CoopBookOutcome::Invalid);
	}
}
