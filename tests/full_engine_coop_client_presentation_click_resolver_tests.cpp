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

void TestTerrainClickReturnsAuthorityGrid()
{
	const auto model = Model();
	FullEngineCoopClientPresentationClick click = RetainedClick();
	CHECK(ResolveFullEngineCoopClientPresentationClick(
			model, Layout(), Viewport(), 320, 180, click) &&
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
	CHECK(ResolveFullEngineCoopClientPresentationClick(model, Layout(), viewport, 320, 180, click,
			&ground) && click.kind == ClickKind::WorldGrid && click.grid == 80 * model.dimensions.columns + 80 &&
		click.level == 1, "a click on a raised roof returns its tile and the level in view");
	click = RetainedClick();
	click.level = 1;
	CHECK(ResolveFullEngineCoopClientPresentationClick(model, Layout(), Viewport(), 320, 180, click) &&
		click.level == 0, "without a ground the click is on the ground level");
}

void TestOutsideCoordinatesPreserveOutput()
{
	const auto retained = RetainedClick();
	auto click = retained;
	CHECK(!ResolveFullEngineCoopClientPresentationClick(
			Model(), Layout(), Viewport(), 700, 400, click) &&
		SameClick(click, retained),
		"a point outside the view fails without changing output");

	auto outsideWorld = Viewport();
	outsideWorld.renderCenterWorldX = 0;
	outsideWorld.renderCenterWorldY = 0;
	click = retained;
	CHECK(!ResolveFullEngineCoopClientPresentationClick(
			Model(), Layout(), outsideWorld, 0, 200, click) &&
		SameClick(click, retained),
		"a valid viewport point outside authority world bounds is transactional");
}

void TestMalformedInputsAreRejected()
{
	const auto retained = RetainedClick();
	const auto rejected = [&](const FullEngineCoopClientPassiveUiModel& model,
		const FullEngineCoopClientPassiveUiLayout& layout,
		const FullEngineCoopClientPresentationViewportTransform& viewport,
		const char* message) {
		auto click = retained;
		CHECK(!ResolveFullEngineCoopClientPresentationClick(
			model, layout, viewport, 10, 10, click) &&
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
}

// HandleCoopClientRadarInput has every click on the radar; where it covers the view a
// point on it is never the tile underneath.
void TestTheRadarIsNoTile()
{
	auto viewport = Viewport();
	viewport.viewportRight = 800;
	auto click = RetainedClick();
	CHECK(!ResolveFullEngineCoopClientPresentationClick(Model(), Layout(), viewport, 720, 60, click) &&
		!ResolveFullEngineCoopClientPresentationClick(Model(), Layout(), viewport, 640, 0, click) &&
		SameClick(click, RetainedClick()), "a click on the radar walks nobody");
	CHECK(ResolveFullEngineCoopClientPresentationClick(Model(), Layout(), viewport, 639, 60, click) &&
		click.kind == ClickKind::WorldGrid, "a point beside it is the view's");
}
}

int main()
{
	TestTerrainClickReturnsAuthorityGrid();
	TestTheRadarIsNoTile();
	TestTerrainClickKnowsTheGroundAndTheLevelInView();
	TestOutsideCoordinatesPreserveOutput();
	TestMalformedInputsAreRejected();
	if (Failures != 0)
	{
		std::printf("%d full-engine co-op click-resolver test(s) failed\n",
			Failures);
		return 1;
	}
	std::printf("full-engine co-op presentation click-resolver tests passed\n");
	return 0;
}
