#ifndef JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_INVENTORY_H
#define JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_INVENTORY_H

#include "FullEngineCoopClientPresentationPassiveUi.h"
#include <Engine/Adapters/JA2/TacticalWorldItem.h>

#include <array>
#include <cstddef>
#include <cstdint>

namespace CoopSession { struct CoopOwnerInventorySnapshot; }

inline constexpr std::uint16_t FullEngineCoopClientInventoryNoSlot = 0xffff;
inline constexpr std::size_t FullEngineCoopClientInventoryNativeSlots = 55;
inline constexpr std::size_t FullEngineCoopClientInventoryNameCapacity = 80;

// Controller-owned choices only; not a second inventory or item cursor.
struct FullEngineCoopClientPresentationInventoryControls
{
	bool open = false;
	TacticalEntityId actor;
	std::uint64_t worldGeneration = 0;
	std::uint16_t selectedSourceSlot = FullEngineCoopClientInventoryNoSlot;
	bool actionsEnabled = false;
	std::uint16_t inspectedSlot = FullEngineCoopClientInventoryNoSlot;
	// In give mode actor is the recipient; transferSource remains the focused
	// merc. The source item is copied for display, never a native cursor object.
	TacticalEntityId transferSource;
	std::uint16_t transferItem = 0;
	std::uint8_t transferCount = 0;
	std::array<std::uint16_t, 96> notice{};
	bool pickupOpen = false;
	TacticalWorldItemId groundItem;
	// Stock's talk cursor is up: the panel's Talk button is pressed.
	bool talkCursor = false;
	// The merc keeps quiet: the panel's Mute button is pressed.
	bool muted = false;
	// How many of the selected stack hang on stock's item cursor; 0: all of it.
	std::uint8_t heldCount = 0;
};

struct FullEngineCoopClientPresentationInventoryClick
{
	// The whole covered strip consumes input, even between/around native slots.
	bool consumed = false;
	std::uint16_t slot = FullEngineCoopClientInventoryNoSlot;
	// Stock's body picture in the merc panel (gSMInvCamoRegion, 11.15): an
	// item dropped there is used on the merc.
	bool body = false;
	// Stock's money button (gSM_SELMERCMoneyRegion): money dropped there goes to
	// the players' account.
	bool money = false;
	// Stock's Talk button (BtnTalkCallback): the talk cursor, up or away.
	bool talk = false;
	// Stock's Mute button (BtnMuteCallback): the merc keeps quiet, or no longer.
	bool mute = false;
};

enum class FullEngineCoopClientInventorySlotKind : std::uint8_t
{
	Empty,
	Ordinary,
	Unsupported
};

// Copied authority semantics only; item metadata is used for names/art, never
// to infer the unit of a status value or estimate a stack's resources.
enum class FullEngineCoopClientInventoryStatusKind : std::uint8_t
{
	Unknown,
	Condition,
	AmmoRounds,
	MedicalKitPoints,
	ToolKitPoints,
	Money
};

struct FullEngineCoopClientInventorySlotModel
{
	std::uint16_t item = 0;
	std::uint8_t count = 0;
	std::int16_t firstCondition = 0;
	FullEngineCoopClientInventorySlotKind kind =
		FullEngineCoopClientInventorySlotKind::Empty;
	FullEngineCoopClientInventoryStatusKind statusKind =
		FullEngineCoopClientInventoryStatusKind::Unknown;
	std::uint32_t resourceTotal = 0;
};

struct FullEngineCoopClientPresentationInventoryModel
{
	TacticalEntityId actor;
	std::uint64_t worldGeneration = 0;
	std::uint64_t inventoryRevision = 0;
	std::array<std::uint16_t, TacticalActorDisplayNameCodeUnits> actorName{};
	std::array<FullEngineCoopClientInventorySlotModel,
		FullEngineCoopClientInventoryNativeSlots> slots{};
	std::size_t slotCount = 0;
	std::uint16_t selectedSourceSlot = FullEngineCoopClientInventoryNoSlot;
	std::uint16_t inspectedSlot = FullEngineCoopClientInventoryNoSlot;
	bool actionsEnabled = false;
	bool newInventory = true;
	TacticalEntityId transferSource;
	std::array<std::uint16_t, TacticalActorDisplayNameCodeUnits> transferSourceName{};
	std::uint16_t transferItem = 0;
	std::uint8_t transferCount = 0;
	std::array<std::uint16_t, 96> notice{};
	bool pickupOpen = false;
	TacticalWorldItemId groundItem;
	FullEngineCoopClientInventorySlotModel groundItemSummary;
	std::size_t groundItemIndex = 0;
	std::size_t groundItemCount = 0;
	bool groundItemsTruncated = false;
	bool talkCursor = false;
	bool muted = false;
	std::uint8_t heldCount = 0;
	FullEngineCoopClientPresentationCommandFeedbackTextPlan commandFeedback;
};

