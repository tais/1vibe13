#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MILITIA_BOX_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MILITIA_BOX_H

#include <Multiplayer/CoopRoutes.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

// Stock's box that spreads the militia of a town (Map Screen Interface Map.cpp:
// DrawMilitiaPopUpBox, PickUpATownPersonFromSector, DropAPersonInASector,
// HandleEveningOutOfTroopsAmongstSectors, HandleRemovalOfAllTroopsAmongstSectors,
// HandleShutDownOfMilitiaPanelIfPeopleOnTheCursor; HandleMilitiaRedistributionClick in
// mapscreen.cpp). Everything happens in the box first; when it closes, order() says it to
// the server at once, so nobody is ever missing from a sector while a player thinks.
// Pure, so it is unit-tested without the renderer.
class FullEngineCoopClientMilitiaBox
{
public:
	using Sector = CoopSession::CoopRouteSector;
	using Counts = std::array<unsigned, CoopSession::CoopTownMilitiaRanks>;
	static constexpr std::size_t Ranks = CoopSession::CoopTownMilitiaRanks; // green, regular, elite
	static constexpr std::int32_t Wide = 6, Regions = 36, NoRegion = -1;

	enum class Opening : std::uint8_t { None, Opened, Fighting, NotInThisTown, SamSite };
	enum class Step : std::uint8_t { One, Five, All };

	// HandleMilitiaRedistributionClick: a click on the selected sector while Militia is on.
	Opening open(const CoopSession::CoopTownsMilitia& known, Sector clicked)
	{
		close();
		for (const auto& town : known.towns)
			for (const auto& sector : town.sectors)
			{
				if (sector.sector != clicked) continue;
				named_ = town.town;
				if (!sector.training) return Opening::NotInThisTown;
				if (town.fighting) return Opening::Fighting;
				town_ = town;
				most_ = known.mostPerSector;
				now_.clear();
				for (const auto& row : town_.sectors) now_.push_back({row.count[0], row.count[1], row.count[2]});
				open_ = true;
				return Opening::Opened;
			}
		return std::find(known.samSites.begin(), known.samSites.end(), clicked) != known.samSites.end()
			? Opening::SamSite : Opening::None;
	}
	void close() noexcept { *this = FullEngineCoopClientMilitiaBox{}; }
	bool isOpen() const noexcept { return open_; }
	// The town opened or refused last.
	std::uint8_t town() const noexcept { return named_; }

	// The server's town changed under the box (a class finished, say): what the player did
	// stays, on top of the new numbers. False when it no longer can: the box is closed.
	bool synchronize(const CoopSession::CoopTownsMilitia& known)
	{
		if (!open_) return true;
		const auto found = std::find_if(known.towns.begin(), known.towns.end(),
			[&](const CoopSession::CoopTownMilitia& town) { return town.town == town_.town; });
		bool fits = found != known.towns.end() && !found->fighting && found->sectors.size() == town_.sectors.size();
		std::vector<Counts> now(now_.size());
		for (std::size_t i = 0; fits && i < now_.size(); ++i)
		{
			const auto& before = town_.sectors[i];
			const auto& after = found->sectors[i];
			fits = after.sector == before.sector;
			for (std::size_t rank = 0; fits && rank < Ranks; ++rank)
			{
				const int count = static_cast<int>(after.count[rank]) + static_cast<int>(now_[i][rank]) - before.count[rank];
				fits = count >= 0 && (now_[i][rank] == before.count[rank] || after.peaceful);
				now[i][rank] = static_cast<unsigned>((std::max)(count, 0));
			}
		}
		if (!fits)
		{
			close();
			return false;
		}
		town_ = *found;
		most_ = known.mostPerSector;
		now_ = std::move(now);
		if (selected_ != NoRegion && !mayClick(selected_)) selected_ = NoRegion;
		return true;
	}

	// The town's sector in one of the box's 36 places, or below 0.
	std::int32_t indexAt(std::int32_t region) const noexcept
	{
		if (!open_ || region < 0 || region >= Regions) return -1;
		const int value = town_.base + region % Wide + region / Wide * 16;
		for (std::size_t i = 0; value < 256 && i < town_.sectors.size(); ++i)
			if (town_.sectors[i].sector.packed() == value) return static_cast<std::int32_t>(i);
		return -1;
	}
	const CoopSession::CoopTownMilitiaSector& sector(std::size_t index) const noexcept { return town_.sectors[index]; }
	const Counts& counts(std::size_t index) const noexcept { return now_[index]; }
	const Counts& cursor() const noexcept { return cursor_; }
	unsigned onCursor() const noexcept { return cursor_[0] + cursor_[1] + cursor_[2]; }
	std::int32_t selected() const noexcept { return selected_; }

	// IsThisMilitiaTownSectorAllowable.
	bool mayClick(std::int32_t region) const noexcept
	{
		const std::int32_t index = indexAt(region);
		return index >= 0 && town_.sectors[static_cast<std::size_t>(index)].peaceful;
	}
	void clickRegion(std::int32_t region) noexcept
	{
		selected_ = mayClick(region) && selected_ != region ? region : NoRegion;
	}
	void clearSelection() noexcept { selected_ = NoRegion; }

