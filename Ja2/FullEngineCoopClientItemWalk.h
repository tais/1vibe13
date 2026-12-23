#ifndef JA2_FULL_ENGINE_COOP_CLIENT_ITEM_WALK_H
#define JA2_FULL_ENGINE_COOP_CLIENT_ITEM_WALK_H

#include "Engine/Adapters/JA2/TacticalEntity.h"

#include <cstdint>

// Stock's hand over items farther away (11.23). In the move mode the mouse
// resting on the same visible item pool switches the cursor to the hand
// (Handle UI.cpp, UIHandleMOnTerrain: M_CHANGE_TO_HANDMODE once the pool has
// been under the mouse for more than 1500 ms); leaving the pool switches back
// (UIHandleHCOnTerrain). Until then a click there is an ordinary move, as in
// stock. Pure, so it is unit-tested without the Screen.
class FullEngineCoopClientItemHover
{
public:
	static constexpr std::uint64_t RestMs = 1500;

	// The pool under the mouse this frame (-1 for none); true while the hand
	// shows. On furniture and in open containers it shows at once: to stock those
	// are interactive tiles, not terrain.
	bool update(std::uint64_t world, std::int32_t grid, std::uint64_t now, bool furniture = false) noexcept
	{
		if (grid < 0)
		{
			*this = {};
			return false;
		}
		if (grid != grid_ || world != world_)
		{
			world_ = world;
			grid_ = grid;
			since_ = now;
			hand_ = furniture;
			return hand_;
		}
		hand_ = furniture || now - since_ > RestMs;
		return hand_;
	}
	// The hand shows over this pool (the click there is stock's hand click).
	bool handOver(std::uint64_t world, std::int32_t grid) const noexcept
	{
		return hand_ && grid >= 0 && grid == grid_ && world == world_;
	}

private:
	std::uint64_t world_ = 0;
	std::int32_t grid_ = -1;
	std::uint64_t since_ = 0;
	bool hand_ = false;
};

// The hand click on that pool (11.23; Handle Items.cpp, SoldierPickupItem):
// stock walks the merc to the pool with a pending MERC_PICKUPITEM and picks
// the item up on arrival. Here the click is an ordinary move to the pool's
// tile (the authority walks him beside a table or an open container). Once that
// move is applied and the merc who walked has stood still for a moment where he
// can take the items, the Screen sends stock's hand
// click there (the top item, placed by the authority as stock's
// AutoPlaceObject does; 11.16), once. Another command, another selection,
// another world, a refused move or a stop short of the pool (given up after
// ten seconds) ends the wait.
class FullEngineCoopClientItemWalk
{
public:
	static constexpr std::uint64_t StillMs = 500;
	static constexpr std::uint64_t GiveUpMs = 10000;
	static constexpr unsigned SendAttempts = 3;

	// The walk's answer, when it is this client's latest receipt.
	enum class Answer : std::uint8_t { None, Queued, Applied, Refused };
	struct Seen
	{
		std::uint64_t world = 0;
		TacticalEntityId selected;
		std::uint64_t outstanding = 0;  // this client's command awaiting its answer
		Answer move = Answer::None;
		bool mercPresent = false;       // the merc who walked, active in the sector
		std::int32_t mercGrid = -1;
		bool goalReached = false;       // items there in the private view he can take; on the exit tile (11.26)
	};

	void arm(std::uint64_t world, TacticalEntityId merc, std::int32_t grid, std::uint64_t command) noexcept
	{
		*this = {};
		if (command == 0 || grid < 0 || !merc.valid()) return;
		world_ = world;
		merc_ = merc;
		grid_ = grid;
		move_ = command;
	}
	void disarm() noexcept { *this = {}; }
	bool armed() const noexcept { return move_ != 0; }
	bool walking() const noexcept { return walking_; }
	std::int32_t grid() const noexcept { return grid_; }
	// The walk's command, whose answer the Screen reads until it is applied.
	std::uint64_t command() const noexcept { return move_; }

	// True when the pickup at the merc's feet is to be sent now.
	bool update(const Seen& seen, std::uint64_t now) noexcept
	{
		if (!armed()) return false;
		// Another world, selection or command the owner sends ends the wait.
		if (seen.world != world_ || seen.selected != merc_ || !seen.mercPresent ||
			(seen.outstanding != 0 && seen.outstanding != move_))
		{
			disarm();
			return false;
		}
		if (!walking_)
		{
			// Queued is not an answer yet: the walk is applied later.
			if (seen.move == Answer::None || seen.move == Answer::Queued) return false;
			if (seen.move != Answer::Applied)
			{
				disarm();
				return false;
			}
			walking_ = true;
			lastGrid_ = -1;
			return false;
		}
		if (seen.mercGrid != lastGrid_)
		{
			lastGrid_ = seen.mercGrid;
			stillSince_ = now;
			return false;
		}
		if (now - stillSince_ < StillMs) return false;
		if (!seen.goalReached)
		{
			// He stopped short of the pool (no points left, a halt), or the
			// items went: the wait ends after a while.
			if (now - stillSince_ >= GiveUpMs) disarm();
			return false;
		}
		return true;
	}
	// The Screen's send: taken by the client core ends the walk; one refused
	// for a moment is tried again a little later, at most three times.
	void sent(bool accepted, std::uint64_t now) noexcept
	{
		if (accepted || ++failures_ >= SendAttempts)
		{
			disarm();
			return;
		}
		stillSince_ = now;
	}

private:
	std::uint64_t world_ = 0;
	TacticalEntityId merc_;
	std::int32_t grid_ = -1;
	std::uint64_t move_ = 0;
	bool walking_ = false;
	std::int32_t lastGrid_ = -1;
	std::uint64_t stillSince_ = 0;
	unsigned failures_ = 0;
};

#endif
