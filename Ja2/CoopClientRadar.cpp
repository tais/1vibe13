#include "CoopClientRadar.h"

#include "CoopClientMessages.h"
#include "CoopClientOverheadMap.h"
#include "CoopClientRadarPolicy.h"
#include "CoopClientWorldUse.h"
#include "CoopClientStockPanels.h"
#include "FullEngineCoopClientPresentationInventory.h"
#include "FullEngineCoopClientPresentationRuntime.h"
#include "FullEngineCoopClientRuntime.h"

#include "types.h"
#include "mousesystem.h"
#include "Radar Screen.h"
#include "english.h"
#include "input.h"
#include "vobject.h"

#include <cstdio>
#include <cstring>

namespace
{
CoopClientRadarInput Input;
TacticalMapAssetKey PictureKey;
UINT32 Picture = 0;
bool PictureFailed = false;

// Stock's merc panel has the radar in another place than its team panel.
std::int32_t Left() noexcept { return CoopClientMercPanelShown() ? RADAR_WINDOW_SM_X : RADAR_WINDOW_TM_X; }
std::int32_t Top() noexcept { return CoopClientMercPanelShown() ? RADAR_WINDOW_SM_Y : RADAR_WINDOW_TM_Y; }

// The map screens load a picture of their own, so the handle is compared too.
void LoadPicture(const TacticalMapAssetKey& key)
{
	if (key == PictureKey && (PictureFailed || (Picture != 0 && GetRadarScreenBitmap() == Picture))) return;
	PictureKey = key;
	// Stock puts the name into a buffer of SGPFILENAME_LEN with a folder before it.
	PictureFailed = std::strlen(key.c_str()) >= SGPFILENAME_LEN - 20 || !LoadRadarScreenBitmap(key.c_str());
	Picture = GetRadarScreenBitmap();
	if (PictureFailed)
	{
		std::fprintf(stderr, "[co-op client] no radar picture for %s; the radar shows only people\n", key.c_str());
		std::fflush(stderr);
	}
}

bool UnderPanel(std::int32_t x, std::int32_t y) noexcept
{
	FullEngineCoopClientPresentationInventoryClick panel;
	return ResolveFullEngineCoopClientPresentationInventoryClick(x, y, panel) && panel.consumed;
}

bool CentreOnRadar(const FullEngineCoopClientPresentationView& view, std::int32_t x, std::int32_t y) noexcept
{
	INT16 worldX = 0, worldY = 0;
	return WorldCenterFromRadarPointForStaticPresentation(static_cast<INT16>(x), static_cast<INT16>(y), &worldX, &worldY) &&
		CenterFullEngineCoopClientPresentationCameraAtPoint(view.state.worldGeneration, worldX, worldY);
}

CoopClientRadarEvent EventOf(const InputAtom& event) noexcept
{
	using Event = CoopClientRadarEvent;
	switch (event.usEvent)
	{
		case LEFT_BUTTON_DOWN: return Event::LeftPress;
		case LEFT_BUTTON_UP: return Event::LeftRelease;
		case RIGHT_BUTTON_DOWN: return Event::RightPress;
		case RIGHT_BUTTON_UP: return Event::RightRelease;
		case KEY_UP: return Event::KeyRelease;
		case KEY_DOWN:
		case KEY_REPEAT:
			break;
		default: return Event::OtherMouse;
	}
	// Stock acts on the press of a key alone.
	if (event.usEvent == KEY_REPEAT) return Event::OtherKey;
	if (event.usParam == INSERT) return Event::KeyInsert;
	if (event.usParam == ESC) return Event::KeyEscape;
	if (event.usParam == F12) return Event::KeyF12;
	if ((event.usParam == 'x' || event.usParam == 'X') && (event.usKeyState & ALT_DOWN) != 0) return Event::KeyLeave;
	return Event::OtherKey;
}
}

