#include "FullEngineCoopClientPresentationPassiveUi.h"
#include "FullEngineCoopClientPresentationPassiveUiRosterRaster.h"

#include <Multiplayer/CoopTacticalProtocol.h>

#ifndef JA2_PASSIVE_UI_DATA_FREE_TEST
#include "FullEngineCoopClientPresentationPassiveUiRosterTextPlan.h"
#include "Font Control.h"
#include "Font.h"
#include "Utilities.h"
#include "himage.h"
#include "local.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

namespace
{
bool ContainsActor(const TacticalEntityId* actors, std::size_t count,
	TacticalEntityId sought) noexcept
{
	for (std::size_t index = 0; index < count; ++index)
		if (actors[index] == sought) return true;
	return false;
}

bool IsRosterActor(const TacticalActorSnapshot& actor,
	const TacticalWorldDimensions& dimensions) noexcept
{
	return actor.active && actor.inSector && dimensions.contains(actor.grid) &&
		actor.level >= 0 && actor.level <= 1 && actor.direction < 8 &&
		(actor.presentation.flags & TacticalActorRenderPosePresent) != 0;
}

bool ValidAssignmentList(const TacticalWorldSnapshot& snapshot,
	const TacticalEntityId* assignedActors, std::size_t assignedActorCount,
	TacticalEntityId selectedActor) noexcept
{
	if (assignedActorCount >
			CoopSession::MaximumCoopTacticalAssignedActors ||
		(assignedActorCount != 0 && assignedActors == nullptr) ||
		(selectedActor.valid() &&
		 !ContainsActor(assignedActors, assignedActorCount, selectedActor)))
		return false;
	bool haveTeam = false;
	std::uint8_t team = 0;
	for (std::size_t index = 0; index < assignedActorCount; ++index)
	{
		if (!assignedActors[index].valid() ||
			(index != 0 &&
			 !(assignedActors[index - 1] < assignedActors[index])))
			return false;
		const TacticalActorSnapshot* const actor =
			snapshot.find(assignedActors[index]);
		if (actor == nullptr ||
			!IsRosterActor(*actor, snapshot.dimensions()) ||
			(haveTeam && actor->team != team))
			return false;
		team = actor->team;
		haveTeam = true;
	}
	return true;
}

FullEngineCoopClientPassiveRosterEntry CopyRosterEntry(
	const TacticalActorSnapshot& actor) noexcept
{
	FullEngineCoopClientPassiveRosterEntry entry;
	entry.actor = actor.id;
	entry.team = actor.team;
	entry.profile = actor.profile;
	entry.bodyType = actor.presentation.bodyType;
	entry.portrait = actor.presentation.portrait;
	entry.displayNameUtf16 = actor.presentation.displayNameUtf16;
	entry.stance = actor.stance;
	entry.actionPoints = actor.actionPoints;
	entry.life = actor.life;
	entry.maximumLife = actor.maximumLife;
	entry.breath = actor.breath;
	entry.maximumBreath = actor.maximumBreath;
	entry.primaryHand = actor.loadout.primaryHand;
	entry.secondaryHand = actor.loadout.secondaryHand;
	entry.interruptActionEligible = actor.interruptActionEligible;
	return entry;
}

const FullEngineCoopClientPassiveRosterEntry* FindAvailableActor(
	const std::vector<FullEngineCoopClientPassiveRosterEntry>& actors,
	TacticalEntityId sought) noexcept
{
	const auto found = std::lower_bound(actors.begin(), actors.end(), sought,
		[](const FullEngineCoopClientPassiveRosterEntry& entry,
			TacticalEntityId id) { return entry.actor < id; });
	return found != actors.end() && found->actor == sought
		? &*found : nullptr;
}

std::size_t RosterWindowStart(
	const std::vector<FullEngineCoopClientPassiveRosterEntry>& roster,
	TacticalEntityId selectedActor) noexcept
{
	if (!selectedActor.valid()) return 0;
	for (std::size_t index = 0; index < roster.size(); ++index)
		if (roster[index].actor == selectedActor)
			return (index /
				FullEngineCoopClientPassiveUiRosterVisibleSlots) *
				FullEngineCoopClientPassiveUiRosterVisibleSlots;
	return 0;
}

bool SamePanelAsset(const FullEngineCoopClientPassiveUiLayout& left,
	const FullEngineCoopClientPassiveUiLayout& right) noexcept
{
	return std::strcmp(FullEngineCoopClientPassiveTeamPanelAsset(left),
		FullEngineCoopClientPassiveTeamPanelAsset(right)) == 0;
}

#ifndef JA2_PASSIVE_UI_DATA_FREE_TEST
bool LoadPanelResource(const char* path, std::uint32_t& handle,
	void*) noexcept
{
	if (path == nullptr) return false;
	VOBJECT_DESC description{};
	description.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	if (!FilenameForBPP(path, description.ImageFile)) return false;
	return AddVideoObject(&description, &handle) != FALSE;
}

void ReleaseResource(std::uint32_t handle, void*) noexcept
{
	(void)DeleteVideoObjectFromIndex(handle);
}

bool BlitResource(std::uint32_t handle, std::int32_t x,
	std::int32_t y, void*) noexcept
{
	return BltVideoObjectFromIndex(FRAME_BUFFER, handle, 0, x, y,
		VO_BLT_SRCTRANSPARENCY, nullptr) != FALSE;
}

PIXEL RosterPixel(FullEngineCoopClientPassiveRosterColor color) noexcept
{
	switch (color)
	{
		case FullEngineCoopClientPassiveRosterColor::PortraitBackground:
			return Get16BPPColor(FROMRGB(8, 14, 18));
		case FullEngineCoopClientPassiveRosterColor::PortraitSilhouette:
			return Get16BPPColor(FROMRGB(82, 92, 98));
		case FullEngineCoopClientPassiveRosterColor::BodyBadge:
			return Get16BPPColor(FROMRGB(0, 180, 0));
		case FullEngineCoopClientPassiveRosterColor::SelectedBorder:
			return Get16BPPColor(FROMRGB(255, 220, 0));
		case FullEngineCoopClientPassiveRosterColor::MeterBackground:
			return Get16BPPColor(FROMRGB(28, 28, 28));
		case FullEngineCoopClientPassiveRosterColor::Life:
			return Get16BPPColor(FROMRGB(220, 20, 20));
		case FullEngineCoopClientPassiveRosterColor::Breath:
			return Get16BPPColor(FROMRGB(35, 105, 235));
		case FullEngineCoopClientPassiveRosterColor::HandBorder:
			return Get16BPPColor(FROMRGB(92, 86, 68));
		case FullEngineCoopClientPassiveRosterColor::HandOccupied:
			return Get16BPPColor(FROMRGB(34, 39, 34));
		case FullEngineCoopClientPassiveRosterColor::Condition:
			return Get16BPPColor(FROMRGB(20, 190, 30));
		case FullEngineCoopClientPassiveRosterColor::Jammed:
			return Get16BPPColor(FROMRGB(255, 35, 20));
	}
	return Get16BPPColor(FROMRGB(255, 255, 255));
}

template <std::size_t Capacity>
struct PreparedRosterTextRun
{
	HVOBJECT font = nullptr;
	std::array<std::uint16_t, Capacity> glyphs{};
	std::array<std::uint32_t, Capacity> widths{};
	std::size_t count = 0;
	std::int32_t x = 0;
	std::int32_t y = 0;
	SGPRect clip{};
};

struct PreparedRosterText
{
	std::array<PreparedRosterTextRun<
		FullEngineCoopClientPassiveRosterNameTextCapacity>,
		FullEngineCoopClientPassiveUiRosterVisibleSlots> names{};
	std::array<PreparedRosterTextRun<
		FullEngineCoopClientPassiveRosterActionPointTextCapacity>,
		FullEngineCoopClientPassiveUiRosterVisibleSlots> actionPoints{};
	std::array<bool, FullEngineCoopClientPassiveUiRosterVisibleSlots>
		selected{};
	std::size_t visibleSlotCount = 0;
};

bool ResolveRosterGlyph(HVOBJECT font, CHAR16 character,
	INT16& glyph) noexcept
{
	if (font == nullptr) return false;
	if (TryGetIndex(character, &glyph) && glyph >= 0 &&
		static_cast<std::uint16_t>(glyph) < font->usNumberOfObjects)
		return true;
	return character != L'?' && TryGetIndex(L'?', &glyph) && glyph >= 0 &&
		static_cast<std::uint16_t>(glyph) < font->usNumberOfObjects;
}

template <std::size_t TextCapacity, std::size_t RunCapacity>
bool PrepareRosterTextRun(HVOBJECT font,
	const std::array<std::uint16_t, TextCapacity>& text, std::size_t count,
	const FullEngineCoopClientPassiveUiRect& alignment,
	const FullEngineCoopClientPassiveUiRect& clip,
	std::int32_t bitmapFontHeight, bool topAligned,
	PreparedRosterTextRun<RunCapacity>& output) noexcept
{
	if (font == nullptr || font->pETRLEObject == nullptr ||
		font->usNumberOfObjects == 0 || bitmapFontHeight <= 0 ||
		!alignment.valid() || !clip.valid() || count > TextCapacity ||
		count > RunCapacity)
		return false;
	PreparedRosterTextRun<RunCapacity> candidate;
	candidate.font = font;
	candidate.count = count;
	std::int64_t width = 0;
	for (std::size_t index = 0; index < count; ++index)
	{
		INT16 glyph = -1;
		if (!ResolveRosterGlyph(
				font, static_cast<CHAR16>(text[index]), glyph))
			return false;
		candidate.glyphs[index] = static_cast<std::uint16_t>(glyph);
		candidate.widths[index] = GetWidth(font, glyph);
		width += candidate.widths[index];
		if (width > (std::numeric_limits<std::int32_t>::max)()) return false;
	}
	FullEngineCoopClientPassiveUiPoint origin;
	if (!PositionFullEngineCoopClientPassiveRosterTextRun(alignment,
			static_cast<std::int32_t>(width), bitmapFontHeight,
			topAligned, origin) ||
		static_cast<std::int64_t>(origin.x) + width >
			(std::numeric_limits<std::int32_t>::max)())
		return false;
	candidate.x = origin.x;
	candidate.y = origin.y;
	candidate.clip = {clip.left, clip.top, clip.right, clip.bottom};
	output = candidate;
	return true;
}

bool PrepareRosterText(const FullEngineCoopClientPassiveUiModel& model,
	const FullEngineCoopClientPassiveUiRect& panel,
	PreparedRosterText& output) noexcept
{
	if (!gfFontsInit || BLOCKFONT2 < 0 || BLOCKFONT2 >= MAX_FONTS ||
		TINYFONT1 < 0 || TINYFONT1 >= MAX_FONTS ||
		!IsFontLoaded(BLOCKFONT2) || !IsFontLoaded(TINYFONT1))
		return false;
	HVOBJECT const nameFont = GetFontObject(BLOCKFONT2);
	HVOBJECT const actionPointFont = GetFontObject(TINYFONT1);
	if (nameFont == nullptr || actionPointFont == nullptr) return false;
	const auto bitmapHeight = [](HVOBJECT font) noexcept -> std::int32_t {
		return static_cast<std::int32_t>(font->pETRLEObject[0].usHeight) +
			font->pETRLEObject[0].sOffsetY;
	};
	const std::int32_t nameFontHeight = bitmapHeight(nameFont);
	const std::int32_t actionPointFontHeight = bitmapHeight(actionPointFont);

	FullEngineCoopClientPassiveRosterTextPlan plan;
	if (!BuildFullEngineCoopClientPassiveRosterTextPlan(
			model, panel, plan))
		return false;
	PreparedRosterText candidate;
	candidate.visibleSlotCount = plan.visibleSlotCount;
	for (std::size_t slot = 0; slot < plan.visibleSlotCount; ++slot)
	{
		const auto& source = plan.slots[slot];
		if (!PrepareRosterTextRun(nameFont, source.name,
				source.nameLength, source.nameAlignment, source.nameClip,
				nameFontHeight, false,
				candidate.names[slot]) ||
			!PrepareRosterTextRun(actionPointFont, source.actionPoints,
				source.actionPointLength, source.actionPointAlignment,
				source.actionPointClip, actionPointFontHeight, true,
				candidate.actionPoints[slot]))
			return false;
		candidate.selected[slot] = source.selected;
	}
	output = candidate;
	return true;
}

template <std::size_t Capacity>
bool DrawPreparedRosterTextRun(PIXEL* pixels, std::uint32_t pitchBytes,
	const PreparedRosterTextRun<Capacity>& run,
	PIXEL foreground, PIXEL shadow) noexcept
{
	if (pixels == nullptr || run.font == nullptr ||
		run.font->pETRLEObject == nullptr || run.count > Capacity)
		return false;
	std::int64_t cursor = run.x;
	SGPRect clip = run.clip;
	for (std::size_t index = 0; index < run.count; ++index)
	{
		if (cursor < (std::numeric_limits<std::int32_t>::min)() ||
			cursor > (std::numeric_limits<std::int32_t>::max)() ||
			!Blt8BPPDataTo16BPPBufferMonoShadowClip(pixels, pitchBytes,
				run.font, static_cast<std::int32_t>(cursor), run.y,
				run.glyphs[index], &clip, foreground, 0, shadow))
			return false;
		cursor += run.widths[index];
	}
	return true;
}

bool RenderRosterText(const PreparedRosterText& prepared,
	PIXEL* pixels, std::uint32_t pitchBytes) noexcept
{
	const PIXEL ordinary = Get16BPPColor(FROMRGB(190, 190, 180));
	const PIXEL selected = Get16BPPColor(FROMRGB(255, 230, 35));
	const PIXEL shadow = Get16BPPColor(FROMRGB(12, 12, 12));
	for (std::size_t slot = 0; slot < prepared.visibleSlotCount; ++slot)
	{
		const PIXEL foreground = prepared.selected[slot]
			? selected : ordinary;
		if (!DrawPreparedRosterTextRun(pixels, pitchBytes,
				prepared.names[slot], foreground, shadow) ||
			!DrawPreparedRosterTextRun(pixels, pitchBytes,
				prepared.actionPoints[slot], foreground, shadow))
			return false;
	}
	return true;
}

bool FillPixelRectangle(PIXEL* pixels, std::uint32_t pitchBytes,
	std::int32_t surfaceWidth, std::int32_t surfaceHeight,
	const FullEngineCoopClientPassiveUiRect& rectangle,
	PIXEL color) noexcept
{
	if (pixels == nullptr || !rectangle.valid() || rectangle.left < 0 ||
		rectangle.top < 0 || rectangle.right > surfaceWidth ||
		rectangle.bottom > surfaceHeight ||
		pitchBytes % sizeof(PIXEL) != 0 ||
		static_cast<std::uint64_t>(surfaceWidth) * sizeof(PIXEL) > pitchBytes)
		return false;
	const std::size_t stride = pitchBytes / sizeof(PIXEL);
	for (std::int32_t y = rectangle.top; y < rectangle.bottom; ++y)
	{
		PIXEL* const row = pixels + static_cast<std::size_t>(y) * stride;
		std::fill(row + rectangle.left, row + rectangle.right, color);
	}
	return true;
}

constexpr std::size_t TurnBannerTextCapacity = 48;

struct PreparedTurnBanner
{
	bool visible = false;
	bool button = false;
	FullEngineCoopClientPassiveTurnBannerGeometry geometry;
	PreparedRosterTextRun<TurnBannerTextCapacity> label;
	PreparedRosterTextRun<16> buttonLabel;
	PIXEL background = 0;
};

template <std::size_t Capacity>
std::size_t Utf16FromAscii(const char* text, std::array<std::uint16_t, Capacity>& output) noexcept
{
	std::size_t count = 0;
	while (text[count] != '\0' && count < Capacity)
	{
		output[count] = static_cast<std::uint8_t>(text[count]);
		++count;
	}
	return count;
}

const char* TurnBannerLabel(const FullEngineCoopClientPassiveTurnBanner& banner) noexcept
{
	using State = FullEngineCoopClientPassiveTurnState;
	switch (banner.state)
	{
		case State::PlayerTurn: return "Your team's turn";
		case State::InterruptMine: return "Interrupt: your merc may act";
		case State::InterruptOther: return "Interrupt: another player's merc acts";
		case State::Resolving: return "Resolving...";
		case State::OtherTeamTurn:
			// Stock team numbers: 1 enemy, 2 creatures, 3 militia, 4 civilians.
			switch (banner.activeTeam)
			{
				case 1: return "Enemy turn";
				case 2: return "Creature turn";
				case 3: return "Militia turn";
				case 4: return "Civilian turn";
				default: return "Other team's turn";
			}
		case State::None: break;
	}
	return "";
}

PIXEL TurnBannerBackground(const FullEngineCoopClientPassiveTurnBanner& banner) noexcept
{
	using State = FullEngineCoopClientPassiveTurnState;
	switch (banner.state)
	{
		case State::PlayerTurn: return Get16BPPColor(FROMRGB(25, 90, 35));
		case State::InterruptMine: return Get16BPPColor(FROMRGB(130, 95, 10));
		case State::InterruptOther: return Get16BPPColor(FROMRGB(90, 70, 20));
		case State::Resolving: return Get16BPPColor(FROMRGB(55, 55, 55));
		case State::OtherTeamTurn:
			return banner.activeTeam == 3 ? Get16BPPColor(FROMRGB(25, 45, 110))
				: Get16BPPColor(FROMRGB(115, 25, 25));
		case State::None: break;
	}
	return Get16BPPColor(FROMRGB(0, 0, 0));
}

bool PrepareTurnBanner(const FullEngineCoopClientPassiveUiModel& model,
	const FullEngineCoopClientPassiveUiLayout& layout,
	PreparedTurnBanner& output) noexcept
{
	PreparedTurnBanner candidate;
	if (model.turn.state == FullEngineCoopClientPassiveTurnState::None)
	{
		output = candidate;
		return true;
	}
	if (!gfFontsInit || TINYFONT1 < 0 || TINYFONT1 >= MAX_FONTS ||
		!IsFontLoaded(TINYFONT1))
		return false;
	HVOBJECT const font = GetFontObject(TINYFONT1);
	if (font == nullptr || font->pETRLEObject == nullptr) return false;
	const std::int32_t fontHeight =
		static_cast<std::int32_t>(font->pETRLEObject[0].usHeight) +
		font->pETRLEObject[0].sOffsetY;
	if (fontHeight <= 0 ||
		!BuildFullEngineCoopClientPassiveTurnBannerGeometry(layout, candidate.geometry))
		return false;
	const auto& banner = candidate.geometry.banner;
	const auto& button = candidate.geometry.endTurn;
	candidate.button = model.turn.endTurnAvailable;
	const FullEngineCoopClientPassiveUiRect labelArea{banner.left + 4, banner.top + 2,
		(candidate.button ? button.left : banner.right) - 4, banner.bottom - 1};
	std::array<std::uint16_t, TurnBannerTextCapacity> text{};
	const std::size_t count = Utf16FromAscii(TurnBannerLabel(model.turn), text);
	if (!PrepareRosterTextRun(font, text, count, labelArea, labelArea, fontHeight, true, candidate.label))
		return false;
	if (candidate.button)
	{
		std::array<std::uint16_t, 16> buttonText{};
		const bool interrupt = model.turn.state == FullEngineCoopClientPassiveTurnState::InterruptMine;
		const std::size_t buttonCount = Utf16FromAscii(interrupt ? "Pass (D)" : "End turn (D)", buttonText);
		const FullEngineCoopClientPassiveUiRect buttonArea{button.left + 2, button.top + 2,
			button.right - 2, button.bottom - 1};
		if (!PrepareRosterTextRun(font, buttonText, buttonCount, buttonArea, buttonArea, fontHeight, true,
				candidate.buttonLabel))
			return false;
	}
	candidate.background = TurnBannerBackground(model.turn);
	candidate.visible = true;
	output = candidate;
	return true;
}

bool RenderTurnBanner(const PreparedTurnBanner& prepared,
	PIXEL* pixels, std::uint32_t pitchBytes,
	std::int32_t surfaceWidth, std::int32_t surfaceHeight) noexcept
{
	if (!prepared.visible) return true;
	const PIXEL white = Get16BPPColor(FROMRGB(245, 245, 235));
	const PIXEL shadow = Get16BPPColor(FROMRGB(0, 0, 0));
	if (!FillPixelRectangle(pixels, pitchBytes, surfaceWidth, surfaceHeight,
			prepared.geometry.banner, prepared.background) ||
		!DrawPreparedRosterTextRun(pixels, pitchBytes, prepared.label, white, shadow))
		return false;
	if (!prepared.button) return true;
	const auto& button = prepared.geometry.endTurn;
	const FullEngineCoopClientPassiveUiRect face{button.left + 1, button.top + 1,
		button.right - 1, button.bottom - 1};
	return FillPixelRectangle(pixels, pitchBytes, surfaceWidth, surfaceHeight,
			button, Get16BPPColor(FROMRGB(210, 200, 150))) &&
		FillPixelRectangle(pixels, pitchBytes, surfaceWidth, surfaceHeight,
			face, Get16BPPColor(FROMRGB(70, 60, 35))) &&
		DrawPreparedRosterTextRun(pixels, pitchBytes, prepared.buttonLabel, white, shadow);
}

// The label over the actor under the mouse (10.5b): its name centred above
// its body, as stock's DrawSelectedUIAboveGuy, and a life bar like stock's
// health bars on heads. Hostiles' names are drawn red.
struct PreparedHoverLabel
{
	bool visible = false;
	PreparedRosterTextRun<TacticalActorDisplayNameCodeUnits> name;
	PIXEL nameColor = 0;
	bool bar = false;
	FullEngineCoopClientPassiveUiRect barBack;
	FullEngineCoopClientPassiveUiRect barFill;
};

constexpr std::int32_t HoverBarWidth = 30;

bool PrepareHoverLabel(const FullEngineCoopClientPassiveUiModel& model,
	const FullEngineCoopClientPassiveUiLayout& layout,
	PreparedHoverLabel& output) noexcept
{
	PreparedHoverLabel candidate;
	const FullEngineCoopClientHoverLabel& hover = model.hover;
	if (!hover.actor.valid() || hover.labelled)
	{
		output = candidate;
		return true;
	}
	if (hover.nameLength > hover.name.size() || !gfFontsInit ||
		TINYFONT1 < 0 || TINYFONT1 >= MAX_FONTS || !IsFontLoaded(TINYFONT1))
		return false;
	HVOBJECT const font = GetFontObject(TINYFONT1);
	if (font == nullptr || font->pETRLEObject == nullptr || font->usNumberOfObjects == 0)
		return false;
	const std::int32_t fontHeight =
		static_cast<std::int32_t>(font->pETRLEObject[0].usHeight) +
		font->pETRLEObject[0].sOffsetY;
	if (fontHeight <= 0 || !layout.panel.valid()) return false;
	// Everything stays above the TEAM panel: the view's own area.
	const FullEngineCoopClientPassiveUiRect area{0, 0, layout.screenWidth, layout.panel.top};
	const std::int32_t centreX = (hover.body.left + hover.body.right) / 2;
	const std::int32_t barTop = hover.body.top - 6;
	std::int64_t width = 0;
	candidate.name.font = font;
	for (std::size_t index = 0; index < hover.nameLength; ++index)
	{
		INT16 glyph = -1;
		if (!ResolveRosterGlyph(font, static_cast<CHAR16>(hover.name[index]), glyph)) return false;
		candidate.name.glyphs[candidate.name.count] = static_cast<std::uint16_t>(glyph);
		candidate.name.widths[candidate.name.count] = GetWidth(font, glyph);
		width += candidate.name.widths[candidate.name.count];
		++candidate.name.count;
	}
	candidate.name.x = static_cast<std::int32_t>(centreX - width / 2);
	candidate.name.y = barTop - 2 - fontHeight;
	candidate.name.clip = {area.left, area.top, area.right, area.bottom};
	candidate.nameColor = hover.hostile ? Get16BPPColor(FROMRGB(255, 90, 70))
		: Get16BPPColor(FROMRGB(245, 245, 235));
	candidate.barBack = {centreX - HoverBarWidth / 2 - 1, barTop, centreX + HoverBarWidth / 2 + 1, barTop + 5};
	// A bar that would leave the view is left out, never clipped into a lie.
	candidate.bar = hover.maximumLife > 0 && candidate.barBack.left >= area.left &&
		candidate.barBack.top >= area.top && candidate.barBack.right <= area.right &&
		candidate.barBack.bottom <= area.bottom;
	if (candidate.bar)
	{
		const std::int32_t life = (std::max)(0, (std::min)(static_cast<std::int32_t>(hover.life),
			static_cast<std::int32_t>(hover.maximumLife)));
		const std::int32_t filled = life * HoverBarWidth / hover.maximumLife;
		candidate.barFill = {candidate.barBack.left + 1, barTop + 1,
			candidate.barBack.left + 1 + filled, barTop + 4};
	}
	candidate.visible = true;
	output = candidate;
	return true;
}

bool RenderHoverLabel(const PreparedHoverLabel& prepared,
	PIXEL* pixels, std::uint32_t pitchBytes,
	std::int32_t surfaceWidth, std::int32_t surfaceHeight) noexcept
{
	if (!prepared.visible) return true;
	const PIXEL shadow = Get16BPPColor(FROMRGB(0, 0, 0));
	if (!DrawPreparedRosterTextRun(pixels, pitchBytes, prepared.name, prepared.nameColor, shadow))
		return false;
	if (!prepared.bar) return true;
	if (!FillPixelRectangle(pixels, pitchBytes, surfaceWidth, surfaceHeight,
			prepared.barBack, Get16BPPColor(FROMRGB(10, 10, 10))))
		return false;
	return prepared.barFill.right <= prepared.barFill.left ||
		FillPixelRectangle(pixels, pitchBytes, surfaceWidth, surfaceHeight,
			prepared.barFill, Get16BPPColor(FROMRGB(200, 20, 20)));
}

// Stock's locked-door menu (11.2; Interface.cpp InitDoorOpenMenu): a dark box
// beside the clicked door, one row per stock button text, Cancel last. Input
// hit-tests the same geometry (FullEngineCoopClientDoorMenuPolicy.h).
struct PreparedDoorMenu
{
	bool visible = false;
	FullEngineCoopClientPassiveUiRect border;
	FullEngineCoopClientPassiveUiRect inner;
	std::array<PreparedRosterTextRun<FullEngineCoopClientDoorMenuLabelUnits>, FullEngineCoopClientDoorMenuRows> rows{};
	// Stock's greyed buttons (11.22).
	std::array<bool, FullEngineCoopClientDoorMenuRows> disabled{};
};

bool PrepareDoorMenu(const FullEngineCoopClientPassiveUiModel& model,
	const FullEngineCoopClientPassiveUiLayout& layout,
	PreparedDoorMenu& output) noexcept
{
	PreparedDoorMenu candidate;
	const FullEngineCoopClientDoorMenuView& menu = model.doorMenu;
	if (!menu.open)
	{
		output = candidate;
		return true;
	}
	FullEngineCoopClientDoorMenuGeometry geometry;
	if (!BuildFullEngineCoopClientDoorMenuGeometry(menu, geometry) || !gfFontsInit ||
		TINYFONT1 < 0 || TINYFONT1 >= MAX_FONTS || !IsFontLoaded(TINYFONT1))
		return false;
	HVOBJECT const font = GetFontObject(TINYFONT1);
	if (font == nullptr || font->pETRLEObject == nullptr || font->usNumberOfObjects == 0)
		return false;
	const std::int32_t fontHeight =
		static_cast<std::int32_t>(font->pETRLEObject[0].usHeight) +
		font->pETRLEObject[0].sOffsetY;
	// The menu stays above the TEAM panel, on the screen.
	if (fontHeight <= 0 || fontHeight > FullEngineCoopClientDoorMenuRowHeight || !layout.panel.valid() ||
		geometry.box.left < 0 || geometry.box.top < 0 || geometry.box.right > layout.screenWidth ||
		geometry.box.bottom > layout.panel.top)
		return false;
	candidate.border = {geometry.box.left, geometry.box.top, geometry.box.right, geometry.box.bottom};
	candidate.inner = {geometry.box.left + 1, geometry.box.top + 1, geometry.box.right - 1, geometry.box.bottom - 1};
	for (std::size_t row = 0; row < FullEngineCoopClientDoorMenuRows; ++row)
	{
		if (menu.labelLengths[row] > FullEngineCoopClientDoorMenuLabelUnits) return false;
		auto& run = candidate.rows[row];
		run.font = font;
		// A character the tiny font lacks is left out rather than losing the menu.
		for (std::size_t unit = 0; unit < menu.labelLengths[row]; ++unit)
		{
			INT16 glyph = -1;
			if (!ResolveRosterGlyph(font, static_cast<CHAR16>(menu.labels[row][unit]), glyph)) continue;
			run.glyphs[run.count] = static_cast<std::uint16_t>(glyph);
			run.widths[run.count] = GetWidth(font, glyph);
			++run.count;
		}
		const FullEngineCoopClientDoorMenuRect& area = geometry.rows[row];
		run.x = area.left + 4;
		run.y = area.top + (FullEngineCoopClientDoorMenuRowHeight - fontHeight) / 2;
		run.clip = {area.left, area.top, area.right, area.bottom};
		candidate.disabled[row] = menu.disabled[row];
	}
	candidate.visible = true;
	output = candidate;
	return true;
}

bool RenderDoorMenu(const PreparedDoorMenu& prepared,
	PIXEL* pixels, std::uint32_t pitchBytes,
	std::int32_t surfaceWidth, std::int32_t surfaceHeight) noexcept
{
	if (!prepared.visible) return true;
	if (!FillPixelRectangle(pixels, pitchBytes, surfaceWidth, surfaceHeight,
			prepared.border, Get16BPPColor(FROMRGB(150, 140, 110))) ||
		!FillPixelRectangle(pixels, pitchBytes, surfaceWidth, surfaceHeight,
			prepared.inner, Get16BPPColor(FROMRGB(30, 28, 24))))
		return false;
	const PIXEL text = Get16BPPColor(FROMRGB(240, 230, 200));
	const PIXEL greyed = Get16BPPColor(FROMRGB(110, 104, 92));
	const PIXEL shadow = Get16BPPColor(FROMRGB(0, 0, 0));
	for (std::size_t index = 0; index < prepared.rows.size(); ++index)
	{
		const auto& row = prepared.rows[index];
		if (row.count != 0 && !DrawPreparedRosterTextRun(pixels, pitchBytes, row,
				prepared.disabled[index] ? greyed : text, shadow))
			return false;
	}
	return true;
}

// Stock's damage counter (Interface Control.cpp): "-N" in white over black in
// the tiny font beside the hurt soldier, "+N" in light green, "?" for a secret one.
struct PreparedDamageNumbers
{
	std::size_t count = 0;
	std::array<PreparedRosterTextRun<12>, FullEngineCoopClientDamageNumbers> runs{};
	std::array<PIXEL, FullEngineCoopClientDamageNumbers> colors{};
};

bool PrepareDamageNumbers(const FullEngineCoopClientPassiveUiModel& model,
	const FullEngineCoopClientPassiveUiLayout& layout,
	PreparedDamageNumbers& output) noexcept
{
	PreparedDamageNumbers candidate;
	const FullEngineCoopClientPassiveDamageNumbers& damage = model.damage;
	if (damage.count == 0)
	{
		output = candidate;
		return true;
	}
	if (damage.count > damage.numbers.size() || !gfFontsInit ||
		TINYFONT1 < 0 || TINYFONT1 >= MAX_FONTS || !IsFontLoaded(TINYFONT1) || !layout.panel.valid())
		return false;
	HVOBJECT const font = GetFontObject(TINYFONT1);
	if (font == nullptr || font->pETRLEObject == nullptr || font->usNumberOfObjects == 0)
		return false;
	for (std::size_t index = 0; index < damage.count; ++index)
	{
		const FullEngineCoopClientPassiveDamageNumber& number = damage.numbers[index];
		char digits[16] = {};
		const int written = number.hidden ? std::snprintf(digits, sizeof(digits), "?") :
			std::snprintf(digits, sizeof(digits), "%c%d", number.damage < 0 ? '+' : '-',
				number.damage < 0 ? -number.damage : number.damage);
		if (written <= 0 || written >= static_cast<int>(sizeof(digits))) return false;
		PreparedRosterTextRun<12>& run = candidate.runs[candidate.count];
		run.font = font;
		for (int character = 0; character < written && run.count < run.glyphs.size(); ++character)
		{
			INT16 glyph = -1;
			if (!ResolveRosterGlyph(font, static_cast<CHAR16>(digits[character]), glyph)) return false;
			run.glyphs[run.count] = static_cast<std::uint16_t>(glyph);
			run.widths[run.count] = GetWidth(font, glyph);
			++run.count;
		}
		candidate.colors[candidate.count] = Get16BPPColor(FROMRGB(250, 250, 250));
		if (!number.hidden && number.damage < 0 && font->pPaletteEntry != nullptr)
		{
			const SGPPaletteEntry& green = font->pPaletteEntry[FONT_MCOLOR_LTGREEN];
			candidate.colors[candidate.count] = Get16BPPColor(FROMRGB(green.peRed, green.peGreen, green.peBlue));
		}
		run.x = number.x;
		run.y = number.y;
		// Only over the view, never over the TEAM panel.
		run.clip = {0, 0, layout.screenWidth, layout.panel.top};
		++candidate.count;
	}
	output = candidate;
	return true;
}

bool RenderDamageNumbers(const PreparedDamageNumbers& prepared,
	PIXEL* pixels, std::uint32_t pitchBytes) noexcept
{
	const PIXEL shadow = Get16BPPColor(FROMRGB(0, 0, 0));
	for (std::size_t index = 0; index < prepared.count; ++index)
		if (!DrawPreparedRosterTextRun(pixels, pitchBytes, prepared.runs[index], prepared.colors[index], shadow)) return false;
	return true;
}

bool RenderOverlay(const FullEngineCoopClientPassiveUiModel& model,
	const FullEngineCoopClientPassiveUiLayout& layout,
	const FullEngineCoopClientPassiveUiProjection& projection,
	void*) noexcept
{
	if (!layout.valid() || !projection.valid() || !model.dimensions.valid())
		return false;
	PreparedRosterText preparedText;
	PreparedTurnBanner preparedBanner;
	PreparedHoverLabel preparedHover;
	PreparedDamageNumbers preparedDamage;
	PreparedDoorMenu preparedDoorMenu;
	if (!PrepareRosterText(model, layout.panel, preparedText) ||
		!PrepareTurnBanner(model, layout, preparedBanner) ||
		!PrepareHoverLabel(model, layout, preparedHover) ||
		!PrepareDamageNumbers(model, layout, preparedDamage) ||
		!PrepareDoorMenu(model, layout, preparedDoorMenu))
		return false;
	UINT32 pitch = 0;
	UINT8* const pixels = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (pixels == nullptr) return false;
	bool success = false;
	try
	{
		FullEngineCoopClientPassiveRosterPixelColors rosterColors{};
		for (std::size_t index = 0; index < rosterColors.size(); ++index)
			rosterColors[index] = RosterPixel(
				static_cast<FullEngineCoopClientPassiveRosterColor>(index));
		success = RasterFullEngineCoopClientPassiveUiRoster(model, layout.panel,
				pixels, pitch, SCREEN_WIDTH, SCREEN_HEIGHT, rosterColors) &&
			RenderRosterText(preparedText,
				reinterpret_cast<PIXEL*>(pixels), pitch) &&
			RenderTurnBanner(preparedBanner,
				reinterpret_cast<PIXEL*>(pixels), pitch,
				SCREEN_WIDTH, SCREEN_HEIGHT) &&
			RenderHoverLabel(preparedHover,
				reinterpret_cast<PIXEL*>(pixels), pitch,
				SCREEN_WIDTH, SCREEN_HEIGHT) &&
			RenderDamageNumbers(preparedDamage,
				reinterpret_cast<PIXEL*>(pixels), pitch) &&
			RenderDoorMenu(preparedDoorMenu,
				reinterpret_cast<PIXEL*>(pixels), pitch,
				SCREEN_WIDTH, SCREEN_HEIGHT);
	}
	catch (...)
	{
		success = false;
	}
	UnLockVideoSurface(FRAME_BUFFER);
	return success;
}

FullEngineCoopClientPassiveUiServices DefaultServices() noexcept
{
	return {LoadPanelResource, ReleaseResource, BlitResource, RenderOverlay, nullptr,
		MakeFullEngineCoopClientPortraitNativeServices()};
}
#else
FullEngineCoopClientPassiveUiServices DefaultServices() noexcept
{
	return {};
}
#endif

void ResetControlFeedback(
	FullEngineCoopClientPassiveUiModel& model) noexcept
{
	// An idle plan (mode None) that keeps only the resulting local selection;
	// the next update classifies it again against the authority snapshot.
	model.controlFeedback = {};
	model.controlFeedback.feedback.selectedActor = model.selectedActor;
	for (auto& marker : model.markers) marker.targeted = false;
	for (auto& door : model.doors) door.selected = false;
}
}

