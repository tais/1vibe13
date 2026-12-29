#ifndef COOP_CLIENT_MAP_INVENTORY_H
#define COOP_CLIENT_MAP_INVENTORY_H

#include <Engine/Adapters/JA2/TacticalEntity.h>
#include <Multiplayer/CoopMapInventory.h>

#include <cstdint>

struct InputAtom;

// Stock's two inventories on the strategic map: the selected merc's over the team list
// (in the wide layout beside it, always), and a sector's over the map with its pages,
// zoom, filters, tools and prices (mapscreen.cpp, Map Screen Interface Map Inventory.cpp).
//
// Stock draws both. The merc is the one CoopClientMapPeople.h keeps in stock's list; the
// sector's items are copies of what the server tells of the sector this player looks into,
// and stay on the server. The mouse and the keys are read here, by the rules of
// CoopClientMapInventoryPlan.h: what only changes this player's view happens here, all
// else is an order (Multiplayer/CoopMapInventory.h). What hangs on the cursor is still
// where it was, until it is put somewhere.

// Stock's words, which the Screen has at hand.
struct CoopClientMapInventoryWords
{
	const wchar_t* notReachable = nullptr;
	const wchar_t* notThatMerc = nullptr;
	const wchar_t* notThereToTake = nullptr;  // with %s for the merc
	const wchar_t* notThereToDrop = nullptr;  // ... too
	const wchar_t* battleTake = nullptr;
	const wchar_t* battleDrop = nullptr;
	const wchar_t* battleBox = nullptr;
	const wchar_t* battleAttach = nullptr;
	const wchar_t* battleMerge = nullptr;
	const wchar_t* robotWeaponStays = nullptr;
	const wchar_t* robotAttachments = nullptr;
	const wchar_t* trash = nullptr;           // the questions
	const wchar_t* sellAll = nullptr;
	const wchar_t* deleteAll = nullptr;
	const wchar_t* boxOpen = nullptr;         // the item's box has to be closed first
	const wchar_t* timeStands = nullptr;      // no time while a sector's inventory is open
	const wchar_t* yes = nullptr;
	const wchar_t* no = nullptr;
	const wchar_t* gearName = nullptr;        // stock's gear templates
	const wchar_t* gearBattle = nullptr;
	const wchar_t* gearElsewhere = nullptr;
	const wchar_t* gearMore = nullptr;
	const wchar_t* gearCancel = nullptr;
};
void AttachCoopClientMapInventory(const CoopClientMapInventoryWords& words) noexcept;

struct CoopClientMapInventoryView
{
	// The map, with its people in stock's places (CoopClientMapPeopleShown).
	bool shown = false;
	// ShowCoopClientMapPeople's answer in this frame.
	bool changed = false;
	// Stock's pre-battle panel is up: it closes both.
	bool covered = false;
	// Something lies over the map and has the mouse.
	bool mouseElsewhere = false;
	std::uint64_t session = 0;
	std::uint32_t worldSeconds = 0;
	// Whose panel it is, and the sector selected on the map.
	TacticalEntityId merc{};
	CoopSession::CoopPoolSector sector{};
	std::int32_t mouseX = -1, mouseY = -1;
};

// Once a frame, after ShowCoopClientMapPeople and before the drawing; also without the map.
void FollowCoopClientMapInventory(const CoopClientMapInventoryView& view) noexcept;
// Into the frame, over the map and the team list; then what stands over everything there.
void RenderCoopClientMapInventory() noexcept;
void RenderCoopClientMapInventoryQuestion() noexcept;
// True when it took the event.
bool HandleCoopClientMapInventoryInput(const InputAtom& event) noexcept;
// The people go: no merc of stock's is touched after it.
void CloseCoopClientMapInventory() noexcept;

// Opens the sector's inventory, as a click on the map with Items on does. False while the
// pictures are missing here, or another one is open.
bool OpenCoopClientSectorInventory(const CoopSession::CoopPoolSector& sector) noexcept;
// The sector of the merc whose item hangs on the cursor; none when nothing does.
CoopSession::CoopPoolSector CoopClientMapInventoryHeldFrom() noexcept;
bool CoopClientSectorInventoryShown() noexcept;
bool CoopClientMercInventoryShown() noexcept;
// One of their questions, or of the item's box there, waits for its answer.
bool CoopClientMapInventoryAsks() noexcept;
// The place is under one of the two: nothing below it lights up or tells its name.
bool CoopClientMapInventoryCovers(std::int32_t x, std::int32_t y) noexcept;
// What hangs on the cursor, 0 for nothing.
std::uint16_t CoopClientMapInventoryHeld() noexcept;
// Stock selects a merc with an item on the cursor only when that merc could be given it.
bool CoopClientMapInventoryMayPass(TacticalEntityId merc) noexcept;
// ... and nobody by the list or the keys whose things could not be shown where another
// merc's are open now, nor while a stack's popup or the key ring is (ValidSelectableCharForNextOrPrev).
bool CoopClientMapInventoryMayShow(TacticalEntityId merc) noexcept;
// Stock runs no time while a sector's inventory is open, and says so. True: it did.
bool CoopClientMapInventoryHoldsTime() noexcept;

// What the server says to an order of this chapter (Ja2/CoopClientBook.cpp).
bool TakeCoopClientMapInventoryAnswer(const CoopSession::CoopBookAnswer& answer);

// Another book than the shared one (Ja2/CoopClientBook.h), for tests without a server.
struct CoopClientMapInventoryBook
{
	const CoopSession::CoopBookPage* (*page)(CoopSession::CoopBookChapter chapter, std::uint8_t number) = nullptr;
	std::uint64_t (*changes)(CoopSession::CoopBookChapter chapter) = nullptr;
	bool (*pending)() = nullptr;
	bool (*send)(std::uint16_t kind, const CoopSession::CoopBookWriter& order) = nullptr;
};
void SetCoopClientMapInventoryBook(const CoopClientMapInventoryBook& book) noexcept;

// What is on the screen, for probes and tests.
struct CoopClientMapInventoryControls
{
	struct Place { std::int32_t left = 0, top = 0, right = 0, bottom = 0; };
	bool sector = false, known = false, merc = false, zoomed = false, asks = false, gearAsks = false, gearListed = false, menu = false;
	CoopSession::CoopPoolSector where{};
	std::uint16_t held = 0;
	std::uint8_t heldCount = 0;
	std::int32_t page = 0, lastPage = 0, slots = 0;
	std::uint32_t filter = 0;
};
CoopClientMapInventoryControls CaptureCoopClientMapInventoryControls() noexcept;
// The place of a pile in the shown page, of one of the merc's slots, and of the trash can.
bool CoopClientPoolPlaceOf(std::uint32_t handle, CoopClientMapInventoryControls::Place& place) noexcept;
bool CoopClientMercSlotPlaceOf(std::uint8_t slot, CoopClientMapInventoryControls::Place& place) noexcept;
// A line of the list of gear templates.
bool CoopClientGearLineOf(std::size_t line, CoopClientMapInventoryControls::Place& place) noexcept;

#endif
