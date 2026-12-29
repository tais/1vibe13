#include "DedicatedCoopNativePrompt.h"
#include "DedicatedCoopMapBoxes.h"

#include "Font Control.h"
#include "Game Clock.h"
#include "random.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "TacticalActor.h"
#include "TacticalEntityHost.h"
#include "interface Dialogue.h"
#include "message.h"
#include "screenids.h"

#include "DedicatedCoopScenes.h"
#include "DedicatedServerOptions.h"

#include <cstdio>

// Stock callbacks the table recognises (all have external linkage).
void MapScreenDefaultOkBoxCallback(UINT8 bExitValue);
void MineSpottedMessageBoxCallBack(UINT8 ubExitValue);
void DialogueMessageBoxCallBack(UINT8 ubExitValue);
void MercDepartEquipmentBoxCallBack(UINT8 bExitValue);
void RetreatBandageCallback(UINT8 ubResult);
extern UINT16 gusDialogueMessageBoxType;
extern BOOLEAN gfInMsgBox;

namespace
{
char failure[768] = "";
bool failed = false;
CoopSession::CoopConversation asked;
std::uint32_t lastQuestion = 0;
bool pausedForQuestion = false;

const char* AnswerName(INT8 answer) noexcept
{
	switch (answer)
	{
		case MSG_BOX_RETURN_OK: return "OK";
		case MSG_BOX_RETURN_YES: return "YES";
		case MSG_BOX_RETURN_NO: return "NO";
		default: return "nothing";
	}
}

// What the players answer themselves, in stock's box on their own screens.
bool AskedNpcRequestor(UINT16 type) noexcept
{
	switch (type)
	{
		case NPC_ACTION_ASK_ABOUT_ESCORTING_EPC:
		case NPC_ACTION_ASK_ABOUT_PAYING_RPC:
		case NPC_ACTION_ASK_ABOUT_PAYING_RPC_WITH_DAILY_SALARY:
		case NPC_ACTION_REDUCE_CONRAD_SALARY_CONDITIONS:
		case NPC_ACTION_BUY_LEATHER_KEVLAR_VEST:
		case NPC_ACTION_MEDICAL_REQUESTOR:
		case NPC_ACTION_MEDICAL_REQUESTOR_2:
		case NPC_ACTION_KROTT_REQUESTOR:
		// Darren's ring in San Mona: the match runs on the server like any other fight.
		case NPC_ACTION_DARREN_REQUESTOR:
		case NPC_ACTION_FIGHT_AGAIN_REQUESTOR:
		// Daryl asks the merc who talks to him; "yes" takes them off the team, which either
		// player may do on the map as well.
		case NPC_ACTION_TRIGGER_MARRY_DARYL_PROMPT:
			return true;
		default:
			return false;
	}
}

// What an NPC asks and co-op cannot do yet (vehicles, the helicopter's repairs): the
// server gives the stock "No", and they ask again when somebody talks to them once
// more. The queen's prisoner answers her in the scene (Ja2/DedicatedCoopScenes.h).
bool DeclinedNpcRequestor(UINT16 type) noexcept
{
	switch (type)
	{
		case NPC_ACTION_BUY_VEHICLE_REQUESTOR:
		case NPC_ACTION_WALDO_REPAIR_REQUESTOR:
		case NPC_ACTION_PROMPT_PLAYER_TO_LIE:
			return true;
		default:
			return type == JA25_NPC_ACTION_WALDO_REPAIR_REQUESTOR;
	}
}

const MERCPROFILESTRUCT* AskingNpc() noexcept
{
	const TacticalActor* const npc = GetDialogueDestinationSoldier();
	return npc && npc->identity().profile() != NO_PROFILE ? &gMercProfiles[npc->identity().profile()] : nullptr;
}

// One line in the message history of both players. The reason comes first: a
// long line loses its end.
void TellPlayersDeclined(const CHAR16* question, bool somebodyAsks) noexcept
{
	const MERCPROFILESTRUCT* const npc = somebodyAsks ? AskingNpc() : nullptr;
	if (npc && npc->zNickname[0])
		ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE,
			L"Not possible in co-op yet, so the server said no to %s: \"%s\"", npc->zNickname, question);
	else
		ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE,
			L"Not possible in co-op yet, so the server said no: \"%s\"", question);
}

// Boxes that only tell something: militia who left for want of pay, a promotion,
// a town the creatures ate from. The players get the box on their own screens, and
// its words in the message history for who was away.
void TellPlayersNotice(const CHAR16* text) noexcept
{
	if (!text || !*text) return;
	ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"%s", text);
	TellDedicatedCoopMapBox(text);
}

