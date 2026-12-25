#include "FullEngineCoopClientTalkPanel.h"

#include "Font Control.h"
#include "Interface.h"
#include "Isometric Utils.h"
#include "line.h"
#include "MercTextBox.h"
#include "Utilities.h"
#include "local.h"
#include "renderworld.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"
#include "video.h"
#include "worlddef.h"

#include <algorithm>
#include <cstdio>
#include <cwchar>

namespace
{
enum class Load : std::uint8_t { NotTried, Ready, Failed };
Load PictureLoad = Load::NotTried;
UINT32 Panel = 0, Buttons = 0;
std::int32_t PanelWidth = 0, PanelHeight = 0, DoneWidth = 0, DoneHeight = 0;

// LoadButtonImage(talkbox2.sti, -1, 3, -1, 4, -1): Done shows frame 3, frame 4 while held.
constexpr UINT16 DoneFrame = 3, DoneHeldFrame = 4;

// A button picture's MaxWidth and MaxHeight over its frames, offsets included.
bool ButtonSize(UINT32 picture, std::int32_t& width, std::int32_t& height) noexcept
{
	HVOBJECT object = nullptr;
	if (!GetVideoObject(&object, picture) || object == nullptr || object->pETRLEObject == nullptr ||
		object->usNumberOfObjects <= DoneHeldFrame) return false;
	width = height = 0;
	for (const UINT16 frame : {DoneFrame, DoneHeldFrame})
	{
		const ETRLEObject& image = object->pETRLEObject[frame];
		width = (std::max)(width, static_cast<std::int32_t>(image.usWidth + image.sOffsetX));
		height = (std::max)(height, static_cast<std::int32_t>(image.usHeight + image.sOffsetY));
	}
	return width > 0 && height > 0;
}

bool PicturesLoaded() noexcept
{
	if (PictureLoad == Load::NotTried)
	{
		PictureLoad = Load::Failed;
		try
		{
			VOBJECT_DESC panel{};
			panel.fCreateFlags = VOBJECT_CREATE_FROMFILE;
			FilenameForBPP(const_cast<STR>("INTERFACE\\talkbox1.sti"), panel.ImageFile);
			VOBJECT_DESC buttons{};
			buttons.fCreateFlags = VOBJECT_CREATE_FROMFILE;
			FilenameForBPP(const_cast<STR>("INTERFACE\\talkbox2.sti"), buttons.ImageFile);
			HVOBJECT object = nullptr;
			if (AddVideoObject(&panel, &Panel) != FALSE && AddVideoObject(&buttons, &Buttons) != FALSE &&
				GetVideoObject(&object, Panel) && object != nullptr && object->pETRLEObject != nullptr &&
				object->usNumberOfObjects > 0 && ButtonSize(Buttons, DoneWidth, DoneHeight))
			{
				// InternalInitTalkingMenu: the panel's size is frame 0's.
				PanelWidth = object->pETRLEObject[0].usWidth;
				PanelHeight = object->pETRLEObject[0].usHeight;
				if (PanelWidth > 0 && PanelHeight > 0) PictureLoad = Load::Ready;
			}
		}
		catch (...) {}
		if (PictureLoad != Load::Ready)
		{
			std::fputs("[co-op client] stock's talk panel pictures could not be loaded; conversations draw no panel on "
				"this client\n", stderr);
			std::fflush(stderr);
		}
	}
	return PictureLoad == Load::Ready;
}

template <std::size_t Units>
void Copy(const wchar_t* text, CHAR16 (&output)[Units]) noexcept
{
	const std::size_t length = text != nullptr ? (std::min)(std::wcslen(text), Units - 1) : 0;
	if (length) std::copy(text, text + length, output);
	output[length] = L'\0';
}

// RenderTalkingMenu's words: centred in their box with VarFindFontCenterCoordinates.
void Centred(std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height, const wchar_t* text) noexcept
{
	if (text == nullptr) return;
	CHAR16 words[128];
	Copy(text, words);
	INT16 textX = 0, textY = 0;
	VarFindFontCenterCoordinates(static_cast<INT16>(x), static_cast<INT16>(y), static_cast<INT16>(width),
		static_cast<INT16>(height), MILITARYFONT1, &textX, &textY, L"%ls", words);
	mprintf(textX, textY, L"%ls", words);
}

// The Done button as the button system draws it: frame 3 (4 while held), its
// word by DrawTextOnButton (centred inside 3-pixel sides and a 2-pixel top,
// one pixel down and right while held; FONT_MCOLOR_WHITE while the mouse is on
// the enabled button, else colour 33), and when disabled, with no grayed
// picture, DrawShadeOnButton's shade over the region less its last column and row.
void DrawDone(std::int32_t x, std::int32_t y, const wchar_t* word, bool enabled, bool lit, bool held) noexcept
{
	BltVideoObjectFromIndex(FRAME_BUFFER, Buttons, held ? DoneHeldFrame : DoneFrame, x, y, VO_BLT_SRCTRANSPARENCY,
		nullptr);
	if (word != nullptr)
	{
		CHAR16 label[64];
		Copy(word, label);
		SetFontDestBuffer(FRAME_BUFFER, x + 3, y + 2, x + DoneWidth - 3, y + DoneHeight - 2, FALSE);
		SetFont(MILITARYFONT1);
		SetFontBackground(FONT_MCOLOR_BLACK);
		SetFontForeground(static_cast<UINT8>(enabled && lit ? FONT_MCOLOR_WHITE : TalkPanelNameColor));
		SetFontShadow(DEFAULT_SHADOW);
		std::int32_t textX = ((DoneWidth - 6) - StringPixLength(label, MILITARYFONT1)) / 2 + x + 3;
		std::int32_t textY = (DoneHeight - GetFontHeight(MILITARYFONT1)) / 2 + y + 2 - 1;
		if (held)
		{
			++textX;
			++textY;
		}
		mprintf(textX, textY, L"%ls", label);
		SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	}
	if (enabled) return;
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (buffer == nullptr) return;
	SetClippingRegionAndImageWidth(pitch, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	SGPRect area;
	area.iLeft = x;
	area.iTop = y;
	area.iRight = x + DoneWidth - 1;
	area.iBottom = y + DoneHeight - 1;
	Blt16BPPBufferShadowRect(reinterpret_cast<PIXEL*>(buffer), pitch, &area);
	UnLockVideoSurface(FRAME_BUFFER);
}
}

bool FullEngineCoopClientTalkPanel::picturesReady() noexcept
{
	return PicturesLoaded();
}

bool FullEngineCoopClientTalkPanel::anchorAt(std::int32_t grid, TalkPanelPoint& anchor) noexcept
{
	if (grid < 0 || grid >= WORLD_MAX) return false;
	INT16 mapX = 0, mapY = 0, screenX = 0, screenY = 0;
	ConvertGridNoToXY(grid, &mapX, &mapY);
	// Be careful to convert to cell coordinates, as stock says.
	CellXYToScreenXY(static_cast<INT16>(mapX * CELL_X_SIZE), static_cast<INT16>(mapY * CELL_Y_SIZE), &screenX, &screenY);
	anchor = {screenX, screenY};
	return true;
}

void FullEngineCoopClientTalkPanel::releaseSubtitle() noexcept
{
	if (subtitleBox_ != -1) RemoveMercPopupBoxFromIndex(static_cast<UINT32>(subtitleBox_));
	subtitleBox_ = -1;
	subtitleText_.clear();
	subtitleWidth_ = subtitleHeight_ = 0;
}

// InitFace's big face: FACES\b<index>.sti (IMPFACES\ for an IMP), and
// FACES\placeholder.sti when it cannot be loaded; with a letter behind the number
// for somebody who looks different by now. Kept for the next panel with the same face.
bool FullEngineCoopClientTalkPanel::loadFace(const TacticalPortraitSnapshot& face, std::uint8_t variant) noexcept
{
	// Camouflage paints only the small faces.
	if (faceTried_ && faceKey_.family == face.family && faceKey_.faceIndex == face.faceIndex &&
		faceVariant_ == variant) return faceLoaded_;
	if (faceLoaded_) DeleteVideoObjectFromIndex(faceObject_);
	faceTried_ = true;
	faceKey_ = face;
	faceVariant_ = variant;
	faceLoaded_ = false;
	facePath_ = {};
	std::array<char, 32> named{};
	const bool hasName = face.family != TacticalPortraitFamily::Absent &&
		std::snprintf(named.data(), named.size(), "%s\\b%02u.sti",
			face.family == TacticalPortraitFamily::ImpFaces ? "IMPFACES" : "FACES", unsigned(face.faceIndex)) > 0;
	if (hasName && variant)
		std::snprintf(named.data(), named.size(), "FACES\\b%02u%c.sti", unsigned(face.faceIndex), int(variant));
	for (int attempt = hasName ? 0 : 1; attempt < 2 && !faceLoaded_; ++attempt)
	{
		const char* file = attempt == 0 ? named.data() : "FACES\\placeholder.sti";
		try
		{
			VOBJECT_DESC description{};
			description.fCreateFlags = VOBJECT_CREATE_FROMFILE;
			FilenameForBPP(const_cast<STR>(file), description.ImageFile);
			UINT32 object = 0;
			if (AddVideoObject(&description, &object) == FALSE) continue;
			HVOBJECT picture = nullptr;
			if (!GetVideoObject(&picture, object) || picture == nullptr || picture->pETRLEObject == nullptr ||
				picture->usNumberOfObjects < 1 || picture->pETRLEObject[0].usWidth == 0 ||
				picture->pETRLEObject[0].usWidth > TalkPanelFaceWidth || picture->pETRLEObject[0].usHeight == 0 ||
				picture->pETRLEObject[0].usHeight > TalkPanelFaceHeight)
			{
				DeleteVideoObjectFromIndex(object);
				continue;
			}
			faceObject_ = object;
			faceLoaded_ = true;
			std::snprintf(facePath_.data(), facePath_.size(), "%s", file);
		}
		catch (...) {}
	}
	return faceLoaded_;
}

void FullEngineCoopClientTalkPanel::render(const FullEngineCoopClientTalkPanelView* view) noexcept
{
	// What the last frame drew: pixels a closed panel, or a subtitle box that
	// went away, moved or shrank, leaves until the world is drawn again.
	const FullEngineCoopClientTalkPanelDrawn before = drawn_;
	if (view == nullptr || !PicturesLoaded())
	{
		releaseSubtitle();
		drawn_ = {};
		if (before.shown) SetRenderFlags(RENDER_FLAG_FULL);
		return;
	}
	try
	{
		const std::int32_t panelLine = INV_INTERFACE_START_Y > 0 ? INV_INTERFACE_START_Y : SCREEN_HEIGHT;
		const TalkPanelPoint panel = TalkPanelPlace(view->anchor.x, view->anchor.y, PanelWidth, PanelHeight,
			SCREEN_WIDTH, gsVIEWPORT_WINDOW_START_Y, panelLine);
		drawn_ = {};
		// RenderTalkingMenu's order: the panel, the name, the face, the busy
		// shade, the subtitle, the word rows; the button system draws Done.
		BltVideoObjectFromIndex(FRAME_BUFFER, Panel, 0, panel.x, panel.y, VO_BLT_SRCTRANSPARENCY, nullptr);
		SetFont(MILITARYFONT1);
		SetFontBackground(FONT_MCOLOR_BLACK);
		SetFontForeground(static_cast<UINT8>(view->nameLit ? FONT_WHITE : TalkPanelNameColor));
		SetFontShadow(DEFAULT_SHADOW);
		Centred(panel.x + TalkPanelNameX, panel.y + TalkPanelNameY, TalkPanelNameWidth, TalkPanelNameHeight, view->name);
		if (loadFace(view->face, view->variant))
		{
			// The face's save buffer, copied opaque: frame 0 over black.
			HVOBJECT picture = nullptr;
			if (GetVideoObject(&picture, faceObject_) && picture != nullptr)
			{
				const ETRLEObject& frame = picture->pETRLEObject[0];
				ColorFillVideoSurfaceArea(FRAME_BUFFER, panel.x + TalkPanelFaceX, panel.y + TalkPanelFaceY,
					panel.x + TalkPanelFaceX + frame.usWidth, panel.y + TalkPanelFaceY + frame.usHeight, 0);
				BltVideoObjectFromIndex(FRAME_BUFFER, faceObject_, 0, panel.x + TalkPanelFaceX, panel.y + TalkPanelFaceY,
					VO_BLT_SRCTRANSPARENCY, nullptr);
				if (picture->usNumberOfObjects >= CoopClientFaceMoves::PictureFrames)
				{
					if (view->frames.eyes)
						BltVideoObjectFromIndex(FRAME_BUFFER, faceObject_, view->frames.eyes,
							panel.x + TalkPanelFaceX + view->spots.eyesX, panel.y + TalkPanelFaceY + view->spots.eyesY,
							VO_BLT_SRCTRANSPARENCY, nullptr);
					if (view->frames.mouth)
						BltVideoObjectFromIndex(FRAME_BUFFER, faceObject_, view->frames.mouth,
							panel.x + TalkPanelFaceX + view->spots.mouthX, panel.y + TalkPanelFaceY + view->spots.mouthY,
							VO_BLT_SRCTRANSPARENCY, nullptr);
				}
				drawn_.face = facePath_;
			}
		}
		if (view->state.shaded)
			ShadowVideoSurfaceRect(FRAME_BUFFER, panel.x + TalkPanelShadowX, panel.y + TalkPanelShadowY,
				panel.x + TalkPanelShadowX + TalkPanelShadowWidth, panel.y + TalkPanelShadowY + TalkPanelShadowHeight);
		// The subtitle: stock's box for the line, beside the panel, while the
		// line is spoken; prepared again when the line changes or when another
		// screen released the popup boxes.
		const bool subtitle = view->speaking && view->quote != nullptr && view->quote[0] != L'\0';
		if (!subtitle) releaseSubtitle();
		else if (subtitleBox_ == -1 || subtitleText_ != view->quote)
		{
			releaseSubtitle();
			CHAR16 text[CoopSession::MaximumCoopSpokenText + 1];
			Copy(view->quote, text);
			UINT16 width = 0, height = 0;
			const INT32 box = PrepareMercPopupBox(-1, BASIC_MERC_POPUP_BACKGROUND, BASIC_MERC_POPUP_BORDER, text,
				static_cast<UINT16>(TalkPanelSubtitleWidth), 0, 0, 0, &width, &height);
			if (box != -1)
			{
				subtitleBox_ = box;
				subtitleText_ = view->quote;
				subtitleWidth_ = width;
				subtitleHeight_ = height;
			}
		}
		if (subtitleBox_ != -1)
		{
			const TalkPanelSubtitleSide side = TalkPanelSubtitleSideFor(panel, PanelHeight, subtitleWidth_,
				subtitleHeight_, gsVIEWPORT_WINDOW_START_Y, panelLine);
			const TalkPanelPoint at = TalkPanelSubtitlePosition(side, panel, PanelWidth, PanelHeight, subtitleWidth_,
				subtitleHeight_);
			if (RenderMercPopUpBoxFromIndex(subtitleBox_, static_cast<INT16>(at.x), static_cast<INT16>(at.y),
				FRAME_BUFFER))
			{
				drawn_.subtitleShown = true;
				drawn_.subtitle = at;
				drawn_.subtitleWidth = subtitleWidth_;
				drawn_.subtitleHeight = subtitleHeight_;
			}
			else
			{
				// The box is gone: prepare it again next frame.
				subtitleBox_ = -1;
				subtitleText_.clear();
			}
		}
		SetFont(MILITARYFONT1);
		SetFontBackground(FONT_MCOLOR_BLACK);
		for (std::size_t row = 0; row < TalkPanelRows; ++row)
		{
			const bool lit = view->state.rowsEnabled && view->litRow == static_cast<std::int32_t>(row);
			SetFontForeground(static_cast<UINT8>(lit ? FONT_WHITE : FONT_BLACK));
			SetFontShadow(static_cast<UINT8>(lit ? DEFAULT_SHADOW : MILITARY_SHADOW));
			Centred(panel.x + TalkPanelMenuTextX,
				panel.y + TalkPanelMenuTextY + TalkPanelMenuTextSpaceY * static_cast<std::int32_t>(row),
				TalkPanelMenuTextWidth, TalkPanelMenuTextHeight, view->words[row]);
		}
		SetFontShadow(DEFAULT_SHADOW);
		const bool held = view->state.doneEnabled && view->donePressed;
		DrawDone(panel.x + TalkPanelButtonX, panel.y + TalkPanelButtonY, view->done, view->state.doneEnabled,
			view->doneLit, held);
		drawn_.shown = true;
		drawn_.panel = panel;
		drawn_.width = PanelWidth;
		drawn_.height = PanelHeight;
		drawn_.doneWidth = DoneWidth;
		drawn_.doneHeight = DoneHeight;
		drawn_.state = view->state;
		drawn_.litRow = view->state.rowsEnabled ? view->litRow : -1;
		drawn_.doneLit = view->state.doneEnabled && view->doneLit;
		drawn_.donePressed = held;
	}
	catch (...)
	{
		releaseSubtitle();
		drawn_ = {};
	}
	if (before.shown && (!drawn_.shown || before.panel.x != drawn_.panel.x || before.panel.y != drawn_.panel.y))
		SetRenderFlags(RENDER_FLAG_FULL);
	else if (before.subtitleShown && (!drawn_.subtitleShown || before.subtitle.x != drawn_.subtitle.x ||
		before.subtitle.y != drawn_.subtitle.y || before.subtitleWidth > drawn_.subtitleWidth ||
		before.subtitleHeight > drawn_.subtitleHeight))
		SetRenderFlags(RENDER_FLAG_FULL);
}

std::int32_t FullEngineCoopClientTalkPanel::rowAt(std::int32_t x, std::int32_t y) const noexcept
{
	return drawn_.shown ? TalkPanelRowAt(drawn_.panel, x, y) : -1;
}

bool FullEngineCoopClientTalkPanel::doneAt(std::int32_t x, std::int32_t y) const noexcept
{
	return drawn_.shown && TalkPanelDoneRegion(drawn_.panel, drawn_.doneWidth, drawn_.doneHeight).contains(x, y);
}

bool FullEngineCoopClientTalkPanel::nameAt(std::int32_t x, std::int32_t y) const noexcept
{
	return drawn_.shown && TalkPanelNameRegion(drawn_.panel).contains(x, y);
}

bool FullEngineCoopClientTalkPanel::over(std::int32_t x, std::int32_t y) const noexcept
{
	return drawn_.shown && (TalkPanelBackRegion(drawn_.panel, drawn_.width, drawn_.height).contains(x, y) ||
		(drawn_.subtitleShown && TalkPanelBackRegion(drawn_.subtitle, drawn_.subtitleWidth, drawn_.subtitleHeight).contains(x, y)));
}
