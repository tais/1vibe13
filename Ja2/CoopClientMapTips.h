#ifndef COOP_CLIENT_MAP_TIPS_H
#define COOP_CLIENT_MAP_TIPS_H

#include <Multiplayer/CoopCampaignTeam.h>

#include <cstdint>

class FullEngineCoopClientMapTeam;

// Stock's yellow help text on the strategic map: over the team list and its sort buttons
// (mapscreen.cpp, EnableDisableTeamListRegionsAndHelpText), the character panel, and the
// buttons, the clock, the filters and the four levels under the map. CoopClientMapBoxes draws it after
// stock's wait. Call it only while nothing lies over the map that has the mouse.
struct CoopClientMapTipsView
{
	const FullEngineCoopClientMapTeam* list = nullptr;     // null: the list does not show
	const CoopSession::CoopCampaignTeam* team = nullptr;
	bool panel = false;                                    // the panel under the map shows
	bool paused = false;                                   // the player's own pause stands
	std::int32_t mouseX = -1, mouseY = -1;
};
void WantCoopClientMapTip(const CoopClientMapTipsView& view) noexcept;

#endif
