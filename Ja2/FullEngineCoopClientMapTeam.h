#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_TEAM_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_TEAM_H

#include <Multiplayer/CoopCampaignGroups.h>
#include <Multiplayer/CoopCampaignTeam.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <utility>

// Stock's team list on the co-op client's strategic map (S2a), as a pure
// model over the replicated team (mapscreen.cpp ReBuildCharactersList,
// SortListOfMercsInTeamPanel, ChangeCharacterListSortMethod,
// ChangeSelectedInfoChar, ChangeSelectedMapSector, DisplayCharacterList,
// GetMapscreenMercDepartureString, HighLightDestLine, HandleCommonGlowTimer,
// HandleContractTimeFlashForMercThatIsAboutLeave,
// HandleAssignmentsDoneAndAwaitingFurtherOrders, TeamListInfoRegionBtnCallBack;
// Map Screen Interface.cpp CharacterIsGettingPathPlotted,
// HandleDisplayOfSelectedMercArrows):
// - the list's order changes only when stock's does: when who is on the team
//   changes or the map opens (a rebuild: slot order, then the current sort,
//   never reversed), and on a sort button. Stock sorts with an exchange loop
//   whose ties depend on the order it starts from; it runs here as in stock;
// - the selected merc (stock's info character; kept by identity, where stock
//   keeps a list index) and the selected sector (the map's yellow sector);
// - several mercs selected at once (stock's fSelectedListOfMercsForMapScreen): Ctrl, Shift,
//   a right click on an assignment, a squad's number. One order then goes to all of them,
//   so only this player's own mercs can be among them (`Mine`);
// - each row's colour, its Departure column, the destination column's glow and
//   the contract and assignment flashes.
// The strings come from the Screen (stock's text tables); the panel draws.
class FullEngineCoopClientMapTeam
{
public:
	using Team = CoopSession::CoopCampaignTeam;
	using Member = CoopSession::CoopCampaignTeamMember;
	using Name = std::array<wchar_t, 32>;
	// Each member's name, by the member's index in the team.
	using Names = std::array<Name, CoopSession::MaximumCoopCampaignTeamMembers>;
	static constexpr std::size_t Capacity = CoopSession::MaximumCoopCampaignTeamMembers;
	// Stock's assignment values (Strategic/Assignments.h); the panel checks them against the enum.
	static constexpr std::int8_t OnDuty = 40, Vehicle = 43, InTransit = 44, TrainTeammate = 50, TrainByOther = 51, Dead = 57,
		Pow = 59, Concealed = 76, GatherIntel = 77, MiniEvent = 83, RebelCommand = 84;
	// The sort buttons left to right (gMapSortButtons), and the name button with Alt (by soldier id).
	enum class Sort : std::uint8_t { Name, Assignment, Sleep, Location, Destination, Departure, Id };
	static constexpr std::uint8_t SortButtons = 6;
	struct Sector
	{
		std::uint8_t x = 0, y = 0, z = 0;
		bool valid() const noexcept { return CoopSession::ValidCoopCampaignTeamSector(x, y); }
	};
	// DisplayCharacterList's row colours: the hovered row, the dead, the rows
	// getting a route plotted, the selected sector's mobile and other mercs, the rest.
	enum class Colour : std::uint8_t { Highlight, Dead, Plotted, SectorMobile, SectorStatic, Away };
	// GetMapscreenMercDepartureString: what the Departure column shows, and its colour.
	struct Departure
	{
		enum class Kind : std::uint8_t { NotApplicable, Days, Hours };
		enum class Shade : std::uint8_t { Row, Green, Red, White };
		Kind kind = Kind::NotApplicable;
		std::int32_t value = 0;
		Shade shade = Shade::Row;
	};

	void reset() noexcept { *this = {}; }

	// Follows the replicated team (null or unavailable: no rows). `opened`
	// is stock's map screen opening, which rebuilds the list like a team change.
	void synchronize(const Team* team, const Names& names, bool opened) noexcept
	{
		if (team == nullptr || !team->available || team->memberCount > Capacity)
		{
			count_ = 0;
			known_ = false;
			return;
		}
		bool same = known_ && count_ == team->memberCount;
		for (std::size_t index = 0; same && index < count_; ++index)
			same = members_[index] == team->members[index].actor;
		if (same && !opened) return;
		// Stock's map screen entry also stops the assignment flash.
		if (opened) assignmentFlash_ = false;
		// ReBuildCharactersList: the active soldiers in slot order, then the current sort, not reversed.
		count_ = team->memberCount;
		known_ = true;
		for (std::size_t index = 0; index < count_; ++index)
			members_[index] = order_[index] = team->members[index].actor;
		sort(*team, names, false);
		dropTheGone();
		// Stock re-selects after its sort (ChangeSelectedInfoChar), which keeps
		// the selected row in the shown window; nobody selected, or the
		// selected merc left: the first row.
		const std::int32_t row = selectedRow();
		if (row >= 0) select(row, false);
		else choose(count_ ? 0 : -1);
	}

