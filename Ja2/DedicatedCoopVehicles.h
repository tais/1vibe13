#ifndef DEDICATED_COOP_VEHICLES_H
#define DEDICATED_COOP_VEHICLES_H

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopVehicles.h>

#include "DedicatedCoopVehicleHooks.h"

#include <cstdint>
#include <vector>

// The server's side of the chapter Vehicles (Multiplayer/CoopVehicles.h).

// What stands in stock's vehicle list now. A vehicle the team may not use yet is left out:
// nobody may learn from the page where one waits.
bool CaptureDedicatedCoopVehicles(CoopSession::CoopVehiclesPage& output);
void WriteDedicatedCoopVehicles(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);

// Stock's vehicle box on the map (VehicleMenuBtnCallback) for one merc.
CoopSession::CoopVehicleRefusal BoardDedicatedCoopVehicle(TacticalEntityId merc, std::uint8_t vehicle) noexcept;
// Stock's plotted route for Skyrider, confirmed (CheckIfClickOnLastSectorInPath): the whole
// way from the sector he is in. That sector alone takes his route back.
CoopSession::CoopVehicleRefusal FlyDedicatedCoopHelicopter(const std::vector<CoopSession::CoopVehicleSector>& way,
	bool& stale) noexcept;
// Why he takes no orders now, in the order stock explains it.
CoopSession::CoopHelicopterGrounded DedicatedCoopHelicopterGrounded() noexcept;

CoopSession::CoopBookAnswer RunDedicatedCoopVehicleBoarding(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer RunDedicatedCoopHelicopterFlight(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer RunDedicatedCoopVehicleAnswer(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);

// The question the players still have to answer. It never holds the campaign up: after
// five minutes of game time, when it no longer means anything, or when the server saves
// and stops, stock's "No" is given for them.
const CoopSession::CoopVehicleQuestion& DedicatedCoopVehicleQuestion() noexcept;
bool AnswerDedicatedCoopVehicleQuestion(std::uint32_t question, bool yes) noexcept;
void DeclineDedicatedCoopVehicleQuestion(const char* reason) noexcept;
// Once a frame.
void ServeDedicatedCoopVehicles() noexcept;

// The lines of the last seconds, oldest first.
std::vector<CoopSession::CoopVehicleSaying> DedicatedCoopVehicleSayings();

#endif
