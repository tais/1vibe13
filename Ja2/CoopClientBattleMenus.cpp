#include "CoopClientBattleMenus.h"

#include "CoopClientBook.h"
#include "FullEngineCoopClientRuntime.h"

#include "Font Control.h"
#include "Item Types.h"
#include "Items.h"
#include "SoldierTooltips.h"
#include "TileDat.h"
#include "Utilities.h"
#include "english.h"
#include "input.h"
#include "line.h"
#include "local.h"
#include "renderworld.h"
#include "tiledef.h"
#include "video.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <vector>

using namespace CoopBattleMenu;

namespace
{
using CoopSession::CoopBookChapter;

enum class Load : std::uint8_t { NotTried, Ready, Failed };
Load PictureLoad = Load::NotTried;
UINT32 Icons = 0, DoorIcons = 0, Border = 0;

bool LoadPicture(const char* name, UINT32& handle)
{
	VOBJECT_DESC picture{};
	picture.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	FilenameForBPP(const_cast<STR>(name), picture.ImageFile);
	return AddVideoObject(&picture, &handle) != FALSE;
}

bool PicturesReady() noexcept
{
	if (PictureLoad == Load::NotTried)
	{
		PictureLoad = Load::Failed;
		try
		{
			if (LoadPicture("INTERFACE\\newicons3.sti", Icons) && LoadPicture("INTERFACE\\door_op2.sti", DoorIcons) &&
				LoadPicture("INTERFACE\\button_frame.sti", Border))
				PictureLoad = Load::Ready;
		}
		catch (...) {}
		if (PictureLoad != Load::Ready)
		{
			std::fputs("[co-op client] stock's battle menu pictures could not be loaded; the right button opens no menu on this client\n",
				stderr);
			std::fflush(stderr);
		}
	}
	return PictureLoad == Load::Ready;
}

std::vector<CoopSession::CoopBattleMenuMerc> Mercs;
CoopSession::CoopPersonLook Person;
std::uint64_t ReadChanges = 0;
bool PagesRead = false;

void ReadPages() noexcept
{
	const std::uint64_t changes = CoopClientBookChanges(CoopBookChapter::BattleMenus);
	if (PagesRead && changes == ReadChanges) return;
	PagesRead = true;
	ReadChanges = changes;
	try
	{
		const auto* const mercs = CoopClientBookPage(CoopBookChapter::BattleMenus, CoopSession::CoopBattleMenuMercsPage);
		if (!mercs || !CoopSession::ReadCoopBattleMenuMercs(mercs->bytes, Mercs)) Mercs.clear();
		const auto* const person = CoopClientBookPage(CoopBookChapter::BattleMenus, CoopSession::CoopBattleMenuPersonPage);
		if (!person || !CoopSession::ReadCoopPersonLook(person->bytes, Person)) Person = {};
	}
	catch (...)
	{
		Mercs.clear();
		Person = {};
	}
}

// The action menu.
TacticalEntityId MenuMerc{};
Place MenuPlace;
std::int32_t MenuPressed = -1;
std::int32_t DoorPressed = -1;

// The button the mouse rests on, for stock's tooltip (gsFastHelpDelay).
constexpr std::uint64_t HelpDelay = 600;
std::int32_t HelpButton = -1;
std::uint64_t HelpSince = 0;

// What the last frame drew.
struct Shown
{
	std::int32_t panel = 0; // 1 the action menu, 2 the door's
	Place at;
	bool help = false;
	std::int32_t helpButton = -1;
	std::uint8_t arrows = 0;
	std::int32_t footX = 0, footY = 0;
	bool person = false;
};
bool Same(const Shown& left, const Shown& right) noexcept
{
	return left.panel == right.panel && left.at.x == right.at.x && left.at.y == right.at.y && left.help == right.help &&
		left.helpButton == right.helpButton && left.arrows == right.arrows &&
		(left.arrows == 0 || (left.footX == right.footX && left.footY == right.footY)) && left.person == right.person;
}
Shown Last;

// Stock's DisplayFastHelp: a shaded box over the button; a letter behind '|' is the
// button's key and drawn bold.
void Help(const wchar_t* text, Place button) noexcept
{
	CHAR16 words[128];
	bool bold[128] = {};
	std::size_t length = 0;
	bool key = false;
	for (const wchar_t* at = text; *at != L'\0' && length + 1 < std::size(words); ++at)
	{
		if (*at == L'|') { key = true; continue; }
		bold[length] = key;
		words[length++] = *at;
		key = false;
	}
	words[length] = L'\0';
	if (length == 0) return;
	const auto letter = [&](std::size_t index, bool draw, std::int32_t x, std::int32_t y) {
		CHAR16 one[2] = {words[index], L'\0'};
		const INT32 font = bold[index] ? FONT10ARIALBOLD : FONT10ARIAL;
		if (draw)
		{
			SetFont(font);
			SetFontBackground(FONT_MCOLOR_BLACK);
			SetFontForeground(bold[index] ? 146 : FONT_BEIGE);
			mprintf(x, y, L"%s", one);
		}
		return static_cast<std::int32_t>(StringPixLength(one, font));
	};
	std::int32_t width = 10;
	for (std::size_t index = 0; index < length; ++index) width += letter(index, false, 0, 0);
	const std::int32_t height = GetFontHeight(FONT10ARIAL) + 9;
	std::int32_t x = button.x + 10, y = (std::max)(button.y - height, std::int32_t{0});
	if (x + width >= SCREEN_WIDTH) x = SCREEN_WIDTH - width - 4;
	x = (std::max)(x, std::int32_t{0});

	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (buffer == nullptr) return;
	SetClippingRegionAndImageWidth(pitch, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	RectangleDraw(TRUE, x + 1, y + 1, x + width - 1, y + height - 1, Get16BPPColor(FROMRGB(65, 57, 15)), buffer);
	RectangleDraw(TRUE, x, y, x + width - 2, y + height - 2, Get16BPPColor(FROMRGB(227, 198, 88)), buffer);
	UnLockVideoSurface(FRAME_BUFFER);
	ShadowVideoSurfaceRect(FRAME_BUFFER, x + 2, y + 2, x + width - 3, y + height - 3);
	ShadowVideoSurfaceRect(FRAME_BUFFER, x + 2, y + 2, x + width - 3, y + height - 3);
	SetFontShadow(FONT_NEARBLACK);
	std::int32_t pen = x + 5;
	for (std::size_t index = 0; index < length; ++index) pen += letter(index, true, pen, y + 5);
	SetFontShadow(DEFAULT_SHADOW);
	InvalidateRegion(x, y, x + width, y + height);
}

// DrawQuickButton: idle, under the mouse and pressed are three pictures in a row; a
// disabled button is the second one under DrawHatchOnButton's hatch.
void Button(UINT32 picture, std::int32_t first, Place at, bool over, bool pressed, bool greyed) noexcept
{
	const auto frame = static_cast<UINT16>(first + (greyed ? 1 : pressed ? 2 : over ? 1 : 0));
	BltVideoObjectFromIndex(FRAME_BUFFER, picture, frame, at.x, at.y, VO_BLT_SRCTRANSPARENCY, nullptr);
	if (!greyed) return;
	HVOBJECT object = nullptr;
	if (!GetVideoObject(&object, picture) || object == nullptr || object->pETRLEObject == nullptr ||
		frame >= object->usNumberOfObjects) return;
	const ETRLEObject& image = object->pETRLEObject[frame];
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (buffer == nullptr) return;
	SetClippingRegionAndImageWidth(pitch, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	SGPRect clip;
	clip.iLeft = at.x;
	clip.iTop = at.y;
	clip.iRight = at.x + image.usWidth + image.sOffsetX - 1;
	clip.iBottom = at.y + image.usHeight + image.sOffsetY - 1;
	Blt16BPPBufferHatchRect(reinterpret_cast<PIXEL*>(buffer), pitch, &clip);
	UnLockVideoSurface(FRAME_BUFFER);
}

// Stock's pictures for the door's choices, by their HANDLE_DOOR_* code (Interface.cpp,
// iIconImages). Its untrap button shows the action menu's explosive.
void DoorPicture(std::uint8_t action, UINT32& picture, std::int32_t& first) noexcept
{
	picture = DoorIcons;
	switch (action)
	{
		case 9: first = 0; break;
		case 6: first = 6; break;
		case 1: first = 9; break;
		case 2: first = 12; break;
		case 7: first = 15; break;
		case 3: first = 21; break;
		case 4: first = 25; break;
		case 8: picture = Icons; first = ActionPicture(Entry::Action, HandUse::Explosive); break;
		default: picture = Icons; first = ActionPicture(CancelEntry, HandUse::None); break;
	}
}

// The panel, its buttons and the tooltip of the one the mouse rests on.
template <class Draw, class Words>
void Panel(Place panel, std::int32_t pressed, Shown& now, Draw draw, Words words) noexcept
{
	BltVideoObjectFromIndex(FRAME_BUFFER, Border, 0, panel.x, panel.y, VO_BLT_SRCTRANSPARENCY, nullptr);
	const std::int32_t over = ButtonAt(panel, gusMouseXPos, gusMouseYPos);
	for (std::size_t button = 0; button < Buttons; ++button)
	{
		const bool under = static_cast<std::int32_t>(button) == over;
		draw(button, ButtonPlace(panel, button), under, under && pressed == over);
	}
	InvalidateRegion(panel.x, panel.y, panel.x + PanelWidth, panel.y + PanelHeight);
	const std::uint64_t clock = FullEngineCoopClientMessageClock();
	if (over != HelpButton)
	{
		HelpButton = over;
		HelpSince = clock;
	}
	now.at = panel;
	if (over < 0 || clock - HelpSince < HelpDelay) return;
	const wchar_t* const text = words(static_cast<std::size_t>(over));
	if (text == nullptr || text[0] == L'\0') return;
	now.help = true;
	now.helpButton = over;
	Help(text, ButtonPlace(panel, static_cast<std::size_t>(over)));
}

void DrawArrows(std::uint8_t shown, std::int32_t footX, std::int32_t footY) noexcept
{
	const Arrows arrows = ArrowsFor(shown);
	for (std::size_t index = 0; index < arrows.count; ++index)
	{
		const Arrow& arrow = arrows.at[index];
		const std::uint16_t tile = arrow.picture == ArrowPicture::Up ? SECONDPOINTERS3 :
			arrow.picture == ArrowPicture::Down ? SECONDPOINTERS4 :
			arrow.picture == ArrowPicture::ClimbUp ? SECONDPOINTERS8 : SECONDPOINTERS7;
		const TILE_ELEMENT& element = gTileDatabase[tile];
		if (element.hTileSurface == nullptr) continue;
		const std::int32_t x = footX + arrow.dx, y = footY + arrow.dy;
		BltVideoObject(FRAME_BUFFER, element.hTileSurface, element.usRegionIndex, x, y, VO_BLT_SRCTRANSPARENCY, nullptr);
		InvalidateRegion(x, y, x + 40, y + 40);
	}
}

// Alt over a person: the server's words for them, asked for again while the key is held,
// for a person drops their gun and a merc comes nearer.
constexpr std::uint64_t LookAgain = 1000;
TacticalEntityId AskedLooker{}, AskedPerson{};
std::uint64_t AskedAt = 0;

bool DrawPerson(TacticalEntityId looker, TacticalEntityId person) noexcept
{
	if (!looker.valid() || !person.valid())
	{
		AskedPerson = {};
		return false;
	}
	const std::uint64_t clock = FullEngineCoopClientMessageClock();
	if ((looker != AskedLooker || person != AskedPerson || clock - AskedAt >= LookAgain) && !CoopClientBookOrderPending())
	{
		try
		{
			CoopSession::CoopBookWriter order;
			CoopSession::WriteCoopPersonLookOrder(order, looker, person);
			if (SendCoopClientBookOrder(CoopSession::CoopPersonLookOrder, order))
			{
				AskedLooker = looker;
				AskedPerson = person;
				AskedAt = clock;
			}
		}
		catch (...) {}
	}
	if (Person.merc != looker || Person.person != person || Person.text.empty()) return false;
	DrawSoldierTooltip(Person.text.c_str());
	return true;
}
}

const CoopSession::CoopBattleMenuMerc* CoopClientBattleMenuMerc(TacticalEntityId merc) noexcept
{
	ReadPages();
	const auto row = std::find_if(Mercs.begin(), Mercs.end(),
		[&](const CoopSession::CoopBattleMenuMerc& candidate) { return candidate.merc == merc; });
	return row == Mercs.end() ? nullptr : &*row;
}

HandUse CoopClientHandUse(std::uint16_t item) noexcept
{
	if (item >= MAXITEMS) return HandUse::None;
	if (ItemIsToolkit(item)) return HandUse::Toolkit;
	if (ItemIsWirecutters(item)) return HandUse::Wirecutters;
	switch (Item[item].usItemClass)
	{
		case IC_PUNCH: return HandUse::Punch;
		case IC_GUN: return HandUse::Gun;
		case IC_BLADE: return HandUse::Blade;
		case IC_GRENADE:
		case IC_BOMB: return HandUse::Explosive;
		case IC_MEDKIT: return HandUse::Medkit;
		default: return HandUse::None;
	}
}

bool OpenCoopClientActionMenu(TacticalEntityId merc, std::int32_t mouseX, std::int32_t mouseY) noexcept
{
	if (!merc.valid() || !PicturesReady()) return false;
	MenuMerc = merc;
	MenuPlace = ActionMenuPlace(mouseX, mouseY, SCREEN_WIDTH, gsVIEWPORT_WINDOW_END_Y);
	MenuPressed = HelpButton = -1;
	return true;
}

bool CoopClientActionMenuOpen() noexcept { return MenuMerc.valid(); }
TacticalEntityId CoopClientActionMenuMerc() noexcept { return MenuMerc; }

void CloseCoopClientActionMenu() noexcept
{
	MenuMerc = {};
	MenuPressed = -1;
}

CoopClientActionPick HandleCoopClientActionMenuInput(const InputAtom& event, HandUse hand) noexcept
{
	CoopClientActionPick pick;
	if (!CoopClientActionMenuOpen()) return pick;
	const std::int32_t button = ButtonAt(MenuPlace, static_cast<std::int32_t>(_EvMouseX(&event)),
		static_cast<std::int32_t>(_EvMouseY(&event)));
	switch (event.usEvent)
	{
		case KEY_DOWN:
			if (event.usParam == ESC) CloseCoopClientActionMenu();
			break;
		case LEFT_BUTTON_DOWN:
			MenuPressed = button;
			break;
		case LEFT_BUTTON_UP:
		{
			const std::int32_t pressed = MenuPressed;
			MenuPressed = -1;
			// Beside the buttons the menu closes; a grey button does nothing.
			if (button < 0) CloseCoopClientActionMenu();
			else if (button == pressed)
			{
				const Entry entry = ActionButtons[static_cast<std::size_t>(button)];
				if (ActionGreyed(entry, hand, CoopClientBattleMenuMerc(MenuMerc))) break;
				CloseCoopClientActionMenu();
				pick.picked = entry != CancelEntry;
				pick.entry = entry;
			}
			break;
		}
		case RIGHT_BUTTON_DOWN:
			// The right button that held the menu open is let go first; a new press closes it.
			CloseCoopClientActionMenu();
			break;
		default:
			break;
	}
	return pick;
}

void PressCoopClientDoorMenu(const FullEngineCoopClientDoorMenuView& menu, std::int32_t x, std::int32_t y) noexcept
{
	FullEngineCoopClientDoorMenuGeometry geometry;
	DoorPressed = BuildFullEngineCoopClientDoorMenuGeometry(menu, geometry)
		? ButtonAt({geometry.box.left, geometry.box.top}, x, y) : -1;
}

void ReleaseCoopClientDoorMenu() noexcept { DoorPressed = -1; }

bool TakeCoopClientBattleMenusAnswer(const CoopSession::CoopBookAnswer& answer)
{
	return answer.kind == CoopSession::CoopPersonLookOrder;
}

void RenderCoopClientBattleMenus(const CoopClientBattleMenusView& view) noexcept
{
	ReadPages();
	Shown now;
	FullEngineCoopClientDoorMenuGeometry geometry;
	const bool door = BuildFullEngineCoopClientDoorMenuGeometry(view.door, geometry) && PicturesReady();
	if (!door) DoorPressed = -1;
	if (view.arrows != 0)
	{
		DrawArrows(view.arrows, view.footX, view.footY);
		now.arrows = view.arrows;
		now.footX = view.footX;
		now.footY = view.footY;
	}
	if (door)
	{
		now.panel = 2;
		std::array<wchar_t, FullEngineCoopClientDoorMenuLabelUnits + 1> label{};
		Panel({geometry.box.left, geometry.box.top}, DoorPressed, now,
			[&](std::size_t button, Place at, bool over, bool pressed) {
				UINT32 picture = 0;
				std::int32_t first = 0;
				DoorPicture(FullEngineCoopClientDoorMenuActions[button], picture, first);
				Button(picture, first, at, over, pressed, view.door.disabled[button]);
			},
			[&](std::size_t button) -> const wchar_t* {
				const std::size_t length = (std::min)(std::size_t{view.door.labelLengths[button]}, label.size() - 1);
				for (std::size_t unit = 0; unit < length; ++unit) label[unit] = static_cast<wchar_t>(view.door.labels[button][unit]);
				label[length] = L'\0';
				return label.data();
			});
	}
	else if (CoopClientActionMenuOpen())
	{
		now.panel = 1;
		const CoopSession::CoopBattleMenuMerc* const merc = CoopClientBattleMenuMerc(MenuMerc);
		Panel(MenuPlace, MenuPressed, now,
			[&](std::size_t button, Place at, bool over, bool pressed) {
				const Entry entry = ActionButtons[button];
				Button(Icons, ActionPicture(entry, view.hand), at, over, pressed, ActionGreyed(entry, view.hand, merc));
			},
			[&](std::size_t button) { return view.actionHelp[button]; });
	}
	now.person = DrawPerson(view.looker, view.person);
	// The world is painted bit by bit: what moved or went leaves its picture behind. The
	// tooltips shade the ground under them, which must be fresh every time.
	if (now.person || now.help || !Same(now, Last)) SetRenderFlags(RENDER_FLAG_FULL);
	Last = now;
}
