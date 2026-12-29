#include "FullEngineCoopClientPresentationInventory.h"
#include "DedicatedCoopAttack.h"

#include "Font Control.h"
#include "Font.h"
#include "Interface Items.h"
#include "InterfaceItemImages.h"
#include "Items.h"
#include "Handle Items.h"
#include "GameSettings.h"
#include "Cursors.h"
#include "Weapons.h"
#include "himage.h"
#include "local.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"

#include <algorithm>
#include <array>
#include <limits>

namespace
{
using Rect = FullEngineCoopClientPassiveUiRect;

bool OnScreen(const Rect& rect) noexcept
{
	return rect.valid() && rect.right <= SCREEN_WIDTH && rect.bottom <= SCREEN_HEIGHT;
}
struct SurfaceLock
{
	UINT32 pitch = 0;
	PIXEL* pixels = reinterpret_cast<PIXEL*>(LockVideoSurface(FRAME_BUFFER, &pitch));
	~SurfaceLock() { if (pixels) UnLockVideoSurface(FRAME_BUFFER); }
	bool valid() const noexcept
	{
		return pixels && pitch % sizeof(PIXEL) == 0 &&
			static_cast<std::uint64_t>(SCREEN_WIDTH) * sizeof(PIXEL) <= pitch;
	}
};
bool Fill(const Rect& rect, PIXEL pixel) noexcept
{
	if (!OnScreen(rect)) return false;
	SurfaceLock surface;
	if (!surface.valid()) return false;
	const auto stride = surface.pitch / sizeof(PIXEL);
	for (std::int32_t y = rect.top; y < rect.bottom; ++y)
		std::fill(surface.pixels + std::size_t(y) * stride + rect.left,
			surface.pixels + std::size_t(y) * stride + rect.right, pixel);
	return true;
}
HVOBJECT TinyFont() noexcept
{
	if (!gfFontsInit || TINYFONT1 < 0 || TINYFONT1 >= MAX_FONTS || !IsFontLoaded(TINYFONT1)) return nullptr;
	HVOBJECT const font = GetFontObject(TINYFONT1);
	return font && font->pETRLEObject && font->usNumberOfObjects ? font : nullptr;
}
bool Text(HVOBJECT font, const std::uint16_t* text, const Rect& rect, PIXEL pixel) noexcept
{
	if (!font || !text || !OnScreen(rect)) return false;
	std::array<std::uint16_t, 160> glyphs{};
	std::array<UINT32, 160> widths{};
	std::size_t count = 0;
	for (; count < glyphs.size() && text[count]; ++count)
	{
		INT16 glyph = -1;
		if (!TryGetIndex(static_cast<CHAR16>(text[count]), &glyph) || glyph < 0 ||
			static_cast<UINT16>(glyph) >= font->usNumberOfObjects)
		{
			if (!TryGetIndex(L'?', &glyph) || glyph < 0 ||
				static_cast<UINT16>(glyph) >= font->usNumberOfObjects) return false;
		}
		glyphs[count] = static_cast<std::uint16_t>(glyph);
		widths[count] = GetWidth(font, glyph);
	}
	if (count == glyphs.size()) return false;
	SurfaceLock surface;
	if (!surface.valid()) return false;
	SGPRect clip{rect.left, rect.top, rect.right, rect.bottom};
	std::int64_t x = rect.left;
	for (std::size_t i = 0; i < count && x < rect.right; ++i)
	{
		if (!Blt8BPPDataTo16BPPBufferMonoShadowClip(surface.pixels, surface.pitch, font,
			static_cast<INT32>(x), rect.top, glyphs[i], &clip, pixel, 0, 0)) return false;
		x += widths[i];
	}
	return true;
}
bool KnownItem(std::uint16_t item) noexcept
{
	return item != 0 && item < MAXITEMS && item < gMAXITEMS_READ &&
		Item[item].ubGraphicType <= MAX_PITEMS;
}
}

bool DrawFullEngineCoopClientLootCaption(const std::uint16_t* text, const Rect& place) noexcept
{
	HVOBJECT const font = TinyFont();
	return font && Fill(place, Get16BPPColor(FROMRGB(9, 12, 10))) &&
		Text(font, text, place, Get16BPPColor(FROMRGB(230, 230, 211)));
}

