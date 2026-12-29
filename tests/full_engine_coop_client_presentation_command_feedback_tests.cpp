#include "Ja2/FullEngineCoopClientPresentationCommandFeedback.h"
#include "Ja2/FullEngineCoopClientRefusalWords.h"

#include <cstdio>
#include <cstring>
#include <limits>
#include <string>

namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, m); } } while (0)

using Feedback = FullEngineCoopClientPresentationCommandFeedback;
using FeedbackInput = FullEngineCoopClientPresentationCommandFeedbackInput;
using FeedbackState =
	FullEngineCoopClientPresentationCommandFeedbackState;
using TextPlan =
	FullEngineCoopClientPresentationCommandFeedbackTextPlan;
using ReceiptStatus = CoopSession::CoopTacticalIntentReceiptStatus;
using ReceiptReason = CoopSession::CoopTacticalIntentReceiptReason;
using LocalFailure = FullEngineCoopClientPresentationLocalFailure;

CoopSession::CoopTacticalIntentReceipt Receipt(
	std::uint64_t worldGeneration, std::uint64_t commandId,
	ReceiptStatus status, ReceiptReason reason)
{
	CoopSession::CoopTacticalIntentReceipt receipt;
	receipt.state.sessionEpoch = 71;
	receipt.state.worldGeneration = worldGeneration;
	receipt.state.revision = 9;
	receipt.state.turnSerial = 3;
	receipt.peerIdentity[0] = 0x41;
	receipt.commandId = commandId;
	receipt.nextExpectedCommandId = commandId ==
		(std::numeric_limits<std::uint64_t>::max)()
		? 0 : commandId + 1;
	receipt.status = status;
	receipt.reason = reason;
	receipt.authoritativeSequence = status == ReceiptStatus::Rejected
		? 0 : 100 + commandId;
	receipt.simulationTick = 700;
	return receipt;
}

bool TextEquals(const TextPlan& plan, const char* expected)
{
	const std::size_t length = std::strlen(expected);
	if (plan.textLength != length || plan.ascii[length] != '\0' ||
		plan.utf16[length] != 0)
		return false;
	for (std::size_t index = 0; index < length; ++index)
		if (plan.ascii[index] != expected[index] ||
			plan.utf16[index] != static_cast<std::uint8_t>(expected[index]))
			return false;
	return true;
}

void TestNoneAndSubmitted()
{
	TextPlan plan;
	CHECK(BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 0, false, {}}, plan) &&
		plan.feedback.state == FeedbackState::None &&
		plan.feedback.commandId == 0 && !plan.feedback.hasReceipt &&
		TextEquals(plan, "No command submitted"),
		"an idle current world produces one bounded neutral line");

	CHECK(BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 42, false, {}}, plan) &&
		plan.feedback.state == FeedbackState::Submitted &&
		plan.feedback.commandId == 42 && !plan.feedback.hasReceipt &&
		TextEquals(plan, "Command 42 submitted"),
		"the one-command lock immediately becomes submitted feedback");
}

void TestMatchingQueuedIsAccepted()
{
	const auto queued = Receipt(
		12, 42, ReceiptStatus::Queued, ReceiptReason::None);
	TextPlan plan;
	CHECK(BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 42, true, queued}, plan) &&
		plan.feedback.state == FeedbackState::Accepted &&
		plan.feedback.commandId == 42 && plan.feedback.hasReceipt &&
		plan.feedback.status == ReceiptStatus::Queued &&
		plan.feedback.reason == ReceiptReason::None &&
		TextEquals(plan, "Command 42 accepted (queued)"),
		"a matching Queued receipt means accepted for processing, not applied");
}

