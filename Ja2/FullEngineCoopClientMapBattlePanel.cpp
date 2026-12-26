#include "FullEngineCoopClientMapBattlePanel.h"

#include "Font Control.h"
#include "Multi Language Graphic Utils.h"
#include "PreBattle Interface.h"
#include "Utilities.h"
#include "WordWrap.h"
#include "input.h"
#include "line.h"
#include "local.h"
#include "mapscreen.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "video.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cwchar>

namespace Code = FullEngineCoopClientMapBattle::Code;
static_assert(Code::Invasion == ENEMY_INVASION_CODE && Code::Encounter == ENEMY_ENCOUNTER_CODE &&
	Code::Ambush == ENEMY_AMBUSH_CODE && Code::EnteringEnemySector == ENTERING_ENEMY_SECTOR_CODE &&
	Code::CreatureAttack == CREATURE_ATTACK_CODE && Code::BloodcatAmbush == BLOODCAT_AMBUSH_CODE &&
	Code::EnteringBloodcatLair == ENTERING_BLOODCAT_LAIR_CODE && Code::AmbushDeployment == ENEMY_AMBUSH_DEPLOYMENT_CODE &&
	Code::InvasionAirdrop == ENEMY_INVASION_AIRDROP_CODE && Code::ConcealInsertion == CONCEALINSERTION_CODE &&
	Code::BloodcatAttack == BLOODCAT_ATTACK_CODE && Code::ZombieAttack == ZOMBIE_ATTACK_CODE &&
	Code::BanditAttack == BANDIT_ATTACK_CODE && Code::TransportIntercept == TRANSPORT_INTERCEPT_CODE,
	"the pre-battle model uses stock's encounter codes");

