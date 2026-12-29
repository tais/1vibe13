#include "CoopClientMapTips.h"

#include "CoopClientMapBoxes.h"
#include "CoopClientMapCharacter.h"
#include "CoopClientMapLevels.h"
#include "FullEngineCoopClientMapContract.h"
#include "FullEngineCoopClientMapPanel.h"
#include "FullEngineCoopClientMapTeam.h"
#include "FullEngineCoopClientMapTeamPanel.h"
#include "Map Screen Interface Border.h"

#include <TextCatalog.h>

#include <string>

// Stock's help texts of the map.
extern STR16 pMapScreenMouseRegionHelpText[];
extern STR16 pMapScreenBorderButtonHelpText[];
extern STR16 pMapScreenBottomFastHelp[];
extern STR16 pRemoveMercStrings[];
extern STR16 wMapScreenSortButtonHelpText[];
extern STR16 zMarksMapScreenText[];

namespace
{
using List = FullEngineCoopClientMapTeam;
using Part = FullEngineCoopClientMapTeamPart;
using Hit = FullEngineCoopClientMapPanelHit;

// Stock turns the help off with a column that does nothing for this merc.
const wchar_t* ColumnTip(Part part, const List::Member& member) noexcept
{
	const bool gone = member.life == 0 || member.assignment == List::Pow;
	switch (part)
	{
		case Part::Name: return pMapScreenMouseRegionHelpText[0];
		case Part::Location: return pMapScreenMouseRegionHelpText[4];
		case Part::Assignment: return member.vehicleActor ? nullptr : gone ? pRemoveMercStrings[0] : pMapScreenMouseRegionHelpText[1];
		case Part::Destination: return gone ? nullptr : pMapScreenMouseRegionHelpText[2];
		case Part::Sleep: return member.sleepChangeable ? pMapScreenMouseRegionHelpText[5] : nullptr;
		case Part::Departure:
			return FullEngineCoopClientMapContract::Available(member) ? pMapScreenMouseRegionHelpText[3] : nullptr;
		default: return nullptr;
	}
}

const wchar_t* PanelTip(Hit hit, bool paused) noexcept
{
	switch (hit)
	{
		case Hit::Laptop: return pMapScreenBottomFastHelp[0];
		case Hit::Tactical: return pMapScreenBottomFastHelp[1];
		case Hit::Options: return pMapScreenBottomFastHelp[2];
		case Hit::Faster: return pMapScreenBottomFastHelp[3];
		case Hit::Slower: return pMapScreenBottomFastHelp[4];
		case Hit::MessageUp: return pMapScreenBottomFastHelp[5];
		case Hit::MessageDown: return pMapScreenBottomFastHelp[6];
		case Hit::Speed: return pMapScreenBottomFastHelp[7];
		case Hit::Clock: return i18n::GetCompiledTextPack().text(i18n::TextTableKey::PausedGame, paused ? 1 : 2).data();
		case Hit::Towns: return pMapScreenBorderButtonHelpText[MAP_BORDER_TOWN_BTN];
		case Hit::Mines: return pMapScreenBorderButtonHelpText[MAP_BORDER_MINE_BTN];
		case Hit::Teams: return pMapScreenBorderButtonHelpText[MAP_BORDER_TEAMS_BTN];
		case Hit::Militia: return pMapScreenBorderButtonHelpText[MAP_BORDER_MILITIA_BTN];
		case Hit::Airspace: return pMapScreenBorderButtonHelpText[MAP_BORDER_AIRSPACE_BTN];
		case Hit::Items: return pMapScreenBorderButtonHelpText[MAP_BORDER_ITEM_BTN];
		case Hit::Disease: return pMapScreenBorderButtonHelpText[MAP_BORDER_DISEASE_BTN];
		case Hit::Weather: return pMapScreenBorderButtonHelpText[MAP_BORDER_WEATHER_BTN];
		case Hit::Intel: return pMapScreenBorderButtonHelpText[MAP_BORDER_INTEL_BTN];
		default: return nullptr;
	}
}
}

void WantCoopClientMapTip(const CoopClientMapTipsView& view) noexcept
{
	try
	{
		std::int32_t left = 0, top = 0;
		if (const wchar_t* const text = CoopClientMapCharacterTip(view.mouseX, view.mouseY, left, top))
		{
			WantCoopClientHelp(text, left, top);
			return;
		}
		if (view.list && view.team)
		{
			const FullEngineCoopClientMapTeamHit hit = FullEngineCoopClientMapTeamAt(view.mouseX, view.mouseY);
			FullEngineCoopClientMapTeamRect place;
			if (hit.part == Part::Sort)
			{
				if (FullEngineCoopClientMapTeamSortButton(hit.button, place))
					WantCoopClientHelp(wMapScreenSortButtonHelpText[hit.button], place.x, place.y);
				return;
			}
			if (hit.part != Part::None && hit.part != Part::List)
			{
				const List::Member* const member = view.list->member(*view.team, view.list->first() + hit.row);
				const wchar_t* const text = member ? ColumnTip(hit.part, *member) : nullptr;
				if (text && FullEngineCoopClientMapTeamCell(hit.part, hit.row, place)) WantCoopClientHelp(text, place.x, place.y);
				return;
			}
		}
		if (!view.panel) return;
		// CreateMouseRegionsForLevelMarkers.
		const std::int32_t level = CoopClientMapLevelAt(view.mouseX, view.mouseY);
		if (CoopClientMapLevelPlace(level, left, top))
		{
			WantCoopClientHelp((std::wstring(zMarksMapScreenText[0]) + L" " + std::to_wstring(level + 1)).c_str(), left, top);
			return;
		}
		const Hit hit = FullEngineCoopClientMapPanelAt(view.mouseX, view.mouseY);
		FullEngineCoopClientMapPanelRect place;
		const wchar_t* const text = PanelTip(hit, view.paused);
		if (text && FullEngineCoopClientMapPanelRegion(hit, place)) WantCoopClientHelp(text, place.x, place.y);
	}
	catch (...) {}
}