void TestTerminalReceipts()
{
	struct Case
	{
		ReceiptStatus status;
		ReceiptReason reason;
		FeedbackState state;
		const char* text;
	};
	const Case cases[]{
		{ReceiptStatus::Applied, ReceiptReason::None,
			FeedbackState::Applied, "Command 42 applied"},
		{ReceiptStatus::Rejected, ReceiptReason::ActorUnavailable,
			FeedbackState::Rejected,
			"Command 42 rejected (actor unavailable)"},
		{ReceiptStatus::Rejected, ReceiptReason::RevisionMismatch,
			FeedbackState::Rejected,
			"Command 42 rejected (state advanced; retry)"},
		{ReceiptStatus::Rejected, ReceiptReason::NotBaselineReady,
			FeedbackState::Rejected,
			"Command 42 rejected (state catching up; retry)"},
		{ReceiptStatus::Discarded, ReceiptReason::AuthoritativeDiscard,
			FeedbackState::Discarded,
			"Command 42 discarded (authority discarded command)"},
		{ReceiptStatus::Cancelled, ReceiptReason::SessionEnded,
			FeedbackState::Cancelled,
			"Command 42 cancelled (session ended)"}
	};
	for (const Case& expected : cases)
	{
		const auto receipt = Receipt(
			12, 42, expected.status, expected.reason);
		TextPlan plan;
		CHECK(BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
				FeedbackInput{12, 0, true, receipt}, plan) &&
			plan.feedback.state == expected.state &&
			plan.feedback.commandId == 42 && plan.feedback.hasReceipt &&
			plan.feedback.status == expected.status &&
			plan.feedback.reason == expected.reason &&
			TextEquals(plan, expected.text),
			"each authoritative terminal receipt retains exact status and reason");
	}
}

void TestStaleReceiptAndOldWorldSuppression()
{
	const auto priorCommand = Receipt(
		12, 41, ReceiptStatus::Applied, ReceiptReason::None);
	TextPlan plan;
	CHECK(BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 42, true, priorCommand}, plan) &&
		plan.feedback.state == FeedbackState::Submitted &&
		plan.feedback.commandId == 42 && !plan.feedback.hasReceipt &&
		TextEquals(plan, "Command 42 submitted"),
		"a stale terminal receipt cannot label the newer outstanding command");

	const auto priorWorld = Receipt(
		11, 99, ReceiptStatus::Rejected, ReceiptReason::GameplayRejected);
	CHECK(BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 0, true, priorWorld}, plan) &&
		plan.feedback.state == FeedbackState::None &&
		TextEquals(plan, "No command submitted"),
		"receipt history from a retired world is suppressed while idle");
	CHECK(BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 42, true, priorWorld}, plan) &&
		plan.feedback.state == FeedbackState::Submitted &&
		plan.feedback.commandId == 42 &&
		TextEquals(plan, "Command 42 submitted"),
		"an old-world receipt cannot mask a new-world submission");
}

void TestCurrentWorldLocalFailureAndAuthorityPrecedence()
{
	TextPlan plan;
	CHECK(BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 0, false, {}, 12,
				LocalFailure::WireFailure}, plan) &&
		plan.feedback.state == FeedbackState::LocalFailure &&
		plan.feedback.commandId == 0 && !plan.feedback.hasReceipt &&
		plan.feedback.localFailure == LocalFailure::WireFailure &&
		TextEquals(plan, "Command not sent: network write failed"),
		"a current-world local send failure is distinct from an authority receipt");

	CHECK(BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 0, false, {}, 11,
				LocalFailure::ActorNotAssigned}, plan) &&
		plan.feedback.state == FeedbackState::None &&
		TextEquals(plan, "No command submitted"),
		"a local send failure from an older tactical world is suppressed");

	CHECK(BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 42, false, {}, 12,
				LocalFailure::IntentOutstanding}, plan) &&
		plan.feedback.state == FeedbackState::Submitted &&
		plan.feedback.commandId == 42 &&
		TextEquals(plan, "Command 42 submitted"),
		"the causal outstanding lock takes precedence over a local failure");

	const auto queued = Receipt(
		12, 42, ReceiptStatus::Queued, ReceiptReason::None);
	CHECK(BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 42, true, queued, 12,
				LocalFailure::IntentOutstanding}, plan) &&
		plan.feedback.state == FeedbackState::Accepted &&
		TextEquals(plan, "Command 42 accepted (queued)"),
		"an authoritative queued receipt also takes precedence over local failure");

	const auto applied = Receipt(
		12, 41, ReceiptStatus::Applied, ReceiptReason::None);
	CHECK(BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 0, true, applied, 12,
				LocalFailure::InvalidIntent}, plan) &&
		plan.feedback.state == FeedbackState::LocalFailure &&
		TextEquals(plan, "Command not sent: invalid command"),
		"a current local failure supersedes an older terminal receipt");
}

