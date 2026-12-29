#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MOVE_BOX_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MOVE_BOX_H

#include <Multiplayer/CoopCampaignGroups.h>
#include <Multiplayer/CoopRoutes.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

// Stock's box "Move mercs" on the strategic map (Map Screen Interface.cpp:
// SetUpMovingListsForSector, AddStringsToMoveBox, MoveMenuBtnCallback,
// HandleMoveoutOfSectorMovementTroops): who of a sector goes. The squads with their
// mercs, the cars with whoever is in them, then everybody else under "Other", each marked
// with stars when they go; a click changes that, and "Plot Travel Route" (or a second
// click at once on any line) sends them off. Nothing here moves anybody: the server parts
// the squads. Pure, so it is unit-tested without the renderer.
class FullEngineCoopClientMoveBox
{
public:
	// Stock's DBL_CLICK_DELAY_FOR_MOVE_MENU, and how many entries its first column holds.
	static constexpr std::uint64_t DoubleClickMs = 200;
	static constexpr std::size_t ColumnEntries = 40, Columns = 4;

	struct Person
	{
		TacticalEntityId actor{};
		std::int8_t squad = -1;   // stock's squad, below 0: in a car or "Other"
		std::int16_t vehicle = -1; // the car they are in, by its number
		StrategicGroupId group{};
		bool betweenSectors = false;
		// This player may send the whole squad, and take this merc out of it.
		bool maySend = false, mayTake = false;
		std::int8_t reason = CoopSession::CoopRouteMayTravel;
	};
	enum class LineKind : std::uint8_t { Title, Blank, All, Squad, Merc, OtherHeader, OtherMerc, Plot, Cancel, Vehicle, Rider };
	struct Line
	{
		LineKind kind = LineKind::Blank;
		std::size_t index = 0;    // the squad in squads(), the car in vehicles(), or the merc in people()
		std::uint8_t column = 0;
		bool marked = false;      // between stars
	};
	enum class Answer : std::uint8_t { None, Changed, Refused, Go, Closed };
	enum class Why : std::uint8_t { None, Stock, OnTheMove, SomeOthers, NotYourSquad, NotYourMerc };
	struct Squad { std::int8_t number = 0; bool goes = false; };
	// A car with somebody in it.
	struct Vehicle
	{
		std::int16_t number = 0;
		bool goes = false;
		// Aboard, but too badly hurt to go or to have a line; stock says so when the car is sent.
		Person helpless{};
	};

	// Opens for a sector's people and cars, in the team list's order; nobody goes yet.
	bool open(CoopSession::CoopRouteSector sector, std::vector<Person> people, std::vector<Vehicle> vehicles = {})
	{
		close();
		if (people.empty() && vehicles.empty()) return false;
		sector_ = sector;
		people_ = std::move(people);
		going_.assign(people_.size(), false);
		vehicles_ = std::move(vehicles);
		for (Vehicle& vehicle : vehicles_) vehicle.goes = false;
		rebuildSquads({});
		open_ = true;
		return true;
	}
	void close() noexcept { *this = FullEngineCoopClientMoveBox{}; }
	bool isOpen() const noexcept { return open_; }
	// The sector's people changed (stock's ReBuildMoveBox): whoever was marked and is still
	// where they were stays marked. Closes when nobody is left.
	void synchronize(const std::vector<Person>& people, std::vector<Vehicle> vehicles = {})
	{
		if (!open_) return;
		std::vector<bool> going(people.size(), false);
		for (std::size_t i = 0; i < people.size(); ++i)
			for (std::size_t j = 0; j < people_.size(); ++j)
				if (people_[j].actor == people[i].actor && people_[j].squad == people[i].squad && people_[j].vehicle == people[i].vehicle)
					going[i] = going_[j] && people[i].reason == CoopSession::CoopRouteMayTravel;
		const std::vector<Squad> before = squads_;
		people_ = people;
		going_ = std::move(going);
		rebuildSquads(before);
		for (Squad& squad : squads_) squad.goes = squad.goes && count(squad.number, true) != 0;
		for (Vehicle& vehicle : vehicles)
			vehicle.goes = std::any_of(vehicles_.begin(), vehicles_.end(),
				[&](const Vehicle& old) { return old.number == vehicle.number && old.goes; }) && riders(vehicle.number, true) != 0;
		vehicles_ = std::move(vehicles);
		if (people_.empty() && vehicles_.empty()) close();
	}

