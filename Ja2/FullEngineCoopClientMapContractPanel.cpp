#include "FullEngineCoopClientMapContractPanel.h"

#include "FullEngineCoopClientMapBoxes.h"

#include <algorithm>

namespace
{
FullEngineCoopClientMapContractDrawn Drawn;
// CreateContractBox's popup box and DoMapMessageBox's "Are you sure?".
FullEngineCoopClientMapPopup Menu;
FullEngineCoopClientMapMessage Question;
}

bool FullEngineCoopClientMapContractReady() noexcept
{
	return FullEngineCoopClientMapBoxesReady();
}

void RenderFullEngineCoopClientMapContractMenu(const FullEngineCoopClientMapContractMenuView* view) noexcept
{
	if (view == nullptr)
	{
		Menu.render(nullptr);
		Drawn.menu = false;
		return;
	}
	// CreateContractBox: left-aligned lines, the title in yellow.
	FullEngineCoopClientMapPopupView box;
	box.lines = view->lines.data();
	box.lineCount = view->lines.size();
	box.centred = false;
	box.titleLine = 0;
	box.shaded = view->shaded;
	box.highlight = view->highlight;
	box.x = view->x;
	box.y = view->y;
	Menu.render(&box);
	const FullEngineCoopClientMapPopupDrawn& drawn = Menu.drawn();
	Drawn.menu = drawn.shown;
	if (!drawn.shown) return;
	Drawn.menuX = drawn.x;
	Drawn.menuY = drawn.y;
	Drawn.menuWidth = drawn.width;
	Drawn.menuHeight = drawn.height;
	Drawn.lineTop = drawn.lineTop;
	Drawn.lineHeight = drawn.lineHeight;
	Drawn.shaded = view->shaded;
	Drawn.highlight = view->highlight;
	for (std::size_t line = 0; line < Drawn.lines.size(); ++line)
	{
		Drawn.lines[line].fill(L'\0');
		const wchar_t* text = Menu.text(line);
		for (std::size_t at = 0; at + 1 < Drawn.lines[line].size() && text[at] != L'\0'; ++at) Drawn.lines[line][at] = text[at];
	}
	++Drawn.frames;
}

std::int32_t FullEngineCoopClientMapContractMenuLineAt(std::int32_t x, std::int32_t y) noexcept
{
	return Menu.lineAt(x, y);
}

void RenderFullEngineCoopClientMapContractQuestion(const FullEngineCoopClientMapContractQuestionView* view) noexcept
{
	if (view == nullptr || view->text == nullptr)
	{
		Question.render(nullptr);
		Drawn.question = false;
		return;
	}
	// DoMapMessageBox with MSG_BOX_FLAG_YESNO.
	FullEngineCoopClientMapMessageView message;
	message.text = view->text;
	message.buttons = {view->yes, view->no};
	message.buttonCount = 2;
	message.pressed = view->pressed;
	Question.render(&message);
	const FullEngineCoopClientMapMessageDrawn& drawn = Question.drawn();
	Drawn.question = drawn.shown;
	if (!drawn.shown) return;
	Drawn.questionX = drawn.x;
	Drawn.questionY = drawn.y;
	Drawn.questionWidth = drawn.width;
	Drawn.questionHeight = drawn.height;
	std::copy_n(drawn.buttonX.begin(), Drawn.buttonX.size(), Drawn.buttonX.begin());
	std::copy_n(drawn.buttonY.begin(), Drawn.buttonY.size(), Drawn.buttonY.begin());
	Drawn.buttonWidth = drawn.buttonWidth;
	Drawn.buttonHeight = drawn.buttonHeight;
	Drawn.pressed = drawn.pressed;
	++Drawn.frames;
}

std::int32_t FullEngineCoopClientMapContractQuestionButtonAt(std::int32_t x, std::int32_t y) noexcept
{
	return Question.buttonAt(x, y);
}

const FullEngineCoopClientMapContractDrawn& GetFullEngineCoopClientMapContractDrawn() noexcept
{
	return Drawn;
}
