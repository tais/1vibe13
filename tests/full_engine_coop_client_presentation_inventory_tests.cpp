#include "Ja2/FullEngineCoopClientPresentationInventory.h"

#include <Multiplayer/CoopInventoryProtocol.h>

#include <array>
#include <cstdio>

namespace
{
using namespace CoopSession;
using Model = FullEngineCoopClientPresentationInventoryModel;
using Layout = FullEngineCoopClientPresentationInventoryLayout;
using Rect = FullEngineCoopClientPassiveUiRect;
using Kind = FullEngineCoopClientInventorySlotKind;
using StatusKind = FullEngineCoopClientInventoryStatusKind;
constexpr auto NoSlot = FullEngineCoopClientInventoryNoSlot;
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (false)

TacticalWorldSnapshot World(std::uint64_t epoch = 12, bool active = true,
	bool inSector = true, bool pose = true, std::uint32_t incarnation = 9)
{
	TacticalActorSnapshot actor;
	actor.id = {7, incarnation};
	actor.grid = 100;
	actor.active = active;
	actor.inSector = inSector;
	actor.life = actor.maximumLife = 90;
	actor.presentation.displayNameUtf16 = {'B', 'u', 'l', 'l', 0};
	if (pose && active && inSector)
	{
		actor.presentation.flags = TacticalActorRenderPosePresent;
		actor.presentation.animationSurface = 0;
		actor.presentation.worldXQ8 = 100 * TacticalWorldCellSize * TacticalWorldCoordinateScale;
	}
	TacticalSectorSnapshot sector{9, 10, 0, true};
	CHECK(AssignTacticalMapAssetKey(sector.mapAssetKey, "A9.dat", 7), "fixture exact map");
	TacticalWorldSnapshot world;
	CHECK(TacticalWorldSnapshot::create(epoch, {160,160}, sector,
		{true,true,0,1}, {actor}, {}, world) == TacticalSnapshotCreateError::None,
		"fixture public actor snapshot");
	return world;
}
CoopOwnerInventorySnapshot Owner(bool newInventory = true)
{
	CoopOwnerInventorySnapshot owner;
	owner.sessionEpoch = 11;
	owner.worldGeneration = 12;
	owner.baselineId = 13;
	owner.inventoryRevision = 14;
	owner.owner[0] = 1;
	owner.actor = {7,9};
	owner.usesNewInventory = newInventory;
	for (std::uint16_t slot = 0; slot < 55; ++slot)
		owner.slots.push_back({slot,0,0,0,CoopInventorySlotSupport::Empty});
	owner.slots[5] = {5,24,1,92,CoopInventorySlotSupport::OrdinarySwappable};
	owner.slots[14] = {14,45,1,99,CoopInventorySlotSupport::OrdinarySwappable};
	owner.slots[25] = {25,67,3,-14,CoopInventorySlotSupport::UnsupportedComplex};
	return owner;
}
FullEngineCoopClientPresentationInventoryControls Controls()
{
	return {true,{7,9},12,14,true,14};
}
Model GoodModel(bool newInventory = true)
{
	Model model;
	CHECK(BuildFullEngineCoopClientPresentationInventoryModel(World(), Owner(newInventory),
		Controls(), model), "fixture UI copies native inventory summaries");
	return model;
}
bool SameRect(const Rect& a, const Rect& b)
{
	return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}
void TestModel()
{
	auto owner = Owner();
	const auto controls = Controls();
	Model model;
	CHECK(BuildFullEngineCoopClientPresentationInventoryModel(World(), owner, controls, model) &&
		model.actor == owner.actor && model.inventoryRevision == 14 && model.worldGeneration == 12 &&
		model.slotCount == 55 && model.selectedSourceSlot == 14 &&
		model.inspectedSlot == 14 &&
		model.slots[6].kind == Kind::Empty && model.slots[14].kind == Kind::Ordinary &&
		model.slots[25].kind == Kind::Unsupported && model.slots[25].firstCondition == -14,
		"exact owner identity/revision, first-object summary and complexity are copied");
	owner.slots[14].item = 88;
	CHECK(model.slots[14].item == 45, "render model retains no borrowed inventory contents");
	for (unsigned invalid = 0; invalid < 16; ++invalid)
	{
		auto badOwner = Owner();
		auto badControls = Controls();
		auto world = World();
		switch (invalid)
		{
			case 0: badControls.open = false; break;
			case 1: ++badControls.actor.incarnation; break;
			case 2: ++badControls.worldGeneration; break;
			case 3: badOwner.sessionEpoch = 0; break;
			case 4: badOwner.baselineId = 0; break;
			case 5: badOwner.inventoryRevision = 0; break;
			case 6: badOwner.owner = {}; break;
			case 7: badOwner.slots[14].slot = 13; break;
			case 8: badOwner.slots.push_back({55,0,0,0,CoopInventorySlotSupport::Empty}); break;
			case 9: badControls.selectedSourceSlot = 25; break;
			case 10: badControls.selectedSourceSlot = 55; break;
			case 11: world = World(13); break;
			case 12: world = World(12, false); break;
			case 13: world = World(12, true, false); break;
			case 14: badControls.inspectedSlot = 55; break;
			case 15: badControls.inspectedSlot = 6; break;
		}
		CHECK(!BuildFullEngineCoopClientPresentationInventoryModel(world, badOwner, badControls, model) &&
			model.actor == (TacticalEntityId{7,9}) && model.inventoryRevision == 14 && model.slots[14].item == 45,
			"stale ownership/world/slot shape/selection fails without replacing the copied panel");
	}
	CHECK(!BuildFullEngineCoopClientPresentationInventoryModel(World(12,true,true,false), Owner(), controls, model) &&
		!BuildFullEngineCoopClientPresentationInventoryModel(World(12,true,true,true,10), Owner(), controls, model),
		"missing pose or recycled incarnation cannot retain a usable panel");
	auto refreshed = Owner();
	refreshed.inventoryRevision = 15;
	refreshed.slots[14] = {14,0,0,0,CoopInventorySlotSupport::Empty};
	refreshed.slots[6] = {6,45,1,99,CoopInventorySlotSupport::OrdinarySwappable};
	auto refreshedControls = controls;
	refreshedControls.selectedSourceSlot = NoSlot;
	refreshedControls.inspectedSlot = NoSlot;
	refreshedControls.actionsEnabled = false;
	CHECK(BuildFullEngineCoopClientPresentationInventoryModel(World(), refreshed, refreshedControls, model) &&
		model.slots[14].item == 0 && model.slots[6].item == 45 && model.inventoryRevision == 15 &&
		!model.actionsEnabled && model.selectedSourceSlot == NoSlot && model.inspectedSlot == NoSlot,
		"authoritative replacement, not local prediction, moves the visible item while pending remains read-only");
	auto oldOwner = Owner(false);
	oldOwner.slots[7] = {7,88,1,100,CoopInventorySlotSupport::UnsupportedComplex};
	CHECK(!BuildFullEngineCoopClientPresentationInventoryModel(World(), oldOwner, controls, model),
		"old layout cannot silently conceal occupied unsupported non-native pockets");
	for (const bool actions : {false,true})
	{
		auto inspectControls = Controls();
		inspectControls.actionsEnabled = actions;
		inspectControls.inspectedSlot = 25;
		if (!actions) inspectControls.selectedSourceSlot = NoSlot;
		CHECK(BuildFullEngineCoopClientPresentationInventoryModel(World(), Owner(), inspectControls, model) &&
			model.inspectedSlot == 25 && model.selectedSourceSlot == (actions ? 14 : NoSlot) &&
			model.slots[25].kind == Kind::Unsupported && model.slots[25].firstCondition == -14,
			"unsupported inspection is independent of source selection and command eligibility");
	}
}

void TestTypedMetricsAreCopied()
{
	struct Metric
	{
		CoopInventoryStatusKind wire;
		StatusKind ui;
		std::int16_t first;
		std::uint32_t total;
	};
	for (const Metric metric : {
		Metric{CoopInventoryStatusKind::Unknown, StatusKind::Unknown, -14, 0},
		Metric{CoopInventoryStatusKind::Condition, StatusKind::Condition, 92, 0},
		Metric{CoopInventoryStatusKind::AmmoRounds, StatusKind::AmmoRounds, -1, 65536},
		Metric{CoopInventoryStatusKind::MedicalKitPoints, StatusKind::MedicalKitPoints, 75, 145},
		Metric{CoopInventoryStatusKind::ToolKitPoints, StatusKind::ToolKitPoints, 75, 145}})
	{
		auto owner = Owner();
		owner.slots[14].count = 2;
		owner.slots[14].firstCondition = metric.first;
		owner.slots[14].statusKind = metric.wire;
		owner.slots[14].resourceTotal = metric.total;
		Model model;
		CHECK(BuildFullEngineCoopClientPresentationInventoryModel(World(), owner, Controls(), model) &&
			model.slots[14].statusKind == metric.ui && model.slots[14].firstCondition == metric.first &&
			model.slots[14].resourceTotal == metric.total && model.slots[14].count == 2,
			"UI copies authority-reported units and exact stack resource totals without guessing from item ID");
		owner.slots[14].statusKind = CoopInventoryStatusKind::Unknown;
		owner.slots[14].resourceTotal = 0;
		CHECK(model.slots[14].statusKind == metric.ui && model.slots[14].resourceTotal == metric.total,
			"typed inventory resources are copied, not borrowed from the changing owner cache");
	}
}

void TestGeometryAndHits()
{
	for (bool newInventory : {false,true})
		for (std::uint16_t width : {640,800,1024})
			for (std::int32_t screen : {std::int32_t(width), 2048})
			{
				Layout layout;
				CHECK(BuildFullEngineCoopClientPresentationInventoryLayout(screen, 768, width, newInventory, layout),
					"native geometry covers each inventory and resolution family");
				CHECK(layout.panel.left == (screen-width)/2 && layout.panel.bottom == 768 &&
					layout.panel.top == (newInventory ? 568 : 628) && layout.covered.top == layout.panel.top &&
					layout.covered.left == 0 && layout.covered.right == screen,
					"stock's panel is at the bottom, and takes the clicks of its whole band and nothing above it");
				const Model model = GoodModel(newInventory);
				for (std::size_t index = 0; index < layout.slots.size(); ++index)
				{
					const Rect& slot = layout.slots[index];
					if (!slot.valid()) continue;
					CHECK(slot.left >= layout.panel.left && slot.top >= layout.panel.top &&
						slot.right <= layout.panel.right && slot.bottom <= layout.panel.bottom,
						"each stock pocket is strictly within the asset bounds");
					for (std::size_t other = index+1; other < layout.slots.size(); ++other)
					{
						const auto& b = layout.slots[other];
						CHECK(!b.valid() || slot.right <= b.left || b.right <= slot.left ||
							slot.bottom <= b.top || b.bottom <= slot.top,
							"native slot hit rectangles never overlap or choose an arbitrary item");
					}
					for (const auto point : {std::array<std::int32_t,2>{slot.left,slot.top},
						std::array<std::int32_t,2>{slot.right-1,slot.bottom-1}})
					{
						const auto hit = HitTestFullEngineCoopClientPresentationInventory(model,layout,point[0],point[1]);
						CHECK(hit.consumed && hit.slot == index, "slot corners resolve exact dense authority indices");
					}
					CHECK(HitTestFullEngineCoopClientPresentationInventory(model,layout,slot.right,slot.top).slot != index,
						"right boundary is exclusive");
				}
				CHECK(HitTestFullEngineCoopClientPresentationInventory(model,layout,0,layout.covered.top).consumed &&
					HitTestFullEngineCoopClientPresentationInventory(model,layout,0,layout.covered.top).slot == NoSlot &&
					HitTestFullEngineCoopClientPresentationInventory(model,layout,screen-1,767).consumed &&
					!HitTestFullEngineCoopClientPresentationInventory(model,layout,0,layout.covered.top-1).consumed &&
					!HitTestFullEngineCoopClientPresentationInventory(model,layout,screen,767).consumed,
					"background, native unused controls and status consume clicks without terrain leakage");
				// Stock's body region (Interface Panels.cpp SM_BODYINV_X/Y, Interface
				// Items.cpp CAMO_REGION_WIDTH/HEIGHT 75; 11.15). Stock overlaps it
				// with the head pockets; a pocket wins there, the centre is the body.
				const std::int32_t bodyX = !newInventory ? 244 : width == 640 ? 141 : 151;
				const std::int32_t bodyY = newInventory ? 68 : 6;
				CHECK(layout.body.left == layout.panel.left + bodyX && layout.body.top == layout.panel.top + bodyY &&
					layout.body.right == layout.body.left + 75 && layout.body.bottom == layout.body.top + 75,
					"the body region is stock's SM_BODYINV square");
				const auto body = HitTestFullEngineCoopClientPresentationInventory(model,layout,
					(layout.body.left+layout.body.right)/2,(layout.body.top+layout.body.bottom)/2);
				CHECK(body.consumed && body.body && body.slot == NoSlot, "the body's centre is the body region");
				for (std::size_t index = 0; index < layout.slots.size(); ++index)
				{
					const Rect& slot = layout.slots[index];
					if (!slot.valid()) continue;
					const auto hit = HitTestFullEngineCoopClientPresentationInventory(model,layout,slot.left,slot.top);
					CHECK(hit.slot == index && !hit.body, "a pocket click is never a body click, even over the body");
				}
				CHECK(!HitTestFullEngineCoopClientPresentationInventory(model,layout,0,layout.covered.top).body &&
					!HitTestFullEngineCoopClientPresentationInventory(model,layout,layout.body.right,layout.body.top).body,
					"outside the square is no body click (right edge exclusive)");
				// Stock's money button (MONEY_X/Y, 30 by 22), clear of every pocket.
				const std::int32_t moneyX = newInventory ? 185 : 460, moneyY = newInventory ? 5 : 105;
				CHECK(layout.money.left == layout.panel.left + moneyX && layout.money.top == layout.panel.top + moneyY &&
					layout.money.right == layout.money.left + 30 && layout.money.bottom == layout.money.top + 22,
					"the money button is stock's");
				const auto money = HitTestFullEngineCoopClientPresentationInventory(model,layout,layout.money.left,layout.money.top);
				CHECK(money.consumed && money.money && !money.body && money.slot == NoSlot && !body.money &&
					!HitTestFullEngineCoopClientPresentationInventory(model,layout,layout.money.right,layout.money.top).money,
					"a click there is the button's and nothing else's");
				Model invalid = model;
				invalid.inventoryRevision = 0;
				const auto inert = HitTestFullEngineCoopClientPresentationInventory(invalid,layout,
					layout.slots[14].left,layout.slots[14].top);
				CHECK(inert.consumed && inert.slot == NoSlot && !HitTestFullEngineCoopClientPresentationInventory(invalid,layout,
					(layout.body.left+layout.body.right)/2,(layout.body.top+layout.body.bottom)/2).body,
					"incoherent owner model consumes its panel but exposes no operation");
			}
	Layout layout;
	CHECK(BuildFullEngineCoopClientPresentationInventoryLayout(640,480,640,true,layout) &&
		SameRect(layout.slots[5], {124,426,185,448}) &&
		SameRect(layout.slots[14], {433,396,481,416}), "640 hand/pocket match exact native chrome coordinates");
	const auto saved = layout.panel;
	for (auto args : {std::array<int,3>{639,480,640}, {640,239,640}, {640,480,641}, {32768,480,640}})
		CHECK(!BuildFullEngineCoopClientPresentationInventoryLayout(args[0],args[1],args[2],true,layout) &&
			SameRect(layout.panel,saved), "bad screen/layout family preserves prior geometry");
}

// How many of the selected stack hang on the item cursor.
void TestHeldCount()
{
	auto owner = Owner();
	owner.slots[14] = {14,45,9,99,CoopInventorySlotSupport::OrdinarySwappable};
	auto controls = Controls();
	controls.inspectedSlot = NoSlot;
	Model model;
	for (const std::uint8_t held : {std::uint8_t(0),std::uint8_t(1),std::uint8_t(9)})
	{
		controls.heldCount = held;
		CHECK(BuildFullEngineCoopClientPresentationInventoryModel(World(),owner,controls,model) && model.heldCount == held,
			"up to the whole stack can be held");
	}
	controls.heldCount = 10;
	CHECK(!BuildFullEngineCoopClientPresentationInventoryModel(World(),owner,controls,model),
		"more than the stack cannot be held");
	controls.selectedSourceSlot = NoSlot;
	controls.heldCount = 1;
	CHECK(!BuildFullEngineCoopClientPresentationInventoryModel(World(),owner,controls,model),
		"nothing held has no number");
}

void TestInvalidTypedMetricModels()
{
	Layout layout;
	CHECK(BuildFullEngineCoopClientPresentationInventoryLayout(640,480,640,true,layout),
		"canonical metric rejection layout");
	for (unsigned invalid = 0; invalid < 20; ++invalid)
	{
		auto model = GoodModel();
		auto& slot = model.slots[14];
		slot.count = 2;
		slot.firstCondition = 75;
		switch (invalid)
		{
			case 0: slot.statusKind = static_cast<StatusKind>(255); break;
			case 1: slot.resourceTotal = 1; break;
			case 2: slot = {0,0,0,Kind::Empty,StatusKind::Condition,0}; break;
			case 3: slot = {0,0,0,Kind::Empty,StatusKind::Unknown,1}; break;
			case 4: slot.kind = Kind::Unsupported; slot.statusKind = StatusKind::Condition; break;
			case 5: slot.statusKind = StatusKind::Condition; slot.firstCondition = -1; break;
			case 6: slot.statusKind = StatusKind::Condition; slot.firstCondition = 101; break;
			case 7: slot.statusKind = StatusKind::Condition; slot.resourceTotal = 75; break;
			case 8: slot.statusKind = StatusKind::MedicalKitPoints; slot.firstCondition = -1; break;
			case 9: slot.statusKind = StatusKind::MedicalKitPoints; slot.firstCondition = 101; slot.resourceTotal = 101; break;
			case 10: slot.statusKind = StatusKind::MedicalKitPoints; slot.resourceTotal = 74; break;
			case 11: slot.statusKind = StatusKind::MedicalKitPoints; slot.resourceTotal = 176; break;
			case 12: slot.statusKind = StatusKind::ToolKitPoints; slot.firstCondition = -1; break;
			case 13: slot.statusKind = StatusKind::ToolKitPoints; slot.firstCondition = 101; slot.resourceTotal = 101; break;
			case 14: slot.statusKind = StatusKind::ToolKitPoints; slot.resourceTotal = 74; break;
			case 15: slot.statusKind = StatusKind::ToolKitPoints; slot.resourceTotal = 176; break;
			case 16: slot.statusKind = StatusKind::AmmoRounds; slot.firstCondition = -1; slot.resourceTotal = 65534; break;
			case 17: slot.statusKind = StatusKind::AmmoRounds; slot.firstCondition = -1; slot.resourceTotal = 131071; break;
			case 18: slot.statusKind = StatusKind::AmmoRounds; slot.count = 1; slot.resourceTotal = 76; break;
			case 19: slot.statusKind = StatusKind::MedicalKitPoints; slot.count = 1; slot.resourceTotal = 76; break;
		}
		// Clear source/inspection so rejection has to be about the malformed
		// slot's metrics, not an invalid choice of an empty/complex source.
		model.selectedSourceSlot = NoSlot;
		model.inspectedSlot = NoSlot;
		const auto hit = HitTestFullEngineCoopClientPresentationInventory(model,layout,
			layout.slots[14].left,layout.slots[14].top);
		CHECK(hit.consumed && hit.slot == NoSlot, "malformed copied metrics expose no inventory operations");
	}
}

void TestTransferRecipientModel()
{
	const auto initial = World();
	auto source = initial.actors()[0];
	source.id = {6,8};
	source.grid = 99;
	source.presentation.worldXQ8 = 99 * TacticalWorldCellSize * TacticalWorldCoordinateScale;
	TacticalWorldSnapshot world;
	CHECK(TacticalWorldSnapshot::create(initial.epoch(),initial.dimensions(),initial.sector(),initial.turn(),
		{source,initial.actors()[0]},world) == TacticalSnapshotCreateError::None,"two owned mercs for recipient presentation");
	auto controls = Controls();
	controls.selectedSourceSlot = controls.inspectedSlot = NoSlot;
	controls.transferSource = source.id;
	controls.transferItem = 45;
	controls.transferCount = 2;
	Model model;
	CHECK(BuildFullEngineCoopClientPresentationInventoryModel(world,Owner(),controls,model) &&
		model.actor == (TacticalEntityId{7,9}) && model.transferSource == source.id &&
		model.transferItem == 45 &&
		model.transferCount == 2 && model.selectedSourceSlot == NoSlot,
		"recipient model shows recipient slots with separately copied source identity/item, not a fabricated cursor");
	for (unsigned invalid = 0; invalid < 6; ++invalid)
	{
		auto bad = controls;
		switch (invalid)
		{
			case 0: bad.transferSource = bad.actor; break;
			case 1: ++bad.transferSource.incarnation; break;
			case 2: bad.transferItem = 0; break;
			case 3: bad.transferCount = 0; break;
			case 4: bad.selectedSourceSlot = 14; break;
			case 5: bad.inspectedSlot = 14; break;
		}
		CHECK(!BuildFullEngineCoopClientPresentationInventoryModel(world,Owner(),bad,model),
			"invalid source identity/item or source slot accidentally mapped onto recipient inventory fails closed");
	}
}

CoopOwnerInventorySnapshot GroundOwner(bool newInventory = true)
{
	auto owner = Owner(newInventory);
	owner.groundGrid = 100;
	owner.groundLevel = 0;
	owner.groundItems = {
		{{70000,9},{0,45,2,99,CoopInventorySlotSupport::OrdinarySwappable,CoopInventoryStatusKind::MedicalKitPoints,180}},
		{{70001,10},{1,77,2,6,CoopInventorySlotSupport::OrdinarySwappable,CoopInventoryStatusKind::AmmoRounds,12}}};
	return owner;
}

FullEngineCoopClientPresentationInventoryControls GroundControls()
{
	auto controls = Controls();
	controls.selectedSourceSlot = controls.inspectedSlot = NoSlot;
	controls.pickupOpen = true;
	controls.groundItem = {70000,9};
	return controls;
}

void TestGroundPickupModelAndNativeGeometry()
{
	for (const bool newInventory : {false,true})
	{
		auto owner = GroundOwner(newInventory);
		auto controls = GroundControls();
		Model model;
		CHECK(BuildFullEngineCoopClientPresentationInventoryModel(World(),owner,controls,model) &&
			model.pickupOpen && model.groundItem == controls.groundItem && model.groundItemIndex == 0 &&
			model.groundItemCount == 2 && model.groundItemSummary.item == 45 &&
			model.groundItemSummary.count == 2 && model.groundItemSummary.statusKind == StatusKind::MedicalKitPoints &&
			model.groundItemSummary.firstCondition == 99 && model.groundItemSummary.resourceTotal == 180,
			"pickup model copies exact native world-item ID, full-stack typed points and same-tile list position");
		Layout layout;
		CHECK(BuildFullEngineCoopClientPresentationInventoryLayout(640,480,640,newInventory,layout),"stock pickup panel geometry");
		const auto hit = HitTestFullEngineCoopClientPresentationInventory(model,layout,layout.slots[16].left,layout.slots[16].top);
		CHECK(hit.consumed && hit.slot == 16,"pickup preserves exact native destination hit geometry");
		owner.groundItems[0].summary.resourceTotal = 150;
		CHECK(model.groundItemSummary.resourceTotal == 180,"the copied ground summary holds no borrowed mutable item pointer");
		controls.actionsEnabled = false;
		CHECK(BuildFullEngineCoopClientPresentationInventoryModel(World(),owner,controls,model),"busy ground state remains inspectable");
	}
}

void TestGroundPickupShowsAPlainMiscItem()
{
	auto owner = GroundOwner(false);
	owner.groundItems[0].summary = {0,45,1,100,CoopInventorySlotSupport::OrdinarySwappable,
		CoopInventoryStatusKind::Unknown,0};
	const auto controls = GroundControls();
	Model model;
	CHECK(BuildFullEngineCoopClientPresentationInventoryModel(World(),owner,controls,model) && model.pickupOpen &&
		model.groundItemCount == 2 && model.groundItemSummary.item == 45 &&
		model.groundItemSummary.statusKind == StatusKind::Unknown,
		"a can, a letter or another plain misc item on the merc's tile can be looked at and picked up");
}

void TestGroundPickupEmptyTruncatedAndInvalidViews()
{
	auto owner = GroundOwner(false);
	auto controls = GroundControls();
	owner.groundItems.clear();
	controls.groundItem = {};
	Model model;
	CHECK(BuildFullEngineCoopClientPresentationInventoryModel(World(),owner,controls,model) && model.pickupOpen &&
		!model.groundItem.valid() && model.groundItemCount == 0,"known same-tile empty list is an explicit inspectable model");
	for (std::uint16_t index = 0; index < 64; ++index)
		owner.groundItems.push_back({{static_cast<std::uint32_t>(70000 + index),9},
			{index,45,2,99,CoopInventorySlotSupport::OrdinarySwappable,CoopInventoryStatusKind::MedicalKitPoints,180}});
	owner.groundItemsTruncated = true;
	controls.groundItem = owner.groundItems.back().id;
	CHECK(BuildFullEngineCoopClientPresentationInventoryModel(World(),owner,controls,model) &&
		model.groundItemIndex == 63 && model.groundItemCount == 64 && model.groundItemsTruncated,
		"last item of a capped list remains selectable by exact authority ID");
	for (unsigned invalid = 0; invalid < 10; ++invalid)
	{
		auto badOwner = GroundOwner();
		auto badControls = GroundControls();
		switch (invalid)
		{
			case 0: ++badOwner.groundGrid; break;
			case 1: badOwner.groundLevel = 1; break;
			case 2: ++badControls.groundItem.incarnation; break;
			case 3: badControls.groundItem = {}; break;
			case 4: badControls.selectedSourceSlot = 14; break;
			case 5: badControls.inspectedSlot = 14; break;
			case 6: badControls.pickupOpen = false; break;
			case 7: badControls.transferSource = badControls.actor; badControls.transferItem = 45; badControls.transferCount = 1; break;
			case 8: badOwner.groundItems.clear(); badOwner.groundGrid = badOwner.groundLevel = -1; break;
			case 9: badOwner.groundItems[0].summary.support = CoopInventorySlotSupport::UnsupportedComplex; break;
		}
		CHECK(!BuildFullEngineCoopClientPresentationInventoryModel(World(),badOwner,badControls,model),
			"stale tile/floor/ID, unavailable scope, overlapping modes or unsupported ground objects fail closed");
	}
}
}

int main()
{
	TestModel();
	TestTypedMetricsAreCopied();
	TestGeometryAndHits();
	TestHeldCount();
	TestInvalidTypedMetricModels();
	TestTransferRecipientModel();
	TestGroundPickupModelAndNativeGeometry();
	TestGroundPickupShowsAPlainMiscItem();
	TestGroundPickupEmptyTruncatedAndInvalidViews();
	std::printf("passive inventory presentation: %s (%d failures)\n", failures ? "FAIL" : "PASS", failures);
	return failures ? 1 : 0;
}
