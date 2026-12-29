#include "CoopClientWindowParts.h"

#include "types.h"
#include "Font Control.h"
#include "FullEngineCoopClientMapAssignPanel.h"
#include "input.h"
#include "line.h"
#include "local.h"
#include "mousesystem.h"
#include "Sound Control.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"
#include "video.h"
#include "english.h"

#include <algorithm>

CoopClientRect CoopClientButtonRect(const TAG_HVOBJECT* picture, std::uint16_t up, std::uint16_t down, std::int32_t x, std::int32_t y) noexcept
{
	CoopClientRect rect;
	if (!picture || !picture->pETRLEObject) return rect;
	rect.x = x;
	rect.y = y;
	for (const std::uint16_t frame : {up, down})
	{
		if (frame >= picture->usNumberOfObjects) return {};
		const ETRLEObject& part = picture->pETRLEObject[frame];
		rect.width = (std::max)(rect.width, static_cast<std::int32_t>(part.usWidth + part.sOffsetX) + 1);
		rect.height = (std::max)(rect.height, static_cast<std::int32_t>(part.usHeight + part.sOffsetY) + 1);
	}
	return rect;
}

void DrawCoopClientButtonText(const CoopClientRect& button, const wchar_t* text, std::int32_t font, std::uint8_t foreground, std::uint8_t shadow, bool down) noexcept
{
	if (!text || !text[0] || button.width <= 0) return;
	const std::int32_t width = button.width - 1, height = button.height - 1, shift = down ? 1 : 0;
	SetFontDestBuffer(FRAME_BUFFER, button.x + 3, button.y + 2, button.x + width - 3, button.y + height - 2, FALSE);
	SetFont(font);
	SetFontBackground(FONT_MCOLOR_BLACK);
	SetFontForeground(foreground);
	SetFontShadow(shadow);
	mprintf(button.x + 3 + (width - 6 - StringPixLength(text, font)) / 2 + shift,
		button.y + 2 + (height - GetFontHeight(font)) / 2 - 1 + shift, L"%s", text);
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
}

void DimCoopClientButton(const CoopClientRect& button, bool hatch) noexcept
{
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (!buffer) return;
	SetClippingRegionAndImageWidth(pitch, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	SGPRect clip;
	clip.iLeft = button.x;
	clip.iTop = button.y;
	clip.iRight = button.x + button.width - 2;
	clip.iBottom = button.y + button.height - 2;
	if (hatch) Blt16BPPBufferHatchRect(reinterpret_cast<PIXEL*>(buffer), pitch, &clip);
	else Blt16BPPBufferShadowRect(reinterpret_cast<PIXEL*>(buffer), pitch, &clip);
	UnLockVideoSurface(FRAME_BUFFER);
}

void PlayCoopClientButtonSound(bool down, bool enabled) noexcept
{
	if (enabled) PlayJA2Sample(down ? SM_SWITCH2_IN : SM_SWITCH2_OUT, RATE_11025, 15, 1, MIDDLEPAN);
	else if (down) PlayJA2SampleFromFile("Sounds\\Disabled Button.wav", RATE_11025, 15, 1, MIDDLEPAN);
}

void DrawCoopClientHelp(const CoopClientRect& button, const wchar_t* text) noexcept
{
	if (!text || !text[0]) return;
	MOUSE_REGION region{};
	region.uiFlags = MSYS_FASTHELP | MSYS_GOT_BACKGROUND;
	region.RegionTopLeftX = static_cast<INT16>(button.x);
	region.RegionTopLeftY = static_cast<INT16>(button.y);
	region.RegionBottomRightX = static_cast<INT16>(button.x + button.width - 1);
	region.RegionBottomRightY = static_cast<INT16>(button.y + button.height - 1);
	region.FastHelpText = const_cast<CHAR16*>(text); // only read
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	DisplayFastHelp(&region);
}

void CoopClientOkBox::handle(const InputAtom& event) noexcept
{
	const std::uint16_t kind = event.usEvent;
	const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	bool ok = kind == KEY_DOWN &&
		(event.usParam == ENTER || event.usParam == ESC || event.usParam == 'n' || event.usParam == 'o');
	if (kind == LEFT_BUTTON_DOWN) pressed = FullEngineCoopClientMapAssignMessageButtonAt(x, y);
	else if (kind == LEFT_BUTTON_UP)
	{
		ok = pressed >= 0 && pressed == FullEngineCoopClientMapAssignMessageButtonAt(x, y);
		pressed = -1;
	}
	if (ok) close();
}

bool CoopClientOkBox::draw(const wchar_t* ok) noexcept
{
	if (!open()) return false;
	FullEngineCoopClientMapAssignMessageView message;
	message.text = text.c_str();
	message.ok = ok;
	message.pressed = pressed;
	message.wholeScreen = true;
	RenderFullEngineCoopClientMapAssignMessage(&message);
	if (!GetFullEngineCoopClientMapAssignDrawn().message) close();
	return open();
}
