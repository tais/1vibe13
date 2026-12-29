#ifndef FULL_ENGINE_COOP_CLIENT_TALK_PANEL_POLICY_H
#define FULL_ENGINE_COOP_CLIENT_TALK_PANEL_POLICY_H

#include <array>
#include <cstddef>
#include <cstdint>

// Stock's talk panel (Tactical/Interface Dialogue.cpp: InternalInitTalkingMenu,
// RenderTalkingMenu, CalculatePopupTextOrientation, CalculatePopupTextPosition;
// 11.27a), pure: where the panel goes, its parts, its mouse regions, the
// subtitle box's side and position, and who may use it. The layout numbers are
// stock's #defines, local to Interface Dialogue.cpp, copied with their names.

// Relative to the panel's top-left corner.
inline constexpr std::int32_t TalkPanelFaceX = 6;              // TALK_PANEL_FACE_X
inline constexpr std::int32_t TalkPanelFaceY = 9;              // TALK_PANEL_FACE_Y
inline constexpr std::int32_t TalkPanelNameX = 5;              // TALK_PANEL_NAME_X
inline constexpr std::int32_t TalkPanelNameY = 114;            // TALK_PANEL_NAME_Y
inline constexpr std::int32_t TalkPanelNameWidth = 92;         // TALK_PANEL_NAME_WIDTH
inline constexpr std::int32_t TalkPanelNameHeight = 15;        // TALK_PANEL_NAME_HEIGHT
inline constexpr std::int32_t TalkPanelRegionX = 102;          // TALK_PANEL_REGION_STARTX
inline constexpr std::int32_t TalkPanelRegionY = 14;           // TALK_PANEL_REGION_STARTY
inline constexpr std::int32_t TalkPanelRegionSpaceY = 16;      // TALK_PANEL_REGION_SPACEY
inline constexpr std::int32_t TalkPanelRegionHeight = 12;      // TALK_PANEL_REGION_HEIGHT
inline constexpr std::int32_t TalkPanelRegionWidth = 95;       // TALK_PANEL_REGION_WIDTH
inline constexpr std::int32_t TalkPanelMenuTextX = 102;        // TALK_PANEL_MENUTEXT_STARTX
inline constexpr std::int32_t TalkPanelMenuTextY = 16;         // TALK_PANEL_MENUTEXT_STARTY
inline constexpr std::int32_t TalkPanelMenuTextSpaceY = 16;    // TALK_PANEL_MENUTEXT_SPACEY
inline constexpr std::int32_t TalkPanelMenuTextHeight = 13;    // TALK_PANEL_MENUTEXT_HEIGHT
inline constexpr std::int32_t TalkPanelMenuTextWidth = 95;     // TALK_PANEL_MENUTEXT_WIDTH
inline constexpr std::int32_t TalkPanelButtonX = 112;          // TALK_PANEL_BUTTON_X
inline constexpr std::int32_t TalkPanelButtonY = 114;          // TALK_PANEL_BUTTON_Y
inline constexpr std::int32_t TalkPanelShadowX = 97;           // TALK_PANEL_SHADOW_AREA_X
inline constexpr std::int32_t TalkPanelShadowY = 9;            // TALK_PANEL_SHADOW_AREA_Y
inline constexpr std::int32_t TalkPanelShadowWidth = 107;      // TALK_PANEL_SHADOW_AREA_WIDTH
inline constexpr std::int32_t TalkPanelShadowHeight = 102;     // TALK_PANEL_SHADOW_AREA_HEIGHT
inline constexpr std::int32_t TalkPanelSubtitleWidth = 200;    // TALK_PANEL_DEFAULT_SUBTITLE_WIDTH
inline constexpr std::int32_t TalkPanelNameColor = 33;         // the name's and Done's colour (unnamed in stock)
// A big face's frame 0 (FACES\b*.sti) fills the face area at most.
inline constexpr std::int32_t TalkPanelFaceWidth = 90;
inline constexpr std::int32_t TalkPanelFaceHeight = 100;

// The six word rows and their approaches, in stock's order
// (ubTalkMenuApproachIDs): APPROACH_REPEAT, APPROACH_FRIENDLY, APPROACH_DIRECT,
// APPROACH_THREATEN, APPROACH_BUYSELL, APPROACH_RECRUIT (TacticalAI/NPC.h).
inline constexpr std::size_t TalkPanelRows = 6;
inline constexpr std::array<std::uint8_t, TalkPanelRows> TalkPanelRowApproaches{5, 1, 2, 3, 28, 4};
// Row 4: "Give" (for a dealer the word of their trade: CoopClientShopWord).
inline constexpr std::size_t TalkPanelGiveRow = 4;

struct TalkPanelPoint
{
	std::int32_t x = 0, y = 0;
};

// A mouse region as MSYS_DefineRegion takes it: both corners belong to it
// (mousesystem.cpp tests left <= x <= right and top <= y <= bottom).
struct TalkPanelRegion
{
	std::int32_t left = 0, top = 0, right = 0, bottom = 0;
	bool contains(std::int32_t x, std::int32_t y) const noexcept
	{
		return x >= left && x <= right && y >= top && y <= bottom;
	}
};

