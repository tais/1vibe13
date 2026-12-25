#include "CoopClientCampaignStart.h"

#include "CoopClientBook.h"
#include "FullEngineCoopClientMapAssignPanel.h"
#include "FullEngineCoopClientMessageLogPolicy.h"
#include "FullEngineCoopClientRuntime.h"

#include "Font Control.h"
#include "english.h"
#include "input.h"
#include "message.h"

#include <cstdint>
#include <string>
#include <vector>

using CoopSession::CoopBookChapter;

namespace
{
FullEngineCoopClientMapStart Start;
std::uint64_t PageRead = UINT64_MAX;
CoopSession::CoopCampaignStartPage Page;
bool HavePage = false;
std::int32_t Pressed = -1;

void Tell(const wchar_t* text) noexcept
{
	(void)GetFullEngineCoopClientRuntime().addOwnMessage(
		FullEngineCoopClientLocalLine(text, FONT_MCOLOR_LTYELLOW, MSG_INTERFACE));
}

bool SendReady(bool ready)
{
	CoopSession::CoopBookWriter order;
	order.flag(ready);
	return SendCoopClientBookOrder(CoopSession::CoopCampaignStartReadyOrder, order);
}
}

const FullEngineCoopClientMapStart& CoopClientMapStart() noexcept
{
	return Start;
}

void ServeCoopClientCampaignStart(bool usable) noexcept
{
	try
	{
		if (const std::uint64_t changes = CoopClientBookChanges(CoopBookChapter::CampaignStart); changes != PageRead)
		{
			PageRead = changes;
			const auto* const page = CoopClientBookPage(CoopBookChapter::CampaignStart);
			HavePage = page && CoopSession::ReadCoopCampaignStartPage(page->bytes, Page);
		}
	}
	catch (...)
	{
		HavePage = false;
	}
	Start.synchronize(HavePage ? &Page : nullptr, usable && !CoopClientBookOrderPending());
	if (Start.box() == FullEngineCoopClientMapStart::Box::None) Pressed = -1;
	switch (Start.takeLine())
	{
		case FullEngineCoopClientMapStart::Line::Waiting:
			Tell(L"You are ready to land. Waiting for your teammate.");
			break;
		case FullEngineCoopClientMapStart::Line::TakenBack:
			Tell(L"You are not ready to land any more.");
			break;
		case FullEngineCoopClientMapStart::Line::None: break;
	}
}

bool PressCoopClientMapStart(FullEngineCoopClientMapTime::Control control, bool usable) noexcept
{
	if (!Start.takes(control)) return false;
	const auto ready = Start.press(control, usable && !CoopClientBookOrderPending());
	if (ready)
		try { (void)SendReady(*ready); } catch (...) {}
	return true;
}

void CoopClientMapStartLaptopOpened() noexcept
{
	Start.laptopOpened();
}

void RenderCoopClientMapStart(const CoopClientMapStartTexts& texts) noexcept
{
	using Box = FullEngineCoopClientMapStart::Box;
	if (Start.box() == Box::None) return;
	const bool question = Start.box() == Box::TeammateReady;
	FullEngineCoopClientMapAssignMessageView message;
	message.text = question ? L"Your teammate is ready to land. Are you ready too?" : texts.nobodyHired;
	message.ok = question ? texts.yes : texts.ok;
	message.no = question ? texts.no : nullptr;
	message.pressed = Pressed;
	RenderFullEngineCoopClientMapAssignMessage(&message);
}

bool HandleCoopClientMapStartInput(const InputAtom& event) noexcept
{
	using Box = FullEngineCoopClientMapStart::Box;
	if (Start.box() == Box::None || !GetFullEngineCoopClientMapAssignDrawn().message) return false;
	const bool question = Start.box() == Box::TeammateReady;
	const std::uint16_t kind = event.usEvent;
	const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	std::int32_t answer = -1; // 0 YES or OK, 1 NO
	if (kind == KEY_DOWN && (event.usParam == ENTER || (question && event.usParam == 'y'))) answer = 0;
	else if (kind == KEY_DOWN && (event.usParam == ESC || event.usParam == 'n' || (!question && event.usParam == 'o')))
		answer = question ? 1 : 0;
	else if (kind == LEFT_BUTTON_DOWN) Pressed = FullEngineCoopClientMapAssignMessageButtonAt(x, y);
	else if (kind == LEFT_BUTTON_UP)
	{
		const std::int32_t pressed = Pressed;
		Pressed = -1;
		if (pressed >= 0 && pressed == FullEngineCoopClientMapAssignMessageButtonAt(x, y)) answer = pressed;
	}
	if (answer < 0) return true;
	Pressed = -1;
	if (const auto ready = Start.answer(answer == 0))
		try { (void)SendReady(*ready); } catch (...) {}
	return true;
}

bool HandleCoopClientSettingsKey(const InputAtom& event) noexcept
{
	if (event.usEvent != KEY_DOWN || event.usParam != 'v' || (event.usKeyState & (ALT_DOWN | CTRL_DOWN)) != 0) return false;
	try
	{
		std::vector<std::wstring> lines;
		const auto* const page = CoopClientBookPage(CoopBookChapter::CampaignStart, CoopSession::CoopCampaignSettingsPage);
		if (!page || !CoopSession::ReadCoopCampaignSettings(page->bytes, lines))
		{
			Tell(L"The server has not told this campaign's settings yet.");
			return true;
		}
		for (const std::wstring& line : lines) Tell(line.c_str());
	}
	catch (...) {}
	return true;
}

bool TakeCoopClientCampaignStartAnswer(const CoopSession::CoopBookAnswer& answer)
{
	// Everything else is said in the usual words.
	if (answer.outcome != CoopSession::CoopBookOutcome::Refused ||
		answer.detail != CoopSession::CoopCampaignStartNobodyHired) return false;
	Start.nobodyHired(true);
	return true;
}