void TestMaximumCommandIdFormatting()
{
	const std::uint64_t maximum =
		(std::numeric_limits<std::uint64_t>::max)();
	TextPlan plan;
	CHECK(BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, maximum, false, {}}, plan) &&
		plan.feedback.commandId == maximum &&
		TextEquals(plan,
			"Command 18446744073709551615 submitted") &&
		plan.textLength + 1 <=
			FullEngineCoopClientPresentationCommandFeedbackTextCapacity,
		"UINT64_MAX formats exactly without allocation or truncation");

	const auto queued = Receipt(
		12, maximum, ReceiptStatus::Queued, ReceiptReason::None);
	CHECK(BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, maximum, true, queued}, plan) &&
		TextEquals(plan,
			"Command 18446744073709551615 accepted (queued)"),
		"the exhausted-sentinel cursor remains valid for a maximum-ID receipt");

	const auto exhausted = Receipt(12, maximum, ReceiptStatus::Rejected,
		ReceiptReason::AuthoritySequenceExhausted);
	CHECK(BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 0, true, exhausted}, plan) &&
		TextEquals(plan,
			"Command 18446744073709551615 rejected (authority sequence exhausted)") &&
		plan.textLength + 1 <=
			FullEngineCoopClientPresentationCommandFeedbackTextCapacity,
		"the longest useful terminal line remains exactly terminated in capacity");

	const auto locked = Receipt(12, 42, ReceiptStatus::Rejected, ReceiptReason::DoorLocked);
	CHECK(BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 0, true, locked}, plan) &&
		TextEquals(plan, "Command 42 rejected (the door is locked)"),
		"a locked door is told plainly; the door menu follows (11.2)");
	const auto interrupted = Receipt(12, 42, ReceiptStatus::Cancelled, ReceiptReason::NativeAttackInterrupted);
	CHECK(BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 0, true, interrupted}, plan) &&
		TextEquals(plan, "Command 42 cancelled (attack interrupted)"),
		"an interrupted attack is a known ending, not a broken view");
}

void TestInvalidInputsPreserveOutput()
{
	TextPlan retained;
	retained.feedback.state = FeedbackState::Discarded;
	retained.feedback.commandId = 777;
	retained.feedback.hasReceipt = true;
	retained.feedback.status = ReceiptStatus::Discarded;
	retained.feedback.reason = ReceiptReason::AuthoritativeDiscard;
	retained.ascii[0] = 'X';
	retained.utf16[0] = static_cast<std::uint16_t>('X');
	retained.textLength = 1;
	const TextPlan original = retained;

	CHECK(!BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{}, retained) && retained == original,
		"zero current world generation fails transactionally");

	auto malformed = Receipt(
		12, 42, ReceiptStatus::Queued, ReceiptReason::GameplayRejected);
	CHECK(!BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 42, true, malformed}, retained) &&
		retained == original,
		"an invalid status/reason pair fails transactionally");

	malformed = Receipt(
		12, 42, ReceiptStatus::Applied, ReceiptReason::None);
	malformed.nextExpectedCommandId = 99;
	CHECK(!BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 0, true, malformed}, retained) &&
		retained == original,
		"a malformed consuming cursor fails transactionally");

	malformed = Receipt(
		12, 42, ReceiptStatus::Applied, ReceiptReason::None);
	malformed.peerIdentity.fill(0);
	CHECK(!BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 0, true, malformed}, retained) &&
		retained == original,
		"an unauthenticated receipt shape fails transactionally");

	const auto terminal = Receipt(
		12, 42, ReceiptStatus::Applied, ReceiptReason::None);
	CHECK(!BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 42, true, terminal}, retained) &&
		retained == original,
		"a terminal receipt cannot coexist with the same outstanding lock");

	const auto futureCommand = Receipt(
		12, 43, ReceiptStatus::Queued, ReceiptReason::None);
	CHECK(!BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 42, true, futureCommand}, retained) &&
		retained == original,
		"a receipt ahead of the outstanding command fails closed");

	const auto futureWorld = Receipt(
		13, 42, ReceiptStatus::Applied, ReceiptReason::None);
	CHECK(!BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 0, true, futureWorld}, retained) &&
		retained == original,
		"a future-world receipt is malformed rather than historical");

	const auto orphanedQueued = Receipt(
		12, 42, ReceiptStatus::Queued, ReceiptReason::None);
	auto abandoned = original, idle = original;
	CHECK(BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 0, false, {}}, idle) &&
		BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 0, true, orphanedQueued}, abandoned) &&
		abandoned.feedback.state == FeedbackState::None && abandoned == idle,
		"an order under way that nobody waits for any more says nothing and breaks nothing");

	CHECK(!BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 0, false, {}, 13,
				LocalFailure::WireFailure}, retained) &&
		retained == original,
		"a future-world local failure fails transactionally");
	CHECK(!BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 0, false, {}, 12, LocalFailure::None},
			retained) && retained == original,
		"a nonzero stamp without a local failure fails transactionally");
	CHECK(!BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			FeedbackInput{12, 0, false, {}, 12,
				static_cast<LocalFailure>(255)}, retained) &&
		retained == original,
		"an unknown local failure value fails transactionally");

	Feedback classified;
	classified.state = FeedbackState::Cancelled;
	classified.commandId = 88;
	const Feedback classifiedOriginal = classified;
	CHECK(!ClassifyFullEngineCoopClientPresentationCommandFeedback(
			FeedbackInput{12, 42, true, terminal}, classified) &&
		classified == classifiedOriginal,
		"the standalone classifier is independently transactional");
}