bool FullEngineCoopClientItemCursorGraphic(std::uint16_t item, std::uint32_t& videoObject,
	std::uint16_t& frame) noexcept
{
	if (!KnownItem(item)) return false;
	try
	{
		const UINT32 handle = GetInterfaceGraphicForItem(&Item[item]);
		HVOBJECT object = nullptr;
		if (!GetVideoObject(&object, handle) || !object || !object->pETRLEObject) return false;
		const UINT16 index = g_bUsePngItemImages ? 0 : Item[item].ubGraphicNum;
		if (index >= object->usNumberOfObjects) return false;
		videoObject = handle;
		frame = index;
		return true;
	}
	catch (...) { return false; }
}

bool FullEngineCoopClientItemFitsOnto(std::uint16_t held, std::uint16_t target) noexcept
{
	try
	{
		if (held == 0 || target == 0 || held >= MAXITEMS || target >= MAXITEMS || held == target) return false;
		// A magazine loads the gun it fits; a box of ammunition does not.
		if (Item[held].usItemClass == IC_AMMO && Item[target].usItemClass == IC_GUN)
			return Magazine[Item[held].ubClassIndex].ubMagType < AMMO_BOX &&
				Magazine[Item[held].ubClassIndex].ubCalibre == Weapon[target].ubCalibre;
		return ValidAttachment(held, target) || ValidLaunchable(held, target);
	}
	catch (...) { return false; }
}

bool FullEngineCoopClientHandItemIsMelee(std::uint16_t item) noexcept
{
	return item < MAXITEMS && (Item[item].usItemClass == IC_BLADE || Item[item].usItemClass == IC_PUNCH);
}

bool FullEngineCoopClientItemIsGun(std::uint16_t item) noexcept
{
	return item < MAXITEMS && (Item[item].usItemClass & IC_GUN) != 0;
}

namespace
{
// What stock's cursor for the item in hand stands for when a click uses it on a
// tile or a person: GetActionModeCursor from item numbers alone, where the
// later rules win.
enum class HandUse : std::uint8_t
{
	None, Bomb, Remote, Wirecutters, Repair, Jar, TinCan, Refuel, Fortify, Handcuffs, Camera, BloodBag, Splint, Apply
};
HandUse HandUseOf(std::uint16_t item) noexcept
{
	const INVTYPE& hand = Item[item];
	// Weapons and first aid have orders of their own.
	if ((hand.usItemClass & (IC_GUN | IC_LAUNCHER | IC_THROWING_KNIFE | IC_THROWN | IC_GRENADE)) != 0 ||
		hand.usItemClass == IC_MEDKIT || item == NONE)
		return HandUse::None;
	if (hand.ubCursor != AIDCURS && hand.usItemClass != IC_BOMB && ItemCanBeAppliedToOthers(item)) return HandUse::Apply;
	if (HasItemFlag(item, MEDICAL_SPLINT)) return HandUse::Splint;
	if (HasItemFlag(item, EMPTY_BLOOD_BAG)) return HandUse::BloodBag;
	if (HasItemFlag(item, CAMERA)) return HandUse::Camera;
	if (gGameExternalOptions.fAllowPrisonerSystem && HasItemFlag(item, HANDCUFFS)) return HandUse::Handcuffs;
	// The tile does not matter to these two (stock passes 1 as well).
	if (!ItemIsWirecutters(item) && (IsStructureConstructItem(item, 1, nullptr) || IsStructureDeconstructItem(item, 1, nullptr)))
		return HandUse::Fortify;
	if (hand.usItemClass == IC_BOMB) return HandUse::Bomb;
	switch (hand.ubCursor)
	{
		case BOMBCURS: return HandUse::Bomb;
		case REMOTECURS: return ItemHasXRay(item) ? HandUse::None : HandUse::Remote;
		case WIRECUTCURS: return HandUse::Wirecutters;
		case REPAIRCURS: return HandUse::Repair;
		case JARCURS: return HandUse::Jar;
		case TINCANCURS: return HandUse::TinCan;
		case REFUELCURS: return HandUse::Refuel;
		default: return HandUse::None;
	}
}
}

