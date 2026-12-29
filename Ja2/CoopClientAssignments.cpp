#include "CoopClientAssignments.h"
#include "Campaign Types.h"
#include "CoopClientAskBox.h"
#include "CoopClientAssignMenu.h"
#include "CoopClientBook.h"
#include "CoopClientMapGroup.h"
#include "FullEngineCoopClientRuntime.h"
#include "FullEngineCoopClientScreen.h"
#include "FullEngineCoopClientStrategicMap.h"
#include "english.h"
#include "input.h"
#include "renderworld.h"

#include <algorithm>
#include <chrono>
#include <vector>

using namespace CoopSession;
using Assign = FullEngineCoopClientMapAssign;

namespace
{
constexpr CoopBookChapter Chapter = CoopBookChapter::Assignments;
// How long stock's fast help waits (mousesystem.cpp gsFastHelpDelay).
constexpr std::chrono::milliseconds TipDelay(600);

std::vector<CoopAssignMenu> Menus;
std::vector<CoopAssignQuestion> Questions;
std::uint64_t ReadChanges = 0;
CoopClientAssignMenu Chain;
// Whose menu is open.
TacticalEntityId OpenFor{};

// The order on its way, whether the menu it came from is still open, and whether that
// menu goes now that the order is carried out.
CoopAssignOrder Sent;
bool MenuWaits = false;
bool MenuDone = false;

// What this client's own order made stock ask or say.
struct Ask
{
	enum class About : std::uint8_t { Nothing, Words, Debt, Cost, Surgery, SurgeryBloodBag };
	About about = About::Nothing;
	std::wstring text;
	// The four buttons' own words, on the box with a blood bag.
	std::vector<std::wstring> labels;
	std::uint32_t sum = 0;
	CoopAssignOrder order;
};
Ask Own;
CoopClientAskBox Box;
bool BoxWholeScreen = false;
std::int32_t Pressed = -1;
// The server's question on screen, its drop-down, and the one just answered.
std::uint32_t Shown = 0, Answered = 0;
std::size_t Chosen = 0;
bool Dropped = false;

struct Tip
{
	const wchar_t* text = nullptr;
	std::int32_t line = -1;
	std::chrono::steady_clock::time_point since{};
};
Tip Help;

void Read()
{
	const std::uint64_t changes = CoopClientBookChanges(Chapter);
	if (changes == ReadChanges) return;
	ReadChanges = changes;
	std::vector<CoopAssignMenu> menus;
	std::vector<CoopAssignQuestion> questions;
	if (const CoopBookPage* const page = CoopClientBookPage(Chapter, CoopAssignQuestionPage))
		(void)ReadCoopAssignQuestions(page->bytes, questions);
	for (unsigned number = CoopAssignFirstMenuPage; number <= 0xFFu; ++number)
	{
		const CoopBookPage* const page = CoopClientBookPage(Chapter, static_cast<std::uint8_t>(number));
		if (!page) continue;
		CoopAssignMenu menu;
		if (ReadCoopAssignMenu(page->bytes, menu)) menus.push_back(std::move(menu));
	}
	Menus = std::move(menus);
	Questions = std::move(questions);
	// Settled: a restarted server counts its questions from the start again.
	if (std::none_of(Questions.begin(), Questions.end(), [](const CoopAssignQuestion& question) { return question.number == Answered; }))
		Answered = 0;
}

const CoopAssignMenu* MenuOf(const TacticalEntityId& merc) noexcept
{
	for (const CoopAssignMenu& menu : Menus)
		if (menu.merc == merc) return &menu;
	return nullptr;
}

// The menu of the open box's merc, when the server's first box is the one on screen.
const CoopAssignMenu* Current(const Assign& assign) noexcept
{
	const CoopAssignMenu* const menu = MenuOf(assign.merc());
	return menu && ((assign.first() == Assign::Box::Main && menu->boxes.front().kind == CoopAssignBox::Main) ||
		(assign.first() == Assign::Box::Epc && menu->boxes.front().kind == CoopAssignBox::Epc)) ? menu : nullptr;
}

Assign::Box Drawn(CoopAssignBox kind) noexcept
{
	switch (kind)
	{
		case CoopAssignBox::Training: return Assign::Box::Training;
		case CoopAssignBox::Attribute: return Assign::Box::Attribute;
		case CoopAssignBox::Repair: return Assign::Box::RepairItems;
		case CoopAssignBox::Snitch: return Assign::Box::Snitch;
		case CoopAssignBox::SnitchToggle: return Assign::Box::SnitchToggle;
		case CoopAssignBox::SnitchSector: return Assign::Box::SnitchSector;
		case CoopAssignBox::Spy: return Assign::Box::Spy;
		case CoopAssignBox::MoveItems: return Assign::Box::MoveItems;
		case CoopAssignBox::Facility: return Assign::Box::Facility;
		case CoopAssignBox::FacilityWork: return Assign::Box::FacilityWork;
		case CoopAssignBox::Prisoners: return Assign::Box::Prisoners;
		case CoopAssignBox::Disease: return Assign::Box::Disease;
		case CoopAssignBox::Vehicle: return Assign::Box::Vehicle;
		default: return Assign::Box::None;
	}
}

// The open box of the chain that was drawn as `box`, or MostOpen.
std::size_t ColumnOf(const CoopAssignMenu& menu, Assign::Box box) noexcept
{
	for (std::size_t column = 0; column < Chain.open(); ++column)
	{
		const CoopAssignBoxPage* const page = Chain.box(menu, column);
		if (page && box != Assign::Box::None && Drawn(page->kind) == box) return column;
	}
	return CoopClientAssignMenu::MostOpen;
}

bool Send(const CoopAssignOrder& order)
{
	// With several mercs selected it is one order for all of them.
	const CoopClientMapGroupSent group = SendCoopClientMapGroupWork(order);
	if (group == CoopClientMapGroupSent::NotNow) return false;
	CoopBookWriter bytes;
	WriteCoopAssignOrder(bytes, order);
	if (group == CoopClientMapGroupSent::Alone && !SendCoopClientBookOrder(CoopAssignWorkOrder, bytes)) return false;
	Sent = order;
	MenuWaits = OpenFor == order.merc;
	return true;
}

void Open(Ask::About about, std::wstring text)
{
	Own = {};
	Own.about = about;
	Own.order = Sent;
	Own.text = std::move(text);
	Pressed = -1;
}

// Another merc's menu starts with no box beside it.
void Keep(const Assign& assign) noexcept
{
	const TacticalEntityId merc = assign.open() ? assign.merc() : TacticalEntityId{};
	if (merc == OpenFor) return;
	OpenFor = merc;
	Chain.close();
	MenuWaits = MenuDone = false;
}

const CoopAssignQuestion* Standing() noexcept
{
	for (const CoopAssignQuestion& question : Questions)
		if (question.number != Answered) return &question;
	return nullptr;
}

// How many buttons the box on screen has: OK, YES and NO, or stock's row of four.
std::size_t Buttons() noexcept
{
	if (Own.about == Ask::About::Nothing) return Standing() && Standing()->choices.empty() ? 2 : 1;
	return Own.about == Ask::About::Words ? 1 : Own.about == Ask::About::SurgeryBloodBag ? 4 : 2;
}

// A button of the box, counted from 0; -1 is stock's Escape key.
void Answer(std::int32_t button)
{
	if (Own.about != Ask::About::Nothing)
	{
		CoopAssignOrder order = Own.order;
		bool yes = button == 0;
		switch (Own.about)
		{
			case Ask::About::Debt:
				order.work = CoopAssignWork::PayFacilityDebt;
				order.a = order.b = order.c = 0;
				order.agreed = Own.sum + 1;
				break;
			case Ask::About::Cost: order.agreed = Own.sum + 1; break;
			case Ask::About::Surgery:
			case Ask::About::SurgeryBloodBag:
			{
				const bool patient = order.work == CoopAssignWork::Patient;
				order.work = CoopAssignWork::Operate;
				order.a = patient ? 1 : 0;
				order.b = Own.about == Ask::About::SurgeryBloodBag && button == 0 ? 1 : 0;
				order.c = 0;
				order.agreed = 0;
				yes = button == 0 || (Own.about == Ask::About::SurgeryBloodBag && button == 1);
				break;
			}
			default: yes = false; break;
		}
		// The box stays when the YES cannot go out now: the next click tries again.
		if (!yes || Send(order)) Own = {};
		return;
	}
	const CoopAssignQuestion* const question = Standing();
	if (!question) return;
	CoopAssignReply reply;
	reply.question = question->number;
	reply.choice = static_cast<std::uint8_t>(question->choices.empty() ? (button == 0 ? 1 : 0) : Chosen);
	CoopBookWriter bytes;
	WriteCoopAssignReply(bytes, reply);
	if (SendCoopClientBookOrder(CoopAssignReplyOrder, bytes)) Answered = question->number;
}
}

