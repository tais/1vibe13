#include "FullEngineCoopClientMapRoutes.h"

#include "CoopClientBook.h"
#include "CoopClientVehicles.h"
#include "FullEngineCoopClientMapBoxes.h"
#include "FullEngineCoopClientMilitiaBoxPanel.h"
#include "FullEngineCoopClientRuntime.h"
#include "FullEngineCoopClientStrategicMap.h"

#include "Assignments.h"
#include "Campaign Types.h"
#include "Font Control.h"
#include "Font.h"
#include "GameSettings.h"
#include "Interface.h"
#include "Map Screen Interface Map.h"
#include "Map Screen Interface.h"
#include "Overhead Types.h"
#include "Vehicles.h"
#include "english.h"
#include "input.h"
#include "local.h"
#include "mapscreen.h"
#include "strategicmap.h"

#include <algorithm>
#include <array>
#include <cwchar>
#include <iterator>
#include <optional>
#include <string>

extern UILayout_Map UI_MAP;
extern STR16 pMapErrorString[];
extern STR16 pMovementMenuStrings[];
extern STR16 pSquadMenuStrings[];
extern STR16 pAssignmentStrings[];
extern STR16 pMilitiaString[];
extern CHAR16 pTownNames[MAX_TOWNS][MAX_TOWN_NAME_LENGHT];

using CoopSession::CoopBookChapter;
using CoopSession::CoopRouteSector;

