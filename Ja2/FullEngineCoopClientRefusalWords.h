#ifndef JA2_FULL_ENGINE_COOP_CLIENT_REFUSAL_WORDS_H
#define JA2_FULL_ENGINE_COOP_CLIENT_REFUSAL_WORDS_H

#include <Multiplayer/CoopTacticalIntent.h>

#include <variant>

// What a player reads when the game itself refused an order and the server gave no
// closer reason (GameplayRejected). Stock mostly shows only a grey cursor there; an order
// that went to the server and came back needs a sentence. Every order is named, so that a
// new one has to be placed on purpose.
struct FullEngineCoopClientRefusalSentence
{
	const char* operator()(const CoopSession::MoveTacticalIntent&) const noexcept { return "The merc cannot go there now."; }
	const char* operator()(const CoopSession::FaceTacticalIntent&) const noexcept { return "The merc cannot turn now."; }
	const char* operator()(const CoopSession::StanceTacticalIntent&) const noexcept { return "The merc cannot do that here."; }
	const char* operator()(const CoopSession::StopTacticalIntent&) const noexcept { return "The merc cannot stop now."; }
	const char* operator()(const CoopSession::EndTurnTacticalIntent&) const noexcept { return "The turn cannot end now."; }
	const char* operator()(const CoopSession::PassInterruptTacticalIntent&) const noexcept { return "The turn cannot end now."; }
	const char* operator()(const CoopSession::AimedFirearmAttackTacticalIntent&) const noexcept { return "The merc cannot shoot at that now."; }
	const char* operator()(const CoopSession::FireAtTileTacticalIntent&) const noexcept { return "The merc cannot shoot at that now."; }
	const char* operator()(const CoopSession::ThrowItemTacticalIntent&) const noexcept { return "The merc cannot throw that there now."; }
	const char* operator()(const CoopSession::MeleeAttackTacticalIntent&) const noexcept { return "The merc cannot reach that now."; }
	const char* operator()(const CoopSession::ReloadTacticalIntent&) const noexcept { return "The weapon is loaded, or nothing fits it."; }
	const char* operator()(const CoopSession::ReloadRobotTacticalIntent&) const noexcept { return "The robot cannot be loaded now."; }
	const char* operator()(const CoopSession::UnloadGunTacticalIntent&) const noexcept { return "The gun cannot be unloaded now."; }
	const char* operator()(const CoopSession::CycleWeaponModeTacticalIntent&) const noexcept { return "This weapon fires in no other way."; }
	const char* operator()(const CoopSession::CycleScopeModeTacticalIntent&) const noexcept { return "This weapon has no other sight."; }
	const char* operator()(const CoopSession::DoorOpenCloseTacticalIntent&) const noexcept { return "That does not open or close now."; }
	const char* operator()(const CoopSession::DoorActionTacticalIntent&) const noexcept { return "The merc cannot do that to it now."; }
	const char* operator()(const CoopSession::BeginFirstAidTacticalIntent&) const noexcept { return "The merc cannot help there now."; }
	const char* operator()(const CoopSession::SwapInventorySlotsTacticalIntent&) const noexcept { return "That cannot be done with the item now."; }
	const char* operator()(const CoopSession::TransferInventoryItemTacticalIntent&) const noexcept { return "That cannot be done with the item now."; }
	const char* operator()(const CoopSession::GiveItemTacticalIntent&) const noexcept { return "That cannot be done with the item now."; }
	const char* operator()(const CoopSession::AttachItemTacticalIntent&) const noexcept { return "That does not go together now."; }
	const char* operator()(const CoopSession::DetachItemTacticalIntent&) const noexcept { return "That does not come off now."; }
	const char* operator()(const CoopSession::ItemBoxTacticalIntent&) const noexcept { return "That cannot be done with the item now."; }
	const char* operator()(const CoopSession::PickupWorldItemTacticalIntent&) const noexcept { return "The merc cannot take that now."; }
	const char* operator()(const CoopSession::PickupPileTacticalIntent&) const noexcept { return "The merc cannot take that now."; }
	const char* operator()(const CoopSession::DropInventoryItemTacticalIntent&) const noexcept { return "The merc cannot drop that now."; }
	const char* operator()(const CoopSession::TalkTacticalIntent&) const noexcept { return "They cannot talk now."; }
	const char* operator()(const CoopSession::ConverseTacticalIntent&) const noexcept { return "They cannot talk now."; }
	const char* operator()(const CoopSession::ToggleStealthTacticalIntent&) const noexcept { return "The merc cannot do that now."; }
	const char* operator()(const CoopSession::TraverseTacticalIntent&) const noexcept { return "The merc cannot climb or jump here."; }
	const char* operator()(const CoopSession::UseItemTacticalIntent&) const noexcept { return "The merc cannot use that now."; }
	const char* operator()(const CoopSession::UseHandItemTacticalIntent&) const noexcept { return "The merc cannot use that here now."; }
	const char* operator()(const CoopSession::DepositMoneyTacticalIntent&) const noexcept { return "The money cannot be moved now."; }
	const char* operator()(const CoopSession::TakeMoneyTacticalIntent&) const noexcept { return "The money cannot be moved now."; }
	const char* operator()(const CoopSession::TrapAnswerTacticalIntent&) const noexcept { return "The merc cannot work on it from here."; }
	const char* operator()(const CoopSession::UseVehicleTacticalIntent& order) const noexcept
	{
		switch (order.use)
		{
		case CoopSession::VehicleUse::Leave: return "The merc cannot get out here now.";
		case CoopSession::VehicleUse::Seat: return "The merc cannot have that seat now.";
		default: return "The merc cannot get into that now.";
		}
	}
};

inline const char* FullEngineCoopClientRefusalWords(const CoopSession::TacticalIntentPayload& order) noexcept
{
	return order.valueless_by_exception() ? nullptr : std::visit(FullEngineCoopClientRefusalSentence{}, order);
}

#endif