	// The three small buttons of the selected sector.
	bool buttonEnabled(std::size_t rank) const noexcept
	{
		const std::int32_t index = indexAt(selected_);
		return index >= 0 && rank < Ranks && now_[static_cast<std::size_t>(index)][rank] + cursor_[rank] != 0;
	}
	bool pickUp(std::size_t rank, Step step) noexcept
	{
		const std::int32_t index = indexAt(selected_);
		if (index < 0 || rank >= Ranks || !town_.sectors[static_cast<std::size_t>(index)].peaceful) return false;
		unsigned& there = now_[static_cast<std::size_t>(index)][rank];
		const unsigned number = (std::min)(there, Wanted(step));
		there -= number;
		cursor_[rank] += number;
		return number != 0;
	}
	bool drop(std::size_t rank, Step step) noexcept
	{
		const std::int32_t index = indexAt(selected_);
		if (index < 0 || rank >= Ranks || !town_.sectors[static_cast<std::size_t>(index)].peaceful) return false;
		return put(static_cast<std::size_t>(index), rank, Wanted(step)) != 0;
	}

	// CanMilitiaAutoDistribute.
	bool mayEvenOut() const noexcept
	{
		unsigned people = onCursor();
		bool controlled = false;
		for (std::size_t i = 0; i < now_.size(); ++i)
			if (ours(i)) { controlled = true; people += total(i); }
		return controlled && people != 0;
	}
	void unassignAll() noexcept
	{
		for (std::size_t i = 0; i < now_.size(); ++i)
			if (ours(i))
				for (std::size_t rank = 0; rank < Ranks; ++rank) cursor_[rank] += std::exchange(now_[i][rank], 0u);
	}
	// Everybody the same number everywhere, the rest one by one. Who does not fit stays on
	// the cursor (stock loses them, and those it means for a sector with creatures).
	void evenOut() noexcept
	{
		if (!mayEvenOut()) return;
		unassignAll();
		unsigned sectors = 0;
		for (std::size_t i = 0; i < now_.size(); ++i) sectors += ours(i) ? 1u : 0u;
		const Counts share{cursor_[0] / sectors, cursor_[1] / sectors, cursor_[2] / sectors};
		for (std::size_t i = 0; i < now_.size(); ++i)
			if (ours(i))
				for (std::size_t rank = 0; rank < Ranks; ++rank) (void)put(i, rank, share[rank]);
		for (bool some = true; some && onCursor();)
		{
			some = false;
			for (std::size_t i = 0; i < now_.size(); ++i)
				if (ours(i))
					for (std::size_t rank = 0; rank < Ranks; ++rank) some = put(i, rank, 1) != 0 || some;
		}
	}
	// The box closes with people on the cursor and nobody says to disband them: sector by
	// sector as many as fit, one of each rank in turn.
	void putBack() noexcept
	{
		for (std::size_t i = 0; i < now_.size(); ++i)
			if (town_.sectors[i].peaceful)
				while (onCursor() && put(i, 0, 1) + put(i, 1, 1) + put(i, 2, 1) != 0) {}
	}

	bool changed() const noexcept
	{
		for (std::size_t i = 0; i < now_.size(); ++i)
			if (differs(i)) return true;
		return false;
	}
	// What the server must do; people still on the cursor are disbanded.
	CoopSession::CoopTownMilitiaOrder order() const
	{
		CoopSession::CoopTownMilitiaOrder order;
		order.town = town_.town;
		order.disband = onCursor() != 0;
		for (std::size_t i = 0; i < now_.size(); ++i)
		{
			if (!differs(i)) continue;
			CoopSession::CoopTownMilitiaOrder::Row row;
			row.sector = town_.sectors[i].sector;
			row.before = town_.sectors[i].count;
			for (std::size_t rank = 0; rank < Ranks; ++rank) row.count[rank] = static_cast<std::uint8_t>((std::min)(now_[i][rank], 255u));
			order.rows.push_back(row);
		}
		return order;
	}

private:
	static unsigned Wanted(Step step) noexcept { return step == Step::All ? ~0u : step == Step::Five ? 5u : 1u; }
	unsigned total(std::size_t index) const noexcept { return now_[index][0] + now_[index][1] + now_[index][2]; }
	bool ours(std::size_t index) const noexcept { return town_.sectors[index].controlled && town_.sectors[index].peaceful; }
	bool differs(std::size_t index) const noexcept
	{
		for (std::size_t rank = 0; rank < Ranks; ++rank)
			if (now_[index][rank] != town_.sectors[index].count[rank]) return true;
		return false;
	}
	unsigned put(std::size_t index, std::size_t rank, unsigned number) noexcept
	{
		// A sector's own count travels in a byte.
		const unsigned most = (std::min)(most_, 255u), there = total(index) + town_.sectors[index].onTheMove;
		number = (std::min)({number, cursor_[rank], most > there ? most - there : 0u});
		now_[index][rank] += number;
		cursor_[rank] -= number;
		return number;
	}

	bool open_ = false;
	std::uint8_t named_ = 0;
	unsigned most_ = 0;
	CoopSession::CoopTownMilitia town_;
	std::vector<Counts> now_;
	Counts cursor_{};
	std::int32_t selected_ = NoRegion;
};

#endif