	// A sort button (ChangeCharacterListSortMethod): the same button again
	// flips the order, another one keeps it; Alt on the name button sorts by soldier id.
	void sortBy(std::uint8_t button, bool alt, const Team* team, const Names& names) noexcept
	{
		if (button >= SortButtons) return;
		Sort method = static_cast<Sort>(button);
		if (method == Sort::Name && alt) method = Sort::Id;
		if (method == method_) ascending_ = !ascending_;
		method_ = method;
		if (team == nullptr || !known_ || !team->available || team->memberCount != count_) return;
		sort(*team, names, ascending_);
		// SortListOfMercsInTeamPanel re-selects the selected merc (ChangeSelectedInfoChar).
		const std::int32_t row = selectedRow();
		if (row >= 0) select(row, false);
	}

	std::size_t count() const noexcept { return count_; }
	TacticalEntityId actor(std::size_t row) const noexcept { return row < count_ ? order_[row] : TacticalEntityId{}; }
	const Member* member(const Team& team, std::size_t row) const noexcept
	{
		return row < count_ ? CoopSession::FindCoopCampaignTeamMember(team, order_[row]) : nullptr;
	}
	Sort method() const noexcept { return method_; }
	bool ascending() const noexcept { return ascending_; }

	// The selected merc's row, or -1.
	std::int32_t selectedRow() const noexcept
	{
		for (std::size_t row = 0; row < count_; ++row)
			if (order_[row] == selected_) return static_cast<std::int32_t>(row);
		return -1;
	}
	TacticalEntityId selected() const noexcept { return selected_; }
	// Stock's merc keys on the map (S5b): the row Left, Right, PgUp or PgDn
	// selects. GoToPrevCharacterInList and GoToNextCharacterInList wrap
	// around, with nobody selected the last or the first;
	// GoToFirstCharacterInList and GoToLastCharacterInList take the ends.
	// They pass over whoever may not be shown now (ValidSelectableCharForNextOrPrev).
	// -1 for an empty list, or when there is nobody.
	enum class Step : std::uint8_t { Previous, Next, First, Last };
	std::int32_t stepped(Step step, bool (*may)(TacticalEntityId) noexcept = nullptr) const noexcept
	{
		const auto count = static_cast<std::int32_t>(count_);
		const std::int32_t row = selectedRow();
		const bool ahead = step == Step::Next || step == Step::First;
		std::int32_t at = step == Step::First || row < 0 ? (ahead ? 0 : count - 1) : step == Step::Last ? count - 1 : ahead ? row + 1 : row - 1;
		for (std::int32_t passed = 0; passed < count; ++passed, at += ahead ? 1 : -1)
		{
			at = (at + count) % count;
			if (!may || may(order_[static_cast<std::size_t>(at)])) return at;
		}
		return -1;
	}
	Sector selectedSector() const noexcept { return sector_; }
	// The first row shown (stock's FIRSTmercTOdisplay).
	std::size_t first() const noexcept { return first_; }
	// A merc's place among the rows shown (stock's row less FIRSTmercTOdisplay),
	// or -1 when the list does not show the merc.
	std::int32_t shownRow(TacticalEntityId actor) const noexcept
	{
		if (!actor.valid()) return -1;
		for (std::size_t row = first_; row < count_ && row < first_ + visible_; ++row)
			if (order_[row] == actor) return static_cast<std::int32_t>(row - first_);
		return -1;
	}