bool FullEngineCoopClientPassiveUiLayout::valid() const noexcept
{
	return screenWidth > 0 && screenHeight > 0 && panel.valid() &&
		radar.valid() && panel.right <= screenWidth &&
		panel.bottom <= screenHeight && radar.right <= screenWidth &&
		radar.bottom <= screenHeight &&
		panel.right - panel.left >=
			FullEngineCoopClientPassiveUiRosterMinimumPanelWidth &&
		panel.bottom - panel.top >=
			FullEngineCoopClientPassiveUiRosterMinimumPanelHeight;
}

bool FullEngineCoopClientPassiveUiProjection::valid() const noexcept
{
	return radar.valid() && std::isfinite(scaleX) &&
		std::isfinite(scaleY) && scaleX > 0.0 && scaleY > 0.0 &&
		viewportWidth > 0 && viewportHeight > 0;
}

FullEngineCoopClientPassiveTurnBanner BuildFullEngineCoopClientPassiveTurnBanner(
	const TacticalTurnSnapshot& turn,
	const std::vector<FullEngineCoopClientPassiveRosterEntry>& roster) noexcept
{
	using State = FullEngineCoopClientPassiveTurnState;
	// The players' mercs are all on the stock OUR_TEAM (0).
	constexpr std::uint8_t PlayerTeam = 0;
	FullEngineCoopClientPassiveTurnBanner banner;
	if (!turn.turnBased) return banner;
	banner.activeTeam = turn.activeTeam;
	if (turn.interruptPhase == TacticalInterruptPhase::Active)
	{
		bool mine = false;
		for (const auto& entry : roster) mine = mine || entry.interruptActionEligible;
		banner.state = mine ? State::InterruptMine : State::InterruptOther;
		banner.endTurnAvailable = mine && !turn.commandsBlocked;
		return banner;
	}
	// Another team's turn is named even while the server resolves its moves.
	if (turn.activeTeam != PlayerTeam)
	{
		banner.state = State::OtherTeamTurn;
		return banner;
	}
	if (turn.interruptPhase == TacticalInterruptPhase::Resolving)
	{
		banner.state = State::Resolving;
		return banner;
	}
	// While an action resolves it stays the players' turn; the button
	// returns once the server accepts commands again.
	banner.state = State::PlayerTurn;
	banner.endTurnAvailable = !turn.commandsBlocked;
	return banner;
}