namespace
{
using MoveBox = FullEngineCoopClientMoveBox;
using MilitiaBox = FullEngineCoopClientMilitiaBox;
using MilitiaHit = FullEngineCoopClientMilitiaBoxHit;
using MilitiaPart = MilitiaHit::Part;

FullEngineCoopClientMapRoutesFrame Frame;
// The record the Screen reads anew every frame; clicks and answers come between.
CoopSession::CoopCampaignGroups Groups;

// The chapter's pages, read once per change.
std::uint64_t PagesRead = ~std::uint64_t{0};
const CoopSession::CoopBookPage* RoutesPageRead = nullptr;
bool RoutesKnown = false, MilitiaKnown = false;
CoopSession::CoopRoutesOnMap Routes;
CoopSession::CoopTownsMilitia TownsMilitia;

MoveBox Move;
std::int32_t MoveX = 0, MoveY = 0;
bool MoveIsPlaced = false;
std::array<FullEngineCoopClientMapPopup, MoveBox::Columns> MovePopups;
// The line of the box behind each line of each popup.
std::array<std::vector<std::size_t>, MoveBox::Columns> MovePopupLines;

MilitiaBox Militia;
MilitiaHit MilitiaPressed;
bool MilitiaPressedRight = false;

// One box in stock's message style over the others: a refusal, or stock's question
// whether to disband.
enum class Asked : std::uint8_t { None, Told, Disband };
Asked Message = Asked::None;
std::wstring MessageText;
FullEngineCoopClientMapMessage NoticeBox;
std::int32_t MessagePressed = -1;

// Mercs who part from their squads and cars before they go.
struct Parting
{
	std::vector<TacticalEntityId> going;   // those who go together
	TacticalEntityId leader{};
	bool done = false;
	std::uint64_t since = 0;
};
std::optional<Parting> Parts;
constexpr std::uint64_t PartingMs = 5000;
std::optional<FullEngineCoopClientMapRoutesStart> Start;

void Tell(std::wstring text)
{
	MessageText = std::move(text);
	MessagePressed = -1;
	Message = MessageText.empty() ? Asked::None : Asked::Told;
}

const wchar_t* NameOf(TacticalEntityId actor, std::uint16_t slot) noexcept
{
	if (!Frame.team || !Frame.names) return nullptr;
	for (std::size_t i = 0; i < Frame.team->memberCount && i < Frame.names->size(); ++i)
		if (actor.valid() ? Frame.team->members[i].actor == actor : Frame.team->members[i].actor.slot == slot)
			return (*Frame.names)[i].data();
	return nullptr;
}

// ReportMapScreenMovementError.
std::wstring Sentence(std::int8_t reason, const wchar_t* name)
{
	const std::size_t sentence = reason < 0 ? 29u : static_cast<std::size_t>(reason);
	if (sentence > static_cast<std::size_t>(CoopSession::MaximumCoopRouteReason) || !name || !Frame.country) return {};
	CHAR16 text[256] = {};
	// "needs an escort to move..." follows the name; one sentence names the country.
	if (sentence == 6 || sentence == 7) sgp_swprintf(text, std::size(text), L"%s %s", name, pMapErrorString[sentence]);
	else sgp_swprintf(text, std::size(text), pMapErrorString[sentence], sentence == 8 ? Frame.country : name);
	return text;
}

void ReadPages()
{
	const std::uint64_t changes = CoopClientBookChanges(CoopBookChapter::Routes);
	const auto* const routes = CoopClientBookPage(CoopBookChapter::Routes, CoopSession::CoopRoutesPage);
	if (changes == PagesRead && routes == RoutesPageRead) return;
	PagesRead = changes;
	RoutesPageRead = routes;
	const auto* const militia = CoopClientBookPage(CoopBookChapter::Routes, CoopSession::CoopTownMilitiaPage);
	RoutesKnown = routes && CoopSession::ReadCoopRoutes(routes->bytes, Routes);
	MilitiaKnown = militia && CoopSession::ReadCoopTownsMilitia(militia->bytes, TownsMilitia);
}

StrategicGroupId SquadOf(TacticalEntityId actor) noexcept
{
	if (!Frame.groups || !Frame.groups->available) return {};
	for (std::size_t i = 0; i < Frame.groups->groupCount; ++i)
	{
		const auto& group = Frame.groups->groups[i];
		for (std::size_t member = group.firstMember; member < std::size_t(group.firstMember) + group.memberCount &&
			member < Frame.groups->memberCount; ++member)
			if (Frame.groups->members[member].actor == actor) return group.id;
	}
	return {};
}

// The car somebody is in, or the car itself. Not Skyrider's: he takes his orders apart, and
// stock leaves whoever is aboard out of the box.
const CoopSession::CoopVehicle* CarOf(TacticalEntityId actor) noexcept
{
	const CoopSession::CoopVehiclesPage* const known = CoopClientVehicles();
	const CoopSession::CoopVehicle* const car = known ? known->carrying(actor) : nullptr;
	return car && !(known->helicopter.owned && known->helicopter.vehicle == car->id) ? car : nullptr;
}

// SetUpMovingListsForSector.
struct Here
{
	std::vector<MoveBox::Person> people;
	std::vector<MoveBox::Vehicle> vehicles;
};
Here PeopleIn(CoopRouteSector sector)
{
	Here here;
	if (!Frame.team || !Frame.list || !RoutesKnown) return here;
	const auto carLine = [&](std::uint8_t number) -> MoveBox::Vehicle& {
		for (MoveBox::Vehicle& car : here.vehicles)
			if (car.number == number) return car;
		here.vehicles.push_back({number, false, {}});
		return here.vehicles.back();
	};
	for (std::size_t row = 0; row < Frame.list->count(); ++row)
	{
		const auto* const member = Frame.list->member(*Frame.team, row);
		if (!member || member->x != sector.x || member->y != sector.y || member->z) continue;
		const int assignment = member->assignment;
		const bool rides = !member->vehicleActor && assignment == VEHICLE;
		const CoopSession::CoopVehicle* const car = member->vehicleActor || rides ? CarOf(member->actor) : nullptr;
		if (member->vehicleActor)
		{
			// An empty car goes nowhere.
			if (car && car->aboard()) (void)carLine(car->id);
			continue;
		}
		if ((rides && !car) || (!rides && member->life < OKLIFE) || assignment < 0 || assignment >= NUM_ASSIGNMENTS ||
			assignment == IN_TRANSIT || assignment == ASSIGNMENT_POW || SPY_LOCATION(assignment) ||
			assignment == ASSIGNMENT_MINIEVENT || assignment == ASSIGNMENT_REBELCOMMAND) continue;
		const auto* const may = Routes.merc(member->actor);
		if (!may) continue;
		MoveBox::Person person;
		person.actor = member->actor;
		person.squad = assignment < ON_DUTY ? static_cast<std::int8_t>(assignment) : std::int8_t(-1);
		person.vehicle = car ? static_cast<std::int16_t>(car->id) : std::int16_t(-1);
		person.group = SquadOf(member->actor);
		person.betweenSectors = member->betweenSectors;
		const auto* const squad = Routes.squad(person.group);
		person.mayTake = may->mayTake;
		person.maySend = squad ? squad->mayOrder : may->mayTake;
		person.reason = may->reason;
		if (car)
		{
			MoveBox::Vehicle& line = carLine(car->id);
			if (member->life < OKLIFE)
			{
				if (!line.helpless.actor.valid()) line.helpless = person;
				continue;
			}
		}
		here.people.push_back(person);
	}
	return here;
}

// The box says why a click did nothing.
void TellMoveRefusal()
{
	const MoveBox::Person& who = Move.whom();
	switch (Move.why())
	{
		case MoveBox::Why::Stock: Tell(Sentence(who.reason, NameOf(who.actor, 0))); break;
		case MoveBox::Why::OnTheMove: Tell(pMapErrorString[41]); break;
		case MoveBox::Why::SomeOthers: Tell(pMapErrorString[46]); break;
		case MoveBox::Why::NotYourSquad: Tell(CoopSession::CoopRouteOthersSquad); break;
		case MoveBox::Why::NotYourMerc: Tell(CoopSession::CoopRouteOthersMerc); break;
		case MoveBox::Why::None: break;
	}
}

void MoveBoxGoes()
{
	const MoveBox::Going going = Move.going();
	if (going.split.going.empty()) return;
	if (going.parts)
	{
		CoopSession::CoopBookWriter order;
		CoopSession::WriteCoopSquadSplitOrder(going.split, order);
		// The box stays until the server can listen.
		if (!SendCoopClientBookOrder(CoopSession::CoopSquadSplitOrderKind, order)) return;
		Parts = Parting{going.together, going.leader, false, FullEngineCoopClientMessageClock()};
	}
	else if (!going.groups.empty()) Start = FullEngineCoopClientMapRoutesStart{going.groups, going.leader};
	Move.close();
}

// The squads the server made of them, once the map's record shows them.
void AwaitParting()
{
	if (!Parts) return;
	if (Frame.groups && Frame.groups->available && Parts->done)
	{
		FullEngineCoopClientMapRoutesStart start;
		start.leader = Parts->leader;
		bool apart = true;
		for (const TacticalEntityId actor : Parts->going)
		{
			const StrategicGroupId group = SquadOf(actor);
			apart = apart && group.valid();
			if (std::find(start.groups.begin(), start.groups.end(), group) != start.groups.end()) continue;
			if (actor == start.leader) start.groups.insert(start.groups.begin(), group);
			else start.groups.push_back(group);
		}
		std::size_t members = 0;
		for (std::size_t i = 0; i < Frame.groups->groupCount; ++i)
		{
			const auto& group = Frame.groups->groups[i];
			if (std::find(start.groups.begin(), start.groups.end(), group.id) == start.groups.end()) continue;
			for (std::size_t member = group.firstMember; member < std::size_t(group.firstMember) + group.memberCount &&
				member < Frame.groups->memberCount; ++member)
			{
				// A car is a member of its own group.
				const TacticalEntityId actor = Frame.groups->members[member].actor;
				const auto* const car = CarOf(actor);
				if (!car || car->body != actor) ++members;
			}
		}
		if (apart && members == Parts->going.size())
		{
			Start = std::move(start);
			Parts.reset();
			return;
		}
	}
	if (FullEngineCoopClientMessageClock() - Parts->since < PartingMs) return;
	Parts.reset();
	CoopSession::CoopBookAnswer late;
	late.outcome = CoopSession::CoopBookOutcome::Stale;
	if (const wchar_t* const text = CoopClientBookAnswerText(late)) Tell(text);
}

// The militia box closes and the server hears what changed. False: it stays, because the
// server cannot listen now.
bool FinishMilitia(bool disband)
{
	if (!Militia.isOpen()) return true;
	MilitiaBox after = Militia;
	if (!disband) after.putBack();
	// Without a place for everybody nothing happens at all: nobody goes home unasked.
	if (after.changed() && (disband || !after.onCursor()))
	{
		CoopSession::CoopBookWriter order;
		CoopSession::WriteCoopTownMilitiaOrder(after.order(), order);
		if (!SendCoopClientBookOrder(CoopSession::CoopTownMilitiaOrderKind, order)) return false;
	}
	Militia.close();
	MilitiaPressed = {};
	return true;
}

void ClickMilitia(MilitiaHit hit, bool right, const InputAtom& event)
{
	switch (hit.part)
	{
		case MilitiaPart::Region:
			if (right) Militia.clearSelection();
			else Militia.clickRegion(hit.index);
			break;
		case MilitiaPart::Rank:
		{
			const auto step = (event.usKeyState & SHIFT_DOWN) != 0 ? MilitiaBox::Step::All
				: (event.usKeyState & CTRL_DOWN) != 0 ? MilitiaBox::Step::Five : MilitiaBox::Step::One;
			if (right) (void)Militia.pickUp(static_cast<std::size_t>(hit.index), step);
			else (void)Militia.drop(static_cast<std::size_t>(hit.index), step);
			break;
		}
		case MilitiaPart::UnassignAll: if (!right) Militia.unassignAll(); break;
		case MilitiaPart::Auto: if (!right) Militia.evenOut(); break;
		case MilitiaPart::Done:
			if (right) break;
			if (Militia.onCursor())
			{
				Tell(pMilitiaString[3]);
				if (Message == Asked::Told) Message = Asked::Disband;
			}
			else (void)FinishMilitia(false);
			break;
		case MilitiaPart::Outside:
		case MilitiaPart::Panel: break;
	}
}

// Stock's message box answers the keys a stock box answers, and its buttons on release.
bool HandleMessage(const InputAtom& event)
{
	if (Message == Asked::None) return false;
	const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	const bool asks = Message == Asked::Disband;
	std::int32_t answer = -1; // 0 OK or YES, 1 NO
	if (event.usEvent == KEY_DOWN)
	{
		if (event.usParam == ENTER || event.usParam == (asks ? 'y' : 'o')) answer = 0;
		else if (event.usParam == ESC || event.usParam == 'n') answer = asks ? 1 : 0;
	}
	else if (event.usEvent == LEFT_BUTTON_DOWN) MessagePressed = NoticeBox.buttonAt(x, y);
	else if (event.usEvent == LEFT_BUTTON_UP)
	{
		if (MessagePressed >= 0 && MessagePressed == NoticeBox.buttonAt(x, y)) answer = MessagePressed;
		MessagePressed = -1;
	}
	if (answer < 0) return true;
	if (asks && answer == 0 && !FinishMilitia(true)) return true;
	Message = Asked::None;
	return true;
}

std::wstring SquadName(std::int8_t squad)
{
	if (gGameExternalOptions.fUseXMLSquadNames && static_cast<std::size_t>(squad) < gSquadNameVector.size())
		return gSquadNameVector[static_cast<std::size_t>(squad)];
	return squad >= 0 && squad < NUMBER_OF_SQUADS ? pSquadMenuStrings[squad] : L"";
}

std::wstring LineText(const MoveBox::Line& line)
{
	const auto starred = [&](std::wstring text) { return line.marked ? L"*" + text + L"*" : text; };
	const auto person = [&]() -> const MoveBox::Person& { return Move.people()[line.index]; };
	const auto name = [&] {
		const wchar_t* const known = NameOf(person().actor, 0);
		return std::wstring(known ? known : L"");
	};
	switch (line.kind)
	{
		case MoveBox::LineKind::Title:
		{
			CHAR16 sector[16] = {};
			GetShortSectorString(Move.sector().x, Move.sector().y, sector);
			return std::wstring(pMovementMenuStrings[0]) + L" " + sector;
		}
		case MoveBox::LineKind::All: return pMovementMenuStrings[4];
		case MoveBox::LineKind::Squad: return starred(SquadName(Move.squads()[line.index].number));
		case MoveBox::LineKind::Merc:
		case MoveBox::LineKind::Rider: return L"  " + starred(name());
		case MoveBox::LineKind::Vehicle:
		{
			const CoopSession::CoopVehiclesPage* const known = CoopClientVehicles();
			const auto* const car = known ? known->find(static_cast<std::uint8_t>(Move.vehicles()[line.index].number)) : nullptr;
			return starred(car ? gNewVehicle[car->type].NewVehicleStrings : L"");
		}
		case MoveBox::LineKind::OtherHeader: return starred(pMovementMenuStrings[3]);
		case MoveBox::LineKind::OtherMerc:
		{
			const auto* const list = Frame.list;
			const wchar_t* assignment = L"";
			for (std::size_t row = 0; Frame.team && list && row < list->count(); ++row)
				if (const auto* const member = list->member(*Frame.team, row); member && member->actor == person().actor)
					assignment = pAssignmentStrings[member->assignment];
			return L" " + starred(name() + L" ( " + assignment + L" )");
		}
		case MoveBox::LineKind::Plot: return pMovementMenuStrings[1];
		case MoveBox::LineKind::Cancel: return pMovementMenuStrings[2];
		case MoveBox::LineKind::Blank: break;
	}
	return {};
}

void RenderMove()
{
	std::array<std::vector<std::wstring>, MoveBox::Columns> texts;
	for (auto& lines : MovePopupLines) lines.clear();
	if (Move.isOpen())
	{
		const auto lines = Move.lines();
		std::size_t header = 0;
		while (header < lines.size() && lines[header].kind != MoveBox::LineKind::Squad && lines[header].kind != MoveBox::LineKind::Vehicle &&
			lines[header].kind != MoveBox::LineKind::OtherHeader)
			++header;
		for (std::size_t i = 0; i < lines.size(); ++i)
		{
			const std::size_t column = lines[i].column;
			// The further columns start beside the first squad.
			if (column && texts[column].empty())
				for (std::size_t blank = 0; blank < header; ++blank)
				{
					texts[column].emplace_back();
					MovePopupLines[column].push_back(lines.size());
				}
			texts[column].push_back(LineText(lines[i]));
			MovePopupLines[column].push_back(i);
		}
		// CreatePopUpBoxForMovementBox: at the mouse, but inside the map.
		if (!MoveIsPlaced)
		{
			std::int32_t width = 0, height = 0;
			for (auto& column : texts)
			{
				std::int32_t longest = 0;
				for (std::wstring& text : column) longest = (std::max)(longest, static_cast<std::int32_t>(StringPixLength(text.data(), MAP_SCREEN_FONT)));
				if (column.empty()) continue;
				width += longest + 12;
				height = (std::max)(height, static_cast<std::int32_t>(column.size()) * (GetFontHeight(MAP_SCREEN_FONT) + 2) + 8);
			}
			const std::int32_t right = UI_MAP.ViewRegion.x + UI_MAP.ViewRegion.width, bottom = UI_MAP.ViewRegion.y + UI_MAP.ViewRegion.height;
			if (MoveX + width >= right) MoveX = (std::max)(static_cast<std::int32_t>(UI_MAP.ViewRegion.x), right - width);
			if (MoveY + height >= bottom) MoveY = (std::max)(static_cast<std::int32_t>(UI_MAP.ViewRegion.y), bottom - height);
			MoveIsPlaced = true;
		}
	}
	std::int32_t x = MoveX;
	for (std::size_t column = 0; column < texts.size(); ++column)
	{
		if (texts[column].empty())
		{
			MovePopups[column].render(nullptr);
			continue;
		}
		std::vector<const wchar_t*> lines;
		for (const std::wstring& text : texts[column]) lines.push_back(text.c_str());
		FullEngineCoopClientMapPopupView view;
		view.lines = lines.data();
		view.lineCount = (std::min)(lines.size(), FullEngineCoopClientMapPopup::MostLines);
		view.x = x;
		view.y = MoveY;
		if (!column)
		{
			view.whiteLine = 0;
			view.titleLine = static_cast<std::int32_t>(view.lineCount) - 1;
			if (Move.any() && view.lineCount > 1) view.secondary = std::uint64_t{1} << (view.lineCount - 2);
		}
		const std::int32_t over = Message == Asked::None ? MovePopups[column].lineAt(gusMouseXPos, gusMouseYPos) : -1;
		view.highlight = over >= 0 && static_cast<std::size_t>(over) < texts[column].size() && !texts[column][static_cast<std::size_t>(over)].empty()
			? over : -1;
		MovePopups[column].render(&view);
		x += MovePopups[column].drawn().width;
	}
	// A box nobody can see must not take the clicks.
	if (Move.isOpen() && !MovePopups[0].drawn().shown) Move.close();
}

bool HandleMove(const InputAtom& event)
{
	if (!Move.isOpen()) return false;
	if (event.usEvent == KEY_DOWN && event.usParam == ESC)
	{
		Move.close();
		return true;
	}
	const std::uint16_t kind = event.usEvent;
	if (kind != LEFT_BUTTON_DOWN && kind != LEFT_BUTTON_UP && kind != RIGHT_BUTTON_DOWN && kind != RIGHT_BUTTON_UP) return false;
	if (kind != LEFT_BUTTON_UP) return true;
	const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	for (std::size_t column = 0; column < MovePopups.size(); ++column)
	{
		const auto& drawn = MovePopups[column].drawn();
		if (!drawn.shown || x < drawn.x || x > drawn.x + drawn.width || y < drawn.y || y > drawn.y + drawn.height) continue;
		const std::int32_t line = MovePopups[column].lineAt(x, y);
		if (line < 0 || static_cast<std::size_t>(line) >= MovePopupLines[column].size()) return true;
		const auto answer = Move.click(MovePopupLines[column][static_cast<std::size_t>(line)], FullEngineCoopClientMessageClock());
		if (answer == MoveBox::Answer::Refused) TellMoveRefusal();
		else if (answer == MoveBox::Answer::Go) MoveBoxGoes();
		return true;
	}
	// MoveScreenMaskBtnCallback: a click beside the box closes it.
	Move.close();
	return true;
}

bool HandleMilitia(const InputAtom& event)
{
	if (!Militia.isOpen()) return false;
	if (event.usEvent == KEY_DOWN && event.usParam == ESC && !Militia.onCursor())
	{
		(void)FinishMilitia(false);
		return true;
	}
	const std::uint16_t kind = event.usEvent;
	const bool left = kind == LEFT_BUTTON_DOWN || kind == LEFT_BUTTON_UP, right = kind == RIGHT_BUTTON_DOWN || kind == RIGHT_BUTTON_UP;
	if (!left && !right) return false;
	const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	const MilitiaHit hit = FullEngineCoopClientMilitiaBoxAt(Militia, x, y);
	if (kind == LEFT_BUTTON_DOWN || kind == RIGHT_BUTTON_DOWN)
	{
		MilitiaPressed = hit;
		MilitiaPressedRight = right;
		FullEngineCoopClientMapPlot::Sector onMap;
		return hit.part != MilitiaPart::Outside || Militia.selected() >= 0 || FullEngineCoopClientMapSectorAt(x, y, onMap);
	}
	const MilitiaHit pressed = MilitiaPressed;
	MilitiaPressed = {};
	if (hit.part == MilitiaPart::Outside)
	{
		// Stock's mask lies over the whole screen while a sector's buttons are up, and a
		// right click on it closes the box; else a click on the map does nothing.
		if (Militia.selected() >= 0)
		{
			if (right) (void)FinishMilitia(false);
			return true;
		}
		FullEngineCoopClientMapPlot::Sector onMap;
		return FullEngineCoopClientMapSectorAt(x, y, onMap);
	}
	// A button acts when it was pressed there; the town's sectors on any release.
	if (hit.part == MilitiaPart::Region || (hit == pressed && MilitiaPressedRight == right)) ClickMilitia(hit, right, event);
	return true;
}
}