	// A left click on a merc's name or location (TeamListInfoRegionBtnCallBack):
	// select him and, unless dead or away (a POW, an event, rebel command), his sector.
	void clickName(const Team& team, std::size_t row, bool plotting) noexcept
	{
		const Member* clicked = member(team, row);
		if (clicked == nullptr) return;
		choose(static_cast<std::int32_t>(row));
		if (clicked->life > 0 && clicked->assignment != Pow && clicked->assignment != MiniEvent &&
			clicked->assignment != RebelCommand)
			selectSector({clicked->x, clicked->y, clicked->z}, plotting);
	}
	// A right click there selects him; stock's sector test there only passes
	// for rebel command (its `== ASSIGNMENT_REBELCOMMAND`), and that is kept.
	void rightClickName(const Team& team, std::size_t row, bool plotting) noexcept
	{
		const Member* clicked = member(team, row);
		if (clicked == nullptr) return;
		choose(static_cast<std::int32_t>(row));
		if (clicked->life > 0 && clicked->assignment == RebelCommand)
			selectSector({clicked->x, clicked->y, clicked->z}, plotting);
	}
	// Selects a row without touching the sector (the destination column). Nobody else stays
	// selected (ChangeSelectedInfoChar with fResetSelectedList).
	void choose(std::int32_t row) noexcept { select(row, true); }

