#pragma once

#include <cstdint>

class TacticalActor;

namespace TacticalActorWeaponHandling
{
	[[nodiscard]] bool isValidSecondHandShot(
		TacticalActor& actor);
	[[nodiscard]] bool isValidSecondHandBurst(
		TacticalActor& actor);
	[[nodiscard]] bool isValidSecondHandShotForReloading(
		TacticalActor& actor);

	[[nodiscard]] bool isValidAlternativeFireMode(
		TacticalActor& actor,
		std::int16_t aimTime,
		std::int32_t targetGridNo);
	[[nodiscard]] bool isValidShotFromHip(
		TacticalActor& actor,
		std::int16_t aimTime,
		std::int32_t targetGridNo);
	[[nodiscard]] bool isValidPistolFastShot(
		TacticalActor& actor,
		std::int16_t aimTime,
		std::int32_t targetGridNo);

	[[nodiscard]] bool isWeaponMounted(
		TacticalActor& actor);

	// What the merc fires the gun in hand over, as stock's icon beside it shows
	// (Interface Items.cpp): 0 its own iron sights, 1 from the hip or with one
	// hand, 2 a scope, 3 improved iron sights, 4 another sight. 0 without a gun
	// or with stock's scope modes switched off.
	[[nodiscard]] std::uint8_t gunSight(
		TacticalActor& actor) noexcept;
}