void CloseCoopClientAssignments() noexcept
{
	Chain.close();
	MenuWaits = MenuDone = false;
	Help = {};
}

void FollowCoopClientAssignments(FullEngineCoopClientMapAssign& assign) noexcept
{
	try { Read(); } catch (...) { Menus.clear(); Questions.clear(); }
	Keep(assign);
	if (MenuDone)
	{
		assign.close();
		CloseCoopClientAssignments();
		return;
	}
	const CoopAssignMenu* const menu = assign.open() && assign.second() == Assign::Box::None ? Current(assign) : nullptr;
	if (menu) Chain.follow(*menu);
	else Chain.close();
}

void ShowCoopClientAssignments(const FullEngineCoopClientMapAssign& assign, const FullEngineCoopClientMapAssignHit& mouse,
	FullEngineCoopClientMapAssignView& view) noexcept
{
	Tip help;
	const CoopAssignMenu* const menu = Current(assign);
	if (menu)
	{
		FullEngineCoopClientMapAssignBoxView& first = view.boxes[0];
		for (const CoopAssignLine& line : menu->boxes.front().lines)
		{
			if (line.place >= first.lineCount) continue;
			const std::uint64_t bit = std::uint64_t{1} << line.place;
			first.shaded &= ~bit;
			first.secondary &= ~bit;
			if (line.shade == CoopAssignShade::Gray) first.shaded |= bit;
			else if (line.shade == CoopAssignShade::Yellow) first.secondary |= bit;
			if (assign.second() == Assign::Box::None && mouse.box == assign.first() && mouse.line == line.place &&
				line.shade != CoopAssignShade::Gray) first.highlight = line.place;
		}
		const std::size_t under = ColumnOf(*menu, mouse.box);
		if (Chain.open())
		{
			first.highlight = Chain.parentLine(*menu);
			view.parentLine = first.highlight < 0 ? 0 : first.highlight;
		}
		for (std::size_t column = 0; column < Chain.open() && column + 1 < view.boxes.size(); ++column)
		{
			const CoopAssignBoxPage* const page = Chain.box(*menu, column);
			if (!page) break;
			FullEngineCoopClientMapAssignBoxView& out = view.boxes[column + 1];
			out = {};
			out.kind = Drawn(page->kind);
			for (const CoopAssignLine& line : page->lines)
			{
				if (out.lineCount >= out.lines.size()) break;
				if (line.shade == CoopAssignShade::Gray) out.shaded |= std::uint64_t{1} << out.lineCount;
				else if (line.shade == CoopAssignShade::Yellow) out.secondary |= std::uint64_t{1} << out.lineCount;
				out.lines[out.lineCount++] = line.text.c_str();
			}
			out.highlight = Chain.highlight(*menu, column, under, mouse.line);
			if (column != under || page->kind != CoopAssignBox::FacilityWork || mouse.line < 0 ||
				static_cast<std::size_t>(mouse.line) >= page->lines.size()) continue;
			const CoopAssignLine& line = page->lines[static_cast<std::size_t>(mouse.line)];
			if (line.work == CoopAssignWork::Facility && line.a < NUM_FACILITY_TYPES && line.b < NUM_FACILITY_ASSIGNMENTS)
			{
				help.text = gFacilityTypes[line.a].AssignmentData[line.b].szTooltipText;
				help.line = mouse.line;
			}
		}
	}
	if (help.text != Help.text || help.line != Help.line)
	{
		help.since = std::chrono::steady_clock::now();
		Help = help;
	}
}

