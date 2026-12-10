#include "FullEngineCoopClientMapAssignPanel.h"

#include "FullEngineCoopClientMapBoxes.h"

static_assert(FullEngineCoopClientMapAssignMostLines <= FullEngineCoopClientMapPopup::MostLines,
	"a squad box listing every squad fits a popup box");

namespace
{
using Box = FullEngineCoopClientMapAssign::Box;

FullEngineCoopClientMapAssignDrawn Drawn;
// The three columns of boxes and the OK box.
std::array<FullEngineCoopClientMapPopup, FullEngineCoopClientMapAssignColumns> Boxes;
FullEngineCoopClientMapMessage Message;

void Forget(std::size_t column) noexcept
{
	Boxes[column].render(nullptr);
	Drawn.boxes[column] = {};
}
}

bool FullEngineCoopClientMapAssignReady() noexcept
{
	return FullEngineCoopClientMapBoxesReady();
}

void RenderFullEngineCoopClientMapAssign(const FullEngineCoopClientMapAssignView* view) noexcept
{
	for (std::size_t column = 0; column < Boxes.size(); ++column)
	{
		const FullEngineCoopClientMapAssignBoxView* box = view != nullptr ? &view->boxes[column] : nullptr;
		// A column needs the one before it to hang from.
		if (box == nullptr || box->kind == Box::None || box->lineCount == 0 ||
			(column > 0 && Drawn.boxes[column - 1].kind == Box::None))
		{
			Forget(column);
			continue;
		}
		// DetermineBoxPositions: the first box at the anchor; the second right
		// of it, level with its parent line (a line is the font's height and
		// the box's 2-pixel line space); the third right of the second.
		std::int32_t x = view->x, y = view->y;
		if (column > 0)
		{
			const FullEngineCoopClientMapAssignDrawnBox& before = Drawn.boxes[column - 1];
			x = before.x + before.width;
			y = before.y + (column == 1 ? before.lineHeight * view->parentLine : 0);
		}
		FullEngineCoopClientMapPopupView popup;
		popup.lines = box->lines.data();
		popup.lineCount = box->lineCount;
		popup.centred = box->kind != FullEngineCoopClientMapAssign::Box::Squad;
		popup.shaded = box->shaded;
		popup.secondary = box->secondary;
		popup.highlight = box->highlight;
		popup.x = x;
		popup.y = y;
		Boxes[column].render(&popup);
		const FullEngineCoopClientMapPopupDrawn& drawn = Boxes[column].drawn();
		if (!drawn.shown)
		{
			Forget(column);
			continue;
		}
		FullEngineCoopClientMapAssignDrawnBox& out = Drawn.boxes[column];
		out.kind = box->kind;
		out.x = drawn.x;
		out.y = drawn.y;
		out.width = drawn.width;
		out.height = drawn.height;
		out.lineTop = drawn.lineTop;
		out.lineHeight = drawn.lineHeight;
		out.lineCount = box->lineCount;
		out.shaded = box->shaded;
		out.secondary = box->secondary;
		out.highlight = box->highlight;
		for (std::size_t line = 0; line < out.lines.size(); ++line)
		{
			out.lines[line].fill(L'\0');
			const wchar_t* text = line < box->lineCount ? Boxes[column].text(line) : L"";
			for (std::size_t at = 0; at + 1 < out.lines[line].size() && text[at] != L'\0'; ++at) out.lines[line][at] = text[at];
		}
	}
	if (view != nullptr) ++Drawn.frames;
}

FullEngineCoopClientMapAssignHit FullEngineCoopClientMapAssignAt(std::int32_t x, std::int32_t y) noexcept
{
	// The later boxes lie over the earlier ones.
	FullEngineCoopClientMapAssignHit hit;
	for (std::size_t column = Boxes.size(); column-- > 0;)
	{
		if (Drawn.boxes[column].kind == Box::None) continue;
		const std::int32_t line = Boxes[column].lineAt(x, y);
		if (line < 0) continue;
		hit.box = Drawn.boxes[column].kind;
		hit.line = line;
		return hit;
	}
	return hit;
}

void RenderFullEngineCoopClientMapAssignMessage(const FullEngineCoopClientMapAssignMessageView* view) noexcept
{
	if (view == nullptr || view->text == nullptr)
	{
		Message.render(nullptr);
		Drawn.message = false;
		Drawn.text.fill(L'\0');
		Drawn.labels = {};
		return;
	}
	// DoScreenIndependantMessageBox with MSG_BOX_FLAG_OK, on the map:
	// DoMapMessageBox; the fee's question with MSG_BOX_FLAG_YESNO.
	FullEngineCoopClientMapMessageView message;
	message.text = view->text;
	message.buttons = {view->ok, view->no};
	message.buttonCount = view->no != nullptr ? 2 : 1;
	message.pressed = view->pressed;
	message.wholeScreen = view->wholeScreen;
	Message.render(&message);
	const FullEngineCoopClientMapMessageDrawn& drawn = Message.drawn();
	Drawn.message = drawn.shown;
	if (!drawn.shown) return;
	Drawn.messageX = drawn.x;
	Drawn.messageY = drawn.y;
	Drawn.messageWidth = drawn.width;
	Drawn.messageHeight = drawn.height;
	Drawn.buttonCount = drawn.buttonCount;
	Drawn.buttonX = drawn.buttonX;
	Drawn.buttonY = drawn.buttonY;
	Drawn.buttonWidth = drawn.buttonWidth;
	Drawn.buttonHeight = drawn.buttonHeight;
	Drawn.pressed = drawn.pressed;
	Drawn.text.fill(L'\0');
	for (std::size_t at = 0; at + 1 < Drawn.text.size() && view->text[at] != L'\0'; ++at) Drawn.text[at] = view->text[at];
	Drawn.labels = {};
	for (std::size_t button = 0; button < Drawn.labels.size() && button < drawn.buttonCount; ++button)
	{
		const wchar_t* label = button == 0 ? view->ok : view->no;
		for (std::size_t at = 0; label != nullptr && at + 1 < Drawn.labels[button].size() && label[at] != L'\0'; ++at)
			Drawn.labels[button][at] = label[at];
	}
	++Drawn.frames;
}

std::int32_t FullEngineCoopClientMapAssignMessageButtonAt(std::int32_t x, std::int32_t y) noexcept
{
	return Message.buttonAt(x, y);
}

const FullEngineCoopClientMapAssignDrawn& GetFullEngineCoopClientMapAssignDrawn() noexcept
{
	return Drawn;
}
