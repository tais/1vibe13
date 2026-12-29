#ifndef COOP_CLIENT_VEHICLE_SEATS_H
#define COOP_CLIENT_VEHICLE_SEATS_H

#include "FullEngineCoopClientController.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>
#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>

#include <cstddef>
#include <cstdint>

struct FullEngineCoopClientHoverLabel;
struct InputAtom;

// The vehicles of the loaded sector in the co-op client's tactical view: riders are
// inside and not on the road, stock's wheel over a vehicle, its menu of seats, and who
// drives. Who sits where comes from the chapter Vehicles of the shared book; every deed is
// an order the server decides (UseVehicleTacticalIntent).

// Once a frame, before the world is drawn. Riders are neither drawn nor under the mouse,
// and stock's panels find their wheel and their way out on them. Null: no sector is shown.
void SeatCoopClientRiders(const TacticalWorldSnapshot* snapshot) noexcept;
// A rider under the mouse stands for the vehicle.
void NameCoopClientVehicle(const TacticalWorldSnapshot& snapshot, FullEngineCoopClientHoverLabel& hover) noexcept;

enum class CoopClientRide : std::uint8_t { OnFoot, Passenger, Driver };
CoopClientRide CoopClientRideOf(TacticalEntityId merc) noexcept;
// Whether a vehicle finds a way out on that side of the sector (GetSectorMvtTimeForGroup).
bool CoopClientVehicleMayCross(std::uint8_t transportation, std::uint8_t sector, std::uint8_t direction) noexcept;

// A click with `merc` selected. False: it was about no vehicle. `request` is what to
// send, if anything.
bool ClickCoopClientVehicle(const TacticalWorldSnapshot& snapshot, TacticalEntityId merc, TacticalEntityId hovered,
	bool right, std::int32_t x, std::int32_t y, FullEngineCoopClientIntentRequest& request) noexcept;
// Whoever sits in the vehicle under the mouse, the driver first; none when `at` is past the last.
TacticalEntityId CoopClientRiderAt(TacticalEntityId hovered, std::size_t at) noexcept;
// Stock's cursor (CURSORS) for `merc` over what is under the mouse, or 0: the usual one.
std::uint32_t CoopClientVehicleCursor(TacticalEntityId merc, TacticalEntityId hovered, bool turnBased) noexcept;

// The click on the exit in the rider's second hand in the team panel.
FullEngineCoopClientIntentRequest LeaveCoopClientVehicle(TacticalEntityId merc) noexcept;

// Stock's menu of seats (VehicleMenu.cpp). While it is up it takes the mouse.
bool CoopClientSeatMenuOpen() noexcept;
void CloseCoopClientSeatMenu() noexcept;
void RenderCoopClientSeatMenu(TacticalEntityId selected, const wchar_t* cancel) noexcept;
// True when the menu took the event; `request` is the chosen seat.
bool HandleCoopClientSeatMenu(const InputAtom& event, FullEngineCoopClientIntentRequest& request) noexcept;

#endif
