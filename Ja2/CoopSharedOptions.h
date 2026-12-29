#ifndef JA2_COOP_SHARED_OPTIONS_H
#define JA2_COOP_SHARED_OPTIONS_H

#include "GameSettings.h"

#include <Multiplayer/CoopOptions.h>

#include <array>
#include <cstddef>

// Which switch of stock's options screen each shared option is, for the server and its
// clients alike.
struct CoopSharedOptionRow
{
	UINT8 option;
	// For the note to everybody.
	const wchar_t* name;
};
inline constexpr std::array<CoopSharedOptionRow, CoopSession::CoopSharedOptionCount> CoopSharedOptionRows{{
	{TOPTION_ZOMBIES, L"zombies"},
	{TOPTION_ALLOW_CROWS, L"crows"},
	{TOPTION_ALLOW_TAUNTS, L"enemy taunts"},
	{TOPTION_SILENT_SKYRIDER, L"a silent Skyrider"},
	{TOPTION_QUIET_TRAINING, L"quiet training"},
	{TOPTION_QUIET_REPAIRING, L"quiet repairing"},
	{TOPTION_QUIET_DOCTORING, L"quiet doctoring"},
	{TOPTION_GL_HIGH_ANGLE, L"high grenade launcher angles"},
	{TOPTION_ALT_PATHFINDING, L"the alternative path search"},
	{TOPTION_TRACERS_FOR_SINGLE_FIRE, L"tracers for single shots"},
	{TOPTION_SLEEPWAKE_NOTIFICATION, L"notes when mercs go to sleep or wake up"},
	// Any player also has stock's keys for these two (CoopTurnModeOrder).
	{TOPTION_ALLOW_REAL_TIME_SNEAK, L"sneaking in real time"},
	{TOPTION_TOGGLE_TURN_MODE, L"the forced turn mode"},
}};

enum class CoopOptionOwner { Player, Campaign, Nobody };

// Nobody: the server keeps it as it is for the whole campaign. It saves by itself, it
// alone decides how fast a battle goes, and a switch that brings the goods at once is a
// cheat.
inline CoopOptionOwner OwnerOfCoopOption(UINT8 option, CoopSession::CoopSharedOption& shared) noexcept
{
	for (std::size_t i = 0; i < CoopSharedOptionRows.size(); ++i)
		if (CoopSharedOptionRows[i].option == option)
		{
			shared = static_cast<CoopSession::CoopSharedOption>(i);
			return CoopOptionOwner::Campaign;
		}
	switch (option)
	{
		case TOPTION_USE_AUTO_SAVE:
		case TOPTION_AUTO_FAST_FORWARD_MODE:
		case TOPTION_FORCE_BOBBY_RAY_SHIPMENTS: return CoopOptionOwner::Nobody;
		default: return CoopOptionOwner::Player;
	}
}

inline CoopSession::CoopSharedOptions CoopSharedOptionsNow() noexcept
{
	CoopSession::CoopSharedOptions options;
	for (std::size_t i = 0; i < CoopSharedOptionRows.size(); ++i)
		options.set(static_cast<CoopSession::CoopSharedOption>(i), gGameSettings.fOptions[CoopSharedOptionRows[i].option] != FALSE);
	return options;
}

#endif