void SynchronizeFullEngineCoopClientMapRoutes(const FullEngineCoopClientMapRoutesFrame& frame) noexcept
{
	try
	{
		Frame = frame;
		if (frame.groups)
		{
			Groups = *frame.groups;
			Frame.groups = &Groups;
		}
		ReadPages();
		if (!frame.shown || !frame.usable)
		{
			Move.close();
			Message = Asked::None;
			Start.reset();
			// Stock's box spreads who is left on the cursor when the map goes.
			if (!FinishMilitia(false)) Militia.close();
			if (!frame.shown) Parts.reset();
			return;
		}
		AwaitParting();
		if (Move.isOpen())
		{
			Here here = PeopleIn(Move.sector());
			Move.synchronize(here.people, std::move(here.vehicles));
		}
		if (!Militia.isOpen()) return;
		// ToggleShowMilitiaMode takes the box away too.
		if (!frame.militia)
		{
			if (Message == Asked::Disband) Message = Asked::None;
			(void)FinishMilitia(false);
		}
		else if (!MilitiaKnown || !Militia.synchronize(TownsMilitia))
		{
			Militia.close();
			CoopSession::CoopBookAnswer changed;
			changed.outcome = CoopSession::CoopBookOutcome::Stale;
			if (const wchar_t* const text = CoopClientBookAnswerText(changed)) Tell(text);
		}
	}
	catch (...) {}
}