FullEngineCoopClientPassiveUiModelResult
BuildFullEngineCoopClientPassiveUiModel(
	const TacticalWorldSnapshot& snapshot,
	const TacticalEntityId* assignedActors,
	std::size_t assignedActorCount,
	TacticalEntityId selectedActor,
	FullEngineCoopClientPassiveUiModel& output) noexcept
{
	using Result = FullEngineCoopClientPassiveUiModelResult;
	if (snapshot.epoch() == 0 || !snapshot.dimensions().valid() ||
		!snapshot.sector().loaded ||
		!IsValidTacticalSectorSnapshot(snapshot.sector()) ||
		snapshot.actors().size() >
			CoopSession::MaximumCoopTacticalSnapshotActors ||
		snapshot.doors().size() >
			CoopSession::MaximumCoopTacticalSnapshotDoors)
		return Result::InvalidSnapshot;
	if (!ValidAssignmentList(snapshot, assignedActors, assignedActorCount,
		selectedActor))
		return Result::InvalidAssignments;

	try
	{
		FullEngineCoopClientPassiveUiModel candidate;
		candidate.worldGeneration = snapshot.epoch();
		candidate.dimensions = snapshot.dimensions();
		candidate.mapAssetKey = snapshot.sector().mapAssetKey;
		candidate.selectedActor = selectedActor;
		candidate.markers.reserve(snapshot.actors().size());
		candidate.doors.reserve(snapshot.doors().size());
		candidate.availableActors.reserve(snapshot.actors().size());
		candidate.roster.reserve(assignedActorCount);
		for (const TacticalActorSnapshot& actor : snapshot.actors())
		{
			if (!IsRosterActor(actor, candidate.dimensions))
				continue;
			if (candidate.markers.size() >=
				CoopSession::MaximumCoopTacticalSnapshotActors)
				return Result::TooManyMarkers;
			const bool assigned = ContainsActor(
				assignedActors, assignedActorCount, actor.id);
			FullEngineCoopClientPassiveMarker marker;
			marker.actor = actor.id;
			marker.grid = actor.grid;
			marker.level = actor.level;
			marker.hostile = actor.hostileToPlayerTeam;
			marker.kind = assigned
				? FullEngineCoopClientPassiveMarkerKind::Assigned
				: actor.hostileToPlayerTeam
					? FullEngineCoopClientPassiveMarkerKind::Hostile
					: FullEngineCoopClientPassiveMarkerKind::Friendly;
			marker.selected = assigned && actor.id == selectedActor;
			candidate.markers.push_back(marker);
			candidate.availableActors.push_back(CopyRosterEntry(actor));
		}
		for (std::size_t index = 0; index < snapshot.doors().size(); ++index)
		{
			const TacticalDoorSnapshot& door = snapshot.doors()[index];
			if (!candidate.dimensions.contains(door.baseGrid) ||
				door.structureId == 0 ||
				(index != 0 && snapshot.doors()[index - 1].baseGrid >=
					door.baseGrid))
				return Result::InvalidSnapshot;
			// The map picture shows a crate or a switch itself; a mark is for doors only.
			if (door.furniture()) continue;
			candidate.doors.push_back(
				{door.baseGrid, door.structureId, door.open, false});
		}
		for (std::size_t index = 0; index < assignedActorCount; ++index)
		{
			const auto* const available = FindAvailableActor(
				candidate.availableActors, assignedActors[index]);
			if (available == nullptr)
				return Result::InvalidAssignments;
			candidate.roster.push_back(*available);
			candidate.roster.back().selected =
				available->actor == selectedActor;
		}
		candidate.rosterFirstVisible =
			RosterWindowStart(candidate.roster, selectedActor);
		candidate.turn = BuildFullEngineCoopClientPassiveTurnBanner(
			snapshot.turn(), candidate.roster);
		if (!BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
				{candidate.worldGeneration, 0, false, {}},
				candidate.commandFeedback))
			return Result::InvalidSnapshot;
		FullEngineCoopClientPresentationControlFeedbackInput controlInput;
		controlInput.currentWorldGeneration = candidate.worldGeneration;
		for (std::size_t index = 0; index < assignedActorCount; ++index)
			controlInput.assignedActors[index] = assignedActors[index];
		controlInput.assignedActorCount = assignedActorCount;
		controlInput.selectedActor = selectedActor;
		if (!BuildFullEngineCoopClientPresentationControlFeedbackPlan(
				snapshot, controlInput, candidate.controlFeedback))
			return Result::InvalidSnapshot;
		output = std::move(candidate);
		return Result::Success;
	}
	catch (...)
	{
		return Result::AllocationFailure;
	}
}