namespace
{
namespace Battle = FullEngineCoopClientMapBattle;
enum class Load : std::uint8_t { NotTried, Ready, Failed };
Load PanelLoad = Load::NotTried;
UINT32 Panel = 0, ButtonPicture = 0;
FullEngineCoopClientMapBattleDrawn Drawn;

// The panel picture's parts (PreBattle Interface.cpp) and the buttons'
// frames (LoadButtonImage: normal 0, pressed 1, no grayed or hilite frame).
enum : UINT16 { MainPanel, TitleBarPiece, TopColumn, BottomColumn, UninvolvedHeader };
constexpr UINT16 ButtonNormal = 0, ButtonPressed = 1;
constexpr std::array<std::int32_t, Battle::Buttons> ButtonX = {27, 98, 169};
constexpr std::int32_t ButtonY = 54;
// The button labels (SpecifyGeneralButtonTextAttributes, SpecifyButtonHilitedTextColors,
// SpecifyButtonTextOffsets, SpecifyButtonTextWrappedWidth).
constexpr UINT8 ButtonShadow = 141;
constexpr std::int32_t ButtonTextX = 8, ButtonTextY = 7, ButtonTextWidth = 51;

// InitPreBattleInterface's layout for the screen resolution: the panel's
// picture, its place and height, and the blanket's top-left corner.
struct Layout
{
	INT32 picture = MLG_PREBATTLEPANEL_1024x768;
	std::int32_t x = 0, y = 0, height = 647, blanketX = 0, blanketY = 0;
};
Layout PanelLayout() noexcept
{
	Layout layout;
	if (isWidescreenUI())
	{
		layout.picture = MLG_PREBATTLEPANEL_1280x720;
		layout.height = 600;
		layout.x = xResOffset + 15;
		return layout;
	}
	layout.picture = iResolution < _800x600 ? MLG_PREBATTLEPANEL
		: iResolution < _1024x768 ? MLG_PREBATTLEPANEL_800x600 : MLG_PREBATTLEPANEL_1024x768;
	layout.height = iResolution < _800x600 ? 360 : iResolution < _1024x768 ? 478 : 647;
	layout.x = xResOffset;
	layout.y = yResOffset;
	// Stock starts the blanket at yOffset across and down.
	layout.blanketX = layout.blanketY = yResOffset;
	return layout;
}
std::int32_t AllowedListHeight(const Layout& layout) noexcept
{
	return layout.height - Battle::TopY - Battle::BottomHeight;
}

bool LoadPanel()
{
	SGPFILENAME picture{};
	if (GetMLGFilename(picture, PanelLayout().picture) == FALSE) return false;
	VOBJECT_DESC desc{};
	desc.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	std::strncpy(desc.ImageFile, picture, sizeof(desc.ImageFile) - 1);
	if (AddVideoObject(&desc, &Panel) == FALSE) return false;
	VOBJECT_DESC button{};
	button.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	FilenameForBPP(const_cast<STR>("INTERFACE\\PreBattleButton.sti"), button.ImageFile);
	return AddVideoObject(&button, &ButtonPicture) != FALSE;
}

template <std::size_t Size>
void Copy(std::array<wchar_t, Size>& to, const wchar_t* from) noexcept
{
	to.fill(L'\0');
	if (from == nullptr) return;
	const std::size_t length = std::min(std::wcslen(from), to.size() - 1);
	std::copy(from, from + length, to.begin());
}

// A null-terminated copy stock's text routines can take (they want STR16).
struct Line
{
	CHAR16 text[128];
	explicit Line(const wchar_t* from) noexcept
	{
		const std::size_t length = from == nullptr ? 0 : std::min(std::wcslen(from), std::size_t(127));
		if (length) std::copy(from, from + length, text);
		text[length] = L'\0';
	}
	std::int32_t width(UINT32 font) noexcept { return StringPixLength(text, font); }
};

// mprintf through "%s", so a label's '%' prints as itself.
void Print(std::int32_t x, std::int32_t y, const CHAR16* text) noexcept
{
	mprintf(static_cast<INT32>(x), static_cast<INT32>(y), L"%s", text);
}

// A label right-aligned on `right`, narrowed as stock narrows one wider than `room`.
void Label(const wchar_t* text, std::int32_t right, std::int32_t y, std::int32_t room) noexcept
{
	Line line(text);
	UINT32 font = BLOCKFONT;
	std::int32_t width = line.width(font);
	if (width > room)
	{
		font = BLOCKFONTNARROW;
		width = line.width(font);
	}
	SetFont(font);
	Print(right - width, y, line.text);
}

// A text centred in a column (left, room), as the panel's rows and counts.
void Centred(const wchar_t* text, UINT32 font, std::int32_t left, std::int32_t room, std::int32_t y,
	std::array<wchar_t, 32>* drawn = nullptr) noexcept
{
	Line line(text);
	if (drawn != nullptr) Copy(*drawn, line.text);
	Print(left + (room - line.width(font)) / 2, y, line.text);
}

// QuickCreateButton's region: from its place to the place plus the largest
// frame (offsets included); MSYS regions include their last column and row.
bool ButtonRegion(std::size_t button, FullEngineCoopClientMapBattleRect& rect) noexcept
{
	HVOBJECT object = nullptr;
	if (button >= Battle::Buttons || !GetVideoObject(&object, ButtonPicture) || object == nullptr ||
		object->pETRLEObject == nullptr) return false;
	std::int32_t width = 0, height = 0;
	for (const UINT16 frame : {ButtonNormal, ButtonPressed})
	{
		if (frame >= object->usNumberOfObjects) return false;
		const ETRLEObject& picture = object->pETRLEObject[frame];
		width = std::max(width, static_cast<std::int32_t>(picture.usWidth + picture.sOffsetX));
		height = std::max(height, static_cast<std::int32_t>(picture.usHeight + picture.sOffsetY));
	}
	const Layout layout = PanelLayout();
	rect.x = ButtonX[button] + layout.x;
	rect.y = ButtonY + layout.y;
	rect.width = width + 1;
	rect.height = height + 1;
	return width > 0 && height > 0;
}

bool Inside(const FullEngineCoopClientMapBattleRect& rect, std::int32_t x, std::int32_t y) noexcept
{
	return rect.width > 0 && rect.height > 0 && x >= rect.x && y >= rect.y && x < rect.x + rect.width &&
		y < rect.y + rect.height;
}

// DrawShadeOnButton: stock's shade over a disabled button with a label,
// less the region's last column and row.
void Shade(const FullEngineCoopClientMapBattleRect& rect) noexcept
{
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (buffer == nullptr) return;
	SetClippingRegionAndImageWidth(pitch, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	SGPRect clip;
	clip.iLeft = rect.x;
	clip.iTop = rect.y;
	clip.iRight = rect.x + rect.width - 2;
	clip.iBottom = rect.y + rect.height - 2;
	Blt16BPPBufferShadowRect(reinterpret_cast<PIXEL*>(buffer), pitch, &clip);
	UnLockVideoSurface(FRAME_BUFFER);
}

// One button as stock's button system draws a quick button with a label:
// pressed frame while held, the label (DrawTextOnButton: offset, shifted
// while held, wrapped and centred, white over an enabled button under the
// mouse) and the shade when disabled.
void DrawButton(HVOBJECT picture, std::size_t button, const FullEngineCoopClientMapBattleView& view) noexcept
{
	FullEngineCoopClientMapBattleRect region;
	if (!ButtonRegion(button, region)) return;
	const bool enabled = view.enabled[button];
	const bool held = enabled && view.pressed[button];
	const UINT16 frame = held ? ButtonPressed : ButtonNormal;
	BltVideoObject(FRAME_BUFFER, picture, frame, region.x, region.y, VO_BLT_SRCTRANSPARENCY, nullptr);
	Drawn.buttonFrames[button] = frame;
	const bool hilited = enabled && Inside(region, gusMouseXPos, gusMouseYPos);
	Drawn.buttonHilited[button] = hilited;
	Line label(view.buttonText[button]);
	if (label.text[0] != L'\0')
	{
		const std::int32_t width = region.width - 1, height = region.height - 1;
		SetFontDestBuffer(FRAME_BUFFER, region.x + 3, region.y + 2, region.x + width - 3, region.y + height - 2, FALSE);
		SetFontShadow(hilited ? FONT_NEARBLACK : ButtonShadow);
		const std::int32_t shift = held ? 1 : 0;
		DisplayWrappedString(static_cast<UINT16>(region.x + ButtonTextX + shift),
			static_cast<UINT16>(region.y + ButtonTextY + shift), static_cast<UINT16>(ButtonTextWidth), 1, BLOCKFONT,
			hilited ? FONT_WHITE : FONT_BEIGE, label.text, FONT_MCOLOR_BLACK, FALSE, CENTER_JUSTIFIED);
		SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	}
	if (!enabled)
	{
		Shade(region);
		Drawn.buttonShaded[button] = true;
	}
}
}

bool FullEngineCoopClientMapBattleReady() noexcept
{
	if (PanelLoad == Load::NotTried)
	{
		PanelLoad = Load::Failed;
		try
		{
			if (LoadPanel()) PanelLoad = Load::Ready;
		}
		catch (...) {}
		if (PanelLoad != Load::Ready)
		{
			std::fputs("[co-op client] the stock pre-battle panel could not be loaded\n", stderr);
			std::fflush(stderr);
		}
	}
	return PanelLoad == Load::Ready;
}

bool FullEngineCoopClientMapBattlePanelRect(FullEngineCoopClientMapBattleRect& rect) noexcept
{
	if (!FullEngineCoopClientMapBattleReady()) return false;
	const Layout layout = PanelLayout();
	// MSYS_DefineRegion(&PBInterfaceBlanket, blanketX, blanketY, WIDTH + x, height + y): inclusive.
	rect.x = layout.blanketX;
	rect.y = layout.blanketY;
	rect.width = Battle::Width + layout.x - layout.blanketX + 1;
	rect.height = layout.height + layout.y - layout.blanketY + 1;
	return true;
}

bool FullEngineCoopClientMapBattleButtonRect(FullEngineCoopClientMapBattle::Button button,
	FullEngineCoopClientMapBattleRect& rect) noexcept
{
	return FullEngineCoopClientMapBattleReady() && ButtonRegion(static_cast<std::size_t>(button), rect);
}

std::int32_t FullEngineCoopClientMapBattleListRoom() noexcept
{
	return AllowedListHeight(PanelLayout());
}

std::size_t FullEngineCoopClientMapBattleButtonAt(std::int32_t x, std::int32_t y) noexcept
{
	for (std::size_t button = 0; button < Battle::Buttons; ++button)
	{
		FullEngineCoopClientMapBattleRect rect;
		if (FullEngineCoopClientMapBattleButtonRect(static_cast<Battle::Button>(button), rect) && Inside(rect, x, y))
			return button;
	}
	return Battle::Buttons;
}

bool FullEngineCoopClientMapBattleOver(std::int32_t x, std::int32_t y) noexcept
{
	FullEngineCoopClientMapBattleRect rect;
	return FullEngineCoopClientMapBattlePanelRect(rect) && Inside(rect, x, y);
}

void RenderFullEngineCoopClientMapBattle(const FullEngineCoopClientMapBattleView* view) noexcept
{
	Drawn.shown = false;
	if (view == nullptr || !FullEngineCoopClientMapBattleReady()) return;
	HVOBJECT panel = nullptr, buttons = nullptr;
	if (!GetVideoObject(&panel, Panel) || !GetVideoObject(&buttons, ButtonPicture)) return;
	const Layout layout = PanelLayout();
	const std::int32_t x0 = layout.x, y0 = layout.y;
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	BltVideoObject(FRAME_BUFFER, panel, MainPanel, x0, y0, VO_BLT_SRCTRANSPARENCY, nullptr);

	// RenderPBHeader: the header centred on 130, blinking white and light red
	// for an ambush or a raid; then the title bar pieces out to each side.
	SetFont(FONT10ARIALBOLD);
	const UINT8 headerColour = view->blink ? (view->blinkWhite ? FONT_WHITE : FONT_LTRED) : FONT_BEIGE;
	SetFontForeground(headerColour);
	SetFontShadow(FONT_NEARBLACK);
	Line header(view->header);
	const std::int32_t headerWidth = header.width(FONT10ARIALBOLD);
	const std::int32_t headerX = 130 - headerWidth / 2;
	Print(headerX + x0, 4 + y0, header.text);
	for (std::int32_t x = headerX - 12; x > 20; x -= 10)
		BltVideoObject(FRAME_BUFFER, panel, TitleBarPiece, x + x0, 6 + y0, VO_BLT_SRCTRANSPARENCY, nullptr);
	for (std::int32_t x = headerX + headerWidth + 2; x < 231; x += 10)
		BltVideoObject(FRAME_BUFFER, panel, TitleBarPiece, x + x0, 6 + y0, VO_BLT_SRCTRANSPARENCY, nullptr);

	// The labels, narrowed when wide.
	SetFontForeground(FONT_BEIGE);
	Label(view->location, 65 + x0, 17 + y0, 64);
	Label(view->foes, 54 + x0, 38 + y0, 52);
	Label(view->mercs, 139 + x0, 38 + y0, 52);
	Label(view->militia, 224 + x0, 38 + y0, 52);

	// The lists' background: the involved rows' column pieces down to the
	// uninvolved block, its rows' pieces, and its header, clipped to the room.
	const std::int32_t allowed = AllowedListHeight(layout);
	const std::size_t involved = view->listsKnown ? std::min(view->involvedCount, view->involved.size()) : 0;
	const std::size_t uninvolved = view->listsKnown ? std::min(view->uninvolvedCount, view->uninvolved.size()) : 0;
	const std::int32_t start = Battle::UninvolvedStart(involved, uninvolved, allowed);
	const std::int32_t uninvolvedHeight = Battle::UninvolvedRelevantHeight +
		static_cast<std::int32_t>(uninvolved ? uninvolved : 1) * Battle::RowHeight;
	SGPRect saved;
	GetClippingRect(&saved);
	SGPRect clip;
	clip.iLeft = x0;
	clip.iTop = y0 + Battle::TopY;
	clip.iRight = x0 + Battle::Width;
	clip.iBottom = y0 + Battle::TopY + allowed;
	SetClippingRect(&clip);
	const std::int32_t top = Battle::TopY - view->scroll;
	for (std::int32_t y = top; y < top + start; y += Battle::RowHeight)
		BltVideoObject(FRAME_BUFFER, panel, TopColumn, 186 + x0, y + y0, VO_BLT_CLIP | VO_BLT_SRCTRANSPARENCY, nullptr);
	for (std::int32_t y = top + start + Battle::RowHeight; y < top + start + uninvolvedHeight; y += Battle::RowHeight)
		BltVideoObject(FRAME_BUFFER, panel, BottomColumn, 161 + x0, y + y0, VO_BLT_CLIP | VO_BLT_SRCTRANSPARENCY, nullptr);
	BltVideoObject(FRAME_BUFFER, panel, UninvolvedHeader, 8 + x0,
		y0 + top + start - Battle::UninvolvedOffsetHeight, VO_BLT_CLIP | VO_BLT_SRCTRANSPARENCY, nullptr);
	SetClippingRect(&saved);

	// The sector line and the three counts.
	SetFont(FONT10ARIAL);
	SetFontForeground(FONT_YELLOW);
	SetFontShadow(FONT_NEARBLACK);
	Line sector(view->sector);
	Print(70 + x0, 17 + y0, sector.text);
	SetFont(FONT14ARIAL);
	wchar_t enemies[16], mercs[16], militia[16];
	if (view->enemiesKnown) (std::swprintf)(enemies, 16, L"%u", view->enemies);
	else std::wcscpy(enemies, L"?");
	(std::swprintf)(mercs, 16, L"%u", view->involvedMercs);
	(std::swprintf)(militia, 16, L"%u", view->militiaCount);
	Centred(enemies, FONT14ARIAL, 57 + x0, 27, 36 + y0);
	Centred(mercs, FONT14ARIAL, 142 + x0, 27, 36 + y0);
	Centred(militia, FONT14ARIAL, 227 + x0, 27, 36 + y0);

	// The rows, clipped to the lists' room: the battle's mercs with their
	// assignment, condition, HP and BP; the others with their assignment,
	// location, destination and departure.
	SetFont(BLOCKFONT2);
	SetFontForeground(FONT_YELLOW);
	SetFontDestBuffer(FRAME_BUFFER, x0, y0 + Battle::TopY, x0 + Battle::Width, y0 + Battle::TopY + allowed, FALSE);
	Drawn.involvedCount = involved;
	Drawn.uninvolvedCount = uninvolved;
	std::int32_t y = top + Battle::TopTextBuffer + y0;
	for (std::size_t index = 0; index < involved; ++index, y += Battle::RowHeight)
	{
		const auto& row = view->involved[index];
		auto& drawn = Drawn.involved[index];
		wchar_t health[16], breath[16];
		(std::swprintf)(health, 16, L"%u%%", row.health);
		(std::swprintf)(breath, 16, L"%u%%", row.breath);
		Centred(row.name, BLOCKFONT2, 17 + x0, 52, y, &drawn[0]);
		Centred(row.assignment, BLOCKFONT2, 72 + x0, 54, y, &drawn[1]);
		Centred(row.condition, BLOCKFONT2, 129 + x0, 58, y, &drawn[2]);
		Centred(health, BLOCKFONT2, 189 + x0, 25, y, &drawn[3]);
		Centred(breath, BLOCKFONT2, 217 + x0, 25, y, &drawn[4]);
	}
	const std::int32_t uninvolvedTop = y0 + top + Battle::TopTextBuffer + start + Battle::UninvolvedRelevantHeight;
	Drawn.scroll = view->scroll;
	Drawn.none = view->listsKnown && !uninvolved;
	if (Drawn.none) Centred(view->none, BLOCKFONT2, 17 + x0, 52, uninvolvedTop);
	y = uninvolvedTop;
	for (std::size_t index = 0; index < uninvolved; ++index, y += Battle::RowHeight)
	{
		const auto& row = view->uninvolved[index];
		auto& drawn = Drawn.uninvolved[index];
		Centred(row.name, BLOCKFONT2, 17 + x0, 52, y, &drawn[0]);
		Centred(row.assignment, BLOCKFONT2, 72 + x0, 54, y, &drawn[1]);
		Centred(row.location, BLOCKFONT2, 128 + x0, 33, y, &drawn[2]);
		if (row.destination != nullptr && row.destination[0] != L'\0')
			Centred(row.destination, BLOCKFONT2, 164 + x0, 41, y, &drawn[3]);
		else drawn[3].fill(L'\0');
		Centred(row.departure, BLOCKFONT2, 208 + x0, 34, y, &drawn[4]);
	}
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);

	// The buttons, on top.
	Drawn.buttonShaded = {};
	for (std::size_t button = 0; button < Battle::Buttons; ++button) DrawButton(buttons, button, *view);

	++Drawn.frames;
	Drawn.shown = true;
	Drawn.headerColour = headerColour;
	Copy(Drawn.header, header.text);
	Copy(Drawn.sector, sector.text);
	Copy(Drawn.enemies, enemies);
	Copy(Drawn.mercs, mercs);
	Copy(Drawn.militia, militia);
}

const FullEngineCoopClientMapBattleDrawn& GetFullEngineCoopClientMapBattleDrawn() noexcept
{
	return Drawn;
}