void RenderFullEngineCoopClientMapRoutes() noexcept
{
	try
	{
		RenderMove();
		RenderFullEngineCoopClientMilitiaBox(Militia, MilitiaPressed, gusMouseXPos, gusMouseYPos, FullEngineCoopClientMessageClock());
		if (Message == Asked::None)
		{
			NoticeBox.render(nullptr);
			return;
		}
		FullEngineCoopClientMapMessageView view;
		view.text = MessageText.c_str();
		const bool asks = Message == Asked::Disband;
		view.buttons = {asks ? Frame.yes : Frame.ok, asks ? Frame.no : nullptr};
		view.buttonCount = asks ? 2 : 1;
		view.pressed = MessagePressed;
		NoticeBox.render(&view);
		// Nor a box nobody can see.
		if (!NoticeBox.drawn().shown) Message = Asked::None;
	}
	catch (...) {}
}

const CoopSession::CoopRoutesOnMap* FullEngineCoopClientRoutesOnMap() noexcept
{
	return RoutesKnown ? &Routes : nullptr;
}

bool OpenFullEngineCoopClientMoveBox(FullEngineCoopClientMapPlot::Sector sector, std::int32_t mouseX, std::int32_t mouseY) noexcept
{
	try
	{
		if (!Frame.usable || FullEngineCoopClientMapRoutesBusy() || !FullEngineCoopClientMapBoxesReady()) return false;
		Here here = PeopleIn({sector.x, sector.y});
		if (!Move.open({sector.x, sector.y}, std::move(here.people), std::move(here.vehicles))) return false;
		MoveX = mouseX;
		MoveY = mouseY;
		MoveIsPlaced = false;
		return true;
	}
	catch (...) { return false; }
}

