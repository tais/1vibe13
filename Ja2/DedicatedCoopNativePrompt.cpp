#include "DedicatedCoopNativePrompt.h"

#include "Font Control.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "TacticalActor.h"
#include "interface Dialogue.h"
#include "message.h"

#include <cstdio>

// Stock callbacks the table recognises (all have external linkage).
void MapScreenDefaultOkBoxCallback(UINT8 bExitValue);
void MineSpottedMessageBoxCallBack(UINT8 ubExitValue);
void DialogueMessageBoxCallBack(UINT8 ubExitValue);
void MercDepartEquipmentBoxCallBack(UINT8 bExitValue);
extern UINT16 gusDialogueMessageBoxType;

namespace
{
char failure[768] = "";
bool failed = false;

const char* AnswerName(INT8 answer) noexcept
{
	switch (answer)
	{
		case MSG_BOX_RETURN_OK: return "OK";
		case MSG_BOX_RETURN_YES: return "YES";
		case MSG_BOX_RETURN_NO: return "NO";
		default: return "none";
	}
}

// What an NPC asks and co-op has no yes/no for yet: the server gives the stock
// "No". Most ask again when somebody talks to them once more; Daryl does not ask
// the same woman twice, but a "yes" would take her away from her player. The lie
// to the queen has no answer here: that box still stops the run.
bool DeclinedNpcRequestor(UINT16 type) noexcept
{
	switch (type)
	{
		case NPC_ACTION_ASK_ABOUT_ESCORTING_EPC:
		case NPC_ACTION_ASK_ABOUT_PAYING_RPC:
		case NPC_ACTION_ASK_ABOUT_PAYING_RPC_WITH_DAILY_SALARY:
		case NPC_ACTION_REDUCE_CONRAD_SALARY_CONDITIONS:
		case NPC_ACTION_DARREN_REQUESTOR:
		case NPC_ACTION_FIGHT_AGAIN_REQUESTOR:
		case NPC_ACTION_BUY_LEATHER_KEVLAR_VEST:
		case NPC_ACTION_MEDICAL_REQUESTOR:
		case NPC_ACTION_MEDICAL_REQUESTOR_2:
		case NPC_ACTION_BUY_VEHICLE_REQUESTOR:
		case NPC_ACTION_WALDO_REPAIR_REQUESTOR:
		case NPC_ACTION_TRIGGER_MARRY_DARYL_PROMPT:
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
void TellPlayersDeclined(const CHAR16* question) noexcept
{
	const MERCPROFILESTRUCT* const npc = AskingNpc();
	if (npc && npc->zNickname[0])
		ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE,
			L"Not possible in co-op yet, so the server said no to %s: \"%s\"", npc->zNickname, question);
	else
		ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE,
			L"Not possible in co-op yet, so the server said no: \"%s\"", question);
}

void TellPlayersKrottIsSpared() noexcept
{
	const MERCPROFILESTRUCT* const npc = AskingNpc();
	ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE,
		L"The server said yes for you: %s is spared, and he promised you a special weapon.",
		npc && npc->zName[0] ? npc->zName : L"Sergeant Krott");
}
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
		if (flags & MSG_BOX_FLAG_OK) answer = MSG_BOX_RETURN_OK;
	}
	else if (callback == &MapScreenDefaultOkBoxCallback)
	{
		// Militia promotions and other map notices: the callback only redraws.
		name = "map notice";
		answer = MSG_BOX_RETURN_OK;
	}
	else if (callback == &MineSpottedMessageBoxCallBack)
	{
		// "Place a blue flag?": what the stock automatic-flag option does.
		name = "mine spotted";
		answer = MSG_BOX_RETURN_YES;
	}
	else if (callback == &MercDepartEquipmentBoxCallBack)
	{
		// A merc goes home unasked, over a colleague they can't stand: the gear stays
		// where they are, as when the players dismiss someone. That is the box's only
		// button there, or the first of two (the other sends it to Drassen or Omerta).
		name = "gear of a leaving merc";
		answer = (flags & (MSG_BOX_FLAG_OK | MSG_BOX_FLAG_OKCONTRACT)) ? MSG_BOX_RETURN_OK : MSG_BOX_RETURN_YES;
	}
	else if (callback == &DialogueMessageBoxCallBack)
	{
		name = "NPC requestor";
		if ((flags & MSG_BOX_FLAG_YESNO) && gusDialogueMessageBoxType == NPC_ACTION_KROTT_REQUESTOR)
		{
			// "Spare Krott?" comes once. Yes costs nothing and he hands over his rocket
			// rifle; after a "no" he takes it himself and turns on the mercs.
			answer = MSG_BOX_RETURN_YES;
			TellPlayersKrottIsSpared();
		}
		else if ((flags & MSG_BOX_FLAG_YESNO) && DeclinedNpcRequestor(gusDialogueMessageBoxType))
		{
			answer = MSG_BOX_RETURN_NO;
			TellPlayersDeclined(text ? text : L"");
		}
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
		std::snprintf(failure, sizeof(failure), "native prompt (%s, flags=%u, npc-type=%u) has no co-op answer: %.300ls",
			name, static_cast<unsigned>(flags),
			callback == &DialogueMessageBoxCallBack ? static_cast<unsigned>(gusDialogueMessageBoxType) : 0u,
			text ? text : L"<none>");
	}
	return 0;
}

const char* DedicatedCoopNativePromptFailure() noexcept
{
	return failed ? failure : nullptr;
}
