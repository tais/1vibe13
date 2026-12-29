#include "FullEngineCoopClientPresentationCommandFeedback.h"

#include <limits>

namespace
{
using ReceiptStatus = CoopSession::CoopTacticalIntentReceiptStatus;
using ReceiptReason = CoopSession::CoopTacticalIntentReceiptReason;

bool NonzeroPeer(const CoopSession::PeerIdentity& peer) noexcept
{
	for (const std::uint8_t byte : peer)
		if (byte != 0) return true;
	return false;
}

bool KnownStatus(ReceiptStatus status) noexcept
{
	switch (status)
	{
		case ReceiptStatus::Queued:
		case ReceiptStatus::Rejected:
		case ReceiptStatus::Applied:
		case ReceiptStatus::Discarded:
		case ReceiptStatus::Cancelled:
			return true;
	}
	return false;
}

bool KnownReason(ReceiptReason reason) noexcept
{
	switch (reason)
	{
		case ReceiptReason::None:
		case ReceiptReason::MalformedIntent:
		case ReceiptReason::NotAdmitted:
		case ReceiptReason::SessionMismatch:
		case ReceiptReason::WorldMismatch:
		case ReceiptReason::RevisionMismatch:
		case ReceiptReason::TurnMismatch:
		case ReceiptReason::InvalidCommandSequence:
		case ReceiptReason::ActorNotOwned:
		case ReceiptReason::NotBaselineReady:
		case ReceiptReason::ActorUnavailable:
		case ReceiptReason::WrongTeam:
		case ReceiptReason::GameplayRejected:
		case ReceiptReason::InboxCapacityReached:
		case ReceiptReason::InboxSequenceExhausted:
		case ReceiptReason::AllocationFailure:
		case ReceiptReason::QueueUnavailable:
		case ReceiptReason::UnavailableContext:
		case ReceiptReason::AuthoritativeDiscard:
		case ReceiptReason::SessionEnded:
		case ReceiptReason::AuthoritySequenceExhausted:
		case ReceiptReason::NativeAttackInterrupted:
		case ReceiptReason::DoorLocked:
		case ReceiptReason::NotEnoughPoints:
		case ReceiptReason::NoStanceChange:
		case ReceiptReason::NoPath:
		case ReceiptReason::NoRoomToFire:
		case ReceiptReason::HandItemAsksCorpseUse:
		case ReceiptReason::HandItemAsksTimer:
		case ReceiptReason::HandItemAsksRemoteFrequency:
		case ReceiptReason::HandItemAsksTriggerFrequency:
		case ReceiptReason::HandItemAsksTimerAndDefuse:
		case ReceiptReason::HandItemAsksRemoteAndDefuse:
		case ReceiptReason::HandItemAsksTripwireNetwork:
		case ReceiptReason::HandItemAsksTripwireDisarm:
		case ReceiptReason::HandItemNothingThere:
		case ReceiptReason::HandItemRefused:
		case ReceiptReason::HandItemBroken:
		case ReceiptReason::HandItemNoDetonator:
		case ReceiptReason::HandItemAlreadyArmed:
		case ReceiptReason::HandItemNoBuilding:
		case ReceiptReason::NoRoom:
		case ReceiptReason::WrongAmmunition:
		case ReceiptReason::NoSightToTalk:
		case ReceiptReason::ItemDoesNotFit:
		case ReceiptReason::ItemNotInBattle:
			return true;
	}
	return false;
}

bool ValidReceipt(
	const CoopSession::CoopTacticalIntentReceipt& receipt) noexcept
{
	if (receipt.state.wireVersion != CoopSession::CoopTacticalWireVersion ||
		receipt.state.protocolVersion != CoopSession::CurrentProtocolVersion ||
		receipt.state.sessionEpoch == 0 ||
		receipt.state.worldGeneration == 0 || receipt.state.revision == 0 ||
		receipt.state.turnSerial == 0 || !NonzeroPeer(receipt.peerIdentity) ||
		receipt.commandId == 0 || !KnownStatus(receipt.status) ||
		!KnownReason(receipt.reason))
		return false;

	const std::uint64_t after = receipt.commandId ==
		(std::numeric_limits<std::uint64_t>::max)()
		? 0 : receipt.commandId + 1;
	const bool sequenceMismatch = receipt.status == ReceiptStatus::Rejected &&
		receipt.reason == ReceiptReason::InvalidCommandSequence;
	const bool inboxExhausted = receipt.status == ReceiptStatus::Rejected &&
		receipt.reason == ReceiptReason::InboxSequenceExhausted;
	if ((!sequenceMismatch && !inboxExhausted &&
			receipt.nextExpectedCommandId != after) ||
		(sequenceMismatch && receipt.nextExpectedCommandId == 0) ||
		(inboxExhausted && receipt.nextExpectedCommandId != 0))
		return false;

	switch (receipt.status)
	{
		case ReceiptStatus::Queued:
			return receipt.reason == ReceiptReason::None;
		case ReceiptStatus::Rejected:
			return receipt.authoritativeSequence == 0 &&
				receipt.reason != ReceiptReason::None &&
				receipt.reason != ReceiptReason::NativeAttackInterrupted;
		case ReceiptStatus::Applied:
			return receipt.reason == ReceiptReason::None;
		case ReceiptStatus::Discarded:
			return receipt.reason == ReceiptReason::AuthoritativeDiscard;
		case ReceiptStatus::Cancelled:
			// As the protocol's receipt rules: a session end, or a native attack
			// that ended without a round (it may have charged points).
			return receipt.reason == ReceiptReason::SessionEnded ||
				receipt.reason == ReceiptReason::NativeAttackInterrupted;
	}
	return false;
}

const char* ReasonText(ReceiptReason reason) noexcept
{
	switch (reason)
	{
		case ReceiptReason::None: return "none";
		case ReceiptReason::MalformedIntent: return "malformed intent";
		case ReceiptReason::NotAdmitted: return "not admitted";
		case ReceiptReason::SessionMismatch: return "session mismatch";
		case ReceiptReason::WorldMismatch: return "world mismatch";
		case ReceiptReason::RevisionMismatch: return "state advanced; retry";
		case ReceiptReason::TurnMismatch: return "turn mismatch";
		case ReceiptReason::InvalidCommandSequence:
			return "command sequence mismatch";
		case ReceiptReason::ActorNotOwned: return "actor not owned";
		case ReceiptReason::NotBaselineReady: return "state catching up; retry";
		case ReceiptReason::ActorUnavailable: return "actor unavailable";
		case ReceiptReason::WrongTeam: return "wrong team";
		case ReceiptReason::GameplayRejected: return "gameplay rejected";
		case ReceiptReason::InboxCapacityReached: return "server inbox full";
		case ReceiptReason::InboxSequenceExhausted:
			return "server sequence exhausted";
		case ReceiptReason::AllocationFailure:
			return "server allocation failure";
		case ReceiptReason::QueueUnavailable: return "server queue unavailable";
		case ReceiptReason::UnavailableContext:
			return "server context unavailable";
		case ReceiptReason::AuthoritativeDiscard:
			return "authority discarded command";
		case ReceiptReason::SessionEnded: return "session ended";
		case ReceiptReason::AuthoritySequenceExhausted:
			return "authority sequence exhausted";
		case ReceiptReason::NativeAttackInterrupted: return "attack interrupted";
		case ReceiptReason::DoorLocked: return "the door is locked";
		case ReceiptReason::NotEnoughPoints: return "not enough points";
		case ReceiptReason::NoStanceChange: return "no stance change here";
		case ReceiptReason::NoPath: return "no path";
		case ReceiptReason::NoRoomToFire: return "no room to fire";
		case ReceiptReason::HandItemAsksCorpseUse: return "what to do with the body";
		case ReceiptReason::HandItemAsksTimer: return "which delay";
		case ReceiptReason::HandItemAsksRemoteFrequency:
		case ReceiptReason::HandItemAsksTriggerFrequency: return "which frequency";
		case ReceiptReason::HandItemAsksTimerAndDefuse: return "which delay and frequency";
		case ReceiptReason::HandItemAsksRemoteAndDefuse: return "which frequencies";
		case ReceiptReason::HandItemAsksTripwireNetwork: return "which network";
		case ReceiptReason::HandItemAsksTripwireDisarm: return "whether to disarm the wire";
		case ReceiptReason::HandItemNothingThere: return "nothing there to use it on";
		case ReceiptReason::HandItemRefused: return "not possible there";
		case ReceiptReason::HandItemBroken: return "the item is broken";
		case ReceiptReason::HandItemNoDetonator: return "no detonator";
		case ReceiptReason::HandItemAlreadyArmed: return "armed already";
		case ReceiptReason::HandItemNoBuilding: return "no building with enemies around";
		case ReceiptReason::NoRoom: return "no room for it";
		case ReceiptReason::WrongAmmunition: return "wrong ammunition";
		case ReceiptReason::NoSightToTalk: return "out of sight";
		case ReceiptReason::ItemDoesNotFit: return "these do not go together";
		case ReceiptReason::ItemNotInBattle: return "not in a battle";
	}
	return nullptr;
}

struct TextWriter
{
	std::array<char,
		FullEngineCoopClientPresentationCommandFeedbackTextCapacity>& text;
	std::size_t length = 0;