bool OpenFullEngineCoopClientMilitiaBox(FullEngineCoopClientMapPlot::Sector sector) noexcept
{
	try
	{
		if (!Frame.usable || !Frame.militia || !MilitiaKnown || FullEngineCoopClientMapRoutesBusy() ||
			!FullEngineCoopClientMapBoxesReady()) return false;
		CHAR16 text[128] = {};
		switch (Militia.open(TownsMilitia, {sector.x, sector.y}))
		{
			case MilitiaBox::Opening::Opened:
				MilitiaPressed = {};
				if (!FullEngineCoopClientMilitiaBoxReady()) Militia.close();
				return Militia.isOpen();
			case MilitiaBox::Opening::Fighting: Tell(pMilitiaString[2]); return true;
			case MilitiaBox::Opening::NotInThisTown:
				if (Militia.town() >= MAX_TOWNS) return false;
				sgp_swprintf(text, std::size(text), pMapErrorString[31], pTownNames[Militia.town()]);
				Tell(text);
				return true;
			case MilitiaBox::Opening::SamSite: Tell(pMapErrorString[30]); return true;
			case MilitiaBox::Opening::None: break;
		}
	}
	catch (...) {}
	return false;
}

bool FullEngineCoopClientMayTravel(StrategicGroupId squad, bool turnsBack) noexcept
{
	try
	{
		const auto* const known = RoutesKnown ? Routes.squad(squad) : nullptr;
		if (!known || !Frame.groups) return true; // the server says it then
		if (!known->mayOrder)
		{
			Tell(CoopSession::CoopRouteOthersSquad);
			return false;
		}
		for (std::size_t i = 0; !turnsBack && i < Frame.groups->groupCount; ++i)
		{
			const auto& group = Frame.groups->groups[i];
			if (!(group.id == squad)) continue;
			// CanEntireMovementGroupMercIsInMove.
			for (std::size_t member = 0; member < group.memberCount; ++member)
			{
				const TacticalEntityId actor = Frame.groups->members[group.firstMember + member].actor;
				const auto* const merc = Routes.merc(actor);
				if (!merc || merc->reason == CoopSession::CoopRouteMayTravel) continue;
				Tell(Sentence(merc->reason, NameOf(actor, 0)));
				if (Message != Asked::None) return false;
			}
		}
	}
	catch (...) {}
	return true;
}

