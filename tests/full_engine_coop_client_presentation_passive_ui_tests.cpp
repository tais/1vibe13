#include "Ja2/FullEngineCoopClientPresentationPassiveUi.h"

#include <cstdio>
#include <cstring>
#include <utility>

namespace
{
using Layout = FullEngineCoopClientPassiveUiLayout;
using Result = FullEngineCoopClientPassiveUiResult;
using Render = FullEngineCoopClientPassiveUiRenderResult;
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, m); } } while (0)

TacticalWorldSnapshot World(std::uint64_t generation, bool loaded = true)
{
	TacticalSectorSnapshot sector{9, 10, 0, loaded};
	if (loaded) CHECK(AssignTacticalMapAssetKey(sector.mapAssetKey, "A9.dat", 7), "fixture map key is valid");
	TacticalWorldSnapshot snapshot;
	CHECK(TacticalWorldSnapshot::create(generation, {20, 10}, sector,
		TacticalTurnSnapshot{true, true, 0, 1}, {}, {}, snapshot) ==
		TacticalSnapshotCreateError::None, "fixture snapshot is valid");
	return snapshot;
}

Layout Place()
{
	return {1280, 720, {240, 600, 1040, 720}, {1170, 613, 1258, 657}};
}

struct FakeServices
{
	int overlays = 0;
	bool overlaySucceeds = true;
	FullEngineCoopClientPassiveUiModel drawn;
	Layout where;

	static bool Overlay(const FullEngineCoopClientPassiveUiModel& model, const Layout& layout,
		void* context) noexcept
	{
		auto& self = *static_cast<FakeServices*>(context);
		++self.overlays;
		self.drawn = model;
		self.where = layout;
		return self.overlaySucceeds;
	}
	FullEngineCoopClientPassiveUiServices services() { return {Overlay, this}; }
};

FullEngineCoopClientHoverLabel Label()
{
	FullEngineCoopClientHoverLabel label;
	label.actor = {1, 4};
	label.life = 40;
	label.maximumLife = 80;
	return label;
}

void TestLabelAndNumbersAreDrawnOnce()
{
	FakeServices fake;
	FullEngineCoopClientPresentationPassiveUi ui(fake.services());
	CHECK(!ui.ready() && ui.render() == Render::NotReady && fake.overlays == 0, "nothing before there is a world");
	CHECK(ui.synchronize(World(7), Place()) == Result::Success && ui.ready() && ui.model().worldGeneration == 7 &&
		ui.model().dimensions.columns == 20 && ui.model().dimensions.rows == 10 &&
		!ui.model().hover.actor.valid() && ui.model().damage.count == 0,
		"the first picture of the battle has nobody under the mouse and nobody hurt");
	FullEngineCoopClientPassiveDamageNumbers damage;
	damage.count = 2;
	damage.numbers[0] = {{1, 4}, 300, 200, 12, false};
	damage.numbers[1] = {{2, 5}, 340, 210, -6, true};
	ui.updateHover(Label());
	ui.updateDamage(damage);
	CHECK(ui.render() == Render::Success && fake.overlays == 1 && fake.drawn.hover.actor == (TacticalEntityId{1, 4}) &&
		fake.drawn.hover.life == 40 && fake.drawn.damage.count == 2 && fake.drawn.damage.numbers[0].damage == 12 &&
		fake.drawn.damage.numbers[1].hidden, "one overlay for one frame, with the label and the numbers");
	CHECK(ui.synchronize(World(7), Place()) == Result::Success && !ui.model().hover.actor.valid() &&
		ui.model().damage.count == 0, "those of the picture before are not about the next one");
}

// Stock's merc panel is higher than its team panel and has the radar in another place;
// what floats over the battle goes along.
void TestPlaceGoesAlongWithStocksPanel()
{
	FakeServices fake;
	FullEngineCoopClientPresentationPassiveUi ui(fake.services());
	CHECK(!ui.updatePanel(Place()), "nothing to change before there is a world");
	CHECK(ui.synchronize(World(40), Place()) == Result::Success, "over the team panel");
	auto merc = Place();
	merc.panel.top -= 20;
	merc.radar.top -= 20;
	merc.radar.bottom -= 20;
	CHECK(ui.updatePanel(merc) && ui.layout().panel.top == merc.panel.top &&
		ui.render() == Render::Success && fake.where.panel.top == merc.panel.top &&
		fake.where.radar.top == merc.radar.top, "over the merc panel");
	auto bad = merc;
	bad.panel.bottom = bad.screenHeight + 1;
	CHECK(!ui.updatePanel(bad) && ui.layout().panel.bottom == merc.panel.bottom, "a place off the screen is refused");
}

void TestWhatCannotBeDrawnIsTold()
{
	FakeServices fake;
	FullEngineCoopClientPresentationPassiveUi ui(fake.services());
	auto narrow = Place();
	narrow.panel.right = narrow.panel.left + FullEngineCoopClientPassiveUiMinimumPanelWidth - 1;
	auto low = Place();
	low.panel.top = low.panel.bottom - FullEngineCoopClientPassiveUiMinimumPanelHeight + 1;
	CHECK(ui.synchronize(World(7), narrow) == Result::InvalidInput &&
		ui.synchronize(World(7), low) == Result::InvalidInput && !ui.ready(),
		"a panel smaller than stock's smallest is refused");
	CHECK(ui.synchronize(World(7, false), Place()) == Result::InvalidSnapshot && !ui.ready(),
		"nor is there anything over a sector that is not there");
	CHECK(ui.synchronize(World(7), Place()) == Result::Success, "the picture of the battle");
	fake.overlaySucceeds = false;
	CHECK(ui.render() == Render::OverlayFailure && fake.overlays == 1 &&
		ui.lastRenderResult() == Render::OverlayFailure, "what could not be drawn is told");
	ui.teardown();
	ui.teardown();
	CHECK(!ui.ready() && ui.render() == Render::NotReady && fake.overlays == 1, "and nothing after the battle");
	FullEngineCoopClientPresentationPassiveUi none(FullEngineCoopClientPassiveUiServices{});
	CHECK(none.synchronize(World(7), Place()) == Result::InvalidInput && !none.ready(), "nothing to draw with");
}
}

int main()
{
	TestLabelAndNumbersAreDrawnOnce();
	TestPlaceGoesAlongWithStocksPanel();
	TestWhatCannotBeDrawnIsTold();
	if (failures == 0)
		std::printf("full-engine co-op passive overlay tests passed\n");
	return failures == 0 ? 0 : 1;
}
