#ifndef JA2_DEDICATED_COOP_PLAYERS_H
#define JA2_DEDICATED_COOP_PLAYERS_H

#include <Multiplayer/CoopBookServer.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// The players of this run by name, who comes and goes, and what they write to each
// other (chapters Players and Chat). The notes also go into stock's message lines,
// which every player gets.

// Once a frame: who is ready to play now and who leads the time.
void ObserveDedicatedCoopPlayers(const std::vector<CoopSession::PeerIdentity>& ready,
	const CoopSession::PeerIdentity& timeLeader, std::uint64_t nowMilliseconds);
std::wstring DedicatedCoopPlayerName(const CoopSession::PeerIdentity& player);

void WriteDedicatedCoopPlayers(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
void WriteDedicatedCoopChat(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
CoopSession::CoopBookAnswer RunDedicatedCoopPlayerName(const CoopSession::CoopBookView& view,
	const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer RunDedicatedCoopChatSay(const CoopSession::CoopBookView& view,
	const CoopSession::CoopBookOrder& order);

#endif
