#ifndef JA2_FULL_ENGINE_COOP_CLIENT_SECTOR_EXIT_H
#define JA2_FULL_ENGINE_COOP_CLIENT_SECTOR_EXIT_H

#include <Multiplayer/CoopSectorExit.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

// One player's way out of the loaded sector, from the click on an exit arrow to the
// moment the mercs are gone: the server is asked first (the wait cursor stands), its
// answer opens stock's Exiting Sector menu with the choices stock offers there, and the
// menu's OK sends them. State only: the Screen draws, says the words and walks the merc.
class FullEngineCoopClientSectorExit
{
public:
	enum class Stage : std::uint8_t
	{
		None,
		Asking,   // the click waits for the server
		Answered, // the menu may open
		Menu,     // stock's menu stands
		Walking,  // OK, but the merc is not on the exit yet
		Leaving   // the order is on its way
	};
	// Where the exit is, for the arrows and the menu's guard.
	struct Place
	{
		std::uint8_t edge = 0;     // stock's NORTH, EAST, SOUTH or WEST at a map edge, else 0
		std::uint8_t x = 0, y = 0; // the sector across that edge
	};
	// What a refusal is told with.
	struct Refused
	{
		CoopSession::CoopSectorExitRefusal why = CoopSession::CoopSectorExitRefusal::None;
		bool female = false;
		std::wstring escorted;
	};
	// Stock's help text waits this long over one line (mousesystem.cpp gsFastHelpDelay).
	static constexpr std::uint64_t HelpMs = 600;
	// Whoever has not left by then stays in the player's sight.
	static constexpr std::uint64_t GoneMs = 30000;

	// The question went out.
	void asked(const CoopSession::CoopSectorExitOrder& wish, Place place)
	{
		reset();
		wish_ = wish;
		place_ = place;
		stage_ = Stage::Asking;
	}
	// An answer to one of the two orders. False: say the usual words for it.
	bool take(const CoopSession::CoopBookAnswer& answer)
	{
		using namespace CoopSession;
		const bool ask = answer.kind == CoopSectorExitAskOrder;
		if (!ask && answer.kind != CoopSectorExitLeaveOrder) return false;
		const bool awaited = stage_ == (ask ? Stage::Asking : Stage::Leaving);
		if (awaited) stage_ = Stage::None;
		if (answer.outcome == CoopBookOutcome::Applied)
		{
			CoopSectorExitFacts facts;
			if (!ask) stays_ = awaited && answer.detail != 0;
			else if (awaited && UnpackCoopSectorExitFacts(answer.detail, facts))
			{
				menu_.open(facts);
				escorted_ = answer.text;
				stage_ = Stage::Answered;
			}
			return true;
		}
		if ((answer.outcome != CoopBookOutcome::Refused && answer.outcome != CoopBookOutcome::NotNow) ||
			!UnpackCoopSectorExitRefusal(answer.detail, refused_.why, refused_.female)) return false;
		refused_.escorted = answer.text;
		return true;
	}
	void open() noexcept { if (stage_ == Stage::Answered) stage_ = Stage::Menu; }
	// Another world, another merc chosen, or the menu's Cancel.
	void reset() noexcept
	{
		stage_ = Stage::None;
		stays_ = false;
		goneSince_ = 0;
		option_ = -1;
	}

	Stage stage() const noexcept { return stage_; }
	// The wait cursor.
	bool waiting() const noexcept { return stage_ == Stage::Asking || stage_ == Stage::Leaving; }
	const CoopSession::CoopSectorExitOrder& wish() const noexcept { return wish_; }
	const Place& place() const noexcept { return place_; }
	CoopSession::CoopSectorExitMenu& menu() noexcept { return menu_; }
	const CoopSession::CoopSectorExitMenu& menu() const noexcept { return menu_; }
	const std::wstring& escorted() const noexcept { return escorted_; }

	// The menu's OK: the order as chosen, and whether the merc walks to the exit first.
	CoopSession::CoopSectorExitOrder choice() const noexcept
	{
		CoopSession::CoopSectorExitOrder order = wish_;
		order.whole = menu_.whole();
		order.load = menu_.load();
		return order;
	}
	void walk() noexcept { if (stage_ == Stage::Menu) stage_ = Stage::Walking; }
	void left() noexcept
	{
		stage_ = Stage::Leaving;
		stays_ = false;
	}

	// Stock then shows the map when the player chose to go there, or when none of
	// theirs is left; `gone` once the merc is out, `any` while one of the player's is here.
	bool goesToMap(bool gone, bool any, std::uint64_t now) noexcept
	{
		if (!stays_) { goneSince_ = 0; return false; }
		if (!goneSince_) goneSince_ = now;
		if (!gone)
		{
			if (now - goneSince_ > GoneMs) stays_ = false;
			return false;
		}
		stays_ = false;
		return !any || (menu_.load() && !menu_.instant());
	}

	// The refusal to tell, once.
	Refused refused() { return std::exchange(refused_, Refused{}); }

	// The line the mouse rests on (-1 none): whether its help text shows.
	bool help(std::int32_t option, std::uint64_t now) noexcept
	{
		if (option != option_) { option_ = option; since_ = now; }
		return option >= 0 && now - since_ >= HelpMs;
	}

private:
	Stage stage_ = Stage::None;
	CoopSession::CoopSectorExitOrder wish_{};
	Place place_{};
	CoopSession::CoopSectorExitMenu menu_{};
	std::wstring escorted_;
	Refused refused_{};
	bool stays_ = false; // the sector stays loaded for whoever is still in it
	std::uint64_t goneSince_ = 0, since_ = 0;
	std::int32_t option_ = -1;
};

// The Screen's one, which the shared book answers (CoopClientBook.cpp).
FullEngineCoopClientSectorExit& CoopClientSectorExit() noexcept;
bool TakeCoopClientSectorExitAnswer(const CoopSession::CoopBookAnswer& answer);

// The two orders; false when another order of this player is still under way.
bool AskCoopClientSectorExit(const CoopSession::CoopSectorExitOrder& wish, FullEngineCoopClientSectorExit::Place place) noexcept;
bool LeaveThroughCoopClientSectorExit() noexcept;

// Stock's sentence with the names in it.
inline std::wstring CoopClientExitWords(const wchar_t* words, const std::wstring& first, const std::wstring& second)
{
	std::wstring text = words ? words : L"";
	std::size_t from = 0;
	for (const std::wstring* const name : {&first, &second})
	{
		const std::size_t at = text.find(L"%s", from);
		if (at == std::wstring::npos) break;
		text.replace(at, 2, *name);
		from = at + name->size();
	}
	return text;
}

// Stock's help text (DisplayFastHelp) for the line of a menu at that place.
void DrawCoopClientExitHelp(const wchar_t* text, std::int32_t x, std::int32_t y) noexcept;

#endif