using LaneLine = FullEngineCoopClientReceiptLaneLine;
using LaneMark = FullEngineCoopClientReceiptLaneMark;
using LaneOrder = FullEngineCoopClientReceiptLaneOrder;

CoopSession::CoopTacticalStateIdentity Current(
	std::uint64_t sessionEpoch, std::uint64_t worldGeneration)
{
	CoopSession::CoopTacticalStateIdentity current;
	current.sessionEpoch = sessionEpoch;
	current.worldGeneration = worldGeneration;
	current.revision = 9;
	current.turnSerial = 3;
	return current;
}

bool LaneEquals(const LaneLine& line, const char* expected)
{
	const std::size_t length = std::strlen(expected);
	return line.length == length && line.text[length] == '\0' &&
		std::strncmp(line.text.data(), expected, length) == 0;
}

bool SameLane(const LaneLine& first, const LaneLine& second)
{
	return first.mark == second.mark && first.text == second.text &&
		first.length == second.length;
}

// The refusals D2 (c) shows, with the strip's words. NotBaselineReady only
// arrives here once the client core has used up its own retries.
const char* ExpectedLane(ReceiptStatus status, ReceiptReason reason)
{
	if (status == ReceiptStatus::Rejected)
		switch (reason)
		{
			case ReceiptReason::GameplayRejected:
				return "The merc cannot do that now.";
			case ReceiptReason::TurnMismatch:
				return "The turn changed meanwhile. Try again.";
			case ReceiptReason::WrongTeam: return "It is not your turn.";
			case ReceiptReason::ActorNotOwned:
				return "That merc is your teammate's.";
			case ReceiptReason::ActorUnavailable:
				return "That merc is not here any more.";
			case ReceiptReason::NotBaselineReady:
				return "The picture was behind the game. Try again.";
			case ReceiptReason::RevisionMismatch:
				return "The items there changed meanwhile. Try again.";
			case ReceiptReason::NotEnoughPoints:
				return "Command rejected: not enough points";
			case ReceiptReason::NoStanceChange:
				return "Command rejected: no stance change here";
			case ReceiptReason::NoPath: return "Command rejected: no path";
			case ReceiptReason::NoRoomToFire: return "Command rejected: no room to fire";
			case ReceiptReason::HandItemNothingThere:
				return "Command rejected: nothing there to use it on";
			case ReceiptReason::HandItemRefused:
				return "Command rejected: not possible there";
			case ReceiptReason::HandItemBroken:
				return "Command rejected: the item is broken";
			case ReceiptReason::HandItemNoDetonator:
				return "Command rejected: no detonator";
			case ReceiptReason::HandItemAlreadyArmed:
				return "Command rejected: armed already";
			case ReceiptReason::HandItemNoBuilding:
				return "Command rejected: no building with enemies around";
			case ReceiptReason::NoRoom: return "Command rejected: no room for it";
			case ReceiptReason::WrongAmmunition: return "Command rejected: wrong ammunition";
			case ReceiptReason::NoSightToTalk: return "Command rejected: out of sight";
			case ReceiptReason::ItemDoesNotFit: return "Command rejected: these do not go together";
			case ReceiptReason::ItemNotInBattle: return "Command rejected: not in a battle";
			default: return nullptr;
		}
	if (status == ReceiptStatus::Cancelled &&
		reason == ReceiptReason::NativeAttackInterrupted)
		return "The attack was broken off.";
	return nullptr;
}

