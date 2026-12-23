#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MONEY_BOX_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MONEY_BOX_H

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <array>
#include <cstddef>
#include <cstdint>

// Stock's money box (Interface Items.cpp: RenderItemDescriptionBox for MONEY,
// BtnMoneyButtonCallback, RemoveMoney). Stock opens it from the money button
// with nothing held, for the account, and with a right-click on money a merc
// carries, to split it. $1000, $100 and $10 count up with the left button and
// down with the right one; Done gives the amount, a right-click beside the
// buttons closes the box and gives nothing.
enum class FullEngineCoopClientMoneyButton : std::int8_t { None = -1, Thousand, Hundred, Ten, Done };
enum class FullEngineCoopClientMoneyPress : std::uint8_t { Nothing, Changed, TooMuch, Done };

class FullEngineCoopClientMoneyBox
{
public:
	static constexpr std::uint16_t Account = 0xffff;
	static constexpr std::uint32_t MostFromAccount = 20000;  // stock's MAX_MONEY_PER_SLOT

	void open(TacticalEntityId merc, std::uint16_t source, std::uint32_t total) noexcept
	{
		*this = {};
		open_ = merc.valid();
		merc_ = merc;
		source_ = source;
		total_ = total;
	}
	void close() noexcept { *this = {}; }
	bool isOpen() const noexcept { return open_; }
	bool fromAccount() const noexcept { return source_ == Account; }
	TacticalEntityId merc() const noexcept { return merc_; }
	std::uint16_t source() const noexcept { return source_; }
	std::uint32_t total() const noexcept { return total_; }
	std::uint32_t removing() const noexcept { return removing_; }
	std::uint32_t remaining() const noexcept { return total_ - removing_; }

	// The account changed while the box was up (the other player paid something):
	// the amount stands while the account still has it.
	void setTotal(std::uint32_t total) noexcept
	{
		total_ = total;
		if (removing_ > total_) removing_ = 0;
	}
	FullEngineCoopClientMoneyPress press(FullEngineCoopClientMoneyButton button, bool right) noexcept
	{
		using Press = FullEngineCoopClientMoneyPress;
		if (!open_ || button == FullEngineCoopClientMoneyButton::None) return Press::Nothing;
		if (button == FullEngineCoopClientMoneyButton::Done) return right ? Press::Nothing : Press::Done;
		constexpr std::array<std::uint32_t, 3> steps{{1000, 100, 10}};
		const std::uint32_t step = steps[static_cast<std::size_t>(button)];
		if (right)
		{
			if (removing_ < step) return Press::Nothing;
			removing_ -= step;
			return Press::Changed;
		}
		if (remaining() < step) return Press::Nothing;
		if (fromAccount() && removing_ + step > MostFromAccount) return Press::TooMuch;
		removing_ += step;
		return Press::Changed;
	}

private:
	bool open_ = false;
	TacticalEntityId merc_{};
	std::uint16_t source_ = Account;
	std::uint32_t total_ = 0, removing_ = 0;
};

// Stock's plain box over the merc's panel (InitItemDescriptionBoxStartCoords,
// infobox_interface.sti frame 0) and its money buttons (gMoneyButtonLoc,
// gMoneyButtonOffsets, info_bil.sti).
struct FullEngineCoopClientMoneyBoxLayout
{
	static constexpr std::int32_t Width = 320, Height = 135, ButtonWidth = 34, ButtonHeight = 20;
	std::int32_t left = 0, top = 0;
	struct Point { std::int32_t x = 0, y = 0; };

	// The merc's panel's top left corner on the screen.
	static constexpr FullEngineCoopClientMoneyBoxLayout At(std::int32_t panelLeft, std::int32_t panelTop, bool newInventory) noexcept
	{
		FullEngineCoopClientMoneyBoxLayout layout;
		layout.left = panelLeft + (newInventory ? 115 : 214);
		layout.top = panelTop + 1;
		return layout;
	}
	constexpr Point frame() const noexcept { return {left + 128, top + 10}; }
	constexpr Point button(std::size_t index) const noexcept
	{
		return {left + 129 + (index % 2 ? 34 : 0), top + 10 + (index >= 2 ? 32 : 0)};
	}
	constexpr Point label() const noexcept { return {left + 137, top + 32}; }
	constexpr FullEngineCoopClientMoneyButton buttonAt(std::int32_t x, std::int32_t y) const noexcept
	{
		for (std::size_t index = 0; index < 4; ++index)
		{
			const Point at = button(index);
			if (x >= at.x && x < at.x + ButtonWidth && y >= at.y && y < at.y + ButtonHeight)
				return static_cast<FullEngineCoopClientMoneyButton>(index);
		}
		return FullEngineCoopClientMoneyButton::None;
	}
};

#endif
