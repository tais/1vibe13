#include "CoopClientVehicleSeats.h"

#include "CoopClientVehicles.h"
#include "FullEngineCoopClientHoverPolicy.h"
#include "FullEngineCoopClientMapBoxes.h"
#include "TacticalEntityHost.h"

#include "Animation Data.h"
#include "Cursors.h"
#include "GameSettings.h"
#include "Overhead Types.h"
#include "Strategic Movement.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "Vehicles.h"
#include "english.h"
#include "input.h"
#include "local.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

using namespace CoopSession;

static_assert(HUMVEE == FullEngineCoopClientFirstVehicleBody && TOTALBODYTYPES == TacticalActorBodyTypeCount,
	"the mouse no longer finds stock's vehicles");

namespace
{
std::vector<TacticalEntityId> Inside;

struct SeatMenu
{
	bool open = false;
	TacticalEntityId merc, body;
	std::int32_t x = 0, y = 0;
	bool combat = false;
	std::uint64_t shaded = 0;
	std::vector<std::wstring> lines;
	FullEngineCoopClientMapPopup box;
};
SeatMenu Menu;

const CoopVehicle* VehicleOfBody(TacticalEntityId body) noexcept
{
	const CoopVehiclesPage* const page = CoopClientVehicles();
	if (!page || !body.valid()) return nullptr;
	const auto found = std::find_if(page->vehicles.begin(), page->vehicles.end(),
		[body](const CoopVehicle& one) { return one.body == body; });
	return found == page->vehicles.end() ? nullptr : &*found;
}

const CoopVehicle* VehicleOfRider(TacticalEntityId merc) noexcept
{
	const CoopVehiclesPage* const page = CoopClientVehicles();
	if (!page || !merc.valid()) return nullptr;
	const auto found = std::find_if(page->vehicles.begin(), page->vehicles.end(), [merc](const CoopVehicle& one) {
		return one.body.valid() && one.seatOf(merc) != CoopVehicle::NoSeat; });
	return found == page->vehicles.end() ? nullptr : &*found;
}

// The news of an empty seat may come after the merc's first steps beside the vehicle.
bool AtVehicle(const TacticalWorldSnapshot& snapshot, std::int32_t rider, std::int32_t body) noexcept
{
	const TacticalWorldDimensions size = snapshot.dimensions();
	return size.contains(rider) && size.contains(body) &&
		std::abs(rider % size.columns - body % size.columns) <= 1 && std::abs(rider / size.columns - body / size.columns) <= 1;
}

FullEngineCoopClientIntentRequest Order(TacticalEntityId merc, TacticalEntityId body, VehicleUse use, std::uint8_t seat) noexcept
{
	FullEngineCoopClientIntentRequest request;
	request.actor = merc;
	request.payload = UseVehicleTacticalIntent{body, use, seat};
	request.valid = merc.valid() && body.valid();
	return request;
}

// The seats as stock's VehicleSelection::Setup greys them: taken ones for whoever gets in,
// the merc's own, and in combat every seat of another compartment.
std::uint64_t ShadedSeats(const CoopVehicle& vehicle, TacticalEntityId merc, bool combat) noexcept
{
	std::uint64_t shaded = 0;
	const std::uint8_t own = vehicle.seatOf(merc);
	const auto& seats = gNewVehicle[vehicle.type].VehicleSeats;
	for (std::uint8_t seat = 0; seat < vehicle.seats; ++seat)
	{
		const bool taken = vehicle.riders[seat].valid();
		if ((own == CoopVehicle::NoSeat ? taken : seat == own) ||
			(combat && own != CoopVehicle::NoSeat && seats[seat].ubCompartment != seats[own].ubCompartment))
			shaded |= std::uint64_t{1} << seat;
	}
	return shaded;
}
}