bool FullEngineCoopClientMapRoutesBusy() noexcept
{
	return Move.isOpen() || Militia.isOpen() || Message != Asked::None || Parts || Start;
}

bool FullEngineCoopClientMapRoutesWaiting() noexcept { return CoopClientBookOrderPending(); }

bool HandleFullEngineCoopClientMapRoutesInput(const InputAtom& event) noexcept
{
	try
	{
		return HandleMessage(event) || HandleMove(event) || HandleMilitia(event);
	}
	catch (...) { return true; }
}

bool TakeFullEngineCoopClientMapRoutesStart(FullEngineCoopClientMapRoutesStart& start) noexcept
{
	if (!Start) return false;
	start = std::move(*Start);
	Start.reset();
	return true;
}

bool SendFullEngineCoopClientMapRoute(const FullEngineCoopClientMapPlot::Click& click,
	const std::vector<StrategicGroupId>& groups) noexcept
{
	try
	{
		CoopSession::CoopRouteOrder route;
		route.groups = groups;
		if (std::find(groups.begin(), groups.end(), click.group) == groups.end()) route.groups = {click.group};
		if (route.groups.size() > CoopSession::MaximumCoopRouteOrderSquads) route.groups.resize(CoopSession::MaximumCoopRouteOrderSquads);
		route.from = {click.from.x, click.from.y};
		route.onTheRoad = click.onTheRoad;
		for (std::size_t i = 0; click.answer == FullEngineCoopClientMapPlot::Answer::Send && i < click.stopCount; ++i)
			route.stops.push_back({click.stops[i].x, click.stops[i].y});
		CoopSession::CoopBookWriter order;
		CoopSession::WriteCoopRouteOrder(route, order);
		return SendCoopClientBookOrder(CoopSession::CoopRouteOrderKind, order);
	}
	catch (...) { return false; }
}