void ShowCoopClientAssignmentTip(const FullEngineCoopClientMapAssignHit& mouse) noexcept
{
	if (!Help.text || Own.about != Ask::About::Nothing || std::chrono::steady_clock::now() - Help.since < TipDelay) return;
	for (const FullEngineCoopClientMapAssignDrawnBox& box : GetFullEngineCoopClientMapAssignDrawn().boxes)
		if (box.kind == Assign::Box::FacilityWork && mouse.box == box.kind)
			DrawCoopClientTip(Help.text, box.x, box.lineTop + Help.line * box.lineHeight);
}

bool ClickCoopClientAssignments(const FullEngineCoopClientMapAssign& assign, const FullEngineCoopClientMapAssignHit& hit, bool right,
	FullEngineCoopClientMapAssign::Choice& choice) noexcept
{
	choice = {};
	Keep(assign);
	const CoopAssignMenu* const menu = assign.second() == Assign::Box::None ? Current(assign) : nullptr;
	if (!menu || hit.box == Assign::Box::None || hit.line < 0)
	{
		// Off the boxes stock closes them all.
		Chain.close();
		return false;
	}
	const bool first = hit.box == assign.first();
	const std::size_t column = first ? 0 : ColumnOf(*menu, hit.box);
	if (!first && column >= CoopClientAssignMenu::MostOpen) return false;
	if (first && right)
	{
		// Stock's right button on the main box closes the boxes beside it.
		Chain.close();
		return true;
	}
	if (first && !Chain.open() && !CoopClientAssignMenu::first(*menu, hit.line)) return false;
	// An order is on its way: its answer may change the very lines under the mouse.
	if (CoopClientBookOrderPending()) return true;
	const CoopAssignLine* const line = first ? Chain.clickFirst(*menu, hit.line) : Chain.click(*menu, column, hit.line, right);
	if (!line) return true;
	// These two went out as campaign actions before this chapter came, and still do.
	if (line->work == CoopAssignWork::TrainSelf || line->work == CoopAssignWork::RepairItems)
	{
		choice.kind = line->work == CoopAssignWork::TrainSelf ? Assign::Kind::TrainSelf : Assign::Kind::Repair;
		choice.stat = line->work == CoopAssignWork::TrainSelf ? static_cast<std::uint8_t>(line->a + 1) : std::uint8_t{0};
		choice.merc = assign.merc();
		return true;
	}
	CoopAssignOrder order;
	order.merc = menu->merc;
	order.x = menu->x; order.y = menu->y; order.z = menu->z;
	order.work = line->work;
	order.a = line->a; order.b = line->b; order.c = line->c;
	try { (void)Send(order); } catch (...) {}
	return true;
}