// The owner view must already be admitted by the core's current-session,
// current-baseline, current-assignment getter. This additional UI check binds
// it to the exact selected public actor/world and copies all displayed fields.
// Unsupported native layouts (>55 slots) fail rather than hide carried items.
bool BuildFullEngineCoopClientPresentationInventoryModel(
	const TacticalWorldSnapshot& world,
	const CoopSession::CoopOwnerInventorySnapshot& ownerInventory,
	const FullEngineCoopClientPresentationInventoryControls& controls,
	FullEngineCoopClientPresentationInventoryModel& output) noexcept;

struct FullEngineCoopClientPresentationInventoryLayout
{
	FullEngineCoopClientPassiveUiRect panel;
	FullEngineCoopClientPassiveUiRect covered;
	FullEngineCoopClientPassiveUiRect title;
	FullEngineCoopClientPassiveUiRect instructions;
	FullEngineCoopClientPassiveUiRect detail;
	// Stock's body region (SM_BODYINV_X/Y, CAMO_REGION_WIDTH/HEIGHT 75).
	FullEngineCoopClientPassiveUiRect body;
	// Stock's money button (MONEY_X/Y, 30 by 22).
	FullEngineCoopClientPassiveUiRect money;
	// Stock's Talk button (SM_TALKB_X/Y; inventory_buttons.sti draws it 21 by 21).
	FullEngineCoopClientPassiveUiRect talk;
	// Stock's Mute button beside it (SM_MUTEB_X/Y).
	FullEngineCoopClientPassiveUiRect mute;
	std::array<FullEngineCoopClientPassiveUiRect,
		FullEngineCoopClientInventoryNativeSlots> slots{};
	std::uint16_t panelWidth = 0;
	bool newInventory = true;
};

// Pure stock SM-panel geometry, without native global coordinates, regions,
// game options, local inventory, cursor state, or callbacks. Width is the
// already-initialized native family (640/800/1024), not a guessed resolution.
bool BuildFullEngineCoopClientPresentationInventoryLayout(
	std::int32_t screenWidth, std::int32_t screenHeight,
	std::uint16_t nativePanelWidth, bool newInventory,
	FullEngineCoopClientPresentationInventoryLayout& output) noexcept;

const char* FullEngineCoopClientPresentationInventoryPanelAsset(
	const FullEngineCoopClientPresentationInventoryLayout& layout) noexcept;

FullEngineCoopClientPresentationInventoryClick
HitTestFullEngineCoopClientPresentationInventory(
	const FullEngineCoopClientPresentationInventoryModel& model,
	const FullEngineCoopClientPresentationInventoryLayout& layout,
	std::int32_t x, std::int32_t y) noexcept;

// Bounded display-name copy for manifest-matched native item metadata. Bad
// controls/UTF-16 and unterminated source names cannot leak into font/layout
// code. A valid prefix is copied and NUL-terminated; no native actor involved.
bool CopyFullEngineCoopClientInventoryDisplayName(
	const std::uint16_t* source, std::size_t sourceCapacity,
	std::uint16_t* output, std::size_t outputCapacity) noexcept;

enum class FullEngineCoopClientInventoryPaint : std::uint8_t
{
	Background,
	SlotBackground,
	Border,
	Selected,
	Inspected,
	Destination,
	Unsupported,
	Text,
	Muted
};

