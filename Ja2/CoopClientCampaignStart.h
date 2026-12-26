#ifndef COOP_CLIENT_CAMPAIGN_START_H
#define COOP_CLIENT_CAMPAIGN_START_H

#include "FullEngineCoopClientMapStart.h"

#include <Multiplayer/CoopBook.h>

struct InputAtom;

// The client's side of the campaign's start (Multiplayer/CoopCampaignStart.h): the
// map before the first landing, and stock's V key.

// The one model the map screen asks (FullEngineCoopClientMapStart.h).
const FullEngineCoopClientMapStart& CoopClientMapStart() noexcept;
// Once a frame. `usable`: the map is up and no other box, menu or order is in the way.
void ServeCoopClientCampaignStart(bool usable) noexcept;
// A time control of the map. False when it works on the clock as always.
bool PressCoopClientMapStart(FullEngineCoopClientMapTime::Control control, bool usable) noexcept;
void CoopClientMapStartLaptopOpened() noexcept;

// Its box, in stock's words where stock has them.
struct CoopClientMapStartTexts
{
	const wchar_t* nobodyHired = nullptr;
	const wchar_t* ok = nullptr;
	const wchar_t* yes = nullptr;
	const wchar_t* no = nullptr;
};
void RenderCoopClientMapStart(const CoopClientMapStartTexts& texts) noexcept;
// The box takes every key and click while it stands, as stock's message box does.
bool HandleCoopClientMapStartInput(const InputAtom& event) noexcept;

// Stock's V key prints the campaign's difficulty and settings in the message list, on
// the map and in a sector. True when the event was that key.
bool HandleCoopClientSettingsKey(const InputAtom& event) noexcept;

// The answer to "I am ready" (CoopClientBook.cpp).
bool TakeCoopClientCampaignStartAnswer(const CoopSession::CoopBookAnswer& answer);

#endif