// InternalInitTalkingMenu: centred on the anchor (the NPC's tile's top corner
// on the screen), then x kept on the screen (the right edge first, then the
// left) and y below the view's top, then above the bottom panel's line: the
// bottom check runs last and wins.
inline TalkPanelPoint TalkPanelPlace(std::int32_t anchorX, std::int32_t anchorY, std::int32_t width,
	std::int32_t height, std::int32_t screenWidth, std::int32_t viewTop, std::int32_t panelLine) noexcept
{
	TalkPanelPoint at{anchorX - width / 2, anchorY - height / 2};
	if (at.x + width > screenWidth) at.x = screenWidth - width;
	if (at.x < 0) at.x = 0;
	if (at.y < viewTop) at.y = viewTop;
	if (at.y + height > panelLine) at.y = panelLine - height;
	return at;
}

// The panel's mouse regions (InternalInitTalkingMenu). Done's is the button
// system's, its picture's size wide and high (CreateIconAndTextButton).
inline TalkPanelRegion TalkPanelBackRegion(TalkPanelPoint panel, std::int32_t width, std::int32_t height) noexcept
{
	return {panel.x, panel.y, panel.x + width, panel.y + height};
}
inline TalkPanelRegion TalkPanelNameRegion(TalkPanelPoint panel) noexcept
{
	return {panel.x + TalkPanelNameX, panel.y + TalkPanelNameY, panel.x + TalkPanelNameWidth + TalkPanelNameX,
		panel.y + TalkPanelNameHeight + TalkPanelNameY};
}
inline TalkPanelRegion TalkPanelRowRegion(TalkPanelPoint panel, std::size_t row) noexcept
{
	const std::int32_t top = panel.y + TalkPanelRegionY + TalkPanelRegionSpaceY * static_cast<std::int32_t>(row);
	return {panel.x + TalkPanelRegionX, top, panel.x + TalkPanelRegionX + TalkPanelRegionWidth,
		top + TalkPanelRegionHeight};
}
inline TalkPanelRegion TalkPanelDoneRegion(TalkPanelPoint panel, std::int32_t buttonWidth,
	std::int32_t buttonHeight) noexcept
{
	return {panel.x + TalkPanelButtonX, panel.y + TalkPanelButtonY, panel.x + TalkPanelButtonX + buttonWidth,
		panel.y + TalkPanelButtonY + buttonHeight};
}
// The row whose region holds the point (-1: none, e.g. the gaps between rows).
inline std::int32_t TalkPanelRowAt(TalkPanelPoint panel, std::int32_t x, std::int32_t y) noexcept
{
	for (std::size_t row = 0; row < TalkPanelRows; ++row)
		if (TalkPanelRowRegion(panel, row).contains(x, y)) return static_cast<std::int32_t>(row);
	return -1;
}

// Who may use the panel. Stock shades the menu and disables Done while the
// face talks or lines are queued (RenderTalkingMenu); a player who may not
// answer sees that same busy look all along. Where the authority accepts only
// leaving (an NPC-to-NPC scene, or a panel its player does not answer), the
// rows stay shaded but Done works.
struct TalkPanelState
{
	bool rowsEnabled = false;
	bool doneEnabled = false;
	bool shaded = true;
};
inline TalkPanelState TalkPanelStateFor(bool usable, bool speaking, bool leaveOnly) noexcept
{
	TalkPanelState state;
	state.rowsEnabled = usable && !speaking && !leaveOnly;
	state.doneEnabled = usable && !speaking;
	state.shaded = !state.rowsEnabled;
	return state;
}

// The subtitle box's side (TALK_PANEL_POPUP_*) and place, worked out for each
// line with that line's box: below first, then left, then above, else right
// (CalculatePopupTextOrientation, CalculatePopupTextPosition). Not clamped.
enum class TalkPanelSubtitleSide : std::uint8_t { Left = 0, Top = 1, Bottom = 2, Right = 3 };
inline TalkPanelSubtitleSide TalkPanelSubtitleSideFor(TalkPanelPoint panel, std::int32_t panelHeight,
	std::int32_t boxWidth, std::int32_t boxHeight, std::int32_t viewTop, std::int32_t panelLine) noexcept
{
	if (panel.y + boxHeight + panelHeight < panelLine) return TalkPanelSubtitleSide::Bottom;
	if (panel.x - boxWidth > 0) return TalkPanelSubtitleSide::Left;
	if (panel.y - boxHeight > viewTop) return TalkPanelSubtitleSide::Top;
	return TalkPanelSubtitleSide::Right;
}
inline TalkPanelPoint TalkPanelSubtitlePosition(TalkPanelSubtitleSide side, TalkPanelPoint panel,
	std::int32_t panelWidth, std::int32_t panelHeight, std::int32_t boxWidth, std::int32_t boxHeight) noexcept
{
	switch (side)
	{
	case TalkPanelSubtitleSide::Left:
		return {panel.x - boxWidth, panel.y + panelHeight / 2 - boxHeight / 2};
	case TalkPanelSubtitleSide::Right:
		return {panel.x + panelWidth + 1, panel.y + panelHeight / 2 - boxHeight / 2};
	case TalkPanelSubtitleSide::Bottom:
		return {panel.x + panelWidth / 2 - boxWidth / 2, panel.y + panelHeight};
	case TalkPanelSubtitleSide::Top:
	default:
		return {panel.x + panelWidth / 2 - boxWidth / 2, panel.y - boxHeight};
	}
}

#endif
