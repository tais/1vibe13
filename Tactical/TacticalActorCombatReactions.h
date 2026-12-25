#pragma once

#include <cstdint>

class TacticalActor;

namespace TacticalActorCombatReactions
{
	[[nodiscard]] bool setCowering(
		TacticalActor& actor,
		bool cowering);
	[[nodiscard]] bool beginFall(TacticalActor& actor);
	// The fall and its animation. A merc who goes on with what they were doing
	// does not fall, and is not left falling.
	bool fallForward(TacticalActor& actor, std::uint16_t animation);
	[[nodiscard]] bool beginFlyback(
		TacticalActor& actor,
		std::uint8_t impactDirection);
	[[nodiscard]] bool beginFallback(
		TacticalActor& actor,
		std::uint8_t impactDirection);
}