const char* FullEngineCoopClientPassiveTeamPanelAsset(
	const FullEngineCoopClientPassiveUiLayout& layout) noexcept
{
	// Passive chrome deliberately has no roster-slot contract yet. Select the
	// deterministic stock six-slot background from the initialized native
	// layout; do not read a cold campaign's squad-size setting or infer its
	// resolution enum from mutable physical window dimensions. JA2's 1280x720
	// family intentionally shifts the radar beyond its nominal 800-wide panel,
	// which remains true when a window manager adjusts the physical surface.
	if (layout.panel.right - layout.panel.left >= 1024 ||
		layout.radar.right > layout.panel.right)
		return "INTERFACE\\bottom_bar_1024x768.sti";
	if (layout.panel.right - layout.panel.left >= 800)
		return "INTERFACE\\bottom_bar_800x600.sti";
	return "INTERFACE\\bottom_bar.sti";
}

const char* FullEngineCoopClientPassiveUiResultName(
	FullEngineCoopClientPassiveUiResult result) noexcept
{
	switch (result)
	{
		case FullEngineCoopClientPassiveUiResult::Success: return "success";
		case FullEngineCoopClientPassiveUiResult::InvalidInput:
			return "invalid passive UI input";
		case FullEngineCoopClientPassiveUiResult::ModelFailure:
			return "passive UI model failure";
		case FullEngineCoopClientPassiveUiResult::PanelAssetFailure:
			return "TEAM chrome asset failure";
	}
	return "unknown passive UI result";
}

