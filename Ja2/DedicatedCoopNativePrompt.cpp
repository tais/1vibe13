#include "DedicatedCoopNativePrompt.h"

#include "interface Dialogue.h"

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

// NPC requestors the player can bring up again by talking to the NPC once
// more: declining is the stock "No" and loses nothing for good. One-shot
// story choices (lie, Krott, marrying Daryl) have no default here; they wait
// for the conversation's own yes/no in a later slice.
bool RepeatableNpcRequestor(UINT16 type) noexcept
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
			return true;
		default:
			return type == JA25_NPC_ACTION_WALDO_REPAIR_REQUESTOR;
	}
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
		if ((flags & MSG_BOX_FLAG_YESNO) && RepeatableNpcRequestor(gusDialogueMessageBoxType))
			answer = MSG_BOX_RETURN_NO;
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