struct FullEngineCoopClientPresentationInventoryServices
{
	using Rect = FullEngineCoopClientPassiveUiRect;
	bool (*loadPanel)(const char* path, std::uint32_t& handle, void*) noexcept = nullptr;
	void (*releasePanel)(std::uint32_t handle, void*) noexcept = nullptr;
	bool (*blitPanel)(std::uint32_t handle, std::uint16_t frame,
		const Rect&, void*) noexcept = nullptr;
	bool (*fill)(const Rect&, FullEngineCoopClientInventoryPaint, void*) noexcept = nullptr;
	bool (*border)(const Rect&, FullEngineCoopClientInventoryPaint, void*) noexcept = nullptr;
	bool (*text)(const std::uint16_t*, const Rect&,
		FullEngineCoopClientInventoryPaint, void*) noexcept = nullptr;
	bool (*item)(std::uint16_t item, const Rect&, void*) noexcept = nullptr;
	bool (*itemName)(std::uint16_t item, std::uint16_t* output,
		std::size_t capacity, void*) noexcept = nullptr;
	void* context = nullptr;
};

// Resource-owning renderer, separate from the pure slot model. Missing item
// art has a bounded item-number fallback; a missing panel asset does not retain
// stale inventory pixels or invoke the live native inventory UI.
class FullEngineCoopClientPresentationInventory final
{
public:
	explicit FullEngineCoopClientPresentationInventory(
		FullEngineCoopClientPresentationInventoryServices services) noexcept;
	~FullEngineCoopClientPresentationInventory();
	FullEngineCoopClientPresentationInventory(
		const FullEngineCoopClientPresentationInventory&) = delete;
	FullEngineCoopClientPresentationInventory& operator=(
		const FullEngineCoopClientPresentationInventory&) = delete;
	bool render(const FullEngineCoopClientPresentationInventoryModel& model,
		const FullEngineCoopClientPresentationInventoryLayout& layout) noexcept;
	void teardown() noexcept;
private:
	FullEngineCoopClientPresentationInventoryServices services_;
	std::uint32_t panelHandle_ = 0;
	std::uint32_t buttonsHandle_ = 0;
	std::uint16_t panelWidth_ = 0;
	bool panelLoaded_ = false;
	bool buttonsLoaded_ = false;
};

// Supplied by the native renderer translation unit, never by data-free tests.
FullEngineCoopClientPresentationInventoryServices
MakeFullEngineCoopClientPresentationInventoryNativeServices() noexcept;
// From the static item table: the item stabs or punches (an empty hand, item
// 0, punches), so the action cursor targets an adjacent hostile.
bool FullEngineCoopClientHandItemIsMelee(std::uint16_t item) noexcept;
// Stock's item cursor fits a held item onto the one it is placed on when the
// item data allows it (an attachment onto a gun, a grenade into a launcher;
// 11.13). A public preflight from item numbers only: the authority repeats the
// full native check on the real objects.
bool FullEngineCoopClientItemFitsOnto(std::uint16_t held, std::uint16_t target) noexcept;
// Stock's item cursor shows the held item's interface picture (11.19): the
// same video object and frame the panel draws for that item.
bool FullEngineCoopClientItemCursorGraphic(std::uint16_t item, std::uint32_t& videoObject,
	std::uint16_t& frame) noexcept;
// Stock's IC_GUN test for a slot's item (the Shift+right-click unload).
bool FullEngineCoopClientItemIsGun(std::uint16_t item) noexcept;
// Stock's action cursor for the hand item in the weapon mode
// (GetActionModeCursor: the mode, then Item[].ubCursor), as far as a co-op
// action takes it: 1 the target cursor of a gun, a throwing knife or a rocket
// launcher, 2 a blade's or a fist's, 3 a toss or a trajectory launcher, 4 first
// aid, 5 the item is used on a tile or a person (UseHandItem: cutters, a tool
// kit, a bomb, handcuffs and so on), 0 none (a bayonet, a miner's X-ray set).
std::uint8_t FullEngineCoopClientHandActionKind(std::uint16_t item, std::uint8_t weaponMode) noexcept;
// Stock's cursor picture (Cursors.h) for an item of kind 5: `useful` when there
// is something to use it on, `overSomebody` with a person under the mouse (a
// bomb is then handed to them, and shows it).
std::uint32_t FullEngineCoopClientHandItemCursor(std::uint16_t item, bool useful, bool overSomebody) noexcept;

// Implemented by the passive screen, which owns/synchronizes the controller.
bool CaptureFullEngineCoopClientPresentationInventoryControls(
	FullEngineCoopClientPresentationInventoryControls& output) noexcept;

#endif