void SeatCoopClientRiders(const TacticalWorldSnapshot* snapshot) noexcept
{
	try
	{
		std::vector<TacticalEntityId> now;
		const CoopVehiclesPage* const page = snapshot ? CoopClientVehicles() : nullptr;
		if (page)
			for (const CoopVehicle& one : page->vehicles)
			{
				const TacticalActorSnapshot* const body = one.body.valid() ? snapshot->find(one.body) : nullptr;
				TacticalActor* const vehicle = body ? ResolveJa2TacticalEntity(one.body) : nullptr;
				if (!vehicle) continue;
				vehicle->status().set(SOLDIER_VEHICLE);
				vehicle->vehicleState().tacticalVehicleId() = static_cast<INT8>(one.id);
				for (std::uint8_t seat = 0; seat < one.seats; ++seat)
				{
					const TacticalActorSnapshot* const rider = one.riders[seat].valid() ? snapshot->find(one.riders[seat]) : nullptr;
					TacticalActor* const inside = rider && AtVehicle(*snapshot, rider->grid, body->grid)
						? ResolveJa2TacticalEntity(rider->id) : nullptr;
					if (!inside) continue;
					const bool drives = seat == one.driver;
					inside->status().clear(drives ? SOLDIER_PASSENGER : SOLDIER_DRIVER);
					inside->status().set(drives ? SOLDIER_DRIVER : SOLDIER_PASSENGER);
					inside->deployment().vehicleId() = one.id;
					inside->awareness().setVisibilityAndRendered(-1);
					now.push_back(rider->id);
				}
			}
		// Whoever got out stands on the road again.
		if (snapshot)
			for (const TacticalEntityId& before : Inside)
				if (std::find(now.begin(), now.end(), before) == now.end())
					if (TacticalActor* const out = ResolveJa2TacticalEntity(before))
					{
						out->status().clear(SOLDIER_DRIVER | SOLDIER_PASSENGER);
						out->deployment().vehicleId() = -1;
						out->awareness().setVisibilityAndRendered(TRUE);
					}
		Inside.swap(now);
	}
	catch (...) {}
	if (!snapshot) CloseCoopClientSeatMenu();
}

void NameCoopClientVehicle(const TacticalWorldSnapshot& snapshot, FullEngineCoopClientHoverLabel& hover) noexcept
{
	if (std::find(Inside.begin(), Inside.end(), hover.actor) == Inside.end()) return;
	const CoopVehicle* const one = VehicleOfRider(hover.actor);
	const TacticalActorSnapshot* const body = one ? snapshot.find(one->body) : nullptr;
	if (!body) return;
	hover.actor = body->id;
	hover.hostile = body->hostileToPlayerTeam;
	hover.life = body->life;
	hover.maximumLife = body->maximumLife;
	hover.name = body->presentation.displayNameUtf16;
	hover.nameLength = static_cast<std::size_t>(std::find(hover.name.begin(), hover.name.end(), std::uint16_t(0)) - hover.name.begin());
}

CoopClientRide CoopClientRideOf(TacticalEntityId merc) noexcept
{
	const CoopVehicle* const one = VehicleOfRider(merc);
	if (!one || std::find(Inside.begin(), Inside.end(), merc) == Inside.end()) return CoopClientRide::OnFoot;
	return one->seatOf(merc) == one->driver ? CoopClientRide::Driver : CoopClientRide::Passenger;
}

bool CoopClientVehicleMayCross(std::uint8_t transportation, std::uint8_t sector, std::uint8_t direction) noexcept
{
	GROUP vehicle{};
	vehicle.usGroupTeam = OUR_TEAM;
	vehicle.ubTransportationMask = transportation;
	return GetSectorMvtTimeForGroupWithoutUiCache(sector, direction, &vehicle) >= 0;
}

TacticalEntityId CoopClientRiderAt(TacticalEntityId hovered, std::size_t at) noexcept
{
	const CoopVehicle* const one = VehicleOfBody(hovered);
	if (!one) return {};
	// The driver first, then by seat.
	if (one->driver < one->seats && at-- == 0) return one->riders[one->driver];
	for (std::uint8_t seat = 0; seat < one->seats; ++seat)
		if (seat != one->driver && one->riders[seat].valid() && at-- == 0) return one->riders[seat];
	return {};
}

bool ClickCoopClientVehicle(const TacticalWorldSnapshot& snapshot, TacticalEntityId merc, TacticalEntityId hovered,
	bool right, std::int32_t x, std::int32_t y, FullEngineCoopClientIntentRequest& request) noexcept
{
	const CoopVehicle* const one = VehicleOfBody(hovered);
	if (!one || !merc.valid() || one->destroyed || !one->usable) return false;
	const bool rides = CoopClientRideOf(merc) != CoopClientRide::OnFoot;
	// Stock's riders have business with their own vehicle only, and only its menu.
	if (rides && (one->seatOf(merc) == CoopVehicle::NoSeat || !right)) return true;
	if (right)
	{
		CloseCoopClientSeatMenu();
		if (!FullEngineCoopClientMapBoxesReady()) return true;
		Menu.open = true;
		Menu.merc = merc;
		Menu.body = hovered;
		Menu.combat = snapshot.turn().inCombat;
		// Beside the click, and stock's 200 by 130 on the screen.
		Menu.x = (std::max)(0, (std::min)(x + 30, static_cast<std::int32_t>(SCREEN_WIDTH) - 200));
		Menu.y = y + 130 > static_cast<std::int32_t>(SCREEN_HEIGHT) ? static_cast<std::int32_t>(SCREEN_HEIGHT) - 190 : (std::max)(0, y);
		return true;
	}
	request = Order(merc, hovered, VehicleUse::Enter, 0);
	return true;
}