	// Whether this player may give the merc an order together with others.
	using Mine = bool (*)(TacticalEntityId merc) noexcept;
	// The same, and what the list's record does not say of a merc: which car this one is
	// (as Member::vehicle numbers it, 0 none), and what they teach or learn.
	struct About
	{
		bool mine = false;
		std::uint8_t vehicle = 0, trainingStat = 0;
	};
	using Ask = About (*)(TacticalEntityId merc) noexcept;
	bool chosen(TacticalEntityId merc) const noexcept
	{
		for (std::size_t at = 0; at < chosenCount_; ++at)
			if (chosen_[at] == merc) return true;
		return false;
	}
	std::size_t chosenCount() const noexcept { return chosenCount_; }
	// MultipleCharacterListEntriesSelected.
	bool several() const noexcept { return chosenCount_ > 1; }
	// The others an order for this merc also goes to, in the list's order.
	std::size_t othersThan(TacticalEntityId merc, TacticalEntityId* others, std::size_t capacity) const noexcept
	{
		std::size_t count = 0;
		if (!chosen(merc)) return 0;
		for (std::size_t row = 0; row < count_ && count < capacity; ++row)
			if (order_[row] != merc && chosen(order_[row])) others[count++] = order_[row];
		return count;
	}
	// A click on a cell that acts on all the selected (assignment, sleep, destination,
	// contract): they stay selected when the clicked merc is one of them.
	void chooseAmong(std::int32_t row) noexcept
	{
		select(row, row < 0 || static_cast<std::size_t>(row) >= count_ || !chosen(order_[row]));
	}
	// Ctrl (ToggleEntryInSelectedList).
	void toggle(std::size_t row, Mine mine) noexcept
	{
		if (row >= count_) return;
		if (chosen(order_[row])) drop(order_[row]);
		else if (mine(order_[row])) add(order_[row]);
		if (several()) keepOwn(mine);
	}
	// Shift (BuildSelectedListFromAToB): from the selected merc to this one.
	void chooseTo(std::size_t row, Mine mine) noexcept
	{
		if (row >= count_) return;
		chooseAlone();
		const std::int32_t from = selectedRow();
		const std::size_t start = from < 0 ? row : (std::min)(static_cast<std::size_t>(from), row);
		const std::size_t end = from < 0 ? row : (std::max)(static_cast<std::size_t>(from), row);
		for (std::size_t at = start; at <= end; ++at)
			if (mine(order_[at])) add(order_[at]);
		if (several()) keepOwn(mine);
	}
	// ResetSelectedListForMapScreen: only the merc whose panel shows.
	void chooseAlone() noexcept
	{
		chosenCount_ = 0;
		if (selected_.valid()) add(selected_);
	}
	// The right button on an assignment (TeamListAssignmentRegionBtnCallBack): the merc and,
	// down the list, whoever is of the squad or vehicle of somebody selected by then
	// (AnyMercInSameSquadOrVehicleIsSelected). A car belongs to who rides in it.
	void chooseSquadOf(const Team& team, std::size_t row, Ask ask) noexcept
	{
		const Member* const clicked = member(team, row);
		if (clicked == nullptr) return;
		choose(static_cast<std::int32_t>(row));
		for (std::size_t at = 0; at < count_; ++at)
		{
			const Member* const other = member(team, at);
			if (other == nullptr || chosen(other->actor) || (other->assignment >= OnDuty && other->assignment != Vehicle) ||
				!ask(other->actor).mine) continue;
			for (std::size_t with = 0; with < count_; ++with)
				if (const Member* const taken = member(team, with); taken && chosen(taken->actor) && GoTogether(*other, *taken, ask))
				{
					add(other->actor);
					break;
				}
		}
		if (several()) keepOwn(ask);
	}
	// The same with Ctrl or Shift (HandleCtrlOrShiftInTeamPanel): everybody who does the same
	// in the same place joins the selected, or leaves them: with a car who rides in it, and
	// of those who teach or learn the ones with the same stat.
	void toggleAlike(const Team& team, std::size_t row, Ask ask) noexcept
	{
		const Member* const clicked = member(team, row);
		if (clicked == nullptr) return;
		const bool leave = chosen(clicked->actor);
		if (leave) drop(clicked->actor);
		else if (ask(clicked->actor).mine) add(clicked->actor);
		for (std::size_t at = 0; at < count_; ++at)
		{
			const Member* const other = member(team, at);
			if (other == nullptr || other == clicked || (!leave && !ask(other->actor).mine)) continue;
			if (other->assignment == Vehicle)
			{
				if (!SameCar(CarOf(*other, ask), CarOf(*clicked, ask))) continue;
			}
			else if (other->assignment != clicked->assignment || other->x != clicked->x || other->y != clicked->y ||
				other->z != clicked->z || ((other->assignment == TrainTeammate || other->assignment == TrainByOther) &&
				ask(other->actor).trainingStat != ask(clicked->actor).trainingStat)) continue;
			if (leave) drop(other->actor);
			else add(other->actor);
		}
		if (several()) keepOwn(ask);
	}
	// A squad's number (SelectAllCharactersInSquad): its first merc's panel and sector, and
	// everybody in it or in its car. False, and nothing changes, for an empty squad.
	bool chooseSquad(const Team& team, std::int8_t squad, Ask ask, bool plotting) noexcept
	{
		const auto in = [&](const Member& other) noexcept {
			if (other.assignment != Vehicle) return other.assignment == squad;
			for (std::size_t at = 0; at < count_; ++at)
				if (const Member* const car = member(team, at); car && car->vehicleActor && car->assignment == squad &&
					SameCar(CarOf(*car, ask), CarOf(other, ask))) return true;
			return false;
		};
		std::int32_t first = -1;
		for (std::size_t at = 0; at < count_; ++at)
		{
			const Member* const other = member(team, at);
			if (other == nullptr || !in(*other)) continue;
			if (first < 0 || (!ask(order_[static_cast<std::size_t>(first)]).mine && ask(other->actor).mine))
				first = static_cast<std::int32_t>(at);
		}
		if (first < 0) return false;
		choose(first);
		if (const Member* const leader = member(team, static_cast<std::size_t>(first)))
			selectSector({leader->x, leader->y, leader->z}, plotting);
		for (std::size_t at = 0; at < count_; ++at)
			if (const Member* const other = member(team, at))
				if (in(*other) && ask(other->actor).mine) add(other->actor);
		if (several()) keepOwn(ask);
		return true;
	}
	// Who of the selected cannot travel with this merc is no longer selected
	// (DeselectSelectedListMercsWhoCantMoveWithThisGuy; who must come along the plot adds).
	void keepWhoTravelsWith(const Team& team, std::size_t row, Ask ask) noexcept
	{
		const Member* const clicked = member(team, row);
		if (clicked == nullptr) return;
		const int car = CarOf(*clicked, ask);
		for (std::size_t at = 0; at < count_; ++at)
		{
			const Member* const other = member(team, at);
			if (other == nullptr || other == clicked || !chosen(other->actor)) continue;
			// A car and people on foot never plot together, nor do two cars.
			const int others = CarOf(*other, ask);
			const bool together = car || others ? SameCar(car, others)
				: other->assignment < OnDuty && other->x == clicked->x && other->y == clicked->y && other->z == clicked->z &&
					((!other->betweenSectors && !clicked->betweenSectors) || other->assignment == clicked->assignment);
			if (!together) drop(other->actor);
		}
	}
	// ChangeSelectedMapSector: no level while plotting, spies' levels less 10.
	void selectSector(Sector sector, bool plotting) noexcept
	{
		if (!sector.valid() || (sector.z != 0 && plotting)) return;
		if (sector.z >= 10) sector.z = static_cast<std::uint8_t>(sector.z - 10);
		sector_ = sector;
	}
	// The map opening with no sector selected: stock's default arrival sector.
	void defaultSector(Sector sector) noexcept
	{
		if (!sector_.valid()) selectSector(sector, false);
	}
	// Stock's map screen entry: with nobody hired, the default arrival sector;
	// with a sector loaded (the client: the sector its tactical view last
	// showed), that sector; else the selection stays, the default arrival
	// sector when there is none.
	void enterMap(Sector loaded, Sector arrival, bool anyHired) noexcept
	{
		if (!anyHired) selectSector(arrival, false);
		else if (loaded.valid()) selectSector(loaded, false);
		else defaultSector(arrival);
	}
	// The rows the list shows (maxNumberOfMercVisibleInStrategyList); as
	// HandleDisplayOfSelectedMercArrows, the window follows a selected row below it.
	void show(std::size_t visible) noexcept
	{
		visible_ = visible;
		const std::int32_t row = selectedRow();
		if (visible && row >= 0 && static_cast<std::size_t>(row) >= first_ + visible)
			first_ = static_cast<std::size_t>(row) - (visible - 1);
	}

