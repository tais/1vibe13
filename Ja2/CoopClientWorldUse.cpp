#include "CoopClientWorldUse.h"

#include "CoopClientAskBox.h"
#include "CoopClientBook.h"
#include "CoopClientWorldUsePolicy.h"
#include "FullEngineCoopClientHoverPolicy.h"
#include "FullEngineCoopClientMessageLogPolicy.h"
#include "FullEngineCoopClientPresentationInput.h"
#include "FullEngineCoopClientPresentationRuntime.h"
#include "FullEngineCoopClientRuntime.h"

#include "Font Control.h"
#include "GameSettings.h"
#include "Handle Items.h"
#include "Isometric Utils.h"
#include "Render Fun.h"
#include "english.h"
#include "input.h"
#include "mousesystem.h"
#include "message.h"
#include "renderworld.h"
#include "structure.h"
#include "tiledef.h"
#include "worlddef.h"
#include "worldman.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

using namespace CoopSession;

namespace
{
CoopClientUseWords words;
CoopClientUseHands hands;

std::uint64_t world = 0;
std::uint64_t changes = 0;
CoopUsePlaces places;
CoopUseQuestions questions;
std::vector<CoopXRayPerson> rays;

void Tell(const wchar_t* text) noexcept
{
	if (hands.tell && text && *text) hands.tell(text);
}
// A line of stock's own about something the player asked for, on this screen only.
void Line(const std::wstring& text, UINT8 colour)
{
	if (!text.empty()) (void)GetFullEngineCoopClientRuntime().addLocalMessage(FullEngineCoopClientLocalLine(text.c_str(), colour, MSG_INTERFACE));
}

std::wstring Fill(const wchar_t* format, const std::wstring& name, unsigned first = 0, unsigned second = 0)
{
	return CoopClientFillWords(format, name, first, second);
}

std::wstring NameOf(const TacticalEntityId& person)
{
	FullEngineCoopClientPresentationView shown;
	if (!GetFullEngineCoopClientRuntime().presentationView(shown) || !shown.snapshot) return {};
	const TacticalActorSnapshot* const actor = shown.snapshot->find(person);
	std::wstring name;
	if (actor)
		for (const std::uint16_t unit : actor->presentation.displayNameUtf16)
		{
			if (!unit) break;
			name.push_back(static_cast<wchar_t>(unit));
		}
	return name;
}

TacticalEntityId Hovered() noexcept
{
	FullEngineCoopClientHoverLabel hover;
	return ResolveFullEngineCoopClientPresentationHover(hover) ? hover.actor : TacticalEntityId{};
}

// ---- the orders ----

// What an order is about: the answer names nobody.
struct About
{
	CoopUsePerson aid;
	TacticalEntityId meant;
	std::int32_t tile = -1;
};
// The order on its way, whose answer comes next.
About about;

// One order goes at a time: the next one waits for the line, but not for long.
struct
{
	bool set = false;
	std::uint16_t kind = 0;
	CoopBookWriter order;
	About about;
	std::uint64_t since = 0;
} waiting;
constexpr std::uint64_t OrderWaits = 3000;
constexpr const wchar_t* NotNow = L"That is not possible right now.";

// Questions this player has answered; the page still shows them for a moment.
std::uint32_t answeredSteal = 0, answeredParley = 0;
// The merc who is to win somebody over as soon as the talk is closed.
CoopParleyQuestion winning;

// The answer to a question never got there: it is asked again while it stands.
void AskAgain(std::uint16_t kind) noexcept
{
	if (kind == CoopWorldUseOrder::TakeStolen) answeredSteal = 0;
	if (kind != CoopWorldUseOrder::Parley) return;
	answeredParley = 0;
	winning = {};
}

void Order(std::uint16_t kind, const CoopBookWriter& order, const About& what)
{
	// The one that waits keeps its place: neither of them is lost without a word.
	if (waiting.set)
	{
		AskAgain(kind);
		return Tell(NotNow);
	}
	if (SendCoopClientBookOrder(kind, order))
	{
		about = what;
		return;
	}
	waiting.set = true;
	waiting.kind = kind;
	waiting.order = order;
	waiting.about = what;
	waiting.since = FullEngineCoopClientMessageClock();
}
void ServeOrder()
{
	if (!waiting.set) return;
	// Behind an open page or in the paused game nothing is served: an order that got too old
	// there does not go out all at once when the player comes back.
	const bool late = FullEngineCoopClientMessageClock() - waiting.since > OrderWaits;
	const bool sent = !late && SendCoopClientBookOrder(waiting.kind, waiting.order);
	if (!sent && !late) return;
	waiting.set = false;
	if (sent)
	{
		about = waiting.about;
		return;
	}
	AskAgain(waiting.kind);
	Tell(NotNow);
}

// True: the order goes, or the player has heard why not.
template <class Write, class Value>
bool SendTo(std::uint16_t kind, Write write, const Value& value, const About& what)
{
	CoopBookWriter order;
	write(order, value);
	Order(kind, order, what);
	return true;
}
bool SendAid(const CoopUsePerson& aid)
{
	About what;
	what.aid = aid;
	what.meant = aid.person;
	return SendTo(CoopWorldUseOrder::Aid, WriteCoopUsePerson, aid, what);
}
About Of(const TacticalEntityId& meant) noexcept
{
	About what;
	what.meant = meant;
	return what;
}

bool SendTile(const CoopClientUseView& view, std::uint16_t kind, std::int32_t tile, std::uint8_t level, bool held)
{
	if (!view.mayAct || !view.selected.valid() || tile < 0) return false;
	return SendTo(kind, WriteCoopUseTile, CoopUseTile{view.selected, tile, level, held}, Of(view.selected));
}

bool SendPerson(const CoopClientUseView& view, std::uint16_t kind, const TacticalEntityId& person, std::uint8_t choice)
{
	if (!view.mayAct || !view.selected.valid() || !person.valid() || person == view.selected) return false;
	const CoopUsePerson order{view.selected, person, choice};
	return kind == CoopWorldUseOrder::Aid ? SendAid(order) : SendTo(kind, WriteCoopUsePerson, order, Of(person));
}

// ---- the boxes ----

enum class Kind : std::uint8_t { None, Functions, Surrender, Ring, Surgery, SurgeryWithBlood };
struct
{
	Kind kind = Kind::None;
	std::wstring text;
	std::vector<std::wstring> buttons;
	std::int32_t pressed = -1;
	TacticalEntityId merc;     // whose box
	CoopUsePerson aid;         // the surgeries'
	CoopParleyQuestion parley; // the talk's
} box;
CoopClientAskBox drawing;

void Close() noexcept
{
	box.kind = Kind::None;
	box.pressed = -1;
	drawing.render(nullptr);
}

std::wstring Words(const wchar_t* text) { return text ? text : L""; }

void Open(Kind kind, const TacticalEntityId& merc, std::wstring text, std::vector<std::wstring> buttons)
{
	Close();
	if (!CoopClientAskBox::ready()) return Tell(L"Stock's message box is missing here, so nothing can be asked.");
	box.kind = kind;
	box.merc = merc;
	box.text = std::move(text);
	box.buttons = std::move(buttons);
}

void OpenFunctions(const CoopClientUseView& view)
{
	const std::wstring unused = Words(words.unused);
	const bool militia = gGameExternalOptions.fMilitiaUseSectorInventory != FALSE, disguised = places.disguised(view.selected);
	Open(Kind::Functions, view.selected, Words(words.functions), {Words(words.canteens),
		Words(disguised ? words.takeOffDisguise : words.takeOffClothes), unused, Words(words.improveGear),
		militia ? Words(words.militiaDrop) : unused, militia ? Words(words.militiaPickUp) : unused,
		disguised ? Words(words.testDisguise) : unused, unused});
}

void OpenParley(const CoopParleyQuestion& parley)
{
	if (parley.about == CoopParley::AbandonFight)
		Open(Kind::Ring, parley.merc, Words(words.abandonFight), {Words(words.yes), Words(words.no)});
	else
		Open(Kind::Surrender, parley.merc, Words(words.surrender),
			{Words(parley.buttons & CoopParleyDemand ? words.demand : words.talk),
			Words(parley.buttons & CoopParleyGiveUp ? words.giveUp : words.talk),
			Words(parley.buttons & CoopParleyDistract ? words.distract : words.talk),
			Words(parley.buttons & CoopParleyRecruit ? words.recruit : words.talk)});
	box.parley = parley;
}

void OpenSurgery(std::uint32_t detail)
{
	const bool bleeds = CoopSurgeryBleeds(detail);
	const CoopUsePerson aided = about.aid;
	const std::wstring patient = NameOf(aided.person);
	if (CoopSurgeryQuestionOf(detail) == CoopSurgeryQuestion::WithBlood)
		Open(Kind::SurgeryWithBlood, aided.merc, Fill(bleeds ? words.surgeryBloodFirst : words.surgeryBlood, patient,
				CoopSurgeryHeals(detail), CoopSurgeryHealsWithBlood(detail)),
			{Words(words.withBlood), Words(words.withoutBlood), Words(words.noSurgery), Words(words.noSurgery)});
	else
		Open(Kind::Surgery, aided.merc, Fill(bleeds ? words.surgeryFirst : words.surgery, patient, CoopSurgeryHeals(detail)),
			{Words(words.yes), Words(words.no)});
	box.aid = aided;
}

void AnswerParley(std::uint8_t button)
{
	const CoopParleyQuestion parley = box.parley;
	answeredParley = parley.number;
	// Stock opens the box with the ways to win them over at once; here the talk ends first.
	if (parley.about == CoopParley::Surrender && button == 4 && (parley.buttons & CoopParleyRecruit)) winning = parley;
	(void)SendTo(CoopWorldUseOrder::Parley, WriteCoopParleyAnswer, CoopParleyAnswer{parley.merc, parley.number, button}, Of(parley.merc));
}

// `button` counts from 1, 0: closed with Esc.
void Press(std::uint8_t button)
{
	const Kind kind = box.kind;
	const TacticalEntityId merc = box.merc;
	const CoopUsePerson aid = box.aid;
	switch (kind)
	{
		case Kind::None: return;
		case Kind::Functions:
			// Stock's own does nothing for a button that says so.
			if (button && button <= box.buttons.size() && box.buttons[button - 1u] != Words(words.unused))
				(void)SendTo(CoopWorldUseOrder::Function, WriteCoopUseChoice, CoopUseChoice{merc, button}, Of(merc));
			break;
		case Kind::Surrender: AnswerParley(button); break;
		case Kind::Ring: AnswerParley(button == 1 ? 1 : 0); break;
		case Kind::Surgery:
		case Kind::SurgeryWithBlood:
		{
			// Esc in the box with four buttons is no answer: nobody is bandaged either.
			if (!button) break;
			const std::uint8_t choice = kind == Kind::Surgery ? (button == 1 ? CoopSurgeryYes : CoopSurgeryNo)
				: button == 1 ? CoopSurgeryWithBlood : button == 2 ? CoopSurgeryYes : CoopSurgeryNo;
			(void)SendAid({aid.merc, aid.person, choice});
			break;
		}
	}
	Close();
}

void BoxInput(const InputAtom& event)
{
	const bool question = box.buttons.size() == 2;
	if (event.usEvent == KEY_DOWN)
	{
		const UINT32 key = event.usParam;
		if (key == ESC || key == 'n') Press(question ? 2 : 0);
		else if (question && (key == ENTER || key == 'y')) Press(1);
		return;
	}
	const std::int32_t button = drawing.buttonAt(static_cast<std::int32_t>(_EvMouseX(&event)), static_cast<std::int32_t>(_EvMouseY(&event)));
	if (event.usEvent == LEFT_BUTTON_DOWN) box.pressed = button;
	if (event.usEvent != LEFT_BUTTON_UP) return;
	const std::int32_t pressed = box.pressed;
	box.pressed = -1;
	if (pressed >= 0 && pressed == button) Press(static_cast<std::uint8_t>(button + 1));
}

// ---- the range key ----

void AskRange(const CoopClientUseView& view)
{
	FullEngineCoopClientPresentationClick ground;
	const TacticalEntityId person = Hovered();
	const TacticalActorSnapshot* const there = person.valid() ? view.snapshot->find(person) : nullptr;
	const bool tile = ResolveFullEngineCoopClientPresentationClick(gusMouseXPos, gusMouseYPos, ground) &&
		ground.kind == FullEngineCoopClientPresentationClickKind::WorldGrid;
	if (!there && !tile) return;
	CoopUseRange range;
	range.place = {view.selected, there ? there->grid : ground.grid,
		static_cast<std::uint8_t>(there ? there->level > 0 : ground.level > 0), false};
	if (there) range.person = person;
	About what = Of(view.selected);
	what.tile = tile ? ground.grid : range.place.tile;
	(void)SendTo(CoopWorldUseOrder::Range, WriteCoopUseRange, range, what);
}

// The picture that stands there, for who builds fortifications (PRINTOUTTILESET in the ini).
void SayTileset(std::int32_t grid)
{
	STRUCTURE* const piece = FindStructure(grid, STRUCTURE_TYPE_DEFINED);
	STRUCTURE* const base = piece && !(piece->fFlags & STRUCTURE_BASE_TILE) ? FindBaseStructure(piece) : piece;
	const LEVELNODE* const node = base ? FindLevelNodeBasedOnStructure(base->sGridNo, base) : nullptr;
	UINT32 type = 0;
	if (!node || !base->pDBStructureRef || !base->pDBStructureRef->pDBStructure || giCurrentTilesetID < 0 ||
		!GetTileType(node->usIndex, &type) || type > UINT8_MAX) return;
	const std::string file = GetNameToTileSet(static_cast<UINT8>(type));
	Line(L"Tileset " + std::to_wstring(int(giCurrentTilesetID)) + L": Tilesetname: " + std::wstring(file.begin(), file.end()) +
		L" tileindex: " + std::to_wstring(unsigned(base->pDBStructureRef->pDBStructure->usStructureNumber)), FONT_MCOLOR_LTGREEN);
}

// Under the server's lines what this player's own map knows, as stock's key says it.
void SayRange(const std::wstring& text)
{
	std::wstring line;
	for (const wchar_t letter : text)
	{
		if (letter != L'\n')
		{
			line.push_back(letter);
			continue;
		}
		Line(line, FONT_MCOLOR_LTYELLOW);
		line.clear();
	}
	Line(line, FONT_MCOLOR_LTYELLOW);
	const std::int32_t rangeTile = about.tile;
	if (TileIsOutOfBounds(rangeTile)) return;
	const std::wstring tile = std::to_wstring(rangeTile);
	if (words.tile) Line(std::wstring(words.tile) + L": " + tile, FONT_MCOLOR_LTYELLOW);
	if (gGameExternalOptions.fPrintStructureTileset) SayTileset(rangeTile);
	// Stock has these in English only.
	UINT16 room = NO_ROOM;
	if (InARoom(rangeTile, &room)) Line(L"Room number: " + std::to_wstring(unsigned(room)), FONT_MCOLOR_LTGREEN);
	Line(L"Floor height: " + std::to_wstring(int(GetMapElement(rangeTile).sHeight)), FONT_MCOLOR_LTGREEN);
}

// ---- every frame ----

void Read()
{
	const std::uint64_t now = CoopClientBookChanges(CoopBookChapter::WorldUse);
	if (now == changes) return;
	changes = now;
	places = {};
	questions = {};
	rays.clear();
	if (const CoopBookPage* const page = CoopClientBookPage(CoopBookChapter::WorldUse, CoopWorldUsePage::Places))
		(void)ReadCoopUsePlaces(page->bytes, places);
	if (const CoopBookPage* const page = CoopClientBookPage(CoopBookChapter::WorldUse, CoopWorldUsePage::Questions))
		(void)ReadCoopUseQuestions(page->bytes, questions);
	if (const CoopBookPage* const page = CoopClientBookPage(CoopBookChapter::WorldUse, CoopWorldUsePage::XRay))
		(void)ReadCoopXRay(page->bytes, rays);
}

const CoopParleyQuestion* ParleyAsked(std::uint32_t number) noexcept
{
	for (const CoopParleyQuestion& parley : questions.parleys)
		if (number ? parley.number == number : parley.number != answeredParley) return &parley;
	return nullptr;
}

// Whether what the open box asks about is still there to be asked about.
bool Stands(const CoopClientUseView& view)
{
	switch (box.kind)
	{
		case Kind::None: return true;
		case Kind::Functions: return view.selected == box.merc;
		case Kind::Surrender:
		case Kind::Ring: return ParleyAsked(box.parley.number) != nullptr;
		case Kind::Surgery:
		case Kind::SurgeryWithBlood:
		{
			const TacticalActorSnapshot* const patient = view.snapshot ? view.snapshot->find(box.aid.person) : nullptr;
			return view.selected == box.merc && (!view.snapshot || (patient && patient->life > 0));
		}
	}
	return false;
}

void Serve(const CoopClientUseView* view)
{
	if (!view || view->world != world)
	{
		world = view ? view->world : 0;
		Close();
		waiting.set = false;
		about = {};
		winning = {};
		answeredSteal = answeredParley = 0;
		changes = 0;
		places = {};
		questions = {};
		rays.clear();
	}
	if (!view) return;
	Read();
	ServeOrder();
	if (box.kind != Kind::None && (!view->keys || !Stands(*view))) Close();
	if (box.kind != Kind::None || !view->keys) return;
	if (const CoopParleyQuestion* const parley = ParleyAsked(0))
	{
		OpenParley(*parley);
		// Without a box to show it in the talk ends, and the player is told that once, not every frame.
		if (box.kind == Kind::None) AnswerParley(0);
	}
}

bool Input(const InputAtom& event, const CoopClientUseView& view)
{
	// A key that comes up is everybody's: nothing begins with it.
	if (event.usEvent == KEY_UP) return false;
	if (box.kind != Kind::None) return BoxInput(event), true;
	if (event.usEvent != KEY_DOWN || !view.keys || !view.snapshot || !view.selected.valid()) return false;
	const bool ctrl = (event.usKeyState & CTRL_DOWN) != 0, alt = (event.usKeyState & ALT_DOWN) != 0;
	if (event.usParam == '.' && ctrl && !alt)
	{
		if (view.mayAct) OpenFunctions(view);
		return true;
	}
	if (event.usParam == 'f' && !ctrl && !alt) return AskRange(view), true;
	return false;
}

bool drewOverWorld = false;
void Render()
{
	const bool up = box.kind != Kind::None;
	if (up)
	{
		CoopClientAskView view;
		view.text = box.text.c_str();
		view.shape = box.kind == Kind::Functions ? CoopClientAskShape::Eight : box.kind == Kind::Surrender ? CoopClientAskShape::Column
			: box.kind == Kind::SurgeryWithBlood ? CoopClientAskShape::SmallRow : CoopClientAskShape::Row;
		view.buttons = box.buttons;
		view.pressed = _LeftButtonDown && drawing.buttonAt(gusMouseXPos, gusMouseYPos) == box.pressed ? box.pressed : -1;
		view.wholeScreen = true;
		drawing.render(&view);
	}
	// What stood over the world last frame is painted over in the next one.
	if (up || drewOverWorld) SetRenderFlags(RENDER_FLAG_FULL);
	drewOverWorld = up;
}

// Why not, in stock's words; null: the usual words.
std::wstring ReasonWords(CoopUseReason why, std::uint16_t kind)
{
	const bool aid = kind == CoopWorldUseOrder::Aid;
	switch (why)
	{
		case CoopUseReason::TooFewPoints: return Words(words.tooFewPoints);
		case CoopUseReason::NoPath: return Words(words.noPath);
		case CoopUseReason::NothingThere: return L"There is nothing to use there.";
		case CoopUseReason::Unavailable: return Fill(words.unavailable, NameOf(about.meant));
		case CoopUseReason::EnemyNear: return L"Not while there are enemies here.";
		case CoopUseReason::Theirs: return L"That merc is the other player's.";
		case CoopUseReason::Escorted: return Words(words.escorted);
		case CoopUseReason::NoNeed: return aid ? Fill(words.noNeed, NameOf(about.aid.person)) : std::wstring();
		case CoopUseReason::NeedsRest: return aid ? Fill(words.needsRest, NameOf(about.aid.person)) : std::wstring();
		case CoopUseReason::CannotTreat: return aid ? Fill(words.cannotTreat, NameOf(about.aid.person)) : std::wstring();
		case CoopUseReason::NoMedicalSkill: return aid ? Fill(words.noMedicalSkill, NameOf(about.aid.merc)) : std::wstring();
		case CoopUseReason::NotPossible: return L"That is not possible.";
		case CoopUseReason::None:
		case CoopUseReason::SaidIt: break;
	}
	return {};
}

void TellWinning()
{
	const CoopParleyQuestion parley = winning;
	winning = {};
	FullEngineCoopClientPresentationView shown;
	if (!hands.recruit || !GetFullEngineCoopClientRuntime().presentationView(shown) || !shown.snapshot) return;
	if (const TacticalActorSnapshot* const target = shown.snapshot->find(parley.target))
		hands.recruit(parley.merc, target->grid, target->level > 0 ? 1 : 0);
}

bool TakeAnswer(const CoopBookAnswer& answer)
{
	const bool parley = answer.kind == CoopWorldUseOrder::Parley;
	if (answer.outcome == CoopBookOutcome::Applied)
	{
		if (answer.kind == CoopWorldUseOrder::Range) SayRange(answer.text);
		else if (parley && winning.number) TellWinning();
		else if (answer.kind == CoopWorldUseOrder::Aid)
		{
			const CoopSurgeryQuestion question = CoopSurgeryQuestionOf(answer.detail);
			if (question == CoopSurgeryQuestion::TooSmall) Tell(Fill(words.needsRest, NameOf(about.aid.person)).c_str());
			else if (question != CoopSurgeryQuestion::None) OpenSurgery(answer.detail);
		}
		return true;
	}
	if (parley) winning = {};
	// Not lost for good: the question is asked again while it stands.
	if (answer.outcome == CoopBookOutcome::NotNow || answer.outcome == CoopBookOutcome::Lost) AskAgain(answer.kind);
	if (answer.outcome != CoopBookOutcome::Refused) return false;
	const CoopUseReason why = static_cast<CoopUseReason>(answer.detail);
	if (why == CoopUseReason::SaidIt) return true;
	const std::wstring text = ReasonWords(why, answer.kind);
	if (text.empty()) return false;
	Tell(text.c_str());
	return true;
}
}