// The refusals with a line of their own on the Screen.
FullEngineCoopClientReceiptStockLine ExpectedStockLine(ReceiptReason reason)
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

void TestReceiptLaneShowsOnlyActionableRefusals()
{
	const auto current = Current(71, 12);
	LaneLine sentinel;
	sentinel.mark = LaneMark{5, 6, 7};
	sentinel.text[0] = 'x';
	sentinel.length = 1;
	const ReceiptStatus statuses[] = {ReceiptStatus::Queued,
		ReceiptStatus::Rejected, ReceiptStatus::Applied,
		ReceiptStatus::Discarded, ReceiptStatus::Cancelled};
	int shown = 0, checked = 0;
	bool exact = true, untouched = true, noFormat = true;
	for (const ReceiptStatus status : statuses)
		for (unsigned value = 0;
			value <= unsigned(ReceiptReason::ItemNotInBattle); ++value)
		{
			// The numbers between belong to nobody here.
			if (value > unsigned(ReceiptReason::NoSightToTalk) && value < unsigned(ReceiptReason::HandItemAsksCorpseUse)) continue;
			if (value > unsigned(ReceiptReason::HandItemNoBuilding) && value < unsigned(ReceiptReason::ItemDoesNotFit)) continue;
			const auto reason = static_cast<ReceiptReason>(value);
			const auto receipt = Receipt(12, 40 + value, status, reason);
			LaneLine line = sentinel;
			const bool built = BuildFullEngineCoopClientReceiptLaneLine(
				current, true, receipt, LaneMark{}, LaneOrder{}, line);
			const char* const expected = ExpectedLane(status, reason);
			++checked;
			if (expected == nullptr)
			{
				if (built || !SameLane(line, sentinel)) untouched = false;
				continue;
			}
			++shown;
			if (!built || !LaneEquals(line, expected) ||
				line.mark != LaneMark{71, 12, 40 + value} ||
				line.stock != ExpectedStockLine(reason))
				exact = false;
			if (std::strchr(line.text.data(), '%') != nullptr) noFormat = false;
		}
	CHECK(checked == 5 * (30 + 15 + 2) && shown == 15 + 6 + 2 && exact,
		"exactly the twenty-three actionable refusals give a line, in the strip's words, marked by session, world and command");
	CHECK(untouched,
		"every other status and reason gives no line and leaves the output untouched");
	CHECK(noFormat, "no refusal line holds a format character for ScreenFeedback");

	LaneLine line = sentinel;
	const auto stockLine = [&](ReceiptReason reason, std::uint64_t lootWalk) {
		LaneLine answer = sentinel;
		return BuildFullEngineCoopClientReceiptLaneLine(current, true,
			Receipt(12, 9, ReceiptStatus::Rejected, reason), LaneMark{}, LaneOrder{lootWalk}, answer) ? answer.stock
				: FullEngineCoopClientReceiptStockLine::None;
	};
	CHECK(stockLine(ReceiptReason::GameplayRejected, 9) == FullEngineCoopClientReceiptStockLine::NoPath &&
		stockLine(ReceiptReason::GameplayRejected, 8) == FullEngineCoopClientReceiptStockLine::None &&
		stockLine(ReceiptReason::GameplayRejected, 0) == FullEngineCoopClientReceiptStockLine::None &&
		stockLine(ReceiptReason::TurnMismatch, 9) == FullEngineCoopClientReceiptStockLine::None &&
		stockLine(ReceiptReason::NotEnoughPoints, 9) == FullEngineCoopClientReceiptStockLine::NotEnoughPoints,
		"only a walk to loot that the game itself refused says that there is no way");
	const auto words = [&](ReceiptReason reason, const LaneOrder& order) {
		LaneLine answer = sentinel;
		return BuildFullEngineCoopClientReceiptLaneLine(current, true,
			Receipt(12, 9, ReceiptStatus::Rejected, reason), LaneMark{}, order, answer) &&
			answer.length == std::strlen(answer.text.data()) &&
			answer.stock == FullEngineCoopClientReceiptStockLine::None ? std::string(answer.text.data()) : std::string();
	};
	CHECK(words(ReceiptReason::NotBaselineReady, {0, true, false}) ==
			"Somebody is still moving. Press D again when nobody moves." &&
		words(ReceiptReason::NotBaselineReady, {}) == "The picture was behind the game. Try again.",
		"an end of turn while somebody moves says what to do");
	CHECK(words(ReceiptReason::GameplayRejected, {9, false, true}) == "Wait until the shot is over." &&
		words(ReceiptReason::GameplayRejected, {0, true, false}) == "The merc cannot do that now." &&
		words(ReceiptReason::GameplayRejected, {0, false, false, false,
			FullEngineCoopClientRefusalWords(CoopSession::CycleScopeModeTacticalIntent{})}) == "This weapon has no other sight." &&
		words(ReceiptReason::TurnMismatch, {9, true, true, false, "not this"}) == "The turn changed meanwhile. Try again.",
		"an order during a shot says to wait, a walk to loot too");
	const auto stockFor = [&](ReceiptReason reason, const LaneOrder& order) {
		LaneLine answer = sentinel;
		return BuildFullEngineCoopClientReceiptLaneLine(current, true,
			Receipt(12, 9, ReceiptStatus::Rejected, reason), LaneMark{}, order, answer) ? answer.stock
				: FullEngineCoopClientReceiptStockLine::None;
	};
	using Stock = FullEngineCoopClientReceiptStockLine;
	CHECK(stockFor(ReceiptReason::GameplayRejected, {0, false, false, true}) == Stock::Unavailable &&
		stockFor(ReceiptReason::GameplayRejected, {9, false, true, true}) == Stock::Unavailable,
		"an order for a merc who is down says so, during a shot and for a walk to loot too");
	CHECK(stockFor(ReceiptReason::GameplayRejected, {0, true, false, true}) == Stock::None &&
		words(ReceiptReason::GameplayRejected, {0, true, true, true}) == "Wait until the shot is over." &&
		stockFor(ReceiptReason::TurnMismatch, {0, false, false, true}) == Stock::None &&
		stockFor(ReceiptReason::NotEnoughPoints, {0, false, false, true}) == Stock::NotEnoughPoints,
		"somebody who is down can still end the turn, and the other refusals keep their own words");
	CHECK(!BuildFullEngineCoopClientReceiptLaneLine(current, true,
			Receipt(12, 9, ReceiptStatus::Rejected, ReceiptReason::DoorLocked),
			LaneMark{}, LaneOrder{}, line) && SameLane(line, sentinel),
		"a locked door gives no line: stock's door menu answers it");
	line = sentinel;
	CHECK(!BuildFullEngineCoopClientReceiptLaneLine(current, true,
			Receipt(12, 9, ReceiptStatus::Rejected, ReceiptReason::HandItemAsksTimer),
			LaneMark{}, LaneOrder{}, line) && SameLane(line, sentinel),
		"a question about the item in hand gives no line: stock's box asks it");
	line = sentinel;
	CHECK(!BuildFullEngineCoopClientReceiptLaneLine(current, true,
			Receipt(12, 9, ReceiptStatus::Cancelled, ReceiptReason::SessionEnded),
			LaneMark{}, LaneOrder{}, line) && SameLane(line, sentinel),
		"an ended session gives no line");
}

