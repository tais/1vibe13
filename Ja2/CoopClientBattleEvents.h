#ifndef COOP_CLIENT_BATTLE_EVENTS_H
#define COOP_CLIENT_BATTLE_EVENTS_H

#include <Engine/Adapters/JA2/TacticalEntity.h>
#include <Multiplayer/CoopBook.h>

#include <cstddef>
#include <cstdint>

class TacticalActor;

// The client's side of the battle events (Multiplayer/CoopBattleEvents.h): plays what the
// server saw with stock's own pictures and sounds. The pictures are guests on the drawn
// world: they come and go, and leave every tile as it was.

// Once a frame on every co-op screen: takes the new events out of the server's book (null
// without a connection) and starts them.
void ServeCoopClientBattleEvents(const CoopSession::CoopBookStore* book) noexcept;
// The lights the mercs of the team carry in the dark, for the player who wants to see them
// (TOPTION_MERC_CASTS_LIGHT): exactly these are shown from the next picture on. The names
// are kept as pointers.
struct CoopClientPersonalLight
{
	const char* file = nullptr;
	std::int32_t grid = -1;
	bool onRoof = false;
};
constexpr std::size_t MaximumCoopClientPersonalLights = 40;
void SetCoopClientPersonalLights(const CoopClientPersonalLight* lights, std::size_t count) noexcept;
// Once a frame before the tactical world is drawn, with the world it shows.
void ShowCoopClientBattleEvents(std::uint64_t worldGeneration) noexcept;
// Over the drawn world: the circles that point at somebody or something and those round a
// bomb that counts down. `drawn` gives the merc as this client draws them, or null.
void RenderCoopClientBattleMarks(TacticalActor* (*drawn)(TacticalEntityId actor)) noexcept;
// Before the drawn world goes away.
void ClearCoopClientBattleEvents() noexcept;

// Another picture of a door, from `picture` to `next`: it swings there. It is `open` now.
void MoveCoopClientDoor(std::int32_t grid, std::uint16_t picture, std::uint16_t next, bool open) noexcept;

// The circles that say "this one", round the merc this player leads when their turn begins.
void PointCoopClientBattleAt(TacticalEntityId actor) noexcept;
// They still turn there.
bool CoopClientBattlePointsAt(TacticalEntityId actor) noexcept;

// Where stock moves the camera now; false when nowhere.
struct CoopClientBattleCamera
{
	enum class To : std::uint8_t { Selected, Person, Place };
	To to = To::Selected;
	TacticalEntityId actor;
	std::int32_t grid = -1;
	// Glide there, and only when it is out of view.
	bool slide = false;
};
bool TakeCoopClientBattleCamera(CoopClientBattleCamera& output) noexcept;

// Life somebody lost now, or got back below zero.
struct CoopClientBattleLife
{
	TacticalEntityId actor;
	std::int32_t lost = 0;
	bool hidden = false;
};
bool TakeCoopClientBattleLife(CoopClientBattleLife& output) noexcept;
// The server tells every number of this world; nobody has to work it out.
bool CoopClientBattleLifeIsTold(std::uint64_t worldGeneration) noexcept;

#endif