const char* FullEngineCoopClientPassiveUiRenderResultName(
	FullEngineCoopClientPassiveUiRenderResult result) noexcept
{
	switch (result)
	{
		case FullEngineCoopClientPassiveUiRenderResult::NotReady:
			return "passive UI not ready";
		case FullEngineCoopClientPassiveUiRenderResult::Success:
			return "success";
		case FullEngineCoopClientPassiveUiRenderResult::PanelBlitFailure:
			return "TEAM chrome blit failure";
		case FullEngineCoopClientPassiveUiRenderResult::OverlayFailure:
			return "TEAM overlay failure";
	}
	return "unknown passive UI render result";
}

FullEngineCoopClientPresentationPassiveUi::
FullEngineCoopClientPresentationPassiveUi() noexcept
	: FullEngineCoopClientPresentationPassiveUi(DefaultServices())
{
}

FullEngineCoopClientPresentationPassiveUi::
FullEngineCoopClientPresentationPassiveUi(
	FullEngineCoopClientPassiveUiServices services) noexcept
	: services_(services), portraits_(services.portraits)
{
}

FullEngineCoopClientPresentationPassiveUi::~
FullEngineCoopClientPresentationPassiveUi()
{
	teardown();
}

bool FullEngineCoopClientPresentationPassiveUi::servicesValid() const noexcept
{
	return services_.loadPanel != nullptr && services_.release != nullptr &&
		services_.blit != nullptr && services_.renderOverlay != nullptr;
}

