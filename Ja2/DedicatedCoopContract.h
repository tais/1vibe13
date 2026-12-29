#ifndef JA2_DEDICATED_COOP_CONTRACT_H
#define JA2_DEDICATED_COOP_CONTRACT_H

#include "Engine/Adapters/JA2/TacticalEntity.h"
#include <cstdint>

// Contract decisions on the dedicated co-op authority. The stock renewal
// sequence (EVENT_BEGIN_CONTRACT_RENEWAL_SEQUENCE and the "about to leave"
// update box) is a map-screen dialogue that locks the pause state; in co-op
// the players decide instead, through these stock-backed operations.
enum class DedicatedCoopContractLength : std::uint8_t { OneDay = 1, OneWeek = 2, TwoWeeks = 3 };

enum class DedicatedCoopContractCode : std::uint8_t
{
	Applied = 1,
	WorldLoaded,
	MercUnavailable,
	NotAimMerc,      // only AIM contracts can be extended (stock rule)
	InsufficientFunds,
	MercRefuses,     // stock WillMercRenew: unhappy, signed elsewhere, ...
	InvalidLength,
	Failed
};

class TacticalActor;

// An AIM merc of ours whose contract end lies at or before now.
bool DedicatedCoopContractEnded(const TacticalActor& merc) noexcept;
// AIM mercs on the player team whose contract end lies at or before now.
std::uint8_t CountDedicatedCoopExpiredContracts() noexcept;

// Stock MercContractHandling for 1 day / 1 week / 2 weeks, on the map or in a sector, paid
// from the shared balance, without its insurance prompt (life insurance is not extended) and
// without leaving its renewal quotes queued on the headless server.
DedicatedCoopContractCode ExtendDedicatedCoopContract(TacticalEntityId merc, std::uint8_t length) noexcept;

// Where a leaving merc's inventory goes, stock's two choices: the sector they are in (on
// the road: the one the squad left), or the airfield, or Omerta while the army holds that. WithMerc: stock asks
// nobody, as with a merc who was not paid.
enum class DedicatedCoopLeavingGear : std::uint8_t { Here, DropOff, WithMerc };

// Dismiss (fire) one merc: the stock StrategicRemoveMerc removes them from the team, with no
// departure prompt; the players have answered it (DedicatedCoopMapBoxes). `unasked`: they go
// of their own will, and the history keeps the reason stock gave. While a sector is loaded
// somebody must stay in it, for stock unloads it when nobody does; whoever stands in it goes
// only with `outOfSector` (DedicatedCoopMapOrders.h and SettleDedicatedCoopDepartures, once
// nothing there is half done).
DedicatedCoopContractCode DismissDedicatedCoopMerc(TacticalEntityId merc,
	DedicatedCoopLeavingGear gear = DedicatedCoopLeavingGear::Here, bool unasked = false, bool outOfSector = false) noexcept;

#endif