// The answer that agrees to nothing, for a box this table does not know: what
// stock's own Escape key gives, or the button that lets things go on as ordered.
constexpr INT8 ChoseNothing = 99;
INT8 AnswerUnknownBox(UINT32 flags, const CHAR16* text) noexcept
{
	const CHAR16* const words = text ? text : L"";
	if (flags & (MSG_BOX_FLAG_YESNO | MSG_BOX_FLAG_YESNOCONTRACT | MSG_BOX_FLAG_YESNOLIE | MSG_BOX_FLAG_INPUTBOX |
		MSG_BOX_FLAG_GENERIC_TWO_BUTTONS | MSG_BOX_FLAG_GENERICCONTRACT))
	{
		TellPlayersDeclined(words, false);
		return MSG_BOX_RETURN_NO;
	}
	if (flags & (MSG_BOX_FLAG_FOUR_NUMBERED_BUTTONS | MSG_BOX_FLAG_GENERIC_FOUR_BUTTONS |
		MSG_BOX_FLAG_GENERIC_EIGHT_BUTTONS | MSG_BOX_FLAG_GENERIC_SIXTEEN_BUTTONS))
	{
		ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE,
			L"Not possible in co-op yet, so the server chose nothing: \"%s\"", words);
		return ChoseNothing;
	}
	// A choice from a list keeps its first entry, and stock then says what became of
	// it: the prisoners go to the first prison.
	if (!(flags & (MSG_BOX_FLAG_DROPDOWN_1 | MSG_BOX_FLAG_DROPDOWN_2))) TellPlayersNotice(words);
	return (flags & MSG_BOX_FLAG_OKSKIP) ? MSG_BOX_RETURN_NO : MSG_BOX_RETURN_OK;
}

// An unknown box whose answer only opens it again would hold the campaign up for
// good. True once it came back this often while the campaign's clock stood still.
constexpr unsigned SameBoxLimit = 100;
bool KeepsComingBack(MSGBOX_CALLBACK callback, UINT32 flags) noexcept
{
	static MSGBOX_CALLBACK lastCallback = nullptr;
	static UINT32 lastFlags = 0, lastSecond = 0;
	static unsigned times = 0;
	const UINT32 second = GetWorldTotalSeconds();
	if (callback != lastCallback || flags != lastFlags || second != lastSecond) times = 0;
	lastCallback = callback;
	lastFlags = flags;
	lastSecond = second;
	return ++times > SameBoxLimit;
}

// Leaves stock's box open for the players. False when nobody known asks: stock's
// own callback does nothing then.
bool AskPlayers(const CHAR16* text) noexcept
{
	const TacticalActor* const npc = GetDialogueDestinationSoldier();
	if (!npc || !text || asked.question || lastQuestion == UINT32_MAX) return false;
	CoopSession::CoopConversation value;
	value.sessionEpoch = value.revision = 1; // the runtime's ledger gives the real ones
	value.question = lastQuestion + 1;
	value.npcProfile = npc->identity().profile();
	value.npc = GetJa2TacticalEntityId(*npc);
	// Wide text; replicate UTF-16 code units as the talk record does.
	for (; *text && value.quoteLength < value.quote.size(); ++text)
	{
		const auto unit = static_cast<std::uint32_t>(*text);
		value.quote[value.quoteLength++] = unit > 0xFFFF || (unit >= 0xD800 && unit <= 0xDFFF)
			? std::uint16_t('?') : static_cast<std::uint16_t>(unit);
	}
	if (npc->identity().profile() == NO_PROFILE || !CoopSession::ValidCoopConversation(value)) return false;
	lastQuestion = value.question;
	asked = value;
	pausedForQuestion = false;
	(void)HoldDedicatedCoopNpcQuestionPause();
	return true;
}
}

const CoopSession::CoopConversation* DedicatedCoopNpcQuestion() noexcept
{
	return asked.question ? &asked : nullptr;
}

bool DedicatedCoopNpcQuestionPending() noexcept
{
	return asked.question != 0;
}

bool HoldDedicatedCoopNpcQuestionPause() noexcept
{
	if (!asked.question || GamePaused()) return false;
	PauseGame();
	return pausedForQuestion = true;
}

DedicatedCoopNpcAnswerResult AnswerDedicatedCoopNpcQuestion(std::uint32_t question, bool yes) noexcept
{
	using Result = DedicatedCoopNpcAnswerResult;
	if (!asked.question) return Result::NotPending;
	if (question != asked.question) return Result::StaleQuestion;
	asked = {};
	if (pausedForQuestion) UnPauseGame();
	pausedForQuestion = false;
	if (!gfInMsgBox) return Result::BoxGone;
	gMsgBox.bHandled = yes ? MSG_BOX_RETURN_YES : MSG_BOX_RETURN_NO;
	return Result::Applied;
}