	CoopSession::CoopRouteSector sector() const noexcept { return sector_; }
	const std::vector<Person>& people() const noexcept { return people_; }
	const std::vector<Squad>& squads() const noexcept { return squads_; }
	const std::vector<Vehicle>& vehicles() const noexcept { return vehicles_; }
	bool goes(std::size_t person) const noexcept { return person < going_.size() && going_[person]; }
	// IsAnythingSelectedForMoving.
	bool any() const noexcept { return std::find(going_.begin(), going_.end(), true) != going_.end(); }

	// AddStringsToMoveBox's lines; each column but the first starts with two blank ones.
	std::vector<Line> lines() const
	{
		std::vector<Line> lines;
		if (!open_) return lines;
		std::uint8_t column = 0;
		std::size_t entries = 0;
		const auto add = [&](LineKind kind, std::size_t index, bool marked) {
			lines.push_back({kind, index, column, marked});
			++entries;
		};
		const auto next = [&] {
			if (entries <= ColumnEntries || column + 1u >= Columns) return;
			++column;
			entries = 0;
		};
		lines.push_back({LineKind::Title, 0, 0, false});
		lines.push_back({LineKind::Blank, 0, 0, false});
		if (squads_.size() > 1) lines.push_back({LineKind::All, 0, 0, false});
		for (std::size_t i = 0; i < squads_.size(); ++i)
		{
			add(LineKind::Squad, i, squads_[i].goes);
			for (std::size_t j = 0; j < people_.size(); ++j)
				if (people_[j].squad == squads_[i].number) add(LineKind::Merc, j, going_[j]);
			next();
		}
		for (std::size_t i = 0; i < vehicles_.size(); ++i)
		{
			add(LineKind::Vehicle, i, vehicles_[i].goes);
			for (std::size_t j = 0; j < people_.size(); ++j)
				if (people_[j].vehicle == vehicles_[i].number) add(LineKind::Rider, j, going_[j]);
			next();
		}
		if (count(-1, false))
		{
			add(LineKind::OtherHeader, 0, count(-1, true) == count(-1, false));
			for (std::size_t j = 0; j < people_.size(); ++j)
				if (other(people_[j]))
				{
					// Stock keeps these in the first column; a box holds no more than this.
					next();
					add(LineKind::OtherMerc, j, going_[j]);
				}
		}
		lines.push_back({LineKind::Blank, 0, 0, false});
		// Stock shows "Plot Travel Route" only once somebody goes.
		lines.push_back({any() ? LineKind::Plot : LineKind::Blank, 0, 0, false});
		lines.push_back({LineKind::Cancel, 0, 0, false});
		return lines;
	}