	// The list rows hovered this frame (-1 none): any column, and the destination
	// column's. Leaving the destination column keeps its row while a route is
	// plotted (TeamListDestinationRegionMvtCallBack).
	void hover(std::int32_t row, std::int32_t destinationRow, bool plotting) noexcept
	{
		hovered_ = row;
		if (destinationRow >= 0) destinationLine_ = destinationRow;
		else if (!plotting) destinationLine_ = -1;
	}
	std::int32_t hovered() const noexcept { return hovered_; }
	std::int32_t destinationLine() const noexcept { return destinationLine_; }
	// The sleep, contract and assignment cells that glow this frame (-1
	// none): the hovered row's where stock's click would act
	// (TeamListSleepRegionMvtCallBack, TeamListContractRegionMvtCallBack,
	// TeamListAssignmentRegionMvtCallBack's giAssignHighLine for any but a vehicle).
	void glowCells(std::int32_t sleepRow, std::int32_t contractRow, std::int32_t assignRow = -1) noexcept
	{
		sleepLine_ = sleepRow;
		contractLine_ = contractRow;
		assignLine_ = assignRow;
	}
	std::int32_t sleepLine() const noexcept { return sleepLine_; }
	std::int32_t contractLine() const noexcept { return contractLine_; }
	std::int32_t assignLine() const noexcept { return assignLine_; }
	// A route plot starting for a row's squad: that row's destination glows
	// (TeamListDestinationRegionBtnCallBack; for a plot started on the map,
	// HandleSettingTheSelectedListOfMercs's first merc of the squad).
	void plotStarted(std::int32_t row) noexcept
	{
		if (row >= 0 && static_cast<std::size_t>(row) < count_) destinationLine_ = row;
	}
	// RenderMapCursorsIndexesAnims: the selected sector's box is yellow; under
	// the mouse it trades yellow and white every 300 ms (call it with a
	// millisecond clock while no route is being plotted).
	bool sectorYellow(std::uint64_t nowMs, bool hovered) noexcept
	{
		if (!hovered) return true;
		if (nowMs - cursorBase_ > 300)
		{
			cursorBase_ = nowMs;
			cursorYellow_ = !cursorYellow_;
		}
		return cursorYellow_;
	}

