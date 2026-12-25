#ifndef JA2_FULL_ENGINE_COOP_CLIENT_HAND_ITEM_ORDER_H
#define JA2_FULL_ENGINE_COOP_CLIENT_HAND_ITEM_ORDER_H

#include "Engine/Adapters/JA2/HandItemQuestion.h"
#include "Engine/Adapters/JA2/TacticalEntity.h"

#include <cstdint>

// Stock's click with the item in hand, from the click to the work (HandleItem).
// Stock asks its question (the bomb's delay, what to do with a body) and walks
// the merc there with a pending action. Here the click is an order the authority
// answers in one of three ways: it names a question, whose box this client then
// puts up and sends the order again with the button; it walks the merc to
// stock's action tile, and the order goes again once they stand still there; or
// the work begins. The answer to the box stays with the order all the way.
// Another command, another selection, another world, another item in the hand, a
// refusal or a fight that breaks out ends it. Pure, so it is unit-tested without
// the Screen.
class FullEngineCoopClientHandItemOrder
{
public:
	static constexpr std::uint64_t StillMs = 500;
	// Longer than a walk takes to begin, even from the ground.
	static constexpr std::uint64_t WorkMs = 1500;
	static constexpr std::uint64_t GiveUpMs = 10000;
	static constexpr unsigned SendAttempts = 3;
	// The walk, once more when the merc was stopped just short of it, and the
	// work itself.
	static constexpr unsigned MostOrders = 3;
	// How far stock's action tile can be from the tile clicked: somebody lying
	// down, or the length of a vehicle.
	static constexpr std::int32_t MostReach = 3;

	struct Order
	{
		std::int32_t grid = -1;
		std::int8_t level = 0;
		std::uint16_t item = 0;
		HandItemQuestion question = HandItemQuestion::None;
		std::uint8_t answer = 0;
	};
	// The order's answer, when it is this client's latest receipt.
	enum class Answer : std::uint8_t { None, Queued, Applied, Refused };
	struct Seen
	{
		std::uint64_t world = 0;
		TacticalEntityId selected;
		std::uint64_t outstanding = 0;  // this client's command awaiting its answer
		Answer order = Answer::None;
		HandItemQuestion asked = HandItemQuestion::None;  // the question a refusal named
		bool mercPresent = false;       // the merc who works, active and alive in the sector
		std::int32_t mercGrid = -1;
		std::int32_t columns = 0;       // the world's width in tiles
		std::uint16_t handItem = 0;
		bool settled = false;           // an idle pose, or stock's last stride kept
		bool fighting = false;          // turn-based combat
	};
	enum class Step : std::uint8_t { Nothing, Ask, Send, Stopped };

	// `order` by value: a resend hands in order() itself.
	void arm(std::uint64_t world, TacticalEntityId merc, std::int32_t mercGrid, bool fighting, Order order,
		std::uint64_t command) noexcept
	{
		// The same order again keeps count of how often it went.
		const bool again = merc == merc_ && world == world_ && order.grid == order_.grid && order.level == order_.level &&
			order.item == order_.item && stage_ == Stage::Walking;
		const unsigned sends = again ? sends_ + 1 : 1;
		*this = {};
		if (command == 0 || order.grid < 0 || order.item == 0 || !merc.valid() ||
			!IsHandItemAnswer(order.question, order.answer)) return;
		world_ = world;
		merc_ = merc;
		start_ = mercGrid;
		fighting_ = fighting;
		order_ = order;
		command_ = command;
		sends_ = sends;
		stage_ = Stage::Sent;
	}
	void disarm() noexcept { *this = {}; }
	bool armed() const noexcept { return stage_ != Stage::None; }
	bool walking() const noexcept { return stage_ == Stage::Walking; }
	TacticalEntityId merc() const noexcept { return merc_; }
	const Order& order() const noexcept { return order_; }
	// The command whose answer the Screen reads until it is there.
	std::uint64_t command() const noexcept { return command_; }
	// The question whose box stands now, None without one.
	HandItemQuestion question() const noexcept
	{
		return stage_ == Stage::Asking ? asked_ : HandItemQuestion::None;
	}