	bool append(char character) noexcept
	{
		if (length + 1 >= text.size()) return false;
		text[length++] = character;
		text[length] = '\0';
		return true;
	}

	bool append(const char* source) noexcept
	{
		if (source == nullptr) return false;
		for (std::size_t index = 0; source[index] != '\0'; ++index)
			if (!append(source[index])) return false;
		return true;
	}

};

// D2 (c): the refusals the player can act on. Every reason is listed, so a
// new one has to be placed on purpose.
bool ActionableRefusal(
	const CoopSession::CoopTacticalIntentReceipt& receipt) noexcept
{
	switch (receipt.reason)
	{
		case ReceiptReason::GameplayRejected:
		case ReceiptReason::TurnMismatch:
		case ReceiptReason::WrongTeam:
		case ReceiptReason::ActorNotOwned:
		case ReceiptReason::ActorUnavailable:
		// The client core has sent this one again by itself before it shows.
		case ReceiptReason::NotBaselineReady:
		// What the merc carries, or what lies in reach, was not what the order named.
		case ReceiptReason::RevisionMismatch:
		case ReceiptReason::NotEnoughPoints:
		case ReceiptReason::NoStanceChange:
		case ReceiptReason::NoPath:
		case ReceiptReason::NoRoomToFire:
		case ReceiptReason::HandItemNothingThere:
		case ReceiptReason::HandItemRefused:
		case ReceiptReason::HandItemBroken:
		case ReceiptReason::HandItemNoDetonator:
		case ReceiptReason::HandItemAlreadyArmed:
		case ReceiptReason::HandItemNoBuilding:
		case ReceiptReason::NoRoom:
		case ReceiptReason::WrongAmmunition:
		case ReceiptReason::NoSightToTalk:
		case ReceiptReason::ItemDoesNotFit:
		case ReceiptReason::ItemNotInBattle:
			return receipt.status == ReceiptStatus::Rejected;
		case ReceiptReason::NativeAttackInterrupted:
			return receipt.status == ReceiptStatus::Cancelled;
		// Stock's locked-door menu answers this one (11.2).
		case ReceiptReason::DoorLocked:
		// And stock's boxes these.
		case ReceiptReason::HandItemAsksCorpseUse:
		case ReceiptReason::HandItemAsksTimer:
		case ReceiptReason::HandItemAsksRemoteFrequency:
		case ReceiptReason::HandItemAsksTriggerFrequency:
		case ReceiptReason::HandItemAsksTimerAndDefuse:
		case ReceiptReason::HandItemAsksRemoteAndDefuse:
		case ReceiptReason::HandItemAsksTripwireNetwork:
		case ReceiptReason::HandItemAsksTripwireDisarm:
		// Sync, admission and server-internal reasons: nothing to act on.
		case ReceiptReason::None:
		case ReceiptReason::MalformedIntent:
		case ReceiptReason::NotAdmitted:
		case ReceiptReason::SessionMismatch:
		case ReceiptReason::WorldMismatch:
		case ReceiptReason::InvalidCommandSequence:
		case ReceiptReason::InboxCapacityReached:
		case ReceiptReason::InboxSequenceExhausted:
		case ReceiptReason::AllocationFailure:
		case ReceiptReason::QueueUnavailable:
		case ReceiptReason::UnavailableContext:
		case ReceiptReason::AuthoritativeDiscard:
		case ReceiptReason::SessionEnded:
		case ReceiptReason::AuthoritySequenceExhausted:
			return false;
	}
	return false;
}

// The refusals that stock has no words for, as a player reads them.
const char* PlainRefusal(ReceiptReason reason, const char* order) noexcept
{
	switch (reason)
	{
		case ReceiptReason::GameplayRejected: return order != nullptr ? order : "The merc cannot do that now.";
		case ReceiptReason::TurnMismatch: return "The turn changed meanwhile. Try again.";
		case ReceiptReason::WrongTeam: return "It is not your turn.";
		case ReceiptReason::ActorNotOwned: return "That merc is your teammate's.";
		case ReceiptReason::ActorUnavailable: return "That merc is not here any more.";
		case ReceiptReason::NotBaselineReady: return "The picture was behind the game. Try again.";
		case ReceiptReason::RevisionMismatch: return "The items there changed meanwhile. Try again.";
		case ReceiptReason::NativeAttackInterrupted: return "The attack was broken off.";
		default: return nullptr;
	}
}

// Stock's own line for a refusal, where there is one.
FullEngineCoopClientReceiptStockLine StockLine(ReceiptReason reason) noexcept
{
	using Line = FullEngineCoopClientReceiptStockLine;
	switch (reason)
	{
		case ReceiptReason::NotEnoughPoints: return Line::NotEnoughPoints;
		case ReceiptReason::NoStanceChange: return Line::NoStanceChange;
		case ReceiptReason::NoPath: return Line::NoPath;
		case ReceiptReason::NoRoomToFire: return Line::NoRoomToFire;
		case ReceiptReason::NoRoom: return Line::NoRoom;
		case ReceiptReason::WrongAmmunition: return Line::WrongAmmunition;
		case ReceiptReason::NoSightToTalk: return Line::NoSightToTalk;
		case ReceiptReason::HandItemNothingThere: return Line::HandItemNothingThere;
		case ReceiptReason::HandItemRefused: return Line::HandItemRefused;
		case ReceiptReason::HandItemBroken: return Line::HandItemBroken;
		case ReceiptReason::HandItemNoDetonator: return Line::HandItemNoDetonator;
		case ReceiptReason::HandItemAlreadyArmed: return Line::HandItemAlreadyArmed;
		case ReceiptReason::HandItemNoBuilding: return Line::HandItemNoBuilding;
		case ReceiptReason::ItemDoesNotFit: return Line::ItemDoesNotFit;
		case ReceiptReason::ItemNotInBattle: return Line::ItemNotInBattle;
		default: return Line::None;
	}
}
}

