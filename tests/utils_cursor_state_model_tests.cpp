#include "CursorStateModel.h"
#include "FireControlModel.h"

#include <array>
#include <cstdlib>
#include <iostream>
#include <limits>

namespace
{
	void Require(bool condition, const char* message)
	{
		if (condition) return;
		std::cerr << "FAIL: " << message << '\n';
		std::exit(1);
	}
}

int main()
{
	using namespace CursorStateModel;

	Require(!IsValidIndex(4, -1) && IsValidIndex(4, 3) &&
		!IsValidIndex(4, 4) &&
		!IsValidIndex(4, std::numeric_limits<std::uint64_t>::max()),
		"cursor indices reject negative, exact-end, and oversized values");

	constexpr std::array<SurfacePair, 2> surfacePairs{{{2, 20}, {3, 30}}};
	Require(ResolveSurface(2, true, surfacePairs) == 20 &&
		ResolveSurface(20, false, surfacePairs) == 2 &&
		ResolveSurface(3, false, surfacePairs) == 3 &&
		ResolveSurface(99, true, surfacePairs) == 99,
		"cursor surface selection round-trips legacy and NCTH families");

	Require(NextAnimationFrame(0, 3, true) == 1 &&
		NextAnimationFrame(2, 3, true) == 0 &&
		NextAnimationFrame(99, 3, true) == 0 &&
		NextAnimationFrame(4, 0, true) == 0 &&
		NextAnimationFrame(4, 0, false) == 4,
		"animation frames wrap stale and zero-frame metadata safely");

	constexpr std::array<int, 2> levelOffsets{{0, 50}};
	int selectedOffset = 17;
	Require(!TrySelectMouseLevelOffset(-1, levelOffsets, selectedOffset) &&
		selectedOffset == 17 &&
		!TrySelectMouseLevelOffset(2, levelOffsets, selectedOffset) &&
		selectedOffset == 17 &&
		TrySelectMouseLevelOffset(1, levelOffsets, selectedOffset) &&
		selectedOffset == 50,
		"mouse levels reject negative and exact-end values without publication");

	const ChanceBarGeometry normal =
		ComputeChanceBarGeometry(32, 32, 64, 64, false, 0);
	Require(normal.left == 15 && normal.right == 49 && normal.top == 15 &&
		normal.interiorPixels == 33 && ChanceBarFillPixels(33, 99) == 33 &&
		ChanceBarFillPixels(33, 50) == 16,
		"chance-bar geometry preserves the legacy valid-input layout");
	const ChanceBarGeometry edge =
		ComputeChanceBarGeometry(0, 0, 1, 1, true, 0);
	Require(!edge.drawable() && edge.left == 0 && edge.top == 0 &&
		!PixelOffset(-1, 0, 64, 64, 64).has_value() &&
		!PixelOffset(0, -1, 64, 64, 64).has_value() &&
		!PixelOffset(64, 0, 64, 64, 64).has_value() &&
		!PixelOffset(0, 64, 64, 64, 64).has_value() &&
		!PixelOffset(0, 0, 63, 64, 64).has_value() &&
		!PixelOffset(
			0, 2, std::numeric_limits<std::size_t>::max(), 1, 3).has_value() &&
		!PixelOffset(
			1, 1, std::numeric_limits<std::size_t>::max(), 2, 2).has_value() &&
		PixelOffset(63, 63, 64, 64, 64).value() == 4095,
			"chance-bar geometry stays signed and clips every fixed-buffer write");
	const ChanceBarGeometry extreme = ComputeChanceBarGeometry(
		std::numeric_limits<int>::max(),
		std::numeric_limits<int>::max(),
		std::numeric_limits<std::size_t>::max(),
		std::numeric_limits<std::size_t>::max(),
		true,
		std::numeric_limits<std::size_t>::max());
	Require(extreme.left < extreme.right &&
		extreme.right == std::numeric_limits<int>::max() &&
		extreme.top == std::numeric_limits<int>::max() &&
		ChanceBarFillPixels(std::numeric_limits<std::size_t>::max(), 99) ==
			std::numeric_limits<std::size_t>::max(),
		"chance-bar arithmetic saturates coordinates and avoids size overflow");

	const auto rgb = [](ChanceBarRgb colour, int red, int green, int blue)
	{
		return colour.red == red && colour.green == green && colour.blue == blue;
	};
	const auto palette = [&](std::uint32_t chance, int bar, int background,
		int lowerBar, int lowerBackground)
	{
		const ChanceBarPalette colours = ChanceBarColors(chance);
		return rgb(colours.borderTop, 155, 155, 155) &&
			rgb(colours.borderBottom, 120, 120, 120) &&
			rgb(colours.bar, 255, bar, 0) &&
			rgb(colours.background, 155, background, 0) &&
			rgb(colours.lowerBar, 180, lowerBar, 0) &&
			rgb(colours.lowerBackground, 110, lowerBackground, 0);
	};
	Require(palette(0, 255, 155, 140, 100) && palette(50, 127, 77, 70, 50) &&
		palette(99, 0, 0, 0, 0) && palette(150, 0, 0, 0, 0) &&
		palette((std::numeric_limits<std::uint32_t>::max)(), 0, 0, 0, 0),
		"chance-bar colours follow stock's six FROMRGB formulas, capped at 99");

	Require(BoundedCount(255, 10) == 10 && BoundedCount(2, 10) == 2,
		"chance-bar shot counts clamp to the CTH sample capacity");

	const FlashTransition lit = AdvanceFlash(true, true, 0);
	const FlashTransition dark = AdvanceFlash(true, true, lit.frame);
	Require(lit.changed && lit.frame == 1 && lit.playSound &&
		dark.changed && dark.frame == 0 && !dark.playSound &&
		!AdvanceFlash(false, true, 7).changed,
		"flash transitions preserve sound-on-visible-frame behavior");

	Require(!OneBasedIndex(0, 5).has_value() &&
		OneBasedIndex(1, 5).value() == 0 &&
		OneBasedIndex(5, 5).value() == 4 &&
		OneBasedIndex(255, 5).value() == 4,
		"one-based AP shades clamp oversized requests");

	// Stock's gun cursor (FireControlModel): three rounds for each further point.
	{
		using namespace FireControlModel;
		const auto cost = [](int rounds) { return 5 + (rounds + 2) / 3; };
		const auto enough = [](int have) { return [have](int points) { return points <= have; }; };
		Require(FullAutoMode(2) && FullAutoMode(5) && FullAutoMode(8) && !FullAutoMode(1) && !FullAutoMode(0) &&
			BurstMode(1) && BurstMode(4) && BurstMode(7) && !BurstMode(2) && !BurstMode(6),
			"bursts and full auto of the gun, the launcher and the underbarrel gun");
		Require(AffordedRounds(20, 30, cost, enough(8)) == 9 && AffordedRounds(5, 30, cost, enough(8)) == 5 &&
			AffordedRounds(20, 4, cost, enough(8)) == 4 && AffordedRounds(20, 30, cost, enough(1)) == 1,
			"as many rounds as wanted, loaded and paid, and always one");
		const auto step = [&](int rounds, int loaded, int have, int wanted, bool last)
		{
			const RoundsStep next = MoreRounds(rounds, loaded, cost, enough(have));
			return next.rounds == wanted && next.last == last;
		};
		Require(step(1, 30, 40, 6, false) && step(6, 30, 40, 9, false) && step(0, 30, 40, 6, false),
			"one step more is the next point, with every round it pays for");
		Require(step(9, 30, 8, 9, true) && step(7, 30, 8, 9, true) && step(1, 30, 4, 1, true),
			"without the points it ends at the rounds the present ones pay for");
		Require(step(6, 8, 40, 8, false) && step(8, 8, 40, 8, true) && step(1, 2, 40, 2, false),
			"and at the last loaded round");
		Require(FewerRounds(9, cost) == 6 && FewerRounds(8, cost) == 6 && FewerRounds(6, cost) == 3 &&
			FewerRounds(3, cost) == 1 && FewerRounds(1, cost) == 1,
			"one step fewer gives a point back, down to one round");

		std::array<int, MaximumSpreadTiles> tiles{};
		const std::array<int, 3> gathered{{10, 20, 30}};
		Require(PickSpreadTiles(gathered.data(), 3, 6, tiles) == 6 &&
			tiles == std::array<int, 6>{{10, 10, 10, 20, 20, 30}} &&
			PickSpreadTiles(gathered.data(), 3, 9, tiles) == 6 &&
			PickSpreadTiles(gathered.data(), 3, 2, tiles) == 2 && tiles == std::array<int, 6>{{10, 30, 0, 0, 0, 0}},
			"a spread divides its tiles over the rounds, the last round on the last tile");
		Require(PickSpreadTiles(gathered.data(), 1, 6, tiles) == 0 && PickSpreadTiles(gathered.data(), 3, 1, tiles) == 0 &&
			PickSpreadTiles<int>(nullptr, 3, 6, tiles) == 0 && tiles[0] == 0,
			"one tile or one round is no spread");

		constexpr int Standing = 6, Crouched = 3, Lying = 1;
		Require(AimedBodyPart(Standing, 100, 100, 200) == BodyPart::Head &&
			AimedBodyPart(Standing, 119, 100, 200) == BodyPart::Head &&
			AimedBodyPart(Standing, 120, 100, 200) == BodyPart::Torso &&
			AimedBodyPart(Standing, 159, 100, 200) == BodyPart::Torso &&
			AimedBodyPart(Standing, 160, 100, 200) == BodyPart::Legs &&
			AimedBodyPart(Standing, 200, 100, 200) == BodyPart::Legs,
			"the head is a fifth of a standing body, the torso ends at three fifths");
		Require(AimedBodyPart(Crouched, 169, 100, 200) == BodyPart::Torso &&
			AimedBodyPart(Crouched, 170, 100, 200) == BodyPart::Legs &&
			AimedBodyPart(Lying, 110, 100, 200) == BodyPart::Anywhere &&
			AimedBodyPart(Standing, 99, 100, 200) == BodyPart::Anywhere &&
			AimedBodyPart(Standing, 201, 100, 200) == BodyPart::Anywhere &&
			AimedBodyPart(Standing, 100, 100, 100) == BodyPart::Anywhere,
			"a crouched body shows more torso, a lying one no part, and beside the body there is none");
	}

	std::cout << "Utils cursor state model tests passed\n";
	return 0;
}
