#ifndef FIRE_CONTROL_MODEL_H
#define FIRE_CONTROL_MODEL_H

#include <array>
#include <cstddef>
#include <cstdint>

// The pure rules of stock's gun cursor (Tactical/UI Cursors.cpp) and of its
// spread fire (Tactical/Spread Burst.cpp) for co-op, where the server knows the
// gun and the points and the client only the mouse. Stock itself keeps its own
// code. `cost(rounds)` is what an attack with so many rounds costs, and
// `enough(points)` whether the merc has them.
namespace FireControlModel
{
	// Stock counts the rounds in a byte and the running burst in a signed one,
	// and adds rounds of its own when the merc holds the trigger too long.
	inline constexpr int MaximumRounds = 100;
	// Out of turn-based combat stock fires six rounds in full auto.
	inline constexpr int RealTimeRounds = 6;
	// One spread tile per round, up to stock's MAX_BURST_SPREAD_TARGETS.
	inline constexpr std::size_t MaximumSpreadTiles = 6;
	// Stock's MAX_BURST_LOCATIONS, what one drag of the mouse can gather.
	inline constexpr std::size_t MaximumSpreadLocations = 50;

	// WM_AUTOFIRE, WM_ATTACHED_GL_AUTO and WM_ATTACHED_UB_AUTO.
	constexpr bool FullAutoMode(int weaponMode) noexcept
	{
		return weaponMode == 2 || weaponMode == 5 || weaponMode == 8;
	}

	// WM_BURST, WM_ATTACHED_GL_BURST and WM_ATTACHED_UB_BURST.
	constexpr bool BurstMode(int weaponMode) noexcept
	{
		return weaponMode == 1 || weaponMode == 4 || weaponMode == 7;
	}

	// The rounds after a step of the cursor, and whether stock shows them as the
	// last step (orange): there are no more rounds, or no points for them.
	struct RoundsStep
	{
		int rounds = 1;
		bool last = false;
	};

	// As many rounds as can be paid, up to `wanted` and what is loaded; one at
	// least. Stock's first count for its cursor, and its count for a spread.
	template <typename Cost, typename Enough>
	int AffordedRounds(int wanted, int loaded, Cost&& cost, Enough&& enough)
	{
		const int most = wanted < loaded ? wanted : loaded;
		int rounds = 1;
		while (rounds < most && enough(cost(rounds + 1))) ++rounds;
		return rounds;
	}

	// Stock's right-click and wheel for more rounds (HandleRightClickAdjustCursor):
	// the first count that costs more, and then every round that is free with it.
	template <typename Cost, typename Enough>
	RoundsStep MoreRounds(int rounds, int loaded, Cost&& cost, Enough&& enough)
	{
		if (rounds < 1) rounds = 1;
		if (loaded <= rounds) return {rounds, true};
		int next = rounds;
		const int present = cost(next);
		int price = present;
		while (enough(price) && price <= present && loaded > next) price = cost(++next);
		// Too dear: the rounds that are free with the present ones, and no more.
		if (!enough(price)) return {next > rounds ? next - 1 : rounds, true};
		while (next < loaded && cost(next + 1) == price) ++next;
		return {next, false};
	}

	// Fewer rounds, the way back: the most rounds that cost less than these.
	// (Stock's own wheel stays on one count here: it steps over the price and
	// back again.)
	template <typename Cost>
	int FewerRounds(int rounds, Cost&& cost)
	{
		if (rounds <= 1) return 1;
		const int present = cost(rounds);
		int next = rounds - 1;
		while (next > 1 && cost(next) >= present) --next;
		return next;
	}

	// Stock's PickBurstLocations: the tiles the mouse gathered, spread evenly
	// over the rounds, one tile a round, the last round on the last tile. How
	// many tiles are filled; 0 where there is nothing to spread.
	template <typename Tile, std::size_t Capacity>
	std::size_t PickSpreadTiles(const Tile* gathered, std::size_t count, std::size_t rounds,
		std::array<Tile, Capacity>& tiles) noexcept
	{
		tiles.fill(Tile{});
		if (rounds > Capacity) rounds = Capacity;
		if (gathered == nullptr || count < 2 || rounds < 2) return 0;
		for (std::size_t round = 0; round < rounds; ++round)
			tiles[round] = gathered[round * (count - 1) / (rounds - 1)];
		return rounds;
	}

	// Stock's aimed body part (AIM_SHOT_RANDOM, _HEAD, _TORSO, _LEGS).
	enum class BodyPart : std::uint8_t { Anywhere = 0, Head = 1, Torso = 2, Legs = 3 };

	// Stock's FindRelativeSoldierPosition: where on the drawn body the mouse is.
	// Somebody lying down has no part to pick.
	constexpr BodyPart AimedBodyPart(int stanceHeight, int mouseY, int top, int bottom) noexcept
	{
		constexpr int Prone = 1, Standing = 6;
		if (stanceHeight <= Prone || bottom <= top || mouseY < top || mouseY > bottom) return BodyPart::Anywhere;
		const int height = bottom - top;
		const int fromTop = (mouseY - top) * 10;
		if (fromTop < 2 * height) return BodyPart::Head;
		return fromTop < (stanceHeight >= Standing ? 6 : 7) * height ? BodyPart::Torso : BodyPart::Legs;
	}
}

#endif