	// A left click on a line (MoveMenuBtnCallback). After Refused, why() and whom() say it.
	Answer click(std::size_t line, std::uint64_t nowMs)
	{
		why_ = Why::None;
		const std::vector<Line> all = lines();
		if (line >= all.size()) return Answer::None;
		const Line& at = all[line];
		if (at.kind == LineKind::Title || at.kind == LineKind::Blank) return Answer::None;
		if (clickedLine_ == line && clickedAt_ && nowMs - clickedAt_ < DoubleClickMs)
			return any() ? Answer::Go : Answer::None;
		clickedLine_ = line;
		clickedAt_ = nowMs ? nowMs : 1;
		switch (at.kind)
		{
			case LineKind::All:
			{
				// All this player may send; only when there are none it says why.
				const bool some = std::any_of(squads_.begin(), squads_.end(), [&](const Squad& squad) { return maySend(squad); });
				const auto left = [&](const Squad& squad) { return some && !maySend(squad); };
				const bool everybody = std::all_of(squads_.begin(), squads_.end(), [&](const Squad& squad) {
					return left(squad) || count(squad.number, true) == count(squad.number, false); });
				for (Squad& squad : squads_)
				{
					if (left(squad)) continue;
					if (everybody) squadStays(squad);
					else (void)squadGoes(squad);
				}
				break;
			}
			case LineKind::Squad:
				if (squads_[at.index].goes) squadStays(squads_[at.index]);
				else (void)squadGoes(squads_[at.index]);
				break;
			case LineKind::Vehicle:
				if (vehicles_[at.index].goes) vehicleStays(vehicles_[at.index]);
				else vehicleGoes(vehicles_[at.index]);
				break;
			case LineKind::OtherHeader:
				othersClicked();
				break;
			case LineKind::Merc:
			case LineKind::Rider:
			case LineKind::OtherMerc:
				mercClicked(at.index);
				break;
			case LineKind::Plot: return any() ? Answer::Go : Answer::None;
			case LineKind::Cancel: close(); return Answer::Closed;
			default: return Answer::None;
		}
		return why_ == Why::None ? Answer::Changed : Answer::Refused;
	}
	Why why() const noexcept { return why_; }
	const Person& whom() const noexcept { return whom_; }