	// The timers, once a frame with a millisecond clock: the common glow
	// timer (70 ms) and the destination glow's colour walk, and the contract
	// and assignment flashes (500 ms).
	void tick(std::uint64_t nowMs, bool anyAssignmentDone) noexcept
	{
		const bool expired = nowMs - glowBase_ >= 70;
		if (expired) glowBase_ = nowMs;
		if (destinationLine_ == -1) glowLine_ = NoLine;
		else if (expired)
		{
			if (glowLine_ != destinationLine_)
			{
				glow_ = 5;
				glowDown_ = false;
				glowLine_ = destinationLine_;
			}
			if (glow_ == 0 || glow_ == 10) glowDown_ = !glowDown_;
			glow_ += glowDown_ ? -1 : 1;
		}
		// HighLightSleepLine: from 5 again on each new row.
		if (sleepLine_ == -1) sleepGlowLine_ = NoLine;
		else if (expired)
		{
			if (sleepGlowLine_ != sleepLine_)
			{
				sleepGlow_ = 5;
				sleepGlowDown_ = false;
				sleepGlowLine_ = sleepLine_;
			}
			if (sleepGlow_ == 0 || sleepGlow_ == 10) sleepGlowDown_ = !sleepGlowDown_;
			sleepGlow_ += sleepGlowDown_ ? -1 : 1;
		}
		// HighLightAssignLine: the same walk, its own timer state.
		if (assignLine_ == -1) assignGlowLine_ = NoLine;
		else if (expired)
		{
			if (assignGlowLine_ != assignLine_)
			{
				assignGlow_ = 5;
				assignGlowDown_ = false;
				assignGlowLine_ = assignLine_;
			}
			if (assignGlow_ == 0 || assignGlow_ == 10) assignGlowDown_ = !assignGlowDown_;
			assignGlow_ += assignGlowDown_ ? -1 : 1;
		}
		// ContractListRegionBoxGlow: from black whenever no cell glows.
		if (contractLine_ == -1)
		{
			contractGlow_ = 0;
			contractGlowDown_ = true;
		}
		else if (expired)
		{
			if (contractGlow_ == 0 || contractGlow_ == 10) contractGlowDown_ = !contractGlowDown_;
			contractGlow_ += contractGlowDown_ ? -1 : 1;
		}
		if (nowMs - contractBase_ >= 500)
		{
			contractBase_ = nowMs;
			contractFlash_ = !contractFlash_;
		}
		if (nowMs - assignmentBase_ >= 500)
		{
			assignmentBase_ = nowMs;
			if (anyAssignmentDone || assignmentFlash_) assignmentFlash_ = !assignmentFlash_;
		}
	}
	// GlowColorsA's index for the destination glow (0 black .. 10 bright red).
	std::int32_t glow() const noexcept { return glow_; }
	std::int32_t sleepGlow() const noexcept { return sleepGlow_; }
	std::int32_t contractGlow() const noexcept { return contractGlow_; }
	std::int32_t assignGlow() const noexcept { return assignGlow_; }
	bool contractFlash() const noexcept { return contractFlash_; }
	bool assignmentFlash() const noexcept { return assignmentFlash_; }

	// CharacterIsGettingPathPlotted with the co-op selection: while a route is
	// plotted, the squad's members (stock selects those who must move with
	// the merc); else the hovered destination row.
	bool plotted(std::size_t row, const CoopSession::CoopCampaignGroups* groups, StrategicGroupId plot) const noexcept
	{
		if (row >= count_) return false;
		if (plot.valid()) return InGroup(groups, plot, order_[row]);
		return destinationLine_ >= 0 && row == static_cast<std::size_t>(destinationLine_);
	}
	// HandleDisplayOfSelectedMercArrows: the selected mercs, and while plotting the squad that goes.
	bool arrow(std::size_t row, const CoopSession::CoopCampaignGroups* groups, StrategicGroupId plot) const noexcept
	{
		if (row >= count_) return false;
		return order_[row] == selected_ || chosen(order_[row]) || (plot.valid() && InGroup(groups, plot, order_[row]));
	}

	static Colour RowColour(const Member& member, bool hovered, bool plotted, Sector selected) noexcept
	{
		if (hovered) return Colour::Highlight;
		if (member.life == 0) return Colour::Dead;
		if (plotted) return Colour::Plotted;
		if (member.x == selected.x && member.y == selected.y && member.z == selected.z)
			return member.assignment < OnDuty || member.assignment == Vehicle ? Colour::SectorMobile : Colour::SectorStatic;
		return Colour::Away;
	}

	// The Departure column at a world minute; `flash` is the contract flash.
	static Departure DepartureOf(const Member& member, std::uint32_t nowMinutes, bool flash) noexcept
	{
		Departure departure;
		if (!member.timedContract || member.life == 0) return departure;
		// Stock subtracts the unsigned world minute from the signed end.
		std::int32_t minutes = static_cast<std::int32_t>(static_cast<std::uint32_t>(member.contractEnd) - nowMinutes);
		// In transit, no more than the contract's length.
		if (member.assignment == InTransit && minutes > static_cast<std::int32_t>(member.contractDays) * 1440)
			minutes = static_cast<std::int32_t>(member.contractDays) * 1440;
		if (minutes >= 3 * 24 * 60)
		{
			departure.kind = Departure::Kind::Days;
			departure.value = minutes / (24 * 60);
			departure.shade = Departure::Shade::Green;
			return departure;
		}
		departure.kind = Departure::Kind::Hours;
		departure.value = minutes > 5 ? (minutes + 59) / 60 : 0;
		// The last four hours flash red and white.
		departure.shade = minutes <= 4 * 60 && flash ? Departure::Shade::White : Departure::Shade::Red;
		return departure;
	}

