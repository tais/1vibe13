#ifndef MULTIPLAYER_COOP_ACTOR_ASSIGNMENT_POLICY_H
#define MULTIPLAYER_COOP_ACTOR_ASSIGNMENT_POLICY_H

#include "FullEngineCoopServerSession.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

namespace CoopSession
{
enum class CoopActorAssignmentPolicyResult : std::uint8_t
{
	Success,
	InvalidPeerSet,
	InvalidActorSet,
	CapacityReached
};

enum class CoopWorldParticipantPolicyResult : std::uint8_t
{
	Unchanged,
	Published,
	DeferredUntilFreshBaseline,
	InvalidCurrentSet,
	InvalidReadySet,
	CapacityReached
};

// Grows the retained participant roster from the currently authenticated,
// campaign-ready identities without ever removing an established identity.
// That monotonic rule preserves reconnect ownership and prevents a transient
// disconnect from transferring actors. Once a world has participants, a new
// identity is published only at a caller-proven fresh-baseline boundary.
// Inputs and output are strict identity order; failure or deferral preserves
// both output arguments.
CoopWorldParticipantPolicyResult GrowCoopWorldParticipants(
	const PeerIdentity* current,
	std::size_t currentCount,
	const PeerIdentity* ready,
	std::size_t readyCount,
	bool freshBaselineBoundary,
	std::array<PeerIdentity, MaximumCoopTacticalSessionPeers>& output,
	std::size_t& outputCount) noexcept;

// Builds the stable, actor-sorted ACL used for one tactical world. Peers and
// actors must already be in canonical strict order. The caller retains peer
// identities across transient disconnects and changes the roster only behind
// a fresh-baseline gate. Actors are distributed round-robin so every selected
// peer receives one before any peer receives a second. Failure preserves both
// output arguments.
CoopActorAssignmentPolicyResult BuildCoopActorAssignments(
	const PeerIdentity* peers,
	std::size_t peerCount,
	const TacticalEntityId* actors,
	std::size_t actorCount,
	std::array<CoopTacticalActorAssignment,
		MaximumCoopTacticalAssignments>& output,
	std::size_t& outputCount) noexcept;

// Which world participants are dealt mercs now. A participant offline for at
// least `grace` is left out, so the ownership ledger lends its mercs to the
// players who are here for the world; once it is online again it is dealt
// again and gets its own mercs back (owners come before lends). A short drop
// or a client relaunch within the grace moves nothing. With nobody online,
// everybody stays dealt (nothing moves while there is no one to give to).
class CoopOfflineParticipantFilter
{
public:
	using Clock = std::chrono::steady_clock;
	// `online[i]` is participant i's connection now; output in input order.
	std::size_t select(const PeerIdentity* participants, std::size_t count, const bool* online,
		Clock::time_point now, Clock::duration grace,
		std::array<PeerIdentity, MaximumCoopTacticalSessionPeers>& output) noexcept;
	void clear() noexcept { offlineCount_ = 0; }
private:
	std::array<PeerIdentity, MaximumCoopTacticalSessionPeers> offline_{};
	std::array<Clock::time_point, MaximumCoopTacticalSessionPeers> since_{};
	std::size_t offlineCount_ = 0;
};

inline constexpr std::size_t MaximumCoopActorOwnershipEntries = 256;
// Stable merc ownership for one server run; a campaign save carries it to the
// next (Ja2/DedicatedCoopMercOwners.h). Dealing round-robin over whoever
// is present re-dealt every merc whenever the present set changed (a merc
// falling unconscious, getting up, arriving or leaving), so ownership flipped
// mid-battle. The ledger records each merc's owner the first time it is dealt
// and keeps it, whether or not the merc is present or the owner connected.
// Per world: a merc whose owner is not a participant of this world is lent
// to one who is, and that lend holds until beginWorld() or until the owner
// takes part after all; a merc with no owner yet goes to the participant with
// the fewest present mercs (ties: identity order), which on a first deal is
// exactly the round-robin. A player's first deal with mercs present seats
// them: a player who joined after the others were dealt (the battle starts
// when the first player is ready) takes a fair share then, the last mercs in
// actor order of whoever holds the most (their lent ones first, so nobody
// gives up their own for a player who is away), until no one holds more than
// one merc above them. A seated player is never
// re-dealt, so giving every merc away by hand-over sticks. Only a guest, who
// never owned a merc because there were none but borrowed ones to take, or too
// few, still has that share coming: they take it once they lead nobody and no
// owner is away. assign() is transactional: failure leaves the ledger and both
// outputs untouched.
class CoopActorOwnershipLedger
{
public:
	void beginWorld() noexcept { lendCount_ = 0; }
	void clear() noexcept { ownerCount_ = 0; lendCount_ = 0; seatedCount_ = 0; joinShares_ = 0; }
	CoopActorAssignmentPolicyResult assign(
		const PeerIdentity* peers,
		std::size_t peerCount,
		const TacticalEntityId* actors,
		std::size_t actorCount,
		std::array<CoopTacticalActorAssignment,
			MaximumCoopTacticalAssignments>& output,
		std::size_t& outputCount) noexcept;
	// The player now controlling `actor` (its owner, or the holder of this
	// world's lend) gives it to `to`: an owner's merc changes owner for good, a
	// lent merc moves its lend. False (nothing changed) when `from` does not
	// control it this way or `to` is `from`.
	bool handOver(const TacticalEntityId& actor, const PeerIdentity& from, const PeerIdentity& to) noexcept;
	// What a campaign save brings back. A restored player is seated: they come
	// back to their own mercs and take no share of anybody else's. A restored
	// owner only fills a gap; false when `actor` has an owner or none fits.
	void restorePlayer(const PeerIdentity& player) noexcept;
	bool restoreOwner(const TacticalEntityId& actor, const PeerIdentity& owner) noexcept;
	// A player who left the campaign for good: whoever leads one of their mercs
	// in this world keeps the merc, the next deal gives out the others.
	void forget(const PeerIdentity& player) noexcept;
	// Whoever hires a merc owns them. The hire also seats that player: they have
	// mercs of their own, so their first deal takes no share of another player's.
	// Only somebody who hired nobody still gets one. False when it is no merc or
	// no player, or there is no room; the merc is then dealt like any other.
	bool claim(const TacticalEntityId& actor, const PeerIdentity& owner) noexcept;
	// The recorded owner (not a per-world lend), or nullptr.
	const PeerIdentity* ownerOf(const TacticalEntityId& actor) const noexcept;
	std::size_t ownerCount() const noexcept { return ownerCount_; }
	// Mercs moved to joining players so far this run (a log counter).
	std::size_t joinShares() const noexcept { return joinShares_; }
	static constexpr std::size_t MaximumSeatedPlayers = 32;
	std::size_t seatedCount() const noexcept { return seatedCount_; }
	const PeerIdentity& seated(std::size_t index) const noexcept { return seated_[index].player; }
	// Never owned a merc so far: a new player still, also for a save.
	bool guest(std::size_t index) const noexcept { return seated_[index].guest; }
private:
	struct Seat { PeerIdentity player{}; bool guest = false; };
	std::array<CoopTacticalActorAssignment, MaximumCoopActorOwnershipEntries> owners_{};
	std::size_t ownerCount_ = 0;
	std::array<CoopTacticalActorAssignment, MaximumCoopTacticalAssignments> lends_{};
	std::size_t lendCount_ = 0;
	std::array<Seat, MaximumSeatedPlayers> seated_{};
	std::size_t seatedCount_ = 0;
	std::size_t joinShares_ = 0;
};
}

#endif
