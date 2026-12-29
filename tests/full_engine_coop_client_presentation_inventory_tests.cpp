#include "Ja2/FullEngineCoopClientPresentationInventory.h"

#include <array>
#include <cstdio>

namespace
{
using Layout = FullEngineCoopClientPresentationInventoryLayout;
using Rect = FullEngineCoopClientPassiveUiRect;
constexpr auto NoSlot = FullEngineCoopClientInventoryNoSlot;
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (false)

bool SameRect(const Rect& a, const Rect& b)
{
	return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}

// Where stock's merc panel has things goes by the screen and the kind of inventory alone:
// never by what is in the pockets or hangs on the item cursor.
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
				constexpr std::size_t Pockets = 55;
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
						const auto hit = HitTestFullEngineCoopClientPresentationInventory(layout,Pockets,point[0],point[1]);
						CHECK(hit.consumed && hit.slot == index, "slot corners resolve exact dense authority indices");
					}
					CHECK(HitTestFullEngineCoopClientPresentationInventory(layout,Pockets,slot.right,slot.top).slot != index,
						"right boundary is exclusive");
				}
				CHECK(HitTestFullEngineCoopClientPresentationInventory(layout,Pockets,0,layout.covered.top).consumed &&
					HitTestFullEngineCoopClientPresentationInventory(layout,Pockets,0,layout.covered.top).slot == NoSlot &&
					HitTestFullEngineCoopClientPresentationInventory(layout,Pockets,screen-1,767).consumed &&
					!HitTestFullEngineCoopClientPresentationInventory(layout,Pockets,0,layout.covered.top-1).consumed &&
					!HitTestFullEngineCoopClientPresentationInventory(layout,Pockets,screen,767).consumed,
					"background, native unused controls and status consume clicks without terrain leakage");
				// Stock's body region (Interface Panels.cpp SM_BODYINV_X/Y, Interface
				// Items.cpp CAMO_REGION_WIDTH/HEIGHT 75; 11.15). Stock overlaps it
				// with the head pockets; a pocket wins there, the centre is the body.
				const std::int32_t bodyX = !newInventory ? 244 : width == 640 ? 141 : 151;
				const std::int32_t bodyY = newInventory ? 68 : 6;
				CHECK(layout.body.left == layout.panel.left + bodyX && layout.body.top == layout.panel.top + bodyY &&
					layout.body.right == layout.body.left + 75 && layout.body.bottom == layout.body.top + 75,
					"the body region is stock's SM_BODYINV square");
				const auto body = HitTestFullEngineCoopClientPresentationInventory(layout,Pockets,
					(layout.body.left+layout.body.right)/2,(layout.body.top+layout.body.bottom)/2);
				CHECK(body.consumed && body.body && body.slot == NoSlot, "the body's centre is the body region");
				for (std::size_t index = 0; index < layout.slots.size(); ++index)
				{
					const Rect& slot = layout.slots[index];
					if (!slot.valid()) continue;
					const auto hit = HitTestFullEngineCoopClientPresentationInventory(layout,Pockets,slot.left,slot.top);
					CHECK(hit.slot == index && !hit.body, "a pocket click is never a body click, even over the body");
				}
				CHECK(!HitTestFullEngineCoopClientPresentationInventory(layout,Pockets,0,layout.covered.top).body &&
					!HitTestFullEngineCoopClientPresentationInventory(layout,Pockets,layout.body.right,layout.body.top).body,
					"outside the square is no body click (right edge exclusive)");
				// Stock's money button (MONEY_X/Y, 30 by 22), clear of every pocket.
				const std::int32_t moneyX = newInventory ? 185 : 460, moneyY = newInventory ? 5 : 105;
				CHECK(layout.money.left == layout.panel.left + moneyX && layout.money.top == layout.panel.top + moneyY &&
					layout.money.right == layout.money.left + 30 && layout.money.bottom == layout.money.top + 22,
					"the money button is stock's");
				const auto money = HitTestFullEngineCoopClientPresentationInventory(layout,Pockets,layout.money.left,layout.money.top);
				CHECK(money.consumed && money.money && !money.body && money.slot == NoSlot && !body.money &&
					!HitTestFullEngineCoopClientPresentationInventory(layout,Pockets,layout.money.right,layout.money.top).money,
					"a click there is the button's and nothing else's");
				// A merc with fewer pockets than the panel has places for.
				const auto missing = HitTestFullEngineCoopClientPresentationInventory(layout,14,
					layout.slots[14].left,layout.slots[14].top);
				CHECK(missing.consumed && missing.slot == NoSlot && !missing.body && !missing.money,
					"a place without a pocket takes the click and means nothing");
				Layout moved = layout;
				++moved.slots[14].left;
				CHECK(!HitTestFullEngineCoopClientPresentationInventory(moved,Pockets,
					layout.slots[15].left,layout.slots[15].top).consumed, "a layout that is not stock's has no places");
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
}

int main()
{
	TestGeometryAndHits();
	std::printf("the places of stock's merc panel: %s (%d failures)\n", failures ? "FAIL" : "PASS", failures);
	return failures ? 1 : 0;
}
