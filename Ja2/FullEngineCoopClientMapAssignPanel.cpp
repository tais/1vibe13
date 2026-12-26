#include "FullEngineCoopClientMapAssignPanel.h"

#include "FullEngineCoopClientMapBoxes.h"

#include <algorithm>

static_assert(FullEngineCoopClientMapAssignMostLines <= FullEngineCoopClientMapPopup::MostLines,
	"a squad box listing every squad fits a popup box");

namespace
{
using Box = FullEngineCoopClientMapAssign::Box;

FullEngineCoopClientMapAssignDrawn Drawn;
// The columns of boxes and the OK box.
std::array<FullEngineCoopClientMapPopup, FullEngineCoopClientMapAssignColumns> Boxes;
FullEngineCoopClientMapMessage Message;
// The campaign's shared decisions (11.25), over the map or the tactical view
// and apart from the boxes the map's own menus and questions draw.
FullEngineCoopClientMapAssignDrawn CampaignDrawn;
FullEngineCoopClientMapMessage CampaignMessage;

void Forget(std::size_t column) noexcept
{
	Boxes[column].render(nullptr);
	Drawn.boxes[column] = {};
}

void RenderMessage(FullEngineCoopClientMapMessage& box, FullEngineCoopClientMapAssignDrawn& record,
	const FullEngineCoopClientMapAssignMessageView* view) noexcept
{
	if (view == nullptr || view->text == nullptr)
	{
		box.render(nullptr);
		record.message = false;
		record.text.fill(L'\0');
		record.labels = {};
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
	box.render(&message);
	const FullEngineCoopClientMapMessageDrawn& drawn = box.drawn();
	record.message = drawn.shown;
	if (!drawn.shown) return;
	record.messageX = drawn.x;
	record.messageY = drawn.y;
	record.messageWidth = drawn.width;
	record.messageHeight = drawn.height;
	record.buttonCount = drawn.buttonCount;
	std::copy_n(drawn.buttonX.begin(), record.buttonX.size(), record.buttonX.begin());
	std::copy_n(drawn.buttonY.begin(), record.buttonY.size(), record.buttonY.begin());
	record.buttonWidth = drawn.buttonWidth;
	record.buttonHeight = drawn.buttonHeight;
	record.pressed = drawn.pressed;
	record.text.fill(L'\0');
	for (std::size_t at = 0; at + 1 < record.text.size() && view->text[at] != L'\0'; ++at) record.text[at] = view->text[at];
	record.labels = {};
	for (std::size_t button = 0; button < record.labels.size() && button < drawn.buttonCount; ++button)
	{
		const wchar_t* label = button == 0 ? view->ok : view->no;
		for (std::size_t at = 0; label != nullptr && at + 1 < record.labels[button].size() && label[at] != L'\0'; ++at)
			record.labels[button][at] = label[at];
	}
	++record.frames;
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
			// The box of prisoners hangs as far down as the Facility line does in the main box.
			y = before.y + (column == 1 ? before.lineHeight * view->parentLine :
				column == 3 ? before.lineHeight * FullEngineCoopClientMapAssign::Facility : 0);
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
	RenderMessage(Message, Drawn, view);
}

std::int32_t FullEngineCoopClientMapAssignMessageButtonAt(std::int32_t x, std::int32_t y) noexcept
{
	return Message.buttonAt(x, y);
}

void RenderFullEngineCoopClientCampaignMessage(const FullEngineCoopClientMapAssignMessageView* view) noexcept
{
	RenderMessage(CampaignMessage, CampaignDrawn, view);
}

std::int32_t FullEngineCoopClientCampaignMessageButtonAt(std::int32_t x, std::int32_t y) noexcept
{
	return CampaignMessage.buttonAt(x, y);
}

const FullEngineCoopClientMapAssignDrawn& GetFullEngineCoopClientCampaignMessageDrawn() noexcept
{
	return CampaignDrawn;
}

const FullEngineCoopClientMapAssignDrawn& GetFullEngineCoopClientMapAssignDrawn() noexcept
{
	return Drawn;
}
