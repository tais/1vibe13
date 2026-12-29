#ifndef COOP_CLIENT_VEHICLES_H
#define COOP_CLIENT_VEHICLES_H

#include "FullEngineCoopClientMapPlot.h"

#include <Multiplayer/CoopVehicles.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

struct InputAtom;

// The team's vehicles and Skyrider on the co-op client's map: the plot for the helicopter
// with stock's box of figures, the questions stock asks about it, and what Skyrider answers
// to the player who plots. Everything is read from the chapter Vehicles of the shared book.

// Stock's words for all this; only the Screen has them.
struct CoopClientVehicleWords
{
	const wchar_t* ok = nullptr;
	const wchar_t* yes = nullptr;
	const wchar_t* no = nullptr;
	// The lines of Skyrider's box: distance, safe, unsafe, cost, ETA, passengers, fuel, refuel site.
	std::array<const wchar_t*, 8> figures{};
	const wchar_t* kickOut = nullptr;         // drop the passengers before he flies home?
	const wchar_t* repairOffer = nullptr;     // Waldo's name, price and hours
	const wchar_t* repairing = nullptr;
	const wchar_t* outOfRange = nullptr;
	const wchar_t* emptyHelp = nullptr;       // nobody has got in yet
	const wchar_t* clickAgain = nullptr;
	const wchar_t* unchanged = nullptr;
	const wchar_t* canceled = nullptr;
	const wchar_t* shortened = nullptr;
	const wchar_t* which = nullptr;           // the helicopter or the landing zone under it?
	const wchar_t* skyrider = nullptr;
	const wchar_t* arrivals = nullptr;
	std::wstring (*money)(std::int32_t) = nullptr;
};

// The vehicles as the server last told, or null: nothing is known. Holds until the next frame.
const CoopSession::CoopVehiclesPage* CoopClientVehicles() noexcept;

// Skyrider began to point at the SAM sites, the hospital or Estoni: stock turns the airspace
// on for it. True once each time.
bool TakeCoopClientAirspaceWish() noexcept;

// Once a frame on every co-op screen: reads what is new, and ends a plot that lost its
// helicopter.
void ServeCoopClientVehicles(const CoopClientVehicleWords& words) noexcept;

// The plot for Skyrider. A click on the map is his while he is plotted for, and with the
// airspace shown a left click on his helicopter starts it.
bool CoopClientHelicopterPlotting() noexcept;
bool CoopClientHelicopterConfirming() noexcept;
// AbortMovementPlottingMode: the way he has stays, and the map says so while it shows.
void CancelCoopClientHelicopterPlot(bool tell = true) noexcept;
bool ClickCoopClientHelicopter(FullEngineCoopClientMapPlot::Sector sector, bool right, bool airspace) noexcept;
// A click on the landing zone's bullseye. True when his helicopter hangs over it too: then
// stock's box asks which of the two was meant.
bool AskCoopClientHelicopterOrLanding(FullEngineCoopClientMapPlot::Sector sector) noexcept;
// It was the landing zone. True once each time.
bool TakeCoopClientLandingWish() noexcept;
// The destination column of somebody who sits in the helicopter.
bool CoopClientHelicopterCarries(TacticalEntityId merc) noexcept;
bool StartCoopClientHelicopterPlot(TacticalEntityId merc) noexcept;
// The right button there (CancelPathsOfAllSelectedCharacters): his way ends, or he says why he
// does not fly. False: this one does not sit in the helicopter.
bool EndCoopClientHelicopterWay(TacticalEntityId merc) noexcept;
// The sector the second click confirms.
FullEngineCoopClientMapPlot::Sector CoopClientHelicopterEnd() noexcept;
// Over the drawn map: his way, the sectors he talks about, and the box of figures.
void RenderCoopClientHelicopter(FullEngineCoopClientMapPlot::Sector mouse, bool airspace, const std::int32_t* balance) noexcept;

// Stock's message box with a question about the helicopter, or why it does not fly. While it
// is up it takes all input.
void RenderCoopClientVehicleBox(bool wholeScreen) noexcept;
bool CoopClientVehicleBoxShown() noexcept;
// Such a question waits for this player, drawn or not: whether the passengers get out before he
// flies home, or Waldo's offer. Nobody's answer is a "No" after a while.
bool CoopClientVehicleAsks() noexcept;
void AnswerCoopClientVehicleBox(const InputAtom& event) noexcept;

// The row in CoopClientBook.cpp: false leaves the usual words to it.
bool TakeCoopClientVehicleAnswer(const CoopSession::CoopBookAnswer& answer);

#endif
