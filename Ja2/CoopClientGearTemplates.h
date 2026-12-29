#ifndef COOP_CLIENT_GEAR_TEMPLATES_H
#define COOP_CLIENT_GEAR_TEMPLATES_H

#include "CoopClientAskBox.h"
#include "FullEngineCoopClientMapBoxes.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct InputAtom;

// Stock's gear templates on the co-op client's map: the box that asks what a new one shall be
// called (MessageBoxScreen.cpp, MSG_BOX_FLAG_INPUTBOX), and the list of those there are
// (SkillMenu.cpp, EquipmentSelection). They are files of this computer, as in stock. What is
// done with them is the owner's (CoopClientMapInventory.cpp).
class CoopClientGearTemplates
{
public:
	enum class Did : std::uint8_t
	{
		Nothing, // the event is somebody else's
		Took,
		Named,   // name() is what a new one shall be called
		Chosen   // file() is the one to use; the list stays, as in stock
	};

	// False without stock's pictures for it.
	bool ask() noexcept;
	bool open() noexcept;
	void close() noexcept;

	// The box has all input until it is answered; the list only what is over it, and Esc.
	bool asks() const noexcept { return asks_; }
	bool listed() const noexcept { return listed_; }
	bool covers(std::int32_t x, std::int32_t y) const noexcept;
	Did handle(const InputAtom& event);
	const std::wstring& name() const noexcept { return name_; }
	const std::string& file() const noexcept { return file_; }

	void renderList(std::int32_t mouseX, std::int32_t mouseY, const wchar_t* more, const wchar_t* cancel);
	void renderBox(const wchar_t* question);
	// Where the last frame drew the lines.
	const FullEngineCoopClientMapPopupDrawn& drawn() const noexcept { return popup_.drawn(); }

private:
	void endBox() noexcept;
	void showFrom(std::size_t first);

	bool asks_ = false, field_ = false, listed_ = false, pressed_ = false;
	std::wstring name_;
	std::string file_;
	CoopClientAskBox box_;
	FullEngineCoopClientMapPopup popup_;
	// The files shown, and whether there are more of them than fit.
	std::vector<std::string> files_;
	std::size_t first_ = 0, shown_ = 0;
	std::int32_t x_ = 0, y_ = 0;
	bool more_ = false;
};

#endif
