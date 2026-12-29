#ifndef COOP_CLIENT_MAP_CHARACTER_H
#define COOP_CLIENT_MAP_CHARACTER_H

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <cstdint>

// Stock's character panel at the left of the strategic map: the portrait and the names, the
// stats with their bars, life, energy and morale, the item in the hand, the assignment, the
// contract, the salary and the deposit. Stock's own code draws it (mapscreen.cpp,
// RenderCharacterInfoBackground, DrawFace, HandleCharBarRender) out of the people
// CoopClientMapPeople.h keeps in stock's list, and says its tooltips.
//
// The Screen clears the whole picture for every frame, and stock's panel only draws what
// changed; so this keeps the panel as it was, with and without the face's movements.
enum class CoopClientMapCharacterPart : std::uint8_t { None, Panel, Face, Hand, Contract, Previous, Next };

struct CoopClientMapCharacterView
{
	// ShowCoopClientMapPeople's answer in this frame.
	bool changed = false;
	// The contract button works, and the arrows from merc to merc.
	bool contract = false, step = false;
	// Stock's pre-battle panel is up: it leaves the panel empty.
	bool covered = false;
	// Something lies over the map and has the mouse.
	bool mouseElsewhere = false;
	// The button the mouse holds down.
	CoopClientMapCharacterPart pressed = CoopClientMapCharacterPart::None;
	std::int32_t mouseX = -1, mouseY = -1;
};

// False when a picture is missing here: the Screen keeps its column of text.
bool CoopClientMapCharacterReady() noexcept;
// Into the frame buffer. False: nothing is drawn, and nothing stays of the panel.
bool RenderCoopClientMapCharacter(const CoopClientMapCharacterView& view) noexcept;
// CloseCoopClientMapPeople calls it: without the people there is nothing to draw.
void CloseCoopClientMapCharacter() noexcept;
// Whoever draws over stock's save buffer there, or changes a switch of stock's that the
// panel shows (the open inventory), has it drawn anew.
void CoopClientMapCharacterDirty() noexcept;

bool CoopClientMapCharacterShown() noexcept;
CoopClientMapCharacterPart CoopClientMapCharacterAt(std::int32_t x, std::int32_t y) noexcept;
// The part's place, both corners inside. For the installed test, too.
struct CoopClientMapCharacterPlace { std::int32_t left = 0, top = 0, right = 0, bottom = 0; };
bool CoopClientMapCharacterPlaceOf(CoopClientMapCharacterPart part, CoopClientMapCharacterPlace& place) noexcept;
// Stock's tooltip for what is there, and the corner stock hangs it on; null for none.
const wchar_t* CoopClientMapCharacterTip(std::int32_t x, std::int32_t y, std::int32_t& left, std::int32_t& top) noexcept;

// The merc's inventory over the panel's foot is another part of the client. While it has
// bound itself the item in the hand and a right click on the face open it, as in stock;
// before that they do nothing.
using CoopClientMapInventoryHost = void (*)(TacticalEntityId merc);
void BindCoopClientMapInventory(CoopClientMapInventoryHost host) noexcept;
bool ToggleCoopClientMapInventory(TacticalEntityId merc) noexcept;

// Stock's red glow around the item in the hand (GlowItem): black to red and back, a step
// every 70 ms from the moment the mouse came.
constexpr std::int32_t CoopClientMapGlowShade(std::uint64_t sinceMs) noexcept
{
	const auto step = static_cast<std::int32_t>(sinceMs / 70 % 20);
	return step <= 10 ? step : 20 - step;
}

#endif