std::uint32_t FullEngineCoopClientHandItemCursor(std::uint16_t item, bool useful, bool overSomebody) noexcept
{
	switch (item < MAXITEMS ? HandUseOf(item) : HandUse::None)
	{
		case HandUse::Bomb:
			if (!overSomebody || !ItemCanBeAppliedToOthers(item)) return CURSOR_BOMB_GRAY;
			return useful ? CURSOR_APPLYITEM : CURSOR_APPLYITEM_RED;
		case HandUse::Remote: return CURSOR_REMOTE_GRAY;
		case HandUse::Wirecutters: return useful ? CURSOR_GOOD_WIRECUT : CURSOR_BAD_WIRECUT;
		case HandUse::Repair: return useful ? CURSOR_REPAIR : CURSOR_REPAIRRED;
		// Stock's red jar and red can are the ones with something to fill.
		case HandUse::Jar: return useful ? CURSOR_JARRED : CURSOR_JAR;
		case HandUse::Refuel: return useful ? CURSOR_FUEL_RED : CURSOR_FUEL;
		case HandUse::TinCan: return useful ? CURSOR_CAN : CURSOR_CANRED;
		case HandUse::Fortify: return useful ? CURSOR_FORTIFICATION : CURSOR_FORTIFICATION_RED;
		case HandUse::Handcuffs: return useful ? CURSOR_HANDCUFF : CURSOR_HANDCUFF_RED;
		case HandUse::Camera: return useful ? CURSOR_CAMERA : CURSOR_CAMERA_RED;
		case HandUse::BloodBag: return useful ? CURSOR_BLOODBAG : CURSOR_BLOODBAG_RED;
		case HandUse::Splint: return useful ? CURSOR_SPLINT : CURSOR_SPLINT_RED;
		case HandUse::Apply: return useful ? CURSOR_APPLYITEM : CURSOR_APPLYITEM_RED;
		case HandUse::None: break;
	}
	return CURSOR_NORMAL;
}

std::uint8_t FullEngineCoopClientHandActionKind(std::uint16_t item, std::uint8_t weaponMode) noexcept
{
	if (item >= MAXITEMS) return 0;
	const INVTYPE& hand = Item[item];
	// The weapon mode wins first (GetActionModeCursor, usedWeaponNumber). An
	// attached launcher's modes are stock's trajectory cursor; co-op's aimed
	// path takes them and launches the grenade at the target (FireWeapon
	// treats those modes as IC_LAUNCHER): the gun's cursor. An underbarrel
	// gun is stock's target cursor. A bayonet is stock's knife, but co-op's
	// melee takes only a blade or a fist in the hand: no cursor.
	if (weaponMode == WM_ATTACHED_BAYONET) return 0;
	if (weaponMode >= WM_ATTACHED_GL && weaponMode <= WM_ATTACHED_UB_AUTO) return (hand.usItemClass & IC_GUN) ? 1 : 0;
	if (HandUseOf(item) != HandUse::None) return 5;
	// Stock's own cursors for special items, which no co-op action takes.
	if (HasItemFlag(item, CAMERA) || HasItemFlag(item, EMPTY_BLOOD_BAG) || HasItemFlag(item, MEDICAL_SPLINT) ||
		(hand.ubCursor != AIDCURS && ItemCanBeAppliedToOthers(item)))
		return 0;
	switch (hand.ubCursor)
	{
		// A gun, a throwing knife or a rocket launcher: the aimed shot.
		case TARGETCURS: return IsDedicatedCoopAimedWeapon(item) ? 1 : 0;
		case PUNCHCURS:
		case KNIFECURS: return hand.usItemClass == IC_BLADE || hand.usItemClass == IC_PUNCH ? 2 : 0;
		// The throw command's two kinds: a tossed grenade or thrown item, and a
		// trajectory launcher (grenade launcher, mortar).
		case TOSSCURS: return hand.usItemClass == IC_GRENADE || hand.usItemClass == IC_THROWN ? 3 : 0;
		case TRAJECTORYCURS: return hand.usItemClass == IC_LAUNCHER ? 3 : 0;
		case AIDCURS: return 4;
		default: return 0;
	}
}