	// Who goes after "Plot Travel Route": the first marked merc leads
	// (HandleSettingTheSelectedListOfMercs), and whoever cannot go with them is left out
	// (DeselectSelectedListMercsWhoCantMoveWithThisGuy): a car goes alone, and nobody walks
	// beside it. They part from their squads and cars all the same.
	struct Going
	{
		CoopSession::CoopSquadSplitOrder split;
		std::vector<TacticalEntityId> together; // the leader and whoever goes with them
		std::vector<StrategicGroupId> groups; // when nobody parts
		bool parts = false;
		TacticalEntityId leader{};
		bool betweenSectors = false;
	};
	Going going() const
	{
		Going result;
		result.split.sector = sector_;
		const Person* leader = nullptr;
		for (std::size_t i = 0; i < people_.size(); ++i)
		{
			const Person& person = people_[i];
			if (!going_[i]) continue;
			if (!leader) leader = &person;
			if (leader->betweenSectors ? !(person.group == leader->group) : person.betweenSectors) continue;
			result.split.going.push_back(person.actor);
			if (carried(person) != carried(*leader)) continue;
			result.together.push_back(person.actor);
			if (std::find(result.groups.begin(), result.groups.end(), person.group) == result.groups.end())
				result.groups.push_back(person.group);
		}
		if (!leader) return result;
		result.leader = leader->actor;
		result.betweenSectors = leader->betweenSectors;
		const auto leaves = [&](const Person& person) {
			return std::find(result.split.going.begin(), result.split.going.end(), person.actor) != result.split.going.end();
		};
		for (const Squad& squad : squads_)
			if (squad.goes && std::any_of(people_.begin(), people_.end(),
				[&](const Person& person) { return person.squad == squad.number && leaves(person); }))
				result.split.squads.push_back(static_cast<std::uint8_t>(squad.number));
		for (const Vehicle& vehicle : vehicles_)
			if (vehicle.goes && std::any_of(people_.begin(), people_.end(),
				[&](const Person& person) { return person.vehicle == vehicle.number && leaves(person); }))
				result.split.vehicles.push_back(static_cast<std::uint8_t>(vehicle.number));
		for (const Person& person : people_)
		{
			if (person.vehicle >= 0)
			{
				const bool drives = std::find(result.split.vehicles.begin(), result.split.vehicles.end(),
					static_cast<std::uint8_t>(person.vehicle)) != result.split.vehicles.end();
				result.parts = result.parts || (!person.betweenSectors && leaves(person) != drives);
				continue;
			}
			const bool marked = person.squad >= 0 && std::find(result.split.squads.begin(), result.split.squads.end(),
				static_cast<std::uint8_t>(person.squad)) != result.split.squads.end();
			if (person.betweenSectors) continue;
			result.parts = result.parts || (person.squad >= 0 ? leaves(person) != marked : leaves(person));
		}
		return result;
	}

private:
	// Neither in a squad nor in a car.
	static bool other(const Person& person) noexcept { return person.squad < 0 && person.vehicle < 0; }
	// The car that takes them along, or -1: a rider whose car stays gets out and walks.
	std::int16_t carried(const Person& person) const noexcept
	{
		return person.vehicle >= 0 && std::any_of(vehicles_.begin(), vehicles_.end(),
			[&](const Vehicle& vehicle) { return vehicle.number == person.vehicle && vehicle.goes; }) ? person.vehicle : std::int16_t{-1};
	}
	std::size_t count(std::int8_t squad, bool goingOnly) const noexcept
	{
		std::size_t number = 0;
		for (std::size_t i = 0; i < people_.size(); ++i)
			if ((squad < 0 ? other(people_[i]) : people_[i].squad == squad) && (!goingOnly || going_[i])) ++number;
		return number;
	}
	std::size_t riders(std::int16_t vehicle, bool goingOnly) const noexcept
	{
		std::size_t number = 0;
		for (std::size_t i = 0; i < people_.size(); ++i)
			if (people_[i].vehicle == vehicle && (!goingOnly || going_[i])) ++number;
		return number;
	}
	// SelectVehicleForMovement: everybody aboard who can, and the car once one of them goes.
	void vehicleGoes(Vehicle& vehicle)
	{
		for (std::size_t i = 0; i < people_.size(); ++i)
		{
			if (people_[i].vehicle != vehicle.number) continue;
			if (!people_[i].maySend) return refuse(Why::NotYourSquad, people_[i]);
			if (people_[i].reason == CoopSession::CoopRouteMayTravel) going_[i] = vehicle.goes = true;
			else refuse(Why::Stock, people_[i]);
		}
		if (vehicle.helpless.actor.valid()) refuse(Why::Stock, vehicle.helpless);
	}
	void vehicleStays(Vehicle& vehicle)
	{
		for (std::size_t i = 0; i < people_.size(); ++i)
			if (people_[i].vehicle == vehicle.number) going_[i] = false;
		vehicle.goes = false;
	}
	void rebuildSquads(const std::vector<Squad>& before)
	{
		squads_.clear();
		for (const Person& person : people_)
		{
			if (person.squad < 0 || std::any_of(squads_.begin(), squads_.end(),
				[&](const Squad& squad) { return squad.number == person.squad; })) continue;
			const auto old = std::find_if(before.begin(), before.end(), [&](const Squad& squad) { return squad.number == person.squad; });
			squads_.push_back({person.squad, old != before.end() && old->goes});
		}
	}
	void refuse(Why why, const Person& person)
	{
		// Stock reports the first.
		if (why_ != Why::None) return;
		why_ = why;
		whom_ = person;
	}
	bool maySend(const Squad& squad) const noexcept
	{
		return std::all_of(people_.begin(), people_.end(),
			[&](const Person& person) { return person.squad != squad.number || person.maySend; });
	}
	// SelectSquadForMovement: everybody who can; the squad only when all of them can.
	bool squadGoes(Squad& squad)
	{
		bool all = true;
		for (std::size_t i = 0; i < people_.size(); ++i)
		{
			if (people_[i].squad != squad.number) continue;
			if (!people_[i].maySend) { refuse(Why::NotYourSquad, people_[i]); return false; }
			if (people_[i].reason == CoopSession::CoopRouteMayTravel) going_[i] = true;
			else { all = false; refuse(Why::Stock, people_[i]); }
		}
		if (all) squad.goes = true;
		return all;
	}
	void squadStays(Squad& squad)
	{
		for (std::size_t i = 0; i < people_.size(); ++i)
			if (people_[i].squad == squad.number) going_[i] = false;
		squad.goes = false;
	}
	// SelectAllOtherSoldiersInList and its opposite.
	void othersClicked()
	{
		const bool stay = count(-1, true) == count(-1, false);
		bool some = false;
		Person who;
		for (std::size_t i = 0; i < people_.size(); ++i)
		{
			if (!other(people_[i])) continue;
			const bool can = people_[i].reason == CoopSession::CoopRouteMayTravel && people_[i].mayTake;
			if (!stay && !can)
			{
				some = true;
				who = people_[i];
			}
			going_[i] = !stay && can;
		}
		if (some) refuse(Why::SomeOthers, who);
	}
	void mercClicked(std::size_t index)
	{
		const Person& person = people_[index];
		const auto squad = std::find_if(squads_.begin(), squads_.end(), [&](const Squad& candidate) { return candidate.number == person.squad; });
		if (person.betweenSectors) return refuse(Why::OnTheMove, person);
		if (!person.mayTake) return refuse(Why::NotYourMerc, person);
		if (going_[index])
		{
			// The last one of a squad or in a car: all of it stays.
			const auto car = std::find_if(vehicles_.begin(), vehicles_.end(), [&](const Vehicle& candidate) { return candidate.number == person.vehicle; });
			if (squad != squads_.end() && count(person.squad, true) == 1) squadStays(*squad);
			else if (car != vehicles_.end() && riders(person.vehicle, true) == 1) vehicleStays(*car);
			else going_[index] = false;
			return;
		}
		if (person.reason != CoopSession::CoopRouteMayTravel) return refuse(Why::Stock, person);
		going_[index] = true;
		if (squad != squads_.end() && count(person.squad, true) == count(person.squad, false)) (void)squadGoes(*squad);
	}