bool BuildFullEngineCoopClientReceiptLaneLine(
	const CoopSession::CoopTacticalStateIdentity& current, bool hasReceipt,
	const CoopSession::CoopTacticalIntentReceipt& receipt,
	const FullEngineCoopClientReceiptLaneMark& shown,
	const FullEngineCoopClientReceiptLaneOrder& order,
	FullEngineCoopClientReceiptLaneLine& output) noexcept
{
	if (!hasReceipt || !ValidReceipt(receipt) || current.sessionEpoch == 0 ||
		receipt.state.sessionEpoch != current.sessionEpoch ||
		receipt.state.worldGeneration != current.worldGeneration ||
		!ActionableRefusal(receipt))
		return false;
	FullEngineCoopClientReceiptLaneLine candidate;
	candidate.mark = FullEngineCoopClientReceiptLaneMark{
		receipt.state.sessionEpoch, receipt.state.worldGeneration,
		receipt.commandId};
	if (candidate.mark == shown) return false;
	TextWriter writer{candidate.text};
	// Somebody who is down can still end the turn.
	const bool mercDown = receipt.reason == ReceiptReason::GameplayRejected && order.mercDown && !order.endsTurn;
	const bool duringShot = receipt.reason == ReceiptReason::GameplayRejected && order.shotRunning && !mercDown;
	const char* const plain =
		receipt.reason == ReceiptReason::NotBaselineReady && order.endsTurn ?
			"Somebody is still moving. Press D again when nobody moves." :
		duringShot ? "Wait until the shot is over." : PlainRefusal(receipt.reason, order.words);
	// The one line that is no rejection (an attack broken off) has words of its own.
	if (plain != nullptr ? !writer.append(plain) :
			!writer.append("Command rejected: ") || !writer.append(ReasonText(receipt.reason)))
		return false;
	candidate.length = writer.length;
	candidate.stock = mercDown ? FullEngineCoopClientReceiptStockLine::Unavailable :
		receipt.reason == ReceiptReason::GameplayRejected && !duringShot && order.lootWalk != 0 &&
			receipt.commandId == order.lootWalk ? FullEngineCoopClientReceiptStockLine::NoPath :
		StockLine(receipt.reason);
	output = candidate;
	return true;
}
