#ifndef COOP_CLIENT_WINDOW_PARTS_H
#define COOP_CLIENT_WINDOW_PARTS_H

#include <cstdint>
#include <string>

struct InputAtom;
struct TAG_HVOBJECT; // a video object; the headers of the engine stay with whoever draws

// What stock's button system and message box do for the windows a co-op client draws
// itself, every frame anew: their mouse areas and buttons stay out of the client.
struct CoopClientRect
{
	std::int32_t x = 0, y = 0, width = 0, height = 0;
	bool has(std::int32_t atX, std::int32_t atY) const noexcept
	{
		return width > 0 && atX >= x && atY >= y && atX < x + width && atY < y + height;
	}
};

// QuickCreateButton's area: from its place, as large as its picture. Empty without one.
CoopClientRect CoopClientButtonRect(const TAG_HVOBJECT* picture, std::uint16_t up, std::uint16_t down, std::int32_t x, std::int32_t y) noexcept;
// DrawTextOnButton: centred, and one further while the button is down.
void DrawCoopClientButtonText(const CoopClientRect& button, const wchar_t* text, std::int32_t font, std::uint8_t foreground, std::uint8_t shadow, bool down) noexcept;
// Stock's shade over a disabled button with a label, and its hatch over one without.
void DimCoopClientButton(const CoopClientRect& button, bool hatch) noexcept;
// The switch stock's buttons make on the map and in battle, or the dull one of a button that
// does nothing now.
void PlayCoopClientButtonSound(bool down, bool enabled = true) noexcept;
// Stock's help text beside a button, for the caller to show after the usual moment.
inline constexpr std::uint64_t CoopClientHelpDelayMilliseconds = 600; // gsFastHelpDelay
void DrawCoopClientHelp(const CoopClientRect& button, const wchar_t* text) noexcept;

// DoMessageBox with OK, over the window.
struct CoopClientOkBox
{
	std::wstring text;
	std::int32_t pressed = -1;
	bool open() const noexcept { return !text.empty(); }
	void close() noexcept { text.clear(); pressed = -1; }
	void handle(const InputAtom& event) noexcept;
	// Whether it stands: a box nobody can see is closed.
	bool draw(const wchar_t* ok) noexcept;
};

#endif
