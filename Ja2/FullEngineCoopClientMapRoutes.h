#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_ROUTES_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_ROUTES_H

#include "FullEngineCoopClientMapPlot.h"
#include "FullEngineCoopClientMapTeam.h"
#include "FullEngineCoopClientMilitiaBox.h"
#include "FullEngineCoopClientMoveBox.h"

#include <Multiplayer/CoopRoutes.h>

#include <cstddef>
#include <cstdint>
#include <vector>

struct InputAtom;

// Stock's move box and militia box on the co-op client's map, the route orders and what
// the server says to them, on the shared book's chapter Routes. The Screen keeps the plot
// (FullEngineCoopClientMapPlot) and asks here who goes; everything else is in here.

// What the map shows now. The records but the groups stay where they are.
struct FullEngineCoopClientMapRoutesFrame
{
	bool shown = false;      // the strategic map is up
	bool usable = false;     // and nothing stands over it that takes the clicks
	bool militia = false;    // the Militia filter is on
	const CoopSession::CoopCampaignGroups* groups = nullptr;          // null: not known
	const CoopSession::CoopCampaignTeam* team = nullptr;              // null: not known
	const FullEngineCoopClientMapTeam* list = nullptr;                // stock's order of the team
	const FullEngineCoopClientMapTeam::Names* names = nullptr;
	// Stock's words on its message boxes, and the country's name.
	const wchar_t* ok = nullptr;
	const wchar_t* yes = nullptr;
	const wchar_t* no = nullptr;
	const wchar_t* country = nullptr;
};
void SynchronizeFullEngineCoopClientMapRoutes(const FullEngineCoopClientMapRoutesFrame& frame) noexcept;
void RenderFullEngineCoopClientMapRoutes() noexcept;

// The squads' ways as the server last said; null: not known.
const CoopSession::CoopRoutesOnMap* FullEngineCoopClientRoutesOnMap() noexcept;

// A click on the sector that is selected already. True when a box opened, also one that
// says why not; the click then does nothing else.
bool OpenFullEngineCoopClientMoveBox(FullEngineCoopClientMapPlot::Sector sector, std::int32_t mouseX, std::int32_t mouseY) noexcept;
bool OpenFullEngineCoopClientMilitiaBox(FullEngineCoopClientMapPlot::Sector sector) noexcept;
// Whether a merc's squad may be sent: false, and a box says why not in stock's words.
// A squad that turns back needs only somebody who may order it.
bool FullEngineCoopClientMayTravel(StrategicGroupId squad, bool turnsBack = false) noexcept;

// A box is up, or mercs are parting: no route starts and time stands still, as in stock.
bool FullEngineCoopClientMapRoutesBusy() noexcept;
// The server still has an order of this player: a click that sends one must wait.
bool FullEngineCoopClientMapRoutesWaiting() noexcept;
// True when the event was for one of the boxes.
bool HandleFullEngineCoopClientMapRoutesInput(const InputAtom& event) noexcept;

// "Plot Travel Route": who goes, once they are squads of their own. The leader's first.
struct FullEngineCoopClientMapRoutesStart
{
	std::vector<StrategicGroupId> groups;
	TacticalEntityId leader{};
};
bool TakeFullEngineCoopClientMapRoutesStart(FullEngineCoopClientMapRoutesStart& start) noexcept;
// The plotted route, or the end of one (Answer::Send, Answer::Cleared), for `groups`.
bool SendFullEngineCoopClientMapRoute(const FullEngineCoopClientMapPlot::Click& click,
	const std::vector<StrategicGroupId>& groups) noexcept;

// The answers to this chapter's orders (CoopClientBook.cpp).
bool TakeFullEngineCoopClientMapRoutesAnswer(const CoopSession::CoopBookAnswer& answer);

// What stands on the map now, for the test client.
struct FullEngineCoopClientMapRoutesDrawn
{
	struct Line { std::int32_t x = 0, y = 0; FullEngineCoopClientMoveBox::LineKind kind{}; std::size_t index = 0; bool marked = false; };
	bool move = false, militia = false;
	std::vector<Line> lines;               // the middle of every line of the move box
	const wchar_t* message = nullptr;      // the text of the box over them
	std::size_t buttons = 0;
	std::int32_t buttonX[2]{}, buttonY[2]{}; // the middle of its buttons
};
FullEngineCoopClientMapRoutesDrawn GetFullEngineCoopClientMapRoutesDrawn();
const FullEngineCoopClientMoveBox& GetFullEngineCoopClientMoveBox() noexcept;
const FullEngineCoopClientMilitiaBox& GetFullEngineCoopClientMilitiaBox() noexcept;

#endif
