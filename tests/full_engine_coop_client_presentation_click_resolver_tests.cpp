#include <Ja2/FullEngineCoopClientPresentationClickResolver.h>
#include <Ja2/FullEngineCoopClientPresentationInput.h>
#include <Ja2/FullEngineCoopClientPresentationPassiveUi.h>

#include <cstdio>

namespace
{
int Failures = 0;

#define CHECK(condition, message) do { \
	if (!(condition)) { \
		std::printf("FAIL: %s\n", message); \
		++Failures; \
	} \
} while (false)

using ClickKind = FullEngineCoopClientPresentationClickKind;

FullEngineCoopClientPassiveUiLayout Layout()
{
	return {800, 480, {0, 0, 640, 120}, {640, 0, 800, 120}};
}

FullEngineCoopClientPresentationViewportTransform Viewport()
{
	return {0, 0, 640, 360, 320, 180, 800, 800, 0, 0};
}

FullEngineCoopClientPresentationRadarTransform Radar()
{
	return {640, 0, 800, 120, 0.1, 0.1, 800, -1000};
}

FullEngineCoopClientPassiveUiModel Model()
{
	FullEngineCoopClientPassiveUiModel model;
	model.worldGeneration = 7;
	model.dimensions = {160, 160};
	return model;
}

FullEngineCoopClientPresentationClick RetainedClick()
{
	FullEngineCoopClientPresentationClick click;
	click.kind = ClickKind::WorldGrid;
	click.actor = {77, 777};
	click.grid = 7777;
	return click;
}

bool SameClick(const FullEngineCoopClientPresentationClick& left,
	const FullEngineCoopClientPresentationClick& right)
{
	return left.kind == right.kind && left.actor == right.actor &&
		left.grid == right.grid;
}

void TestLootOverlayPreservesSurfacePriorityAndElevatedIdentity()
{
	auto model = Model(); auto viewport = Viewport();
	FullEngineCoopClientPresentationLootModel loot;
	loot.context.actor = {1,101}; loot.viewport = {0,0,800,360};
	loot.count = 1; loot.markers[0] = {1234,320,180,1,true};
	FullEngineCoopClientPresentationClick click;
	CHECK(ResolveFullEngineCoopClientPresentationClick(model,Layout(),Radar(),viewport,
		320,180,click,&loot) && click.kind == ClickKind::WorldGrid && click.hasLoot &&
		click.grid == 80*160+80 && click.loot.grid == 1234 && click.loot.level == 1,
		"exact marker identity and raw terrain inverse remain separate semantic fields");
	viewport.viewportRight = 800; loot.markers[0].x = 720; loot.markers[0].y = 60;
	CHECK(ResolveFullEngineCoopClientPresentationClick(model,Layout(),Radar(),viewport,
		720,60,click,&loot) && click.kind == ClickKind::RadarGrid && !click.hasLoot,
		"radar wins over a simultaneously hittable loot marker");
	loot.captionRect = {200,200,400,214};
	const auto retained = RetainedClick(); click = retained;
	CHECK(!ResolveFullEngineCoopClientPresentationClick(model,Layout(),Radar(),viewport,
		250,205,click,&loot) && SameClick(click,retained),
		"visible overlay caption consumes a click instead of generating movement");
	loot.captionRect = {}; viewport = Viewport();
	viewport.renderCenterWorldX = viewport.renderCenterWorldY = 0;
	loot.markers[0].x = 10; loot.markers[0].y = 200;
	CHECK(ResolveFullEngineCoopClientPresentationClick(model,Layout(),Radar(),viewport,
		10,200,click,&loot) && click.kind == ClickKind::WorldGrid && click.hasLoot &&
		click.grid == -1 && click.loot.grid == 1234,
		"elevated valid marker remains clickable where ground-plane inverse lies outside world");
}

void TestTerrainClickReturnsAuthorityGrid()
{
	const auto model = Model();
	FullEngineCoopClientPresentationClick click = RetainedClick();
	CHECK(ResolveFullEngineCoopClientPresentationClick(
			model, Layout(), Radar(), Viewport(), 320, 180, click) &&
		click.kind == ClickKind::WorldGrid && !click.actor.valid() &&
		click.grid == 80 * model.dimensions.columns + 80,
		"a point of the view returns the authority row-major grid");
}

void TestTerrainClickKnowsTheGroundAndTheLevelInView()
{
	const auto model = Model();
	auto viewport = Viewport();
	viewport.renderHeight = 80 + 50;
	std::uint16_t plateau = 80;
	const auto height = [](std::int32_t, std::uint16_t& output, void* context) noexcept {
		output = *static_cast<const std::uint16_t*>(context);
		return true;
	};
	const FullEngineCoopClientPresentationGround ground{height, &plateau, 1, 50};
	FullEngineCoopClientPresentationClick click = RetainedClick();
	CHECK(ResolveFullEngineCoopClientPresentationClick(model, Layout(), Radar(), viewport, 320, 180, click, nullptr,
			&ground) && click.kind == ClickKind::WorldGrid && click.grid == 80 * model.dimensions.columns + 80 &&
		click.level == 1, "a click on a raised roof returns its tile and the level in view");
	click = RetainedClick();
	click.level = 1;
	CHECK(ResolveFullEngineCoopClientPresentationClick(model, Layout(), Radar(), Viewport(), 320, 180, click) &&
		click.level == 0, "without a ground the click is on the ground level");
}

