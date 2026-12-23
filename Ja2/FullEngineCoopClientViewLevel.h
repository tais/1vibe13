#ifndef JA2_FULL_ENGINE_COOP_CLIENT_VIEW_LEVEL_H
#define JA2_FULL_ENGINE_COOP_CLIENT_VIEW_LEVEL_H

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>

#include <cstdint>

// Which level of the sector the tactical view shows and the mouse points at
// (stock's gsInterfaceLevel): the ground, or the roofs. Tab changes it. It goes
// along with the selected merc, when another one is selected (SelectSoldier)
// and when the merc has climbed up or down (Soldier Ani.cpp).
class FullEngineCoopClientViewLevelPolicy final
{
public:
	std::int8_t level() const noexcept { return level_; }
	void toggle() noexcept { level_ = level_ == 0 ? 1 : 0; }
	void follow(std::uint64_t worldGeneration, TacticalEntityId merc, std::int8_t mercLevel) noexcept
	{
		if (worldGeneration == worldGeneration_ && merc == merc_ && mercLevel == mercLevel_) return;
		worldGeneration_ = worldGeneration;
		merc_ = merc;
		mercLevel_ = mercLevel;
		level_ = mercLevel == 1 ? 1 : 0;
	}
	void reset() noexcept { *this = {}; }

private:
	std::uint64_t worldGeneration_ = 0;
	TacticalEntityId merc_;
	std::int8_t mercLevel_ = 0;
	std::int8_t level_ = 0;
};

#endif
