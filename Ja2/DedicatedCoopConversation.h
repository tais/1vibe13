#ifndef JA2_DEDICATED_COOP_CONVERSATION_H
#define JA2_DEDICATED_COOP_CONVERSATION_H

#include <Multiplayer/CoopConversation.h>
#include <Engine/Adapters/JA2/SimulationCommand.h>

// Read-only observation of the native talk panel (gTalkPanel/gfInTalkPanel)
// on the dedicated authority. Never opens, advances or closes a conversation.
// Returns true and fills `output` (without session/revision) when the panel is
// open with resolvable participants; returns false when no panel is open.
bool CaptureDedicatedCoopConversation(std::uint32_t conversation,
	const CoopSession::PeerIdentity& initiator, CoopSession::CoopConversation& output) noexcept;

// True while the native talk panel is open.
bool DedicatedCoopTalkPanelOpen() noexcept;
// The open panel's two profiles in one value.
std::uint32_t DedicatedCoopTalkPanelParties() noexcept;
// Takes down, as stock's Done does, an open panel that cannot be shown to the
// players: its person left the sector or died, or stock found nobody to speak to
// and paired the person with themselves. Waits for the last spoken line.
bool CloseDedicatedCoopUnansweredPanel() noexcept;

// Preflight for a co-op Talk intent: peaceful realtime (no combat), no open
// talk panel (merc chatter may play; the stock start queues behind it), an
// exact controllable merc and an exact non-player NPC on the same level. Within
// the stock talk radius it fills the native StartConversationCommand; beyond
// it stock's walk-up (ApproachConversationCommand to the talk spot).
enum class DedicatedCoopTalkCode : std::uint8_t
{
	Prepared = 1, WorldUnavailable, TooFewPoints, PanelBusy, ActorUnavailable, TargetUnavailable, OutOfRange, NoPath,
	NoSight
};
// Stock's talk click (HandleTalkInit): the merc must see the person (only the militia
// hear a radio out of sight); within the talk radius a talk now, in a battle
// for stock's points; beyond it (real time) a walk to stock's talk spot with the talk
// pending. Townspeople and militia without a name answer with a line of their own.
DedicatedCoopTalkCode PrepareDedicatedCoopTalk(TacticalEntityId actor, TacticalEntityId target,
	SimulationCommand& output) noexcept;

// The peer whose accepted Talk intent asked for this exact merc/NPC pair. The
// next panel that opens for exactly that pair takes it as its initiator.
void NoteDedicatedCoopConversationRequest(const CoopSession::PeerIdentity& peer,
	TacticalEntityId merc, TacticalEntityId npc) noexcept;
CoopSession::PeerIdentity TakeDedicatedCoopConversationRequest(TacticalEntityId merc, TacticalEntityId npc) noexcept;
// The merc who last asked for this person and got no panel: a merchant without a name
// opens the shop at once. Nobody when it was somebody else they asked for.
TacticalEntityId DedicatedCoopTalkRequester(TacticalEntityId npc) noexcept;

// The conversation the runtime last published, for validating answers.
struct DedicatedCoopConversationState
{
	std::uint32_t conversation = 0;
	CoopSession::PeerIdentity initiator{};
	TacticalEntityId merc{};
	std::uint8_t npcProfile = 0;
	std::uint8_t mercProfile = 0;
	bool npcSource = false;
	// CoopConversationWatch: the player who may answer has let it stand.
	bool unanswered = false;
};
void SetDedicatedCoopConversationState(const DedicatedCoopConversationState& state) noexcept;
DedicatedCoopConversationState CurrentDedicatedCoopConversation() noexcept;

#endif