void TestReceiptLaneShowsARefusalOnce()
{
	const auto refused = Receipt(
		12, 42, ReceiptStatus::Rejected, ReceiptReason::TurnMismatch);
	LaneLine first;
	CHECK(BuildFullEngineCoopClientReceiptLaneLine(
			Current(71, 12), true, refused, LaneMark{}, LaneOrder{}, first) &&
		LaneEquals(first, "The turn changed meanwhile. Try again."),
		"a fresh refusal gives its line");
	LaneLine again = first;
	again.text[0] = 'y';
	const LaneLine kept = again;
	CHECK(!BuildFullEngineCoopClientReceiptLaneLine(
			Current(71, 12), true, refused, first.mark, LaneOrder{}, again) &&
		SameLane(again, kept),
		"the same refusal again gives no second line");
	LaneLine next;
	CHECK(BuildFullEngineCoopClientReceiptLaneLine(Current(71, 12), true,
			Receipt(12, 43, ReceiptStatus::Rejected, ReceiptReason::TurnMismatch),
			first.mark, LaneOrder{}, next) && (next.mark == LaneMark{71, 12, 43}),
		"the next command's refusal gives its own line, even in the same words");
	auto otherSession = refused;
	otherSession.state.sessionEpoch = 72;
	CHECK(BuildFullEngineCoopClientReceiptLaneLine(
			Current(72, 12), true, otherSession, first.mark, LaneOrder{}, next) &&
		(next.mark == LaneMark{72, 12, 42}),
		"a new session's command with a reused number is a new refusal");
}

