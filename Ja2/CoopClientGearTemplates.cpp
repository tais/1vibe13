#include "CoopClientGearTemplates.h"

#include "Cursors.h"
#include "Font Control.h"
#include "Font.h"
#include "GearTemplates.h"
#include "Text Input.h"
#include "english.h"
#include "himage.h"
#include "input.h"
#include "local.h"
#include "mousesystem.h"
#include "renderworld.h"
#include "video.h"

#include <vfs/Core/vfs_string.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cwchar>
#include <utility>

namespace
{
// Where stock opens the list, and how many it shows at once (EquipmentSelection::Setup).
constexpr std::int32_t ListX = 261 + 406 + 60, ListY = 10 + 30, ListWidth = 400, ListFoot = 150, LineHeight = 12, MostShown = 40;
constexpr std::size_t MostTyped = 100;

// Without the ending, as stock shows it.
std::wstring Title(const std::string& file)
{
	const std::string name = file.substr(0, file.find_last_of('.'));
	try { return vfs::String::as_utf16(name); }
	catch (...) { return std::wstring(name.begin(), name.end()); }
}

// It becomes the name of a file.
std::wstring Clean(const CHAR16* typed)
{
	std::wstring name;
	for (const CHAR16* at = typed; *at; ++at)
		if (*at >= L' ' && *at < 127 && !std::wcschr(L"\\/:*?\"<>|", *at)) name += *at;
	while (!name.empty() && name.back() == L' ') name.pop_back();
	return name;
}
}

bool CoopClientGearTemplates::ask() noexcept
{
	if (!CoopClientAskBox::ready()) return false;
	asks_ = true;
	return true;
}

void CoopClientGearTemplates::endBox() noexcept
{
	asks_ = false;
	if (std::exchange(field_, false)) KillTextInputMode();
}

bool CoopClientGearTemplates::open() noexcept
{
	if (!FullEngineCoopClientMapBoxesReady()) return false;
	try
	{
		GetEquipmentTemplates();
		files_ = gTemplateVector;
		// What the computer hides in a folder is no template (.DS_Store).
		files_.erase(std::remove_if(files_.begin(), files_.end(), [](const std::string& file) { return file.empty() || file.front() == '.'; }), files_.end());
		std::sort(files_.begin(), files_.end());
		showFrom(0);
		listed_ = true;
	}
	catch (...)
	{
		std::fprintf(stderr, "[co-op client] the gear templates could not be read\n");
		listed_ = false;
	}
	return listed_;
}

void CoopClientGearTemplates::showFrom(std::size_t first)
{
	x_ = (std::min)(static_cast<std::int32_t>(ListX + xResOffset), static_cast<std::int32_t>(SCREEN_WIDTH) - ListWidth);
	y_ = ListY + yResOffset;
	const std::int32_t fit = (std::min)(MostShown, (std::max)(1, (static_cast<std::int32_t>(SCREEN_HEIGHT) - ListFoot - y_) / LineHeight));
	first_ = first < files_.size() ? first : 0;
	shown_ = (std::min)(files_.size() - first_, static_cast<std::size_t>(fit));
	more_ = files_.size() > static_cast<std::size_t>(fit);
	pressed_ = false;
}

void CoopClientGearTemplates::close() noexcept
{
	endBox();
	listed_ = pressed_ = false;
	popup_.render(nullptr);
	box_.render(nullptr);
}

bool CoopClientGearTemplates::covers(std::int32_t x, std::int32_t y) const noexcept
{
	const FullEngineCoopClientMapPopupDrawn& drawn = popup_.drawn();
	return listed_ && drawn.shown && x >= drawn.x && y >= drawn.y && x < drawn.x + drawn.width && y < drawn.y + drawn.height;
}