bool TakeCoopClientAssignmentAnswer(const CoopBookAnswer& answer)
{
	if (answer.kind == CoopAssignReplyOrder)
	{
		// The other player was first: the question goes with the next page.
		if (answer.outcome == CoopBookOutcome::Applied || answer.outcome == CoopBookOutcome::Stale) return true;
		if (answer.outcome == CoopBookOutcome::Refused && !answer.text.empty())
		{
			Open(Ask::About::Words, answer.text);
			return true;
		}
		if (answer.outcome != CoopBookOutcome::Refused) Answered = 0;
		return false;
	}
	if (answer.kind != CoopAssignWorkOrder) return false;
	const CoopAssignAsk ask = CoopAssignAskOf(answer.detail);
	if (answer.outcome == CoopBookOutcome::Applied)
	{
		if (ask == CoopAssignAsk::Surgery || ask == CoopAssignAsk::SurgeryBloodBag)
		{
			std::vector<std::wstring> words = SplitCoopAssignWords(answer.text);
			Open(ask == CoopAssignAsk::Surgery ? Ask::About::Surgery : Ask::About::SurgeryBloodBag, words.front());
			if (ask == CoopAssignAsk::SurgeryBloodBag)
			{
				words.erase(words.begin());
				words.resize(4);
				Own.labels = std::move(words);
			}
		}
		else if (!answer.text.empty()) Open(Ask::About::Words, answer.text);
		if (!MenuWaits) return true;
		const CoopAssignMenu* const menu = MenuOf(Sent.merc);
		if (ask == CoopAssignAsk::Prisoners && menu) Chain.showPrisoners(*menu);
		// Paying the debt leaves stock's menu open for the next try.
		else if (Sent.work != CoopAssignWork::PayFacilityDebt) MenuDone = true;
		return true;
	}
	if (answer.outcome != CoopBookOutcome::Refused || answer.text.empty()) return false;
	FullEngineCoopClientPresentationView sector;
	if (Sent.work == CoopAssignWork::BoardVehicle &&
		(FullEngineCoopClientMapViewOpen() || !GetFullEngineCoopClientRuntime().presentationView(sector)))
	{
		// Stock says why nobody gets in on the map, and its menu is gone by then. In a
		// sector no map shows the note: a box says it, as for the other work.
		BeginFullEngineCoopClientMapNote(answer.text.c_str(), FullEngineCoopClientMessageClock());
		MenuDone = MenuDone || MenuWaits;
		return true;
	}
	if (ask == CoopAssignAsk::FacilityDebt || ask == CoopAssignAsk::FacilityCost)
	{
		Open(ask == CoopAssignAsk::FacilityDebt ? Ask::About::Debt : Ask::About::Cost, answer.text);
		Own.sum = CoopAssignAskSum(answer.detail);
	}
	else Open(Ask::About::Words, answer.text);
	return true;
}