FullEngineCoopClientPassiveUiResult
FullEngineCoopClientPresentationPassiveUi::synchronize(
	const TacticalWorldSnapshot& snapshot,
	const TacticalEntityId* assignedActors,
	std::size_t assignedActorCount,
	TacticalEntityId selectedActor,
	const FullEngineCoopClientPassiveUiLayout& layout) noexcept
{
	using Result = FullEngineCoopClientPassiveUiResult;
	if (!servicesValid() || !layout.valid()) return Result::InvalidInput;
	FullEngineCoopClientPassiveUiModel candidate;
	if (BuildFullEngineCoopClientPassiveUiModel(snapshot, assignedActors,
		assignedActorCount, selectedActor, candidate) !=
		FullEngineCoopClientPassiveUiModelResult::Success)
		return Result::ModelFailure;

	const bool replaceAssets = !ready_ || !SamePanelAsset(layout_, layout);
	if (replaceAssets)
	{
		std::uint32_t candidatePanel = 0;
		if (!services_.loadPanel(
				FullEngineCoopClientPassiveTeamPanelAsset(layout),
				candidatePanel, services_.context))
			return Result::PanelAssetFailure;
		releaseHandles();
		panelHandle_ = candidatePanel;
		panelLoaded_ = true;
	}
	model_ = std::move(candidate);
	layout_ = layout;
	synchronizePortraits();
	ready_ = true;
	renderResult_ = FullEngineCoopClientPassiveUiRenderResult::NotReady;
	return Result::Success;
}

