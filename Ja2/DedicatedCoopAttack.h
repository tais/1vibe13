#ifndef JA2_DEDICATED_COOP_ATTACK_H
#define JA2_DEDICATED_COOP_ATTACK_H

#include <Engine/Adapters/JA2/TacticalEntity.h>
#include <cstdint>

class TacticalActor;

enum class DedicatedCoopAttackOutcome
{
	Untracked,
	Pending,
	Completed,
	Interrupted,
	Invalid
};

// One native attack chain at a time. Retain its terminal record until the
// corresponding remote receipt has crossed the outbound boundary. Sequence
// zero is valid; occupancy is independent of the sequence value.
class DedicatedCoopAttackState final
{
public:
	DedicatedCoopAttackState() = default;
	~DedicatedCoopAttackState();
	DedicatedCoopAttackState(const DedicatedCoopAttackState&) = delete;
	DedicatedCoopAttackState& operator=(const DedicatedCoopAttackState&) = delete;
	const char* failure() const noexcept { return failure_; }
	void reset() noexcept;

private:
	friend bool BeginDedicatedCoopAttack(std::uint64_t, TacticalActor&) noexcept;
	friend bool BeginDedicatedCoopMeleeApproach(std::uint64_t, TacticalActor&, std::int32_t, std::uint8_t) noexcept;
	friend void NoteDedicatedCoopMeleeArrival(TacticalActor&, bool) noexcept;
	friend const char* UpdateDedicatedCoopMeleeApproach() noexcept;
	friend void AbandonDedicatedCoopAttack(std::uint64_t) noexcept;
	friend bool ResolveDedicatedCoopAttackOwner(TacticalActor*&) noexcept;
	friend void CompleteDedicatedCoopAttack(TacticalActor&) noexcept;
	friend void RecordDedicatedCoopAttackAmmunitionUse(TacticalActor&, std::uint16_t) noexcept;
	friend void RecordDedicatedCoopAttackStrike(TacticalActor&, std::uint16_t) noexcept;
	friend void RecordDedicatedCoopAttackLaunch(TacticalActor&, std::uint16_t) noexcept;
	friend bool DedicatedCoopAttackPending() noexcept;
	friend bool ObserveDedicatedCoopAttackAtRest() noexcept;
	friend TacticalEntityId SettleDedicatedCoopStalledAttack() noexcept;
	friend DedicatedCoopAttackOutcome CaptureDedicatedCoopAttackOutcome(
		std::uint64_t, std::uint64_t, TacticalEntityId) noexcept;
	friend bool ReleaseDedicatedCoopAttack(std::uint64_t, std::uint64_t, TacticalEntityId) noexcept;
	bool occupied_ = false;
	std::uint64_t sequence_ = 0;
	std::uint64_t world_ = 0;
	TacticalEntityId actor_{};
	std::uint16_t handItem_ = 0;
	std::uint16_t strikeItem_ = 0; // what a blow lands with: the hand item or the bayonet under it
	std::uint16_t ammunition_ = 0;
	bool roundCommitted_ = false; // a round fired or, in melee, the strike resolved
	bool melee_ = false;
	bool launch_ = false; // a throwing knife or a rocket: it leaves the hand
	// A stab or punch at a distant target walks first (stock's pending strike):
	// the attack is the merc's until the walk ends, but no native chain is yet.
	bool approaching_ = false;
	std::uint8_t approachAction_ = 0; // stock's MERC_PUNCH or MERC_KNIFEATTACK
	std::uint8_t approachDirection_ = 0;
	std::int32_t approachStrikeGrid_ = 0;
	std::uint32_t approachFrames_ = 0;
	// Where the attacker was at the last look (ObserveDedicatedCoopAttackAtRest).
	float observedX_ = 0, observedY_ = 0;
	std::uint16_t observedAnimation_ = 0;
	std::uint8_t observedDirection_ = 0;
	DedicatedCoopAttackOutcome outcome_ = DedicatedCoopAttackOutcome::Untracked;
	const char* failure_ = nullptr;
};