void TestOutsideCoordinatesPreserveOutput()
{
	const auto retained = RetainedClick();
	auto click = retained;
	CHECK(!ResolveFullEngineCoopClientPresentationClick(
			Model(), Layout(), Radar(), Viewport(), 700, 400, click) &&
		SameClick(click, retained),
		"a point outside the view fails without changing output");

	auto outsideWorld = Viewport();
	outsideWorld.renderCenterWorldX = 0;
	outsideWorld.renderCenterWorldY = 0;
	click = retained;
	CHECK(!ResolveFullEngineCoopClientPresentationClick(
			Model(), Layout(), Radar(), outsideWorld, 0, 200, click) &&
		SameClick(click, retained),
		"a valid viewport point outside authority world bounds is transactional");
}

void TestMalformedInputsFailBeforeEitherHitPath()
{
	const auto retained = RetainedClick();
	const auto rejected = [&](const FullEngineCoopClientPassiveUiModel& model,
		const FullEngineCoopClientPassiveUiLayout& layout,
		const FullEngineCoopClientPresentationViewportTransform& viewport,
		const char* message) {
		auto click = retained;
		CHECK(!ResolveFullEngineCoopClientPresentationClick(
			model, layout, Radar(), viewport, 10, 10, click) &&
			SameClick(click, retained), message);
	};

	auto malformedModel = Model();
	malformedModel.worldGeneration = 0;
	rejected(malformedModel, Layout(), Viewport(),
		"zero owned world generation is rejected transactionally");
	malformedModel = Model();
	malformedModel.dimensions = {};
	rejected(malformedModel, Layout(), Viewport(),
		"invalid authority dimensions are rejected transactionally");
	auto malformedLayout = Layout();
	malformedLayout.panel.right =
		FullEngineCoopClientPassiveUiMinimumPanelWidth - 1;
	rejected(Model(), malformedLayout, Viewport(),
		"a panel smaller than stock's smallest is rejected");
	auto malformedViewport = Viewport();
	malformedViewport.viewportRight = malformedViewport.viewportLeft;
	rejected(Model(), Layout(), malformedViewport,
		"an invalid view is rejected");

	auto malformedRadar = Radar();
	malformedRadar.scaleX = 0.0;
	auto click = retained;
	CHECK(!ResolveFullEngineCoopClientPresentationClick(
			Model(), Layout(), malformedRadar, Viewport(), 10, 10, click) &&
		SameClick(click, retained),
		"invalid radar state is rejected");
	malformedRadar = Radar();
	malformedRadar.radarLeft += 1;
	click = retained;
	CHECK(!ResolveFullEngineCoopClientPresentationClick(
			Model(), Layout(), malformedRadar, Viewport(), 10, 10, click) &&
		SameClick(click, retained),
		"radar transform must match the exact drawn passive layout");
}

void TestRadarPrecedenceAndExactGrid()
{
	auto viewport = Viewport();
	viewport.viewportRight = 800;
	FullEngineCoopClientPresentationClick click = RetainedClick();
	CHECK(ResolveFullEngineCoopClientPresentationClick(
			Model(), Layout(), Radar(), viewport, 720, 60, click) &&
		click.kind == ClickKind::RadarGrid && !click.actor.valid() &&
		click.grid == 80 * 160 + 80,
		"passive radar wins over overlapping terrain and returns an authority grid");

	const auto layout = Layout();
	auto radar = Radar();
	radar.markerOriginX = 100000;
	radar.markerOriginY = 100000;
	click = RetainedClick();
	CHECK(!ResolveFullEngineCoopClientPresentationClick(
			Model(), layout, radar, viewport, 640, 0, click) &&
		SameClick(click, RetainedClick()),
		"an in-radar point outside the authority map is consumed instead of falling through to movement");
}
}

int main()
{
	TestTerrainClickReturnsAuthorityGrid();
	TestRadarPrecedenceAndExactGrid();
	TestTerrainClickKnowsTheGroundAndTheLevelInView();
	TestOutsideCoordinatesPreserveOutput();
	TestMalformedInputsFailBeforeEitherHitPath();
	TestLootOverlayPreservesSurfacePriorityAndElevatedIdentity();
	if (Failures != 0)
	{
		std::printf("%d full-engine co-op click-resolver test(s) failed\n",
			Failures);
		return 1;
	}
	std::printf("full-engine co-op presentation click-resolver tests passed\n");
	return 0;
}