void FullEngineCoopClientPresentationPassiveUi::updateSelected(
	TacticalEntityId selectedActor) noexcept
{
	if (!ready_) return;
	bool found = false;
	std::size_t selectedIndex = 0;
	for (std::size_t index = 0; index < model_.roster.size(); ++index)
	{
		auto& entry = model_.roster[index];
		entry.selected = entry.actor == selectedActor;
		if (entry.selected)
		{
			found = true;
			selectedIndex = index;
		}
	}
	for (auto& marker : model_.markers)
	{
		marker.selected = found && marker.kind ==
			FullEngineCoopClientPassiveMarkerKind::Assigned &&
			marker.actor == selectedActor;
	}
	model_.selectedActor = found ? selectedActor : TacticalEntityId{};
	model_.rosterFirstVisible = found
		? (selectedIndex /
			FullEngineCoopClientPassiveUiRosterVisibleSlots) *
			FullEngineCoopClientPassiveUiRosterVisibleSlots
		: 0;
	ResetControlFeedback(model_);
	synchronizePortraits();
}

bool FullEngineCoopClientPresentationPassiveUi::updateAssignments(
	const TacticalEntityId* assignedActors, std::size_t assignedActorCount,
	TacticalEntityId selectedActor) noexcept
{
	if (!ready_ ||
		assignedActorCount >
			CoopSession::MaximumCoopTacticalAssignedActors ||
		(assignedActorCount != 0 && assignedActors == nullptr) ||
		(selectedActor.valid() &&
		 !ContainsActor(assignedActors, assignedActorCount, selectedActor)))
		return false;
	std::uint8_t team = 0;
	bool haveTeam = false;
	for (std::size_t index = 0; index < assignedActorCount; ++index)
	{
		if (!assignedActors[index].valid() ||
			(index != 0 &&
			 !(assignedActors[index - 1] < assignedActors[index])))
			return false;
		const auto* const available = FindAvailableActor(
			model_.availableActors, assignedActors[index]);
		if (available == nullptr ||
			(haveTeam && available->team != team))
			return false;
		team = available->team;
		haveTeam = true;
	}

	std::vector<FullEngineCoopClientPassiveRosterEntry> roster;
	try
	{
		roster.reserve(assignedActorCount);
		for (std::size_t index = 0; index < assignedActorCount; ++index)
		{
			const auto* const available = FindAvailableActor(
				model_.availableActors, assignedActors[index]);
			if (available == nullptr) return false;
			roster.push_back(*available);
			roster.back().selected = available->actor == selectedActor;
		}
	}
	catch (...)
	{
		return false;
	}
	for (auto& marker : model_.markers)
	{
		const bool assigned = ContainsActor(
			assignedActors, assignedActorCount, marker.actor);
		marker.kind = assigned
			? FullEngineCoopClientPassiveMarkerKind::Assigned
			: marker.hostile
				? FullEngineCoopClientPassiveMarkerKind::Hostile
				: FullEngineCoopClientPassiveMarkerKind::Friendly;
		marker.selected = assigned && marker.actor == selectedActor;
	}
	model_.roster = std::move(roster);
	model_.selectedActor = selectedActor;
	model_.rosterFirstVisible =
		RosterWindowStart(model_.roster, selectedActor);
	ResetControlFeedback(model_);
	synchronizePortraits();
	return true;
}