void RenderCoopClientRadar(const TacticalWorldSnapshot& snapshot) noexcept
{
	try
	{
		// Stock's squad list takes the place of the radar until a squad is chosen.
		if (CoopClientSquadListShown())
		{
			RenderCoopClientSquadList();
			return;
		}
		LoadPicture(snapshot.sector().mapAssetKey);
		(void)RenderRadarScreenForStaticPresentation(static_cast<INT16>(Left()), static_cast<INT16>(Top()),
			CoopClientRadarNight(CoopClientNight(), snapshot.sector().z) ? TRUE : FALSE,
			CoopClientRadarFlash(FullEngineCoopClientMessageClock()) ? TRUE : FALSE);
		// Whom the X-ray device shows, and nobody sees.
		for (const CoopSession::CoopXRayPerson& person : CoopClientXRay())
			DrawRadarPersonForStaticPresentation(person.tile, person.team, person.hostile ? TRUE : FALSE, person.helpless ? TRUE : FALSE);
	}
	catch (...) {}
}

bool CoopClientRadarAt(std::int32_t x, std::int32_t y) noexcept
{
	return !CoopClientSquadListShown() && x >= Left() && x < Left() + RADAR_WINDOW_WIDTH && y >= Top() && y < Top() + RADAR_WINDOW_HEIGHT;
}

bool CoopClientNight() noexcept
{
	// Between two clocks from the server the last one holds.
	static bool night = false;
	CoopSession::CoopCampaignStatus status;
	bool leader = false;
	if (GetFullEngineCoopClientRuntime().campaignStatus(status, leader)) night = CoopClientNightAt(status.worldSeconds);
	return night;
}

void RefreshCoopClientRadar(const FullEngineCoopClientPresentationView& view, bool blocked) noexcept
{
	const std::int32_t x = gusMouseXPos, y = gusMouseYPos;
	if (Input.drag(_LeftButtonDown != FALSE, CoopClientOverheadMapOpen(),
			!blocked && view.snapshot != nullptr && CoopClientRadarAt(x, y) && !UnderPanel(x, y), x, y))
		(void)CentreOnRadar(view, x, y);
}

bool HandleCoopClientRadarInput(const InputAtom& event, const FullEngineCoopClientPresentationView& view,
	bool blocked) noexcept
{
	const bool open = CoopClientOverheadMapOpen();
	if (!open && (blocked || view.snapshot == nullptr)) return false;
	const CoopClientRadarEvent kind = EventOf(event);
	const bool mouse = kind <= CoopClientRadarEvent::OtherMouse;
	const std::int32_t x = mouse ? _EvMouseX(&event) : 0, y = mouse ? _EvMouseY(&event) : 0;
	const bool onRadar = mouse && CoopClientRadarAt(x, y) && (open || !UnderPanel(x, y));
	switch (Input.handle(kind, open, onRadar, (event.usKeyState & CTRL_DOWN) != 0, (event.usKeyState & ALT_DOWN) != 0))
	{
		case CoopClientRadarAct::PassOn: return false;
		case CoopClientRadarAct::Swallow: break;
		case CoopClientRadarAct::CentreOnRadarPoint: (void)CentreOnRadar(view, x, y); break;
		case CoopClientRadarAct::OpenMap: (void)OpenCoopClientOverheadMap(); break;
		case CoopClientRadarAct::CloseMap: CloseCoopClientOverheadMap(); break;
		case CoopClientRadarAct::CentreOnMapPoint:
		{
			std::int32_t worldX = 0, worldY = 0;
			const bool known = CoopClientOverheadMapPoint(worldX, worldY);
			CloseCoopClientOverheadMap();
			if (known)
				(void)CenterFullEngineCoopClientPresentationCameraAtPoint(view.state.worldGeneration, worldX, worldY);
			break;
		}
		case CoopClientRadarAct::ClearLines: ClearCoopClientMessages(false); break;
		case CoopClientRadarAct::ClearLinesAndQueue: ClearCoopClientMessages(true); break;
	}
	return true;
}