// What stock aims at a target with its target cursor: a gun, a throwing knife or
// a rocket launcher. A grenade launcher or mortar is a throw instead.
bool IsDedicatedCoopAimedWeapon(std::uint16_t item) noexcept;
// What a blow of this merc strikes with: a blade or a fist weapon in the hand, the
// empty hand (NOTHING) or the bayonet under a gun set to it. MAXITEMS: nothing.
std::uint16_t DedicatedCoopMeleeWeapon(const TacticalActor& actor) noexcept;
bool BindDedicatedCoopAttackState(DedicatedCoopAttackState&) noexcept;
void UnbindDedicatedCoopAttackState(DedicatedCoopAttackState&) noexcept;
bool DedicatedCoopAttackPending() noexcept;
bool BeginDedicatedCoopAttack(std::uint64_t sequence, TacticalActor& actor) noexcept;
// A stab or punch that walks up first: stock's HandleItem gives the merc a
// pending strike at strikeGrid in `direction` and a route to its action tile.
// The attack stays pending (orders wait) while the merc walks; its native chain
// starts on arrival (NoteDedicatedCoopMeleeArrival), when the tracker takes
// ownership of it as for an adjacent strike.
bool BeginDedicatedCoopMeleeApproach(std::uint64_t sequence, TacticalActor& actor,
	std::int32_t strikeGrid, std::uint8_t direction) noexcept;
// Stock's arrival (Overhead's pending MERC_PUNCH / MERC_KNIFEATTACK) after it
// asked the native attack to begin: `began` is what that returned.
void NoteDedicatedCoopMeleeArrival(TacticalActor& actor, bool began) noexcept;
// Once per committed frame: a walk that stopped short (a sighting or interrupt
// halt, a cancelled pending strike, the merc down or gone, or a stall) ends the
// attack as interrupted, and stock's leftover pending strike is dropped so it
// can never fire untracked. Returns why it ended the walk, or null.
const char* UpdateDedicatedCoopMeleeApproach() noexcept;
void AbandonDedicatedCoopAttack(std::uint64_t sequence) noexcept;
// true means this chain belongs to the co-op tracker, including a failed
// resolution. A null output must never fall back to the UI-selected actor.
bool ResolveDedicatedCoopAttackOwner(TacticalActor*& actor) noexcept;
// The same for a native chain that has just ended: false while the attacker is
// still turning or getting up, because that chain was someone else's (the last
// bullets of an enemy's burst, an enemy's shot during an interrupt).
bool ResolveDedicatedCoopAttackChainOwner(TacticalActor*& actor) noexcept;
// Who began the native chain that is running, tracked attack or not (a throw is
// not): stock credits its end in the players' turn to the selected merc, whom a
// dedicated server does not have. Forgotten when the chain has been wrapped up.
void NoteDedicatedCoopChainStarter(const TacticalActor& actor) noexcept;
TacticalActor* ResolveDedicatedCoopChainStarter() noexcept;
void ForgetDedicatedCoopChainStarter() noexcept;
void CompleteDedicatedCoopAttack(TacticalActor& actor) noexcept;
// This merc's attack still waits for a stance or a rise from prone, so stock
// forgets it when an interrupt stops them there. One who already raises or
// holds the weapon still fires afterwards.
bool DedicatedCoopAttackAwaitsStance(const TacticalActor& actor) noexcept;
// Stock dropped this merc's shot before it was fired (an interrupt while they
// turned or raised the weapon): nothing of it is left, and the attack ends.
void DropDedicatedCoopAttack(TacticalActor& actor) noexcept;
// The safety net for an attack that will never come. Once per frame: true when
// the attack is pending, no native effect of it runs, and the attacker has not
// moved, turned or changed pose since the last look.
bool ObserveDedicatedCoopAttackAtRest() noexcept;
// Ends such an attack and returns its merc.
TacticalEntityId SettleDedicatedCoopStalledAttack() noexcept;
// Called by native gun ammunition accounting, including external feeding.
// This observes a native discharge; it does not claim a hit or kill.
void RecordDedicatedCoopAttackAmmunitionUse(TacticalActor& actor, std::uint16_t item) noexcept;
// Called by the native melee dispatch (FireWeapon) as a stab or punch resolves.
// This observes the strike; it does not claim a hit.
void RecordDedicatedCoopAttackStrike(TacticalActor& actor, std::uint16_t item) noexcept;
// Called by the same dispatch as a throwing knife, a rocket or an attached
// launcher's grenade goes: afterwards the hand can be empty or hold another item.
void RecordDedicatedCoopAttackLaunch(TacticalActor& actor, std::uint16_t item) noexcept;
DedicatedCoopAttackOutcome CaptureDedicatedCoopAttackOutcome(
	std::uint64_t sequence, std::uint64_t world, TacticalEntityId actor) noexcept;
bool ReleaseDedicatedCoopAttack(
	std::uint64_t sequence, std::uint64_t world, TacticalEntityId actor) noexcept;

#endif
