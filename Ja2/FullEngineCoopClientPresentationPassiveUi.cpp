#include "FullEngineCoopClientPresentationPassiveUi.h"

#ifndef JA2_PASSIVE_UI_DATA_FREE_TEST
#include "Font Control.h"
#include "Font.h"
#include "himage.h"
#include "local.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"
#endif

#include <algorithm>
#include <array>
#include <cstdio>
#include <limits>

namespace
{
#ifndef JA2_PASSIVE_UI_DATA_FREE_TEST
template <std::size_t Capacity>
struct PreparedTextRun
{
	HVOBJECT font = nullptr;
	std::array<std::uint16_t, Capacity> glyphs{};
	std::array<std::uint32_t, Capacity> widths{};
	std::size_t count = 0;
	std::int32_t x = 0;
	std::int32_t y = 0;
	SGPRect clip{};
};

bool ResolveGlyph(HVOBJECT font, CHAR16 character,
	INT16& glyph) noexcept
{
	if (font == nullptr) return false;
	if (TryGetIndex(character, &glyph) && glyph >= 0 &&
		static_cast<std::uint16_t>(glyph) < font->usNumberOfObjects)
		return true;
	return character != L'?' && TryGetIndex(L'?', &glyph) && glyph >= 0 &&
		static_cast<std::uint16_t>(glyph) < font->usNumberOfObjects;
}

template <std::size_t Capacity>
bool DrawPreparedTextRun(PIXEL* pixels, std::uint32_t pitchBytes,
	const PreparedTextRun<Capacity>& run,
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

// The label over the actor under the mouse (10.5b): its name centred above
// its body, as stock's DrawSelectedUIAboveGuy, and a life bar like stock's
// health bars on heads. Hostiles' names are drawn red.
struct PreparedHoverLabel
{
	bool visible = false;
	PreparedTextRun<TacticalActorDisplayNameCodeUnits> name;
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
		if (!ResolveGlyph(font, static_cast<CHAR16>(hover.name[index]), glyph)) return false;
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
	if (!DrawPreparedTextRun(pixels, pitchBytes, prepared.name, prepared.nameColor, shadow))
		return false;
	if (!prepared.bar) return true;
	if (!FillPixelRectangle(pixels, pitchBytes, surfaceWidth, surfaceHeight,
			prepared.barBack, Get16BPPColor(FROMRGB(10, 10, 10))))
		return false;
	return prepared.barFill.right <= prepared.barFill.left ||
		FillPixelRectangle(pixels, pitchBytes, surfaceWidth, surfaceHeight,
			prepared.barFill, Get16BPPColor(FROMRGB(200, 20, 20)));
}

// Stock's damage counter (Interface Control.cpp): "-N" in white over black in
// the tiny font beside the hurt soldier, "+N" in light green, "?" for a secret one.
struct PreparedDamageNumbers
{
	std::size_t count = 0;
	std::array<PreparedTextRun<12>, FullEngineCoopClientDamageNumbers> runs{};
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
		PreparedTextRun<12>& run = candidate.runs[candidate.count];
		run.font = font;
		for (int character = 0; character < written && run.count < run.glyphs.size(); ++character)
		{
			INT16 glyph = -1;
			if (!ResolveGlyph(font, static_cast<CHAR16>(digits[character]), glyph)) return false;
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
		if (!DrawPreparedTextRun(pixels, pitchBytes, prepared.runs[index], prepared.colors[index], shadow)) return false;
	return true;
}

bool RenderOverlay(const FullEngineCoopClientPassiveUiModel& model,
	const FullEngineCoopClientPassiveUiLayout& layout,
	void*) noexcept
{
	if (!layout.valid() || !model.dimensions.valid())
		return false;
	PreparedHoverLabel preparedHover;
	PreparedDamageNumbers preparedDamage;
	if (!PrepareHoverLabel(model, layout, preparedHover) ||
		!PrepareDamageNumbers(model, layout, preparedDamage))
		return false;
	UINT32 pitch = 0;
	UINT8* const pixels = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (pixels == nullptr) return false;
	const bool success = RenderHoverLabel(preparedHover,
			reinterpret_cast<PIXEL*>(pixels), pitch,
			SCREEN_WIDTH, SCREEN_HEIGHT) &&
		RenderDamageNumbers(preparedDamage,
			reinterpret_cast<PIXEL*>(pixels), pitch);
	UnLockVideoSurface(FRAME_BUFFER);
	return success;
}

FullEngineCoopClientPassiveUiServices DefaultServices() noexcept
{
	return {RenderOverlay, nullptr};
}
#else
FullEngineCoopClientPassiveUiServices DefaultServices() noexcept
{
	return {};
}
#endif
}

bool FullEngineCoopClientPassiveUiLayout::valid() const noexcept
{
	return screenWidth > 0 && screenHeight > 0 && panel.valid() &&
		radar.valid() && panel.right <= screenWidth &&
		panel.bottom <= screenHeight && radar.right <= screenWidth &&
		radar.bottom <= screenHeight &&
		panel.right - panel.left >=
			FullEngineCoopClientPassiveUiMinimumPanelWidth &&
		panel.bottom - panel.top >=
			FullEngineCoopClientPassiveUiMinimumPanelHeight;
}

const char* FullEngineCoopClientPassiveUiResultName(
	FullEngineCoopClientPassiveUiResult result) noexcept
{
	switch (result)
	{
		case FullEngineCoopClientPassiveUiResult::Success: return "success";
		case FullEngineCoopClientPassiveUiResult::InvalidInput:
			return "invalid passive UI input";
		case FullEngineCoopClientPassiveUiResult::InvalidSnapshot:
			return "passive UI without a sector";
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
		case FullEngineCoopClientPassiveUiRenderResult::OverlayFailure:
			return "overlay failure";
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
	: services_(services)
{
}

FullEngineCoopClientPassiveUiResult
FullEngineCoopClientPresentationPassiveUi::synchronize(
	const TacticalWorldSnapshot& snapshot,
	const FullEngineCoopClientPassiveUiLayout& layout) noexcept
{
	using Result = FullEngineCoopClientPassiveUiResult;
	if (services_.renderOverlay == nullptr || !layout.valid()) return Result::InvalidInput;
	if (snapshot.epoch() == 0 || !snapshot.dimensions().valid() || !snapshot.sector().loaded ||
		!IsValidTacticalSectorSnapshot(snapshot.sector()))
		return Result::InvalidSnapshot;
	// Label and numbers come at the render boundary; those of the revision before are not
	// about this one.
	model_ = {};
	model_.worldGeneration = snapshot.epoch();
	model_.dimensions = snapshot.dimensions();
	layout_ = layout;
	ready_ = true;
	renderResult_ = FullEngineCoopClientPassiveUiRenderResult::NotReady;
	return Result::Success;
}

bool FullEngineCoopClientPresentationPassiveUi::updatePanel(
	const FullEngineCoopClientPassiveUiLayout& layout) noexcept
{
	if (!ready_ || !layout.valid()) return false;
	layout_ = layout;
	return true;
}

void FullEngineCoopClientPresentationPassiveUi::updateHover(
	const FullEngineCoopClientHoverLabel& hover) noexcept
{
	model_.hover = hover;
}

void FullEngineCoopClientPresentationPassiveUi::updateDamage(
	const FullEngineCoopClientPassiveDamageNumbers& damage) noexcept
{
	model_.damage = damage;
}

FullEngineCoopClientPassiveUiRenderResult
FullEngineCoopClientPresentationPassiveUi::render() noexcept
{
	using Result = FullEngineCoopClientPassiveUiRenderResult;
	if (!ready_) return renderResult_ = Result::NotReady;
	if (!services_.renderOverlay(model_, layout_, services_.context))
		return renderResult_ = Result::OverlayFailure;
	return renderResult_ = Result::Success;
}

void FullEngineCoopClientPresentationPassiveUi::teardown() noexcept
{
	model_ = {};
	layout_ = {};
	ready_ = false;
	renderResult_ = FullEngineCoopClientPassiveUiRenderResult::NotReady;
}