bool CoopClientAssignmentAsks() noexcept
{
	try { Read(); } catch (...) { Menus.clear(); Questions.clear(); }
	return (Own.about != Ask::About::Nothing || Standing() != nullptr) && CoopClientAskBox::ready();
}

void RenderCoopClientAssignmentAsk(bool wholeScreen, const wchar_t* ok, const wchar_t* yes, const wchar_t* no) noexcept
{
	try
	{
		if (CoopClientAssignmentAsks())
		{
			CoopClientAskView view;
			if (Own.about != Ask::About::Nothing)
			{
				view.text = Own.text.c_str();
				view.buttons = Own.labels;
			}
			else
			{
				const CoopAssignQuestion& question = *Standing();
				if (Shown != question.number)
				{
					Shown = question.number;
					Chosen = 0;
					Dropped = false;
					Pressed = -1;
				}
				view.text = question.text.c_str();
				view.choices = question.choices;
				view.choice = Chosen;
				view.dropped = Dropped;
			}
			if (Buttons() == 1) view.buttons = {ok};
			else if (Buttons() == 2) view.buttons = {yes, no};
			view.pressed = Pressed;
			view.wholeScreen = wholeScreen;
			Box.render(&view);
			if (Box.drawn().shown) BoxWholeScreen = wholeScreen;
			return;
		}
		if (!Box.drawn().shown) return;
		Box.render(nullptr);
		// The tactical world it stood over is drawn again.
		if (BoxWholeScreen) SetRenderFlags(RENDER_FLAG_FULL);
	}
	catch (...) {}
}

const CoopClientAskDrawn& GetCoopClientAssignmentAskDrawn() noexcept { return Box.drawn(); }

void AnswerCoopClientAssignmentAsk(const InputAtom& event) noexcept
{
	if (!CoopClientAssignmentAsks()) return;
	try
	{
		const std::size_t buttons = Buttons();
		const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
		if (event.usEvent == KEY_DOWN)
		{
			// Stock's keys: MessageBoxScreen.cpp. On the box with four buttons only Escape counts.
			const auto key = event.usParam;
			if (buttons == 1 && (key == ENTER || key == ESC || key == 'o' || key == 'n')) Answer(0);
			else if (buttons == 2 && (key == ENTER || key == 'y')) Answer(0);
			else if (buttons == 2 && (key == ESC || key == 'n')) Answer(1);
			else if (buttons == 4 && key == ESC) Answer(-1);
			return;
		}
		if (Dropped && Box.rowAt(x, y) >= 0) Chosen = static_cast<std::size_t>(Box.rowAt(x, y));
		if (event.usEvent == LEFT_BUTTON_DOWN) Pressed = Dropped ? -1 : Box.buttonAt(x, y);
		else if (event.usEvent == LEFT_BUTTON_UP)
		{
			const std::int32_t pressed = Pressed;
			Pressed = -1;
			// An open list closes on a click anywhere; the entry under the mouse is chosen.
			if (Dropped) Dropped = false;
			else if (Box.headAt(x, y)) Dropped = true;
			else if (pressed >= 0 && pressed == Box.buttonAt(x, y)) Answer(pressed);
		}
	}
	catch (...) {}
}
