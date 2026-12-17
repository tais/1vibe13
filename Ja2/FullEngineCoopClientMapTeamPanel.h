#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_TEAM_PANEL_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_TEAM_PANEL_H

#include "FullEngineCoopClientMapTeam.h"

#include <array>
#include <cstddef>
#include <cstdint>

// Stock's team list on the co-op client's strategic map (S2a): the list's
// picture (newgoldpiece3*.sti), its six sort buttons, and a row per merc with
// stock's columns, colours, training bar, sleep icon, selected arrows and the
// destination glow (mapscreen.cpp RenderTeamRegionBackground,
// DisplayCharacterList, DrawAssignment, HighLightDestLine,
// DisplayIconsForMercsAsleep; Map Screen Interface.cpp
// HandleDisplayOfSelectedMercArrows). Drawn into the frame buffer every frame
// from the view the Screen builds; the client never runs the stock map screen.
inline constexpr std::size_t FullEngineCoopClientMapTeamMostRows = 57;  // the wide layout's rows

struct FullEngineCoopClientMapTeamRow
{
	// Stock's column texts, null-terminated (the Screen's stock strings).
	const wchar_t* name = nullptr;
	const wchar_t* assignment = nullptr;
	const wchar_t* location = nullptr;
	const wchar_t* destination = nullptr;
	const wchar_t* departure = nullptr;
	FullEngineCoopClientMapTeam::Colour colour = FullEngineCoopClientMapTeam::Colour::Away;
	bool assignmentRed = false;                // the assignment-done flash
	FullEngineCoopClientMapTeam::Departure::Shade departureShade = FullEngineCoopClientMapTeam::Departure::Shade::Row;
	bool asleep = false;                       // the sleep icon
	bool arrow = false;                        // the selected arrow
	bool glow = false;                         // inside the destination glow
	bool sleepGlow = false, contractGlow = false;  // the sleep and contract cells' glows (S2b)
	bool assignGlow = false;                       // the assignment cell's glow (S2c)
	std::uint16_t progress = 0, progressMax = 0;  // the training bar (max 0: none)
};

struct FullEngineCoopClientMapTeamView
{
	std::array<FullEngineCoopClientMapTeamRow, FullEngineCoopClientMapTeamMostRows> rows{};
	std::size_t rowCount = 0;          // rows shown, from the list's top
	std::int32_t pressedSort = -1;     // the sort button held down
	std::int32_t glow = 5;             // GlowColorsA's index
	std::int32_t sleepGlow = 5, contractGlow = 0;  // the same, for the sleep and contract cells
	std::int32_t assignGlow = 5;                   // and the assignment cell
};

enum class FullEngineCoopClientMapTeamPart : std::uint8_t
{
	None, List, Name, Assignment, Sleep, Location, Destination, Departure, Sort
};

struct FullEngineCoopClientMapTeamHit
{
	FullEngineCoopClientMapTeamPart part = FullEngineCoopClientMapTeamPart::None;
	std::size_t row = 0;      // the shown row, for the columns
	std::uint8_t button = 0;  // for Sort
};

struct FullEngineCoopClientMapTeamRect
{
	std::int32_t x = 0, y = 0, width = 0, height = 0;
};

// What the last frame drew, for the test client.
struct FullEngineCoopClientMapTeamDrawnRow
{
	std::array<wchar_t, 32> name{}, assignment{}, location{}, destination{}, departure{};
	std::uint8_t colour = 0, assignmentColour = 0, departureColour = 0;  // stock font colours
	bool asleep = false, arrow = false, glow = false, sleepGlow = false, contractGlow = false, assignGlow = false;
	std::int32_t bar = -1;  // the training bar's width, or -1
};
struct FullEngineCoopClientMapTeamDrawn
{
	std::uint64_t frames = 0;
	std::size_t rowCount = 0;
	std::array<FullEngineCoopClientMapTeamDrawnRow, FullEngineCoopClientMapTeamMostRows> rows{};
	std::array<std::uint16_t, FullEngineCoopClientMapTeam::SortButtons> sortFrames{};
	std::int32_t glow = -1;  // the glow's colour index when one was drawn
	std::int32_t sleepGlow = -1, contractGlow = -1;  // the same, for the sleep and contract cells
	std::int32_t assignGlow = -1;                    // and the assignment cell
};

// Loads the list's stock pictures once and sets its layout; false (logged) leaves it off.
bool FullEngineCoopClientMapTeamReady() noexcept;
// The rows stock shows at this resolution (maxNumberOfMercVisibleInStrategyList).
std::size_t FullEngineCoopClientMapTeamShown() noexcept;
void RenderFullEngineCoopClientMapTeam(const FullEngineCoopClientMapTeamView& view) noexcept;
// What a screen point is over: a sort button, a row's column, elsewhere on the list, or off it.
FullEngineCoopClientMapTeamHit FullEngineCoopClientMapTeamAt(std::int32_t x, std::int32_t y) noexcept;
bool FullEngineCoopClientMapTeamCell(FullEngineCoopClientMapTeamPart part, std::size_t row,
	FullEngineCoopClientMapTeamRect& rect) noexcept;
bool FullEngineCoopClientMapTeamSortButton(std::uint8_t button, FullEngineCoopClientMapTeamRect& rect) noexcept;
bool FullEngineCoopClientMapTeamRegion(FullEngineCoopClientMapTeamRect& rect) noexcept;
// Stock's character panel box (UI_CHARPANEL; in the wide layout with the
// inventory box below it), which the co-op client leaves to its status text.
bool FullEngineCoopClientMapTeamStatusBox(FullEngineCoopClientMapTeamRect& rect) noexcept;
// Stock's font colours for the model's.
std::uint8_t FullEngineCoopClientMapTeamFontColour(FullEngineCoopClientMapTeam::Colour colour) noexcept;
const FullEngineCoopClientMapTeamDrawn& GetFullEngineCoopClientMapTeamDrawn() noexcept;

#endif