void AttachCoopClientWorldUse(const CoopClientUseWords& screenWords, const CoopClientUseHands& screenHands) noexcept
{
	words = screenWords;
	hands = screenHands;
}

void ServeCoopClientWorldUse(const CoopClientUseView* view) noexcept
{
	try { Serve(view); }
	catch (...) {}
}

bool HandleCoopClientWorldUseInput(const InputAtom& event, const CoopClientUseView& view) noexcept
{
	try { return Input(event, view); }
	catch (...) { return false; }
}

void RenderCoopClientWorldUse() noexcept
{
	try { Render(); }
	catch (...) {}
}

bool CoopClientWorldUseBoxUp() noexcept { return box.kind != Kind::None; }
void CloseCoopClientWorldUseBox() noexcept { if (box.kind != Kind::None) Close(); }

std::uint8_t CoopClientPlaceAt(std::int32_t tile) noexcept { return places.actionAt(tile); }
bool CoopClientKnowsPlace(TacticalEntityId merc, std::uint8_t action) noexcept { return places.knows(merc, action); }

bool OrderCoopClientPlace(const CoopClientUseView& view, std::int32_t tile, std::uint8_t level) noexcept
{
	try { return SendTile(view, CoopWorldUseOrder::Place, tile, level, false); }
	catch (...) { return false; }
}
bool OrderCoopClientSearch(const CoopClientUseView& view, std::int32_t tile, std::uint8_t level) noexcept
{
	try { return SendTile(view, CoopWorldUseOrder::Search, tile, level, false); }
	catch (...) { return false; }
}
bool OrderCoopClientJump(const CoopClientUseView& view, std::int32_t tile, std::uint8_t level, bool held) noexcept
{
	try { return SendTile(view, CoopWorldUseOrder::Jump, tile, level, held); }
	catch (...) { return false; }
}
bool OrderCoopClientSteal(const CoopClientUseView& view, TacticalEntityId person) noexcept
{
	try { return SendPerson(view, CoopWorldUseOrder::Steal, person, 0); }
	catch (...) { return false; }
}
bool OrderCoopClientAid(const CoopClientUseView& view, TacticalEntityId patient) noexcept
{
	try { return SendPerson(view, CoopWorldUseOrder::Aid, patient, CoopSurgeryAsk); }
	catch (...) { return false; }
}
bool OrderCoopClientPutAway(const CoopClientUseView& view) noexcept
{
	try { return view.mayAct && view.selected.valid() && SendTo(CoopWorldUseOrder::PutAway, WriteCoopUseChoice, CoopUseChoice{view.selected, 0}, Of(view.selected)); }
	catch (...) { return false; }
}

const CoopStealQuestion* CoopClientStealAsked(std::uint32_t number) noexcept
{
	for (const CoopStealQuestion& steal : questions.steals)
		if (number ? steal.number == number : steal.number != answeredSteal) return &steal;
	return nullptr;
}

void AnswerCoopClientSteal(const CoopStealQuestion& question, const std::vector<std::uint8_t>& slots) noexcept
{
	try
	{
		answeredSteal = question.number;
		(void)SendTo(CoopWorldUseOrder::TakeStolen, WriteCoopTakeStolen, CoopTakeStolen{question.thief, question.number, slots}, Of(question.thief));
	}
	catch (...) {}
}

const std::vector<CoopXRayPerson>& CoopClientXRay() noexcept { return rays; }

bool TakeCoopClientWorldUseAnswer(const CoopBookAnswer& answer) { return TakeAnswer(answer); }