	// Ask: the box opens now. Send: the order goes again now, as order().
	// Stopped: they never got there, and the order ends with a word to the player.
	Step update(const Seen& seen, std::uint64_t now) noexcept
	{
		if (!armed()) return Step::Nothing;
		if (seen.world != world_ || seen.selected != merc_ || !seen.mercPresent || seen.handItem != order_.item ||
			(seen.outstanding != 0 && seen.outstanding != command_))
		{
			// The item may leave the hand with the work itself: that is its end too.
			disarm();
			return Step::Nothing;
		}
		if (stage_ == Stage::Asking) return Step::Nothing;
		if (stage_ == Stage::Sent)
		{
			// Queued is not an answer yet: the order is applied later.
			if (seen.order == Answer::None || seen.order == Answer::Queued) return Step::Nothing;
			if (seen.order == Answer::Applied)
			{
				stage_ = Stage::Walking;
				lastGrid_ = -1;
				return Step::Nothing;
			}
			// A question already answered is not asked again.
			if (seen.asked == HandItemQuestion::None || seen.asked == order_.question)
			{
				disarm();
				return Step::Nothing;
			}
			stage_ = Stage::Asking;
			asked_ = seen.asked;
			return Step::Ask;
		}
		// Enemies in sight: what to do now is the player's to say again.
		if (seen.fighting && !fighting_)
		{
			disarm();
			return Step::Nothing;
		}
		if (seen.mercGrid != lastGrid_ || !seen.settled)
		{
			lastGrid_ = seen.mercGrid;
			stillSince_ = now;
			return Step::Nothing;
		}
		const std::uint64_t still = now - stillSince_;
		// Applied and still where the order found them: it was no walk but the
		// work itself, and it is done.
		if (seen.mercGrid == start_)
		{
			if (still >= WorkMs) disarm();
			return Step::Nothing;
		}
		if (still < StillMs) return Step::Nothing;
		if (sends_ >= MostOrders || !within(seen.mercGrid, order_.grid, seen.columns))
		{
			// They stopped short: no points left, or somebody halted them.
			if (sends_ < MostOrders && still < GiveUpMs) return Step::Nothing;
			disarm();
			return Step::Stopped;
		}
		return Step::Send;
	}
	// The button of the box: the order that goes out now. Not a button: nothing.
	bool answered(std::uint8_t button) noexcept
	{
		if (stage_ != Stage::Asking || !IsHandItemAnswer(asked_, button)) return false;
		order_.question = asked_;
		order_.answer = button;
		return true;
	}
	// A resend the client core refused for a moment is tried again a little
	// later, at most three times; false when that was the last. One that went
	// out is armed anew.
	bool refused(std::uint64_t now) noexcept
	{
		if (stage_ != Stage::Walking || ++failures_ >= SendAttempts)
		{
			disarm();
			return false;
		}
		stillSince_ = now;
		return true;
	}

private:
	enum class Stage : std::uint8_t { None, Sent, Asking, Walking };

	static bool within(std::int32_t grid, std::int32_t target, std::int32_t columns) noexcept
	{
		if (columns <= 0 || grid < 0) return false;
		const std::int32_t rows = grid / columns - target / columns;
		const std::int32_t across = grid % columns - target % columns;
		return rows >= -MostReach && rows <= MostReach && across >= -MostReach && across <= MostReach;
	}

	Stage stage_ = Stage::None;
	std::uint64_t world_ = 0;
	TacticalEntityId merc_;
	std::int32_t start_ = -1;
	bool fighting_ = false;
	Order order_;
	std::uint64_t command_ = 0;
	HandItemQuestion asked_ = HandItemQuestion::None;
	unsigned sends_ = 0;
	std::int32_t lastGrid_ = -1;
	std::uint64_t stillSince_ = 0;
	unsigned failures_ = 0;
};

#endif
