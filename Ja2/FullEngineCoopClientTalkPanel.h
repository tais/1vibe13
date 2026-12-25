#ifndef FULL_ENGINE_COOP_CLIENT_TALK_PANEL_H
#define FULL_ENGINE_COOP_CLIENT_TALK_PANEL_H

#include "CoopClientFaceMoves.h"
#include "FullEngineCoopClientTalkPanelPolicy.h"
#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>
#include <Multiplayer/CoopSpeech.h>

#include <array>
#include <cstdint>
#include <string>

// Stock's talk panel (RenderTalkingMenu; 11.27a), drawn only: talkbox1.sti's
// panel, the NPC's big face (FACES\b<index>.sti, with its moving eyes and
// mouth) and nickname, the six word rows, talkbox2.sti's Done button and, while a line
// is spoken, the subtitle in a basic merc popup box beside the panel. The
// Screen builds the view (the words come from Text.h, which this file does
// not include) and decides what each click does.
struct FullEngineCoopClientTalkPanelView
{
	// The NPC's tile's top corner on the screen when the panel opened
	// (InitTalkingMenu): the panel is centred there and never follows the camera.
	TalkPanelPoint anchor{};
	const wchar_t* name = nullptr;                      // the NPC's nickname
	std::array<const wchar_t*, TalkPanelRows> words{};  // zTalkMenuStrings, in row order
	const wchar_t* done = nullptr;                      // zDialogActions[DIALOG_DONE]
	const wchar_t* quote = nullptr;                     // the spoken line, with stock's quote marks
	bool speaking = false;
	TalkPanelState state{};
	std::int32_t litRow = -1;                           // the enabled row under the mouse
	bool doneLit = false;                               // the mouse on an enabled Done
	bool donePressed = false;                           // Done held down
	TacticalPortraitSnapshot face{};                    // the NPC's portrait (absent: the placeholder)
	std::uint8_t variant = 0;                           // the letter of an NPC who looks different by now
	CoopSession::CoopFaceSpots spots{};                 // where the eyes and the mouth are painted
	CoopClientFaceMoves::Frames frames{};               // what they do now
	bool nameLit = false;                               // the mouse on the name, which asks who they are
};

struct FullEngineCoopClientTalkPanelDrawn
{
	bool shown = false;
	TalkPanelPoint panel{};
	std::int32_t width = 0, height = 0;          // talkbox1.sti frame 0
	std::int32_t doneWidth = 0, doneHeight = 0;  // talkbox2.sti frames 3 and 4
	TalkPanelState state{};
	std::int32_t litRow = -1;
	bool doneLit = false, donePressed = false;
	bool subtitleShown = false;
	TalkPanelPoint subtitle{};
	std::int32_t subtitleWidth = 0, subtitleHeight = 0;
	std::array<char, 32> face{};                 // the big face drawn ("" when none)
};

class FullEngineCoopClientTalkPanel
{
public:
	// Draws the panel (null: none; its subtitle box is released).
	void render(const FullEngineCoopClientTalkPanelView* view) noexcept;
	const FullEngineCoopClientTalkPanelDrawn& drawn() const noexcept { return drawn_; }
	// The mouse regions of the panel drawn last (stock's, both corners inside).
	std::int32_t rowAt(std::int32_t x, std::int32_t y) const noexcept;
	bool doneAt(std::int32_t x, std::int32_t y) const noexcept;
	bool nameAt(std::int32_t x, std::int32_t y) const noexcept;
	// On the panel or on the words beside it.
	bool over(std::int32_t x, std::int32_t y) const noexcept;
	// False when stock's panel pictures cannot be loaded (logged once): then
	// no panel is drawn and nothing may wait on a click in it.
	static bool picturesReady() noexcept;
	// InitTalkingMenu's anchor for a tile of the loaded world: stock's
	// ConvertGridNoToXY and CellXYToScreenXY with the camera as it is now.
	static bool anchorAt(std::int32_t grid, TalkPanelPoint& anchor) noexcept;

private:
	void releaseSubtitle() noexcept;
	bool loadFace(const TacticalPortraitSnapshot& face, std::uint8_t variant) noexcept;

	std::int32_t subtitleBox_ = -1;
	std::wstring subtitleText_;
	std::uint16_t subtitleWidth_ = 0, subtitleHeight_ = 0;
	bool faceTried_ = false;
	TacticalPortraitSnapshot faceKey_{};
	std::uint8_t faceVariant_ = 0;
	bool faceLoaded_ = false;
	std::uint32_t faceObject_ = 0;
	std::array<char, 32> facePath_{};
	FullEngineCoopClientTalkPanelDrawn drawn_;
};

#endif
