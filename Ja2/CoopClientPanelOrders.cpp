#include "CoopClientPanelOrders.h"

#include "FullEngineCoopClientPresentationInventory.h"

bool CoopClientSteppedStance(TacticalStance current, bool up, CoopSession::TacticalIntentStance& stance) noexcept
{
	using Stance = CoopSession::TacticalIntentStance;
	switch (current)
	{
		case TacticalStance::Standing: if (up) return false; stance = Stance::Crouched; return true;
		case TacticalStance::Crouched: stance = up ? Stance::Standing : Stance::Prone; return true;
		case TacticalStance::Prone: if (!up) return false; stance = Stance::Crouched; return true;
		default: return false;
	}
}

namespace
{
CoopClientPanelAnswer Dispatch(FullEngineCoopClientController& controller, const FullEngineCoopClientControllerView& view,
	const CoopClientPanelPress& press, TacticalEntityId nextSquad, bool holding) noexcept
{
	using Action = TacticalPanelAction;
	using Order = CoopClientPanelOrder;
	const auto only = [](Order order) { return CoopClientPanelAnswer{order, {}}; };
	const auto send = [](const FullEngineCoopClientIntentRequest& request) {
		return CoopClientPanelAnswer{request ? Order::Request : Order::None, request};
	};
	// With an item on the cursor only the arrows between the mercs work: the panel of whoever
	// may take it comes up, and the merc who holds it stays selected.
	if (holding)
	{
		if (press.action == Action::PreviousMerc || press.action == Action::NextMerc) (void)controller.cycleInventoryPanel(view);
		return {};
	}
	switch (press.action)
	{
		case Action::EndTurn: return only(Order::EndTurn);
		case Action::Map: return only(Order::Map);
		case Action::Options: return only(Order::Options);
		case Action::Pause: return only(Order::Pause);
		case Action::ViewLevel: return only(Order::ViewLevel);
		case Action::Squads:
			return only(nextSquad.valid() && controller.selectActor(view, nextSquad) ? Order::Selected : Order::None);
		case Action::PreviousMerc: return only(controller.selectPrevious(view) ? Order::Selected : Order::None);
		case Action::NextMerc: return only(controller.selectNext(view) ? Order::Selected : Order::None);
		default: break;
	}
	// The other buttons are orders to the merc of the panel.
	const TacticalActorSnapshot* const merc = view.snapshot ? view.snapshot->find(controller.selectedActor()) : nullptr;
	if (!merc || press.merc != merc->id) return {};
	switch (press.action)
	{
		case Action::StanceUp:
		case Action::StanceDown:
		{
			CoopSession::TacticalIntentStance stance{};
			return CoopClientSteppedStance(merc->stance, press.action == Action::StanceUp, stance)
				? send(controller.stance(view, stance)) : CoopClientPanelAnswer{};
		}
		// Up a roof or down, over a fence or a wall: the server finds which (stock's J).
		case Action::Climb: return send(controller.traverse(view, false));
		case Action::Stealth: return send(controller.toggleStealth(view));
		case Action::FireMode: return send(controller.cycleWeaponMode(view));
		case Action::Look: return only(controller.actionsEnabled(view) ? Order::Look : Order::None);
		case Action::Talk: return only(Order::Talk);
		case Action::HandCursor: return only(Order::Hand);
		case Action::Mute:
		case Action::DropPack:
		case Action::Zipper: return only(Order::NotYet);
		default: return {};
	}
}
}

CoopClientPanelAnswer DispatchCoopClientPanelPress(FullEngineCoopClientController& controller,
	const FullEngineCoopClientControllerView& view, const CoopClientPanelPress& press, TacticalEntityId nextSquad) noexcept
{
	const bool holding = controller.inventorySourceSlot() != FullEngineCoopClientInventoryNoSlot ||
		controller.transferringInventory() || controller.pickingUpInventory();
	// The panel with the button on it is up, and still does not hold back its own button.
	const bool aside = controller.inventoryAside();
	if (!holding) controller.setInventoryAside(true);
	const CoopClientPanelAnswer answer = Dispatch(controller, view, press, nextSquad, holding);
	controller.setInventoryAside(aside);
	return answer;
}

FullEngineCoopClientIntentRequest SwapCoopClientHands(FullEngineCoopClientController& controller,
	const FullEngineCoopClientControllerView& view) noexcept
{
	// HANDPOS and SECONDHANDPOS (Tactical/Item Types.h).
	constexpr std::uint16_t First = 5, Second = 6;
	if (controller.inventoryShown() || !controller.openInventory(view)) return {};
	FullEngineCoopClientIntentRequest request;
	if (controller.selectInventorySource(view, First)) request = controller.inventorySwap(view, Second);
	else if (controller.selectInventorySource(view, Second)) request = controller.inventorySwap(view, First);
	controller.closeInventory();
	return request;
}
