#include "DedicatedCoopLamps.h"
#include "TacticalWorldAdapter.h"
#include "lighting.h"
#include "worlddef.h"
#include <algorithm>
#include <cstring>

namespace
{
constexpr std::uint8_t NoShape = 0xff;
static_assert(MAX_LIGHT_TEMPLATES <= CoopSession::MaximumCoopLampShapes,
	"every light file the game keeps in memory needs a shape");

bool Burns(const LIGHT_SPRITE& light) noexcept
{
	return (light.uiFlags & (LIGHT_SPR_ACTIVE | LIGHT_SPR_ON)) == (LIGHT_SPR_ACTIVE | LIGHT_SPR_ON) &&
		!(light.uiFlags & (MERC_LIGHT | LIGHT_FLASH)) &&
		light.iTemplate >= 0 && light.iTemplate < MAX_LIGHT_TEMPLATES &&
		light.iX >= 0 && light.iX < WORLD_COLS && light.iY >= 0 && light.iY < WORLD_ROWS;
}
}

const char* CaptureDedicatedCoopLamps(CoopSession::CoopLamps& output) noexcept
{
	output = {};
	if (!IsJa2TacticalWorldLoaded()) return nullptr;
	const auto& world = CaptureJa2TacticalWorld();
	if (!world.loaded || !world.worldGeneration) return nullptr;
	output.loaded = true;
	output.worldGeneration = world.worldGeneration;
	output.sectorX = world.sector.x; output.sectorY = world.sector.y; output.sectorZ = world.sector.z;

	// The light files in use, by name. A name the wire does not take (none of
	// the game's own) leaves its lamps out.
	std::array<bool, MAX_LIGHT_TEMPLATES> used{};
	for (const LIGHT_SPRITE& light : LightSprites)
		if (Burns(light)) used[static_cast<std::size_t>(light.iTemplate)] = true;
	struct Shape { CoopSession::CoopLampShapeName name{}; std::uint8_t file = 0; };
	std::array<Shape, MAX_LIGHT_TEMPLATES> shapes{};
	for (std::size_t file = 0; file < used.size(); ++file)
	{
		if (!used[file] || pLightNames[file] == nullptr) continue;
		Shape& shape = shapes[output.shapeCount];
		shape = {};
		const std::size_t length = std::strlen(pLightNames[file]);
		if (length >= shape.name.size()) continue;
		std::memcpy(shape.name.data(), pLightNames[file], length);
		shape.file = static_cast<std::uint8_t>(file);
		if (CoopSession::ValidCoopLampShapeName(shape.name)) ++output.shapeCount;
	}
	std::sort(shapes.begin(), shapes.begin() + output.shapeCount, [](const Shape& a, const Shape& b) {
		return std::strcmp(a.name.data(), b.name.data()) < 0; });
	std::array<std::uint8_t, MAX_LIGHT_TEMPLATES> shapeOf{};
	shapeOf.fill(NoShape);
	for (std::uint8_t shape = 0; shape < output.shapeCount; ++shape)
	{
		output.shapes[shape] = shapes[shape].name;
		shapeOf[shapes[shape].file] = shape;
	}

	std::size_t count = 0;
	for (const LIGHT_SPRITE& light : LightSprites)
	{
		if (!Burns(light) || shapeOf[static_cast<std::size_t>(light.iTemplate)] == NoShape) continue;
		if (count == output.lamps.size())
		{
			output.unavailable = true;
			output.shapeCount = 0;
			output.shapes.fill({});
			output.lamps.fill({});
			return "more lamps burn than the record carries";
		}
		output.lamps[count++] = {static_cast<std::uint16_t>(light.iX), static_cast<std::uint16_t>(light.iY),
			shapeOf[static_cast<std::size_t>(light.iTemplate)], (light.uiFlags & LIGHT_SPR_ONROOF) != 0};
	}
	// Two equal lamps on one tile give no more light than one.
	const auto first = output.lamps.begin(), last = first + static_cast<std::ptrdiff_t>(count);
	std::sort(first, last);
	const auto end = std::unique(first, last);
	std::fill(end, last, CoopSession::CoopLamp{});
	output.count = static_cast<std::uint16_t>(end - first);
	return nullptr;
}