void FullEngineCoopClientPresentationPassiveUi::synchronizePortraits() noexcept
{
	static_assert(FullEngineCoopClientPortraitVisibleSlots ==
		FullEngineCoopClientPassiveUiRosterVisibleSlots, "portrait cache follows the stock roster page");
	std::array<FullEngineCoopClientVisiblePortrait, FullEngineCoopClientPortraitVisibleSlots> visible{};
	if (model_.rosterFirstVisible > model_.roster.size() ||
		model_.rosterFirstVisible % FullEngineCoopClientPassiveUiRosterVisibleSlots != 0)
	{ portraits_.teardown(); return; }
	const auto count = std::min(visible.size(), model_.roster.size() - model_.rosterFirstVisible);
	for (std::size_t slot = 0; slot < count; ++slot)
	{
		const auto& entry = model_.roster[model_.rosterFirstVisible + slot];
		visible[slot] = {entry.actor, entry.portrait};
	}
	(void)portraits_.synchronize(model_.worldGeneration, visible.data(), count);
}

bool FullEngineCoopClientPresentationPassiveUi::updateCommandFeedback(
	const FullEngineCoopClientPresentationCommandFeedbackInput& input)
	noexcept
{
	if (!ready_ || input.currentWorldGeneration != model_.worldGeneration)
		return false;
	FullEngineCoopClientPresentationCommandFeedbackTextPlan candidate;
	if (!BuildFullEngineCoopClientPresentationCommandFeedbackTextPlan(
			input, candidate))
		return false;
	model_.commandFeedback = candidate;
	return true;
}

void FullEngineCoopClientPresentationPassiveUi::updateHover(
	const FullEngineCoopClientHoverLabel& hover) noexcept
{
	model_.hover = hover;
}

void FullEngineCoopClientPresentationPassiveUi::updateDoorMenu(
	const FullEngineCoopClientDoorMenuView& menu) noexcept
{
	model_.doorMenu = menu;
}

void FullEngineCoopClientPresentationPassiveUi::updateDamage(
	const FullEngineCoopClientPassiveDamageNumbers& damage) noexcept
{
	model_.damage = damage;
}

bool FullEngineCoopClientPresentationPassiveUi::updateControlFeedback(
	const TacticalWorldSnapshot& snapshot,
	const FullEngineCoopClientPresentationControlFeedbackInput& input)
	noexcept
{
	if (!ready_ || snapshot.epoch() != model_.worldGeneration ||
		snapshot.dimensions().columns != model_.dimensions.columns ||
		snapshot.dimensions().rows != model_.dimensions.rows ||
		input.currentWorldGeneration != model_.worldGeneration ||
		input.selectedActor != model_.selectedActor)
		return false;
	FullEngineCoopClientPresentationControlFeedbackPlan candidate;
	if (!BuildFullEngineCoopClientPresentationControlFeedbackPlan(
			snapshot, input, candidate))
		return false;

	std::size_t targetIndex = model_.markers.size();
	std::size_t doorIndex = model_.doors.size();
	// A gun aimed at a tile, or with nothing picked yet, marks no actor.
	if (candidate.feedback.mode ==
			FullEngineCoopClientPresentationControlMode::Attack &&
		candidate.feedback.attackTarget.valid())
	{
		for (std::size_t index = 0; index < model_.markers.size(); ++index)
		{
			const auto& marker = model_.markers[index];
			if (marker.actor != candidate.feedback.attackTarget) continue;
			if (!marker.hostile ||
				marker.grid != candidate.feedback.attackTargetGrid ||
				marker.level != candidate.feedback.attackTargetLevel)
				return false;
			targetIndex = index;
			break;
		}
		if (targetIndex == model_.markers.size()) return false;
	}
	if (candidate.feedback.mode ==
		FullEngineCoopClientPresentationControlMode::Door)
	{
		for (std::size_t index = 0; index < model_.doors.size(); ++index)
		{
			const auto& door = model_.doors[index];
			if (door.baseGrid == candidate.feedback.doorBaseGrid &&
				door.structureId == candidate.feedback.doorStructureId &&
				door.open == candidate.feedback.doorOpen)
			{
				doorIndex = index;
				break;
			}
		}
		if (doorIndex == model_.doors.size())
		{
			// A locked crate has the same menu and no mark on the radar.
			const TacticalDoorSnapshot* const chosen = snapshot.findDoor(candidate.feedback.doorBaseGrid);
			if (chosen == nullptr || !chosen->container) return false;
		}
	}

	for (std::size_t index = 0; index < model_.markers.size(); ++index)
		model_.markers[index].targeted = index == targetIndex;
	for (std::size_t index = 0; index < model_.doors.size(); ++index)
		model_.doors[index].selected = index == doorIndex;
	model_.controlFeedback = candidate;
	return true;
}

FullEngineCoopClientPassiveUiRenderResult
FullEngineCoopClientPresentationPassiveUi::render(
	const FullEngineCoopClientPassiveUiProjection& projection) noexcept
{
	using Result = FullEngineCoopClientPassiveUiRenderResult;
	if (!ready_ || !panelLoaded_ ||
		!servicesValid() || !projection.valid() ||
		projection.radar.left != layout_.radar.left ||
		projection.radar.top != layout_.radar.top ||
		projection.radar.right != layout_.radar.right ||
		projection.radar.bottom != layout_.radar.bottom)
		return renderResult_ = Result::NotReady;
	if (!services_.blit(panelHandle_, layout_.panel.left,
		layout_.panel.top, services_.context))
		return renderResult_ = Result::PanelBlitFailure;
	if (!services_.renderOverlay(model_, layout_, projection,
			services_.context))
		return renderResult_ = Result::OverlayFailure;
	// The raster pass has already painted a neutral face. Missing optional
	// artwork retains that silhouette instead of taking down the tactical view.
	for (std::size_t slot = 0; slot < FullEngineCoopClientPassiveUiRosterVisibleSlots; ++slot)
	{
		FullEngineCoopClientPassiveRosterSlotGeometry geometry;
		if (BuildFullEngineCoopClientPassiveRosterSlotGeometry(layout_.panel, slot, geometry))
			(void)portraits_.render(slot, geometry.face);
	}
	return renderResult_ = Result::Success;
}

void FullEngineCoopClientPresentationPassiveUi::releaseHandles() noexcept
{
	if (panelLoaded_)
	{
		services_.release(panelHandle_, services_.context);
		panelLoaded_ = false;
		panelHandle_ = 0;
	}
}

void FullEngineCoopClientPresentationPassiveUi::teardown() noexcept
{
	portraits_.teardown();
	releaseHandles();
	model_ = {};
	layout_ = {};
	ready_ = false;
	renderResult_ = FullEngineCoopClientPassiveUiRenderResult::NotReady;
}
