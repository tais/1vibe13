#pragma once

#include <cstdint>

class TacticalActor;

namespace TacticalActorConditions
{
	inline constexpr std::int16_t bloodDonationAmount = 10;
	[[nodiscard]] std::int16_t bandagedAmount(
		const TacticalActor& actor) noexcept;

	[[nodiscard]] bool isZombie(const TacticalActor& actor) noexcept;
	[[nodiscard]] bool isAssassin(const TacticalActor& actor) noexcept;
	[[nodiscard]] bool canBeCaptured(const TacticalActor& actor) noexcept;
	[[nodiscard]] bool canDonateBlood(TacticalActor& actor);

	[[nodiscard]] bool isCowering(const TacticalActor& actor) noexcept;
	// Cowering, or lying where they fell: a pose that goes on by itself until
	// a turn, an order or a hit ends it. Falling and getting up are not.
	[[nodiscard]] bool cowersOrLiesStill(const TacticalActor& actor) noexcept;
	// Poses that loop for as long as nobody needs the actor: asleep, at the
	// doctor's, giving first aid, treading water, and how crows, larvae, the queen and an idle robot
	// wait. Some of these loops make sounds picked at random, so a load must go on
	// in the middle of one without running it.
	[[nodiscard]] bool loopsInPlace(std::uint16_t animation) noexcept;
	[[nodiscard]] bool isUnconscious(const TacticalActor& actor) noexcept;
	[[nodiscard]] bool isGivingAid(const TacticalActor& actor) noexcept;
	[[nodiscard]] bool hasTakenLargeHit(const TacticalActor& actor) noexcept;
	[[nodiscard]] std::uint8_t suppressionShockPercent(const TacticalActor& actor) noexcept;
}

// Source-compatible spelling for legacy callers. New code should use the
// named conditions query directly.
#define BANDAGED(actor) TacticalActorConditions::bandagedAmount(*(actor))