	bool open_ = false;
	CoopSession::CoopRouteSector sector_{};
	std::vector<Person> people_;
	std::vector<bool> going_;
	std::vector<Squad> squads_;
	std::vector<Vehicle> vehicles_;
	std::size_t clickedLine_ = 0;
	std::uint64_t clickedAt_ = 0;
	Why why_ = Why::None;
	Person whom_{};
};

// The squads of those who go, the leader's first, once the map's record shows them parted:
// nobody else is in them any more. None while it does not. Whoever cannot stand (`canStand`)
// the box did not list: they are still in their squad, and stock's words about them follow.
template <class CanStand>
std::vector<StrategicGroupId> FullEngineCoopClientSquadsApart(const CoopSession::CoopCampaignGroups& groups,
	const std::vector<TacticalEntityId>& going, TacticalEntityId leader, CanStand&& canStand)
{
	std::vector<StrategicGroupId> squads;
	std::size_t found = 0;
	for (std::size_t i = 0; i < groups.groupCount; ++i)
	{
		const auto& group = groups.groups[i];
		bool leads = false, others = false;
		std::size_t here = 0;
		for (std::size_t member = group.firstMember; member < std::size_t(group.firstMember) + group.memberCount &&
			member < groups.memberCount; ++member)
		{
			const TacticalEntityId actor = groups.members[member].actor;
			if (std::find(going.begin(), going.end(), actor) != going.end())
			{
				++here;
				leads = leads || actor == leader;
			}
			else others = others || canStand(actor);
		}
		if (!here) continue;
		if (others) return {};
		found += here;
		squads.insert(leads ? squads.begin() : squads.end(), group.id);
	}
	if (found != going.size()) squads.clear();
	return squads;
}

#endif