INT8 AnswerDedicatedCoopNativePrompt(MSGBOX_CALLBACK callback, UINT32 flags, const CHAR16* text) noexcept
{
	INT8 answer = 0;
	const char* name = "unknown";
	if (callback == nullptr)
	{
		// Informational: nothing runs on close (SAM landing zone, POW notice,
		// sector lost while a world is loaded).
		name = "informational";
		if (flags & MSG_BOX_FLAG_OK)
		{
			answer = MSG_BOX_RETURN_OK;
			TellPlayersNotice(text);
		}
	}
	else if (callback == &MapScreenDefaultOkBoxCallback)
	{
		// Militia promotions and other map notices: the callback only redraws.
		name = "map notice";
		answer = MSG_BOX_RETURN_OK;
		TellPlayersNotice(text);
	}
	else if (callback == &RetreatBandageCallback)
	{
		// Somebody bleeds on the way: they bandage themselves as soon as the box closes.
		name = "bandage while travelling";
		answer = MSG_BOX_RETURN_OK;
		TellPlayersNotice(text);
	}
	else if (callback == &MineSpottedMessageBoxCallBack)
	{
		// "Place a blue flag?": what the stock automatic-flag option does.
		name = "mine spotted";
		answer = MSG_BOX_RETURN_YES;
	}
	else if (callback == &MercDepartEquipmentBoxCallBack)
	{
		// A merc goes home unasked, over a colleague they can't stand. Their owner is asked
		// (AskDedicatedCoopLeavingGear); only when that is not possible stock's own box comes
		// here, and the gear stays where they are. That is the box's only button there, or
		// the first of two (the other sends it to Drassen or Omerta).
		name = "gear of a leaving merc";
		answer = (flags & (MSG_BOX_FLAG_OK | MSG_BOX_FLAG_OKCONTRACT)) ? MSG_BOX_RETURN_OK : MSG_BOX_RETURN_YES;
	}
	else if (callback == &DialogueMessageBoxCallBack)
	{
		name = "NPC requestor";
		if ((flags & MSG_BOX_FLAG_YESNO) && AskedNpcRequestor(gusDialogueMessageBoxType))
		{
			if (AskPlayers(text))
			{
				std::printf("[dedicated] npc question %u waits for the players: type=%u profile=%u: %.200ls\n",
					unsigned(asked.question), unsigned(gusDialogueMessageBoxType), unsigned(asked.npcProfile), text);
				std::fflush(stdout);
				return 0;
			}
			answer = MSG_BOX_RETURN_NO;
		}
		else if ((flags & (MSG_BOX_FLAG_YESNO | MSG_BOX_FLAG_YESNOLIE)) && DeclinedNpcRequestor(gusDialogueMessageBoxType))
		{
			answer = MSG_BOX_RETURN_NO;
			TellPlayersDeclined(text ? text : L"", true);
		}
	}
	const unsigned npcType = callback == &DialogueMessageBoxCallBack ? static_cast<unsigned>(gusDialogueMessageBoxType) : 0u;
	if (answer == 0 && !KeepsComingBack(callback, flags))
	{
		// Named in the log, so that it can get a proper answer; the installed checks
		// fail on this line.
		std::printf("[dedicated] native dialog requires handling: no co-op answer of its own; flags=%u; npc-type=%u; text=%.200ls\n",
			static_cast<unsigned>(flags), npcType, text ? text : L"<none>");
		answer = AnswerUnknownBox(flags, text);
	}
	if (answer != 0)
	{
		std::printf("[dedicated] native prompt answered %s (%s): %.200ls\n", AnswerName(answer), name,
			text ? text : L"<none>");
		std::fflush(stdout);
		return answer;
	}
	if (!failed)
	{
		failed = true;
		std::snprintf(failure, sizeof(failure), "native prompt (%s, flags=%u, npc-type=%u) keeps coming back: %.300ls",
			name, static_cast<unsigned>(flags), npcType, text ? text : L"<none>");
	}
	return 0;
}

const char* DedicatedCoopNativePromptFailure() noexcept
{
	return failed ? failure : nullptr;
}

bool RefuseDedicatedCoopScreen(UINT32 screen) noexcept
{
	const DedicatedServerOptions& options = GetDedicatedServerOptions();
	if (!options.enabled || options.mode != DedicatedServerMode::Coop) return false;
	switch (screen)
	{
		case SHOPKEEPER_SCREEN:
			ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"Trading is not possible in co-op yet.");
			break;
		case SEX_SCREEN:
			// The scene itself is only a picture, which every player sees on their own
			// screen; its time passes as in stock.
			NoteDedicatedCoopSmile();
			WarpGameTime((5 + Random(20)) * NUM_SEC_IN_MIN, WARPTIME_NO_PROCESSING_OF_EVENTS);
			break;
		case MINIGAME_SCREEN: // a script's picture or game
		case OPTIONS_SCREEN:
		case SAVE_LOAD_SCREEN:
			break;
		default:
			return false;
	}
	std::printf("[dedicated] native screen %u not opened: nobody could leave it here\n", static_cast<unsigned>(screen));
	std::fflush(stdout);
	return true;
}
