#ifndef MULTIPLAYER_COOP_OPTIONS_H
#define MULTIPLAYER_COOP_OPTIONS_H

#include "CoopBook.h"

#include <cstdint>
#include <vector>

// The few switches of stock's options screen that change the campaign for everybody
// (chapter Options of the shared book). They are the server's: a player's click asks it,
// and every player's screen shows what it has. All others stay on the player's own
// computer.
namespace CoopSession
{
// In this order on the wire.
enum class CoopSharedOption : std::uint8_t
{
	Zombies,
	Crows,
	EnemyTaunts,
	SilentSkyrider,
	QuietTraining,
	QuietRepairing,
	QuietDoctoring,
	HighGrenadeAngle,
	AlternativePaths,
	SingleShotTracers,
	SleepWakeNotes,
	RealTimeSneaking,
	ForcedTurnMode,
	Count
};
inline constexpr std::uint8_t CoopSharedOptionCount = static_cast<std::uint8_t>(CoopSharedOption::Count);

// u8 option, flag on.
inline constexpr std::uint16_t CoopSharedOptionOrder = CoopBookOrderKind(CoopBookChapter::Options, 0);

struct CoopSharedOptions
{
	std::uint32_t bits = 0;

	bool on(CoopSharedOption option) const noexcept { return (bits >> static_cast<unsigned>(option)) & 1u; }
	void set(CoopSharedOption option, bool value) noexcept
	{
		const std::uint32_t bit = 1u << static_cast<unsigned>(option);
		bits = value ? bits | bit : bits & ~bit;
	}
};

inline void WriteCoopSharedOptions(const CoopSharedOptions& options, CoopBookWriter& output)
{
	output.u8(CoopSharedOptionCount);
	output.u32(options.bits);
}

inline bool ReadCoopSharedOptions(const std::vector<std::uint8_t>& bytes, CoopSharedOptions& output)
{
	CoopBookReader input(bytes);
	const std::uint8_t count = input.u8();
	const std::uint32_t bits = input.u32();
	if (!input.done() || count != CoopSharedOptionCount || bits >> CoopSharedOptionCount) return false;
	output.bits = bits;
	return true;
}

inline bool ReadCoopSharedOptionOrder(const std::vector<std::uint8_t>& bytes, CoopSharedOption& option, bool& on)
{
	CoopBookReader input(bytes);
	const std::uint8_t wanted = input.u8();
	const bool value = input.flag();
	if (!input.done() || wanted >= CoopSharedOptionCount) return false;
	option = static_cast<CoopSharedOption>(wanted);
	on = value;
	return true;
}
}

#endif