bool TakeFullEngineCoopClientMapRoutesAnswer(const CoopSession::CoopBookAnswer& answer)
{
	using Outcome = CoopSession::CoopBookOutcome;
	if (answer.kind == CoopSession::CoopSquadSplitOrderKind && Parts)
	{
		if (answer.outcome == Outcome::Applied)
		{
			Parts->done = true;
			Parts->since = FullEngineCoopClientMessageClock();
			return true;
		}
		Parts.reset();
	}
	// Without the map there is no box: the usual line says it.
	if (answer.outcome != Outcome::Refused || !Frame.shown || !Frame.usable) return false;
	CoopSession::CoopRouteRefusalSaid said;
	if (!answer.text.empty()) Tell(answer.text);
	else if (CoopSession::ReadCoopRouteRefusal(answer.detail, said))
		Tell(Sentence(static_cast<std::int8_t>(said.sentence), NameOf({}, said.slot)));
	return Message == Asked::Told;
}

FullEngineCoopClientMapRoutesDrawn GetFullEngineCoopClientMapRoutesDrawn()
{
	FullEngineCoopClientMapRoutesDrawn drawn;
	drawn.move = Move.isOpen();
	drawn.militia = Militia.isOpen();
	if (drawn.move)
	{
		const auto lines = Move.lines();
		for (std::size_t column = 0; column < MovePopups.size(); ++column)
		{
			const auto& box = MovePopups[column].drawn();
			for (std::size_t line = 0; box.shown && line < MovePopupLines[column].size(); ++line)
			{
				const std::size_t at = MovePopupLines[column][line];
				if (at >= lines.size()) continue;
				drawn.lines.push_back({box.x + box.width / 2, box.lineTop + box.lineHeight * static_cast<std::int32_t>(line) + box.lineHeight / 2,
					lines[at].kind, lines[at].index, lines[at].marked});
			}
		}
	}
	const auto& box = NoticeBox.drawn();
	if (Message != Asked::None && box.shown)
	{
		drawn.message = MessageText.c_str();
		drawn.buttons = box.buttonCount;
		for (std::size_t i = 0; i < box.buttonCount && i < 2; ++i)
		{
			drawn.buttonX[i] = box.buttonX[i] + box.buttonWidth / 2;
			drawn.buttonY[i] = box.buttonY[i] + box.buttonHeight / 2;
		}
	}
	return drawn;
}
const FullEngineCoopClientMoveBox& GetFullEngineCoopClientMoveBox() noexcept { return Move; }
const FullEngineCoopClientMilitiaBox& GetFullEngineCoopClientMilitiaBox() noexcept { return Militia; }
