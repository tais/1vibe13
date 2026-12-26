#ifndef DEDICATED_COOP_AUTO_RESOLVE_H
#define DEDICATED_COOP_AUTO_RESOLVE_H

#include <Multiplayer/CoopBookServer.h>

#include <cstdint>
#include <functional>
#include <vector>

// Stock's autoresolve on a dedicated server: the battle a player starts from the
// pre-battle panel, or the one of militia alone, is fought at stock's pace while every
// player watches it and presses the buttons (Multiplayer/CoopAutoResolve.h). Speed and
// the end are for both players, as the time controls are; everybody calls back, or lets
// surrender, their own mercs only.
struct DedicatedCoopAutoResolveFrame
{
	std::uint64_t nowMilliseconds = 0;
	// The players who can see the window now.
	std::vector<CoopSession::PeerIdentity> players;
	// The battle nobody of the players can fight that waits now, or 0; and whether it may
	// begin: no scene and no box comes first.
	std::uint64_t militiaBattle = 0;
	bool mayBegin = false;
	// Who leads each of these mercs now, in the same order; nobody = the zero identity.
	std::function<std::vector<CoopSession::PeerIdentity>(const std::vector<TacticalEntityId>&)> leaders;
};

// Once a frame, before the campaign's own decisions. False: the campaign cannot go on,
// and `failure` says why.
bool UpdateDedicatedCoopAutoResolve(const DedicatedCoopAutoResolveFrame& frame, const char*& failure) noexcept;
// A battle is under way or waits for its Done button: it holds the campaign.
bool DedicatedCoopAutoResolveActive() noexcept;
// The server stops: the rest of the battle at once, and its Done button. False as above.
bool FinishDedicatedCoopAutoResolve(const char*& failure) noexcept;
void ResetDedicatedCoopAutoResolve() noexcept;

// The rows of the shared book.
void WriteDedicatedCoopAutoResolve(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
CoopSession::CoopBookAnswer OrderDedicatedCoopAutoResolve(const CoopSession::CoopBookView& view,
	const CoopSession::CoopBookOrder& order);

#endif
