#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_BATTLE_PANEL_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_BATTLE_PANEL_H

#include "FullEngineCoopClientMapBattle.h"

#include <array>
#include <cstddef>
#include <cstdint>

// Stock's pre-battle panel on the co-op client's strategic map (S4a): the
// panel's picture for each screen resolution (PreBattlePanel*.sti), its
// header with the title bar pieces, the battle's sector and counts, the two
// merc lists, and its three buttons (PreBattleButton.sti) with stock's
// labels, as RenderPreBattleInterface, RenderPBHeader and the button system
// draw them. Drawn into the frame buffer every frame from the view the Screen
// builds (the Screen supplies stock's texts); the client never runs the
// stock panel.
inline constexpr std::size_t FullEngineCoopClientMapBattleMostRows = 64;  // more scroll in stock

struct FullEngineCoopClientMapBattleInvolvedRow
{
	const wchar_t* name = nullptr;
	const wchar_t* assignment = nullptr;
	const wchar_t* condition = nullptr;
	unsigned health = 0, breath = 0;  // the HP and BP percentages
};
struct FullEngineCoopClientMapBattleUninvolvedRow
{
	const wchar_t* name = nullptr;
	const wchar_t* assignment = nullptr;
	const wchar_t* location = nullptr;
	const wchar_t* destination = nullptr;
	const wchar_t* departure = nullptr;
};

struct FullEngineCoopClientMapBattleView
{
	// Stock's texts: the header, the labels, the sector line and the buttons'.
	const wchar_t* header = nullptr;
	bool blink = false, blinkWhite = false;
	const wchar_t* location = nullptr;
	const wchar_t* foes = nullptr;
	const wchar_t* mercs = nullptr;
	const wchar_t* militia = nullptr;
	const wchar_t* sector = nullptr;
	const wchar_t* none = nullptr;  // the uninvolved list's "None"
	std::array<const wchar_t*, FullEngineCoopClientMapBattle::Buttons> buttonText{};
	// The counts: the enemies' unknown ("?") when not known.
	bool enemiesKnown = false;
	unsigned enemies = 0, involvedMercs = 0, militiaCount = 0;
	// The lists, known once the team agrees with the battle's counts.
	bool listsKnown = false;
	std::size_t involvedCount = 0, uninvolvedCount = 0;
	std::array<FullEngineCoopClientMapBattleInvolvedRow, FullEngineCoopClientMapBattleMostRows> involved{};
	std::array<FullEngineCoopClientMapBattleUninvolvedRow, FullEngineCoopClientMapBattleMostRows> uninvolved{};
	std::array<bool, FullEngineCoopClientMapBattle::Buttons> enabled{}, pressed{};
	// How far the lists are scrolled down, in pixels.
	std::int32_t scroll = 0;
};

struct FullEngineCoopClientMapBattleRect
{
	std::int32_t x = 0, y = 0, width = 0, height = 0;
};

// What the last frame drew, for the test client.
struct FullEngineCoopClientMapBattleDrawn
{
	std::uint64_t frames = 0;
	bool shown = false;  // the last frame drew the panel
	std::array<wchar_t, 64> header{}, sector{}, enemies{}, mercs{}, militia{};
	std::uint8_t headerColour = 0;
	std::size_t involvedCount = 0, uninvolvedCount = 0;
	std::array<std::array<std::array<wchar_t, 32>, 5>, FullEngineCoopClientMapBattleMostRows> involved{}, uninvolved{};
	bool none = false;  // the uninvolved list's "None" was drawn
	std::int32_t scroll = 0;
	std::array<std::uint16_t, FullEngineCoopClientMapBattle::Buttons> buttonFrames{};
	std::array<bool, FullEngineCoopClientMapBattle::Buttons> buttonShaded{}, buttonHilited{};
};

// Loads the panel's pictures once; false when they could not be loaded.
bool FullEngineCoopClientMapBattleReady() noexcept;
// The panel's blanket (stock's PBInterfaceBlanket, which takes every click
// over the panel) and each button's region, as stock's button system makes
// them. False when the panel is not loaded.
bool FullEngineCoopClientMapBattlePanelRect(FullEngineCoopClientMapBattleRect& rect) noexcept;
bool FullEngineCoopClientMapBattleButtonRect(FullEngineCoopClientMapBattle::Button button,
	FullEngineCoopClientMapBattleRect& rect) noexcept;
// The room the two lists have on the panel (stock's ubAllowedListHeight).
std::int32_t FullEngineCoopClientMapBattleListRoom() noexcept;
// The button under a point, or Buttons when none.
std::size_t FullEngineCoopClientMapBattleButtonAt(std::int32_t x, std::int32_t y) noexcept;
bool FullEngineCoopClientMapBattleOver(std::int32_t x, std::int32_t y) noexcept;
// Draws the panel; null records that no panel was drawn this frame.
void RenderFullEngineCoopClientMapBattle(const FullEngineCoopClientMapBattleView* view) noexcept;
const FullEngineCoopClientMapBattleDrawn& GetFullEngineCoopClientMapBattleDrawn() noexcept;

#endif