void TestReceiptLaneIgnoresOtherWorldsAndBadInput()
{
	const auto refused = Receipt(
		12, 42, ReceiptStatus::Rejected, ReceiptReason::GameplayRejected);
	LaneLine line;
	line.text[0] = 'z';
	line.length = 1;
	const LaneLine kept = line;
	CHECK(!BuildFullEngineCoopClientReceiptLaneLine(
			Current(71, 12), false, refused, LaneMark{}, LaneOrder{}, line) &&
		SameLane(line, kept), "no receipt gives no line");
	CHECK(!BuildFullEngineCoopClientReceiptLaneLine(
			Current(71, 13), true, refused, LaneMark{}, LaneOrder{}, line) &&
		SameLane(line, kept), "a refusal from an older world gives no line");
	CHECK(!BuildFullEngineCoopClientReceiptLaneLine(
			Current(72, 12), true, refused, LaneMark{}, LaneOrder{}, line) &&
		SameLane(line, kept), "a refusal from another session gives no line");
	CHECK(!BuildFullEngineCoopClientReceiptLaneLine(
			Current(0, 12), true, refused, LaneMark{}, LaneOrder{}, line) &&
		SameLane(line, kept), "a view without a session gives no line");
	auto sequenced = refused;
	sequenced.authoritativeSequence = 5;
	CHECK(!BuildFullEngineCoopClientReceiptLaneLine(
			Current(71, 12), true, sequenced, LaneMark{}, LaneOrder{}, line) &&
		SameLane(line, kept), "an invalid receipt gives no line");
	auto unnumbered = refused;
	unnumbered.commandId = 0;
	CHECK(!BuildFullEngineCoopClientReceiptLaneLine(
			Current(71, 12), true, unnumbered, LaneMark{}, LaneOrder{}, line) &&
		SameLane(line, kept), "a receipt without a command gives no line");
}
}

int main()
{
	TestNoneAndSubmitted();
	TestMatchingQueuedIsAccepted();
	TestTerminalReceipts();
	TestStaleReceiptAndOldWorldSuppression();
	TestCurrentWorldLocalFailureAndAuthorityPrecedence();
	TestMaximumCommandIdFormatting();
	TestInvalidInputsPreserveOutput();
	TestReceiptLaneShowsOnlyActionableRefusals();
	TestReceiptLaneShowsARefusalOnce();
	TestReceiptLaneIgnoresOtherWorldsAndBadInput();
	if (failures == 0)
		std::printf("full-engine co-op command-feedback tests passed\n");
	return failures == 0 ? 0 : 1;
}