std::uint32_t CoopClientVehicleCursor(TacticalEntityId merc, TacticalEntityId hovered, bool turnBased) noexcept
{
	const CoopVehicle* const one = VehicleOfBody(hovered);
	const CoopClientRide ride = CoopClientRideOf(merc);
	if (ride != CoopClientRide::OnFoot)
	{
		if (one && one->seatOf(merc) != CoopVehicle::NoSeat) return CURSOR_ENTERV;
		if (ride == CoopClientRide::Passenger) return CURSOR_INVALID_ACTION;
		if (!gGameExternalOptions.fAllowDrivingVehiclesInTactical) return CURSOR_X;
		return turnBased ? CURSOR_DRIVEV : 0;
	}
	if (!one || one->destroyed) return 0;
	return one->usable ? CURSOR_ENTERV : CURSOR_X;
}

FullEngineCoopClientIntentRequest LeaveCoopClientVehicle(TacticalEntityId merc) noexcept
{
	const CoopVehicle* const one = VehicleOfRider(merc);
	return one ? Order(merc, one->body, VehicleUse::Leave, 0) : FullEngineCoopClientIntentRequest{};
}

bool CoopClientSeatMenuOpen() noexcept { return Menu.open; }

void CloseCoopClientSeatMenu() noexcept
{
	Menu.open = false;
	Menu.lines.clear();
	Menu.box.render(nullptr);
}

void RenderCoopClientSeatMenu(TacticalEntityId selected, const wchar_t* cancel) noexcept
{
	if (!Menu.open) return;
	try
	{
		const CoopVehicle* const one = VehicleOfBody(Menu.body);
		// Another merc, a ride in another vehicle, or a vehicle that is gone ends the menu.
		if (!one || one->destroyed || !(selected == Menu.merc) || !cancel ||
			(CoopClientRideOf(Menu.merc) != CoopClientRide::OnFoot && one->seatOf(Menu.merc) == CoopVehicle::NoSeat))
		{
			CloseCoopClientSeatMenu();
			return;
		}
		Menu.lines.clear();
		std::vector<const wchar_t*> lines;
		std::uint64_t taken = 0;
		const auto& seats = gNewVehicle[one->type].VehicleSeats;
		for (std::uint8_t seat = 0; seat < one->seats; ++seat)
		{
			const wchar_t* const name = seats[seat].zSeatName;
			Menu.lines.emplace_back(name, std::find(name, name + std::size(seats[seat].zSeatName), L'\0'));
			// Whoever rides may take a taken seat; stock shows it in yellow.
			if (one->riders[seat].valid()) taken |= std::uint64_t{1} << seat;
		}
		Menu.lines.emplace_back(cancel);
		for (const std::wstring& line : Menu.lines) lines.push_back(line.c_str());
		Menu.shaded = ShadedSeats(*one, Menu.merc, Menu.combat);
		FullEngineCoopClientMapPopupView view;
		view.lines = lines.data();
		view.lineCount = lines.size();
		view.centred = true;
		view.shaded = Menu.shaded;
		view.secondary = taken & ~Menu.shaded;
		view.x = Menu.x;
		view.y = Menu.y;
		const std::int32_t under = Menu.box.lineAt(static_cast<std::int32_t>(gusMouseXPos), static_cast<std::int32_t>(gusMouseYPos));
		view.highlight = under >= 0 && (Menu.shaded >> under & 1u) == 0 ? under : -1;
		Menu.box.render(&view);
	}
	catch (...)
	{
		CloseCoopClientSeatMenu();
	}
}

bool HandleCoopClientSeatMenu(const InputAtom& event, FullEngineCoopClientIntentRequest& request) noexcept
{
	if (!Menu.open) return false;
	if (event.usEvent == KEY_DOWN || event.usEvent == KEY_REPEAT || event.usEvent == KEY_UP)
	{
		if (event.usParam != ESC) return false;
		CloseCoopClientSeatMenu();
		return true;
	}
	if (event.usEvent == RIGHT_BUTTON_UP) CloseCoopClientSeatMenu();
	if (event.usEvent != LEFT_BUTTON_UP) return true;
	const std::int32_t line = Menu.box.lineAt(static_cast<std::int32_t>(_EvMouseX(&event)), static_cast<std::int32_t>(_EvMouseY(&event)));
	// A greyed seat does nothing; the menu stays.
	if (line >= 0 && (Menu.shaded >> line & 1u) != 0) return true;
	const CoopVehicle* const one = VehicleOfBody(Menu.body);
	if (one && line >= 0 && line < one->seats)
		request = Order(Menu.merc, Menu.body,
			CoopClientRideOf(Menu.merc) == CoopClientRide::OnFoot ? VehicleUse::Enter : VehicleUse::Seat, static_cast<std::uint8_t>(line));
	CloseCoopClientSeatMenu();
	return true;
}
