#ifndef JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_COMMAND_FEEDBACK_H
#define JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_COMMAND_FEEDBACK_H

#include <Multiplayer/CoopTacticalProtocol.h>

#include <array>
#include <cstddef>
#include <cstdint>

// Includes the trailing NUL.
inline constexpr std::size_t
	FullEngineCoopClientPresentationCommandFeedbackTextCapacity = 96;

// The receipt a refusal line was shown for (slice 8, part 5): a refusal shows
// once, keyed by its session, world and command.
struct FullEngineCoopClientReceiptLaneMark
{
	std::uint64_t sessionEpoch = 0;
	std::uint64_t worldGeneration = 0;
	std::uint64_t commandId = 0;

	bool operator==(const FullEngineCoopClientReceiptLaneMark& other)
		const noexcept
	{
		return sessionEpoch == other.sessionEpoch &&
			worldGeneration == other.worldGeneration &&
			commandId == other.commandId;
	}

	bool operator!=(const FullEngineCoopClientReceiptLaneMark& other)
		const noexcept
	{
		return !(*this == other);
	}
};

// The refusals stock has a line of its own for; the rest keep the strip's words.
enum class FullEngineCoopClientReceiptStockLine : std::uint8_t
{
	None,
	NotEnoughPoints,   // TacticalStr[NOT_ENOUGH_APS_STR]
	NoStanceChange,    // TacticalStr[CANNOT_STANCE_CHANGE_STR], the merc's name
	NoPath,            // TacticalStr[NO_PATH], also for a walk to loot nobody can get beside
	NoSightToTalk,     // TacticalStr[NO_LOS_TO_TALK_TARGET], the merc's name and the other's
	NoRoomToFire,      // pMessageStrings[MSG_CANT_FIRE_HERE]
	NoRoom,            // stock keeps it on the cursor in silence; the player gets a sentence
	WrongAmmunition,   // TacticalStr[ROBOT_NEEDS_GIVEN_CALIBER_STR], the calibre of the robot's gun
	Unavailable,       // TacticalStr[MERC_IS_UNAVAILABLE_STR], the merc's name
	// The item in hand (UseHandItem). Stock has words for the last three; for
	// the others it only shows a grey cursor, so the Screen says them plainly.
	HandItemNothingThere,
	HandItemRefused,
	HandItemBroken,
	HandItemNoDetonator,   // TacticalStr[ARM_MESSAGE_NO_DETONATOR], in stock's OK box
	HandItemAlreadyArmed,  // TacticalStr[ARM_MESSAGE_ALREADY_ARMED], in stock's OK box
	HandItemNoBuilding,    // New113Message[MSG113_CANNOT_BUILD]
	ItemDoesNotFit,        // stock keeps silent, or says which place it is; the player gets a sentence
	ItemNotInBattle        // stock leaves the entry out of its menu
};

// What the client knows about the refused order, for the reasons that mean
// different things for different orders.
struct FullEngineCoopClientReceiptLaneOrder
{
	std::uint64_t lootWalk = 0; // the command of the last walk to loot, 0 for none
	bool endsTurn = false;      // the last order was the end of the turn
	bool shotRunning = false;   // the server still carries out a shot (commandsBlocked)
	bool mercDown = false;      // the selected merc lies unconscious, or is dead
	const char* words = nullptr; // for this order, when the game refused it without a reason
};

struct FullEngineCoopClientReceiptLaneLine
{
	FullEngineCoopClientReceiptLaneMark mark{};
	std::array<char,
		FullEngineCoopClientPresentationCommandFeedbackTextCapacity> text{};
	std::size_t length = 0;
	FullEngineCoopClientReceiptStockLine stock = FullEngineCoopClientReceiptStockLine::None;
};

// Slice 8, part 5 (D2 c): with the strip gone, a refusal the player can act
// on goes to stock's centred UI message and the message lane, where stock
// puts its own refusals (ScreenMsg with MSG_UI_FEEDBACK). True, with the line
// and its mark, for a receipt from the view's own session and world that is
//   - Rejected for GameplayRejected, TurnMismatch, WrongTeam, ActorNotOwned,
//     ActorUnavailable, NotBaselineReady, RevisionMismatch, NotEnoughPoints,
//     NoStanceChange, NoPath, NoRoomToFire, NoRoom, WrongAmmunition,
//     NoSightToTalk or one of the item in hand that asks nothing, or
//   - Cancelled for NativeAttackInterrupted,
// unless `shown` already marks it. False, with output untouched, for all
// else: no receipt, an invalid or other-world receipt, Queued, Applied and
// Discarded receipts, sync and server-internal reasons, DoorLocked (stock's
// door menu answers it), the questions about the item in hand (stock's boxes
// answer them), an ended session, and a refusal already shown. The
// words are plain ones: what went wrong where the order says it (an end of turn
// while somebody moves, any order during a shot, items that changed meanwhile),
// else what kind of order it was (FullEngineCoopClientRefusalWords.h) or the reason. An order the game itself refused to a merc who is
// down says that the merc is unavailable; a walk to loot, that nobody can stand
// where it is taken from.
bool BuildFullEngineCoopClientReceiptLaneLine(
	const CoopSession::CoopTacticalStateIdentity& current, bool hasReceipt,
	const CoopSession::CoopTacticalIntentReceipt& receipt,
	const FullEngineCoopClientReceiptLaneMark& shown,
	const FullEngineCoopClientReceiptLaneOrder& order,
	FullEngineCoopClientReceiptLaneLine& output) noexcept;

#endif
