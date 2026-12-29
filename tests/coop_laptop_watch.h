#pragma once

#include "Button System.h"
#include "CoopCampaignSectionData.h"
#include "email.h"
#include "LaptopSave.h"
#include "mousesystem.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

// Test only: what stock's laptop shows to click on, and whether a client's copy of the
// campaign is still the server's.

// What a visit may leave in the copy: which pages were opened and whom this player hired
// last stay on the client; what was read, heard and marked goes to the server as well.
// Everything else in the campaign must be the server's, byte for byte.
template <class Turn>
inline void TurnLaptopVisitFields(Turn&& turn)
{
	LaptopSaveInfoStruct& laptop = LaptopSaveInfo;
	turn(laptop.fVisitedBookmarkAlready); turn(laptop.iCurrentHistoryPage); turn(laptop.iCurrentFinancesPage);
	turn(laptop.iCurrentEmailPage); turn(laptop.sLastHiredMerc); turn(laptop.iBookMarkList); turn(laptop.ubPlayerBeenToMercSiteStatus); turn(laptop.fFirstVisitSinceServerWentDown);
	turn(laptop.fNewMercsAvailableAtMercSite); turn(laptop.fSaidGenericOpeningInMercSite);
	turn(laptop.fSpeckSaidFloMarriedCousinQuote); turn(laptop.fHasAMercDiedAtMercSite);
	turn(laptop.ubHaveBeenToBobbyRaysAtLeastOnceWhileUnderConstruction); turn(laptop.ubSpeckCanSayPlayersLostQuote);
	turn(laptop.uiSpeckQuoteFlags);
}

inline void TurnLaptopVisit(CoopSession::CoopCampaignSection section)
{
	if (section == CoopSession::CoopCampaignSection::Mail)
		for (EmailPtr mail = pEmailList; mail; mail = mail->Next) mail->fRead = mail->fRead ? FALSE : TRUE;
	// The number of a merc's face among those loaded on this computer.
	if (section == CoopSession::CoopCampaignSection::Mercs)
		for (std::size_t slot = 0; slot < GetJa2SoldierRepository().capacity(); ++slot)
			if (TacticalActor& actor = GetJa2SoldierRepository().record(slot); actor.roster().active())
				actor.renderBindings().faceIndex() = ~actor.renderBindings().faceIndex();
	if (section != CoopSession::CoopCampaignSection::Laptop) return;
	TurnLaptopVisitFields([](auto& field) {
		unsigned char bytes[sizeof(field)];
		std::memcpy(bytes, &field, sizeof(field));
		for (unsigned char& byte : bytes) byte = static_cast<unsigned char>(~byte);
		std::memcpy(&field, bytes, sizeof(field));
	});
}

struct LaptopCopyDifference
{
	std::size_t campaign = 0, visit = 0; // Bytes that are not the server's.
	bool none() const { return !campaign && !visit; }
};

inline LaptopCopyDifference CompareLaptopCopy(CoopSession::CoopCampaignSection section, const std::vector<std::uint8_t>& server)
{
	LaptopCopyDifference difference;
	std::vector<std::uint8_t> present, turned;
	if (!CaptureCoopCampaignSection(section, present) || present.size() != server.size())
	{
		difference.campaign = (std::max)(present.size(), server.size()) + 1;
		return difference;
	}
	// Where a visit writes is found by turning those fields over and back.
	TurnLaptopVisit(section);
	const bool captured = CaptureCoopCampaignSection(section, turned) && turned.size() == present.size();
	TurnLaptopVisit(section);
	for (std::size_t i = 0; i < present.size(); ++i)
		if (present[i] != server[i]) ++(captured && turned[i] != present[i] ? difference.visit : difference.campaign);
	return difference;
}

// Something the mouse can press, with a point of it that nothing covers.
struct LaptopSpot
{
	const MOUSE_REGION* region = nullptr;
	const GUI_BUTTON* button = nullptr;
	INT16 x = 0, y = 0;
};

inline const MOUSE_REGION* LaptopRegionAt(INT16 x, INT16 y)
{
	// Topmost first, as the mouse system looks for them.
	for (const MOUSE_REGION* region = get_first_entry_in_MSYS_RegList(); region; region = region->next)
		if ((region->uiFlags & MSYS_REGION_EXISTS) && (region->uiFlags & (MSYS_REGION_ENABLED | MSYS_ALLOW_DISABLED_FASTHELP)) &&
			x >= region->RegionTopLeftX && x <= region->RegionBottomRightX &&
			y >= region->RegionTopLeftY && y <= region->RegionBottomRightY)
			return region;
	return nullptr;
}

inline std::vector<LaptopSpot> LaptopSpots(INT16 width, INT16 height)
{
	std::vector<LaptopSpot> spots;
	for (const MOUSE_REGION* region = get_first_entry_in_MSYS_RegList(); region; region = region->next)
	{
		if (!(region->uiFlags & MSYS_REGION_EXISTS) || !(region->uiFlags & MSYS_REGION_ENABLED) || !region->ButtonCallback) continue;
		const int left = (std::max)(int(region->RegionTopLeftX), 0), top = (std::max)(int(region->RegionTopLeftY), 0),
			right = (std::min)(int(region->RegionBottomRightX), width - 1), bottom = (std::min)(int(region->RegionBottomRightY), height - 1);
		LaptopSpot spot;
		// The middle, then the rest of a net over it.
		static constexpr int Net[] = {4, 2, 6, 1, 7};
		for (const int down : Net)
			for (const int across : Net)
			{
				if (spot.region || left > right || top > bottom) continue;
				const auto x = static_cast<INT16>(left + (right - left) * across / 8);
				const auto y = static_cast<INT16>(top + (bottom - top) * down / 8);
				if (LaptopRegionAt(x, y) == region) spot = {region, nullptr, x, y};
			}
		if (!spot.region) continue;
		for (const GUI_BUTTON* const button : ButtonList)
			if (button && &button->Area == region) spot.button = button;
		spots.push_back(spot);
	}
	return spots;
}