	// CalcLocationValueForChar: stock's SECTOR as a byte, 1000 a level; 0 for the hidden.
	static std::int32_t LocationKey(const Member& member) noexcept
	{
		if (member.assignment == Pow || member.assignment == MiniEvent || member.assignment == RebelCommand) return 0;
		return static_cast<std::uint8_t>((member.y - 1) * 16 + member.x - 1) + 1000 * member.z;
	}
	// The destination sort: the path's last sector (x + 18 y), else 9999.
	static std::int32_t DestinationKey(const Member& member) noexcept
	{
		return member.destinationFromPath ? member.destinationX + 18 * member.destinationY : 9999;
	}
	// GetContractExpiryTime.
	static std::int32_t ExpiryKey(const Member& member) noexcept
	{
		return member.contractSortTimed ? member.contractEnd : 999999;
	}

	// SortListOfMercsInTeamPanel over a list of member indices, as stock runs
	// it: for each entry, every earlier entry that compares after it trades
	// places with it. The name, assignment and sleep tests read the entry's
	// current occupant; the others keep the key read before the inner loop.
	static void SortList(std::uint16_t* list, std::size_t count, Sort method, bool reverse, const Team& team,
		const Names& names) noexcept
	{
		const auto at = [&](std::size_t position) -> const Member& { return team.members[list[position]]; };
		for (std::size_t i = 1; i < count; ++i)
		{
			const auto keyed = [&](std::int32_t (*key)(const Member&)) noexcept
			{
				const std::int32_t mine = key(at(i));
				for (std::size_t a = 0; a < i; ++a)
				{
					const std::int32_t other = key(at(a));
					if ((!reverse && other > mine) || (reverse && other < mine)) std::swap(list[i], list[a]);
				}
			};
			switch (method)
			{
				case Sort::Name:
					for (std::size_t a = 0; a < i; ++a)
					{
						const int order = std::wcsncmp(names[list[a]].data(), names[list[i]].data(), names[0].size());
						if ((reverse && order < 0) || (!reverse && order > 0)) std::swap(list[i], list[a]);
					}
					break;
				case Sort::Assignment:
					for (std::size_t a = 0; a < i; ++a)
					{
						const Member& first = at(a);
						const Member& second = at(i);
						if (!reverse && first.assignment > second.assignment) std::swap(list[i], list[a]);
						else if (reverse && first.assignment < second.assignment) std::swap(list[i], list[a]);
						// The same assignment: vehicles by their id.
						else if (first.assignment == second.assignment && first.assignment == Vehicle &&
							first.vehicle > second.vehicle) std::swap(list[i], list[a]);
					}
					break;
				case Sort::Sleep:
					for (std::size_t a = 0; a < i; ++a)
					{
						const Member& first = at(a);
						const Member& second = at(i);
						if ((!reverse && first.asleep && !second.asleep) || (reverse && !first.asleep && second.asleep))
							std::swap(list[i], list[a]);
					}
					break;
				case Sort::Location: keyed(&LocationKey); break;
				case Sort::Destination: keyed(&DestinationKey); break;
				case Sort::Departure: keyed(&ExpiryKey); break;
				case Sort::Id: keyed([](const Member& member) noexcept { return std::int32_t(member.actor.slot); }); break;
			}
		}
	}

private:
	static constexpr std::int32_t NoLine = 1 << 20;