CoopClientGearTemplates::Did CoopClientGearTemplates::handle(const InputAtom& event)
{
	if (asks_)
	{
		InputAtom key = event;
		if ((field_ && HandleTextInput(&key)) || event.usEvent != KEY_DOWN || (event.usParam != ENTER && event.usParam != ESC)) return Did::Took;
		std::array<CHAR16, MostTyped + 1> typed{};
		if (field_ && event.usParam == ENTER) Get16BitStringFromField(0, typed.data(), static_cast<UINT32>(typed.size()));
		endBox();
		name_ = Clean(typed.data());
		return name_.empty() ? Did::Took : Did::Named;
	}
	if (!listed_) return Did::Nothing;
	if (event.usEvent == KEY_DOWN && event.usParam == ESC)
	{
		listed_ = false;
		return Did::Took;
	}
	const bool down = event.usEvent == LEFT_BUTTON_DOWN, up = event.usEvent == LEFT_BUTTON_UP;
	if (!down && !up && event.usEvent != RIGHT_BUTTON_DOWN && event.usEvent != RIGHT_BUTTON_UP) return Did::Nothing;
	const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	const bool pressed = up && std::exchange(pressed_, false);
	if (!covers(x, y)) return pressed ? Did::Took : Did::Nothing;
	if (down) pressed_ = true;
	const std::int32_t line = pressed ? popup_.lineAt(x, y) : -1;
	if (line < 0) return Did::Took;
	const auto at = static_cast<std::size_t>(line);
	if (at < shown_)
	{
		file_ = files_[first_ + at];
		return Did::Chosen;
	}
	if (more_ && at == shown_) showFrom(first_ + shown_);
	else listed_ = false;
	return Did::Took;
}

void CoopClientGearTemplates::renderList(std::int32_t mouseX, std::int32_t mouseY, const wchar_t* more, const wchar_t* cancel)
{
	if (!listed_)
	{
		if (popup_.drawn().shown) popup_.render(nullptr);
		return;
	}
	std::vector<std::wstring> texts;
	for (std::size_t at = 0; at < shown_; ++at) texts.push_back(Title(files_[first_ + at]));
	if (more_) texts.push_back(more ? more : L"");
	texts.push_back(cancel ? cancel : L"");
	std::vector<const wchar_t*> lines;
	for (const std::wstring& text : texts) lines.push_back(text.c_str());
	FullEngineCoopClientMapPopupView view;
	view.lines = lines.data();
	view.lineCount = lines.size();
	view.x = x_;
	view.y = y_;
	view.highlight = covers(mouseX, mouseY) ? popup_.lineAt(mouseX, mouseY) : -1;
	popup_.render(&view);
	// A list nobody can see may not hold on to anything.
	if (!popup_.drawn().shown) listed_ = false;
}

void CoopClientGearTemplates::renderBox(const wchar_t* question)
{
	if (!asks_)
	{
		if (box_.drawn().shown) box_.render(nullptr);
		return;
	}
	CoopClientAskView view;
	view.text = question ? question : L"";
	view.entry = true;
	box_.render(&view);
	const CoopClientAskDrawn& drawn = box_.drawn();
	if (!drawn.shown) return endBox();
	if (!field_)
	{
		InitTextInputMode();
		SetTextInputCursor(CUROSR_IBEAM_WHITE);
		SetTextInputFont(static_cast<UINT16>(FONT12ARIALFIXEDWIDTH));
		Set16BPPTextFieldColor(Get16BPPColor(FROMRGB(0, 0, 0)));
		SetBevelColors(Get16BPPColor(FROMRGB(136, 138, 135)), Get16BPPColor(FROMRGB(24, 61, 81)));
		SetTextInputRegularColors(FONT_WHITE, 2);
		SetTextInputHilitedColors(2, FONT_WHITE, FONT_WHITE);
		SetCursorColor(Get16BPPColor(FROMRGB(255, 255, 255)));
		AddTextInputField(static_cast<INT16>(drawn.x + 10), static_cast<INT16>(drawn.y + drawn.height - 30), static_cast<INT16>(drawn.width - 20), 20,
			MSYS_PRIORITY_HIGH + 2, nullptr, static_cast<UINT8>(MostTyped), INPUTTYPE_ASCII);
		field_ = true;
	}
	RenderAllTextFields();
}