	// ChangeSelectedInfoChar.
	void select(std::int32_t row, bool alone) noexcept
	{
		const TacticalEntityId before = selected_;
		selected_ = row >= 0 && static_cast<std::size_t>(row) < count_ ? order_[row] : TacticalEntityId{};
		if (alone) chooseAlone();
		else if (selected_ != before && selected_.valid()) add(selected_);
		if (row < 0) return;
		// The selected row stays in the shown window.
		const auto at = static_cast<std::size_t>(row);
		if (at < first_) first_ = at;
		else if (visible_ && at > first_ + visible_ - 1) first_ = at - (visible_ - 1);
	}
	void add(TacticalEntityId merc) noexcept
	{
		if (merc.valid() && !chosen(merc) && chosenCount_ < chosen_.size()) chosen_[chosenCount_++] = merc;
	}
	// Of several the orders go to this player's own only: whose panel shows need not be one.
	void keepOwn(Mine mine) noexcept
	{
		for (std::size_t at = chosenCount_; at-- > 0;)
			if (!mine(chosen_[at])) drop(chosen_[at]);
	}
	void keepOwn(Ask ask) noexcept
	{
		for (std::size_t at = chosenCount_; at-- > 0;)
			if (!ask(chosen_[at]).mine) drop(chosen_[at]);
	}
	// The car a merc rides in or is, 0 none; one whose number nobody told yet is like no other.
	static constexpr int UnknownCar = 256;
	static int CarOf(const Member& member, Ask ask) noexcept
	{
		if (!member.vehicleActor && member.assignment != Vehicle) return 0;
		const int car = member.vehicleActor ? ask(member.actor).vehicle : member.vehicle;
		return car ? car : UnknownCar;
	}
	static bool SameCar(int one, int other) noexcept { return one == other && one && one != UnknownCar; }
	static bool GoTogether(const Member& one, const Member& other, Ask ask) noexcept
	{
		return (one.assignment < OnDuty && one.assignment == other.assignment) ||
			((one.assignment == Vehicle || other.assignment == Vehicle) && SameCar(CarOf(one, ask), CarOf(other, ask)));
	}
	void drop(TacticalEntityId merc) noexcept
	{
		std::size_t kept = 0;
		for (std::size_t at = 0; at < chosenCount_; ++at)
			if (chosen_[at] != merc) chosen_[kept++] = chosen_[at];
		chosenCount_ = kept;
	}
	// Whoever is no longer on the team is not selected either.
	void dropTheGone() noexcept
	{
		std::size_t kept = 0;
		for (std::size_t at = 0; at < chosenCount_; ++at)
			if (std::find(members_.begin(), members_.begin() + static_cast<std::ptrdiff_t>(count_), chosen_[at]) !=
				members_.begin() + static_cast<std::ptrdiff_t>(count_)) chosen_[kept++] = chosen_[at];
		chosenCount_ = kept;
	}

	static bool InGroup(const CoopSession::CoopCampaignGroups* groups, StrategicGroupId group, TacticalEntityId actor) noexcept
	{
		if (groups == nullptr || !groups->available) return false;
		for (std::size_t index = 0; index < groups->groupCount && index < groups->groups.size(); ++index)
		{
			const auto& squad = groups->groups[index];
			if (squad.id != group) continue;
			for (std::size_t member = squad.firstMember;
				member < std::size_t(squad.firstMember) + squad.memberCount && member < groups->memberCount &&
				member < groups->members.size(); ++member)
				if (groups->members[member].actor == actor) return true;
			return false;
		}
		return false;
	}

	void sort(const Team& team, const Names& names, bool reverse) noexcept
	{
		std::array<std::uint16_t, Capacity> list{};
		for (std::size_t row = 0; row < count_; ++row)
		{
			const Member* found = CoopSession::FindCoopCampaignTeamMember(team, order_[row]);
			if (found == nullptr) return;
			list[row] = static_cast<std::uint16_t>(found - team.members.data());
		}
		SortList(list.data(), count_, method_, reverse, team, names);
		for (std::size_t row = 0; row < count_; ++row) order_[row] = team.members[list[row]].actor;
	}

	std::array<TacticalEntityId, Capacity> order_{}, members_{}, chosen_{};
	std::size_t chosenCount_ = 0;
	std::size_t count_ = 0, first_ = 0, visible_ = 0;
	bool known_ = false;
	Sort method_ = Sort::Name;
	bool ascending_ = true;
	TacticalEntityId selected_{};
	Sector sector_{};
	std::int32_t hovered_ = -1, destinationLine_ = -1;
	std::int32_t glow_ = 5, glowLine_ = NoLine;
	bool glowDown_ = false;
	std::int32_t sleepLine_ = -1, contractLine_ = -1, assignLine_ = -1;
	std::int32_t sleepGlow_ = 5, sleepGlowLine_ = NoLine, contractGlow_ = 0;
	std::int32_t assignGlow_ = 5, assignGlowLine_ = NoLine;
	bool sleepGlowDown_ = false, contractGlowDown_ = true, assignGlowDown_ = false;
	std::uint64_t glowBase_ = 0, contractBase_ = 0, assignmentBase_ = 0;
	bool contractFlash_ = false, assignmentFlash_ = false;
	std::uint64_t cursorBase_ = 0;
	bool cursorYellow_ = false;
};

#endif
