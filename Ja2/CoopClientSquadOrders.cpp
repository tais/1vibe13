#include "CoopClientSquadOrders.h"

#include "CoopClientAtmosphere.h"
#include "CoopClientBook.h"
#include "CoopClientSquadGroup.h"
#include "FullEngineCoopClientHoverPolicy.h"
#include "FullEngineCoopClientMapBoxes.h"
#include "FullEngineCoopClientPresentationInput.h"
#include "FullEngineCoopClientPresentationRuntime.h"
#include "FullEngineCoopClientRuntime.h"

#include "Font Control.h"
#include "Font.h"
#include "MercTextBox.h"
#include "Soldier Profile Constants.h"
#include "TextCatalog.h"
#include "english.h"
#include "himage.h"
#include "input.h"
#include "line.h"
#include "local.h"
#include "renderworld.h"
#include "video.h"
#include "vsurface.h"

#include <Multiplayer/CoopCampaignTeam.h>
#include <Multiplayer/CoopSquadOrders.h>

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace CoopSession;

namespace
{
constexpr std::uint8_t MilitiaTeam = 3;
constexpr std::int16_t StandingLife = 15; // stock's OKLIFE

CoopClientSquadWords words;
CoopClientSquadHands hands;
CoopClientSquadGroup group;
CoopClientSquadMouse mouse;
std::uint64_t world = 0;

// The last group order of this player, for the words with its answer.
CoopGroupAction askedAction = CoopGroupAction::Stop;
std::uint8_t askedMode = 0;
bool asked = false;
std::uint32_t resultTold = 0;
TacticalEntityId exchangeMerc, exchangeWith;
bool exchangeNamed = false; // stock calls only people with a profile by their name
bool exchangeClicked = false; // the mouse asked, not X: that key has a second meaning
bool lieDown = false;       // X, and nobody within reach after all
CoopTurnModeOrder askedTurnMode = CoopTurnModeOrder::Start;

enum class MilitiaStep : std::uint8_t { None, Asked, Menu, Tile };
struct
{
	MilitiaStep step = MilitiaStep::None;
	TacticalEntityId merc, militia;
	std::uint32_t may = 0;
	std::int32_t x = 0, y = 0;
	FullEngineCoopClientMapPopup popup;
} menu;

// A pause or its end that waits for the line: one order goes at a time.
bool pauseWanted = false;
std::uint64_t pauseWantedAt = 0;
constexpr std::uint64_t PauseWaits = 3000;
std::uint32_t goOnFrom = 0;
// The pause whose box is up, and since when. A key pressed just as the box came up was
// meant for the game.
std::uint32_t boxSerial = 0;
std::uint64_t boxSince = 0;
constexpr std::uint64_t BoxStands = 500;
std::int32_t pauseBox = -1;
UINT16 pauseWidth = 0, pauseHeight = 0;
std::wstring pauseText;
bool clickBegun = false;
bool drewOverWorld = false;
bool leftWasUp = true;

void Tell(const wchar_t* text) noexcept
{
	if (hands.tell && text && *text) hands.tell(text);
}

// `format` with each %s replaced in turn; a missing one stays away.
std::wstring Fill(const wchar_t* format, const std::vector<std::wstring>& names)
{
	std::wstring text;
	std::size_t next = 0;
	for (const wchar_t* at = format; at && *at; ++at)
	{
		if (at[0] == L'%' && at[1] == L's')
		{
			if (next < names.size()) text += names[next++];
			++at;
		}
		else text += *at;
	}
	return text;
}

std::wstring NameOf(const TacticalActorSnapshot& actor)
{
	std::wstring name;
	for (const std::uint16_t unit : actor.presentation.displayNameUtf16)
	{
		if (!unit) break;
		name += static_cast<wchar_t>(unit);
	}
	return name;
}

std::wstring NameOf(const TacticalEntityId& id)
{
	FullEngineCoopClientPresentationView view;
	const TacticalActorSnapshot* const actor = GetFullEngineCoopClientRuntime().presentationView(view) && view.snapshot
		? view.snapshot->find(id) : nullptr;
	return actor ? NameOf(*actor) : std::wstring();
}

const TacticalActorSnapshot* OwnMerc(const CoopClientSquadView& view, const TacticalEntityId& id) noexcept
{
	if (!view.snapshot || std::find(view.own, view.own + view.ownCount, id) == view.own + view.ownCount) return nullptr;
	const TacticalActorSnapshot* const merc = view.snapshot->find(id);
	return merc && merc->active && merc->inSector && merc->life >= StandingLife ? merc : nullptr;
}

std::vector<TacticalEntityId> AllOwn(const CoopClientSquadView& view)
{
	std::vector<TacticalEntityId> mercs;
	for (std::size_t i = 0; i < view.ownCount; ++i) if (OwnMerc(view, view.own[i])) mercs.push_back(view.own[i]);
	return mercs;
}

// Stock's CurrentSquad: this player's mercs of the selected merc's squad, that one first.
std::vector<TacticalEntityId> OwnSquad(const CoopClientSquadView& view)
{
	const auto team = std::make_unique<CoopCampaignTeam>();
	const bool known = GetFullEngineCoopClientRuntime().campaignTeam(*team) && team->available;
	const CoopCampaignTeamMember* const chosen = known ? FindCoopCampaignTeamMember(*team, view.selected) : nullptr;
	std::vector<TacticalEntityId> mercs;
	for (const TacticalEntityId& merc : AllOwn(view))
	{
		const CoopCampaignTeamMember* const member = chosen ? FindCoopCampaignTeamMember(*team, merc) : nullptr;
		if (merc == view.selected) mercs.insert(mercs.begin(), merc);
		else if (!chosen || (member && member->assignment == chosen->assignment)) mercs.push_back(merc);
	}
	return mercs;
}

// Whether a group stands: stock picks several mercs in real time only.
bool Grouped(const CoopClientSquadView& view) noexcept
{
	return group.active() && !view.turnBased;
}

void SendGroup(CoopGroupAction action, std::uint8_t mode, const std::vector<TacticalEntityId>& mercs,
	std::int32_t tile = -1, std::int8_t level = 0)
{
	CoopGroupOrder order;
	order.action = action;
	order.mode = mode;
	order.tile = tile;
	order.level = level;
	order.mercs = mercs;
	if (!ValidCoopGroupOrder(order)) return;
	CoopBookWriter write;
	WriteCoopGroupOrder(write, order);
	if (!SendCoopClientBookOrder(CoopSquadOrder::Group, write)) return;
	askedAction = action;
	askedMode = mode;
	asked = true;
}

// Stock's X with nobody to change places with.
void LieDown(const CoopClientSquadView& view)
{
	SendGroup(CoopGroupAction::Stance, CoopGroupMode::Prone,
		Grouped(view) ? group.ordered(view.selected) : std::vector<TacticalEntityId>{view.selected});
}

bool SendTurnMode(CoopTurnModeOrder mode)
{
	CoopBookWriter write;
	WriteCoopTurnModeOrder(write, mode);
	if (!SendCoopClientBookOrder(CoopSquadOrder::TurnMode, write)) return false;
	askedTurnMode = mode;
	return true;
}

TacticalEntityId Hovered() noexcept
{
	FullEngineCoopClientHoverLabel hover;
	return ResolveFullEngineCoopClientPresentationHover(hover) ? hover.actor : TacticalEntityId{};
}

std::int32_t EventX(const InputAtom& event) noexcept { return static_cast<std::int32_t>(_EvMouseX(&event)); }
std::int32_t EventY(const InputAtom& event) noexcept { return static_cast<std::int32_t>(_EvMouseY(&event)); }

bool GroundAt(std::int32_t x, std::int32_t y, FullEngineCoopClientPresentationClick& click) noexcept
{
	return ResolveFullEngineCoopClientPresentationClick(x, y, click) &&
		click.kind == FullEngineCoopClientPresentationClickKind::WorldGrid;
}

bool PausePage(CoopPausePage& pause)
{
	const CoopBookPage* const page = CoopClientBookPage(CoopBookChapter::SquadOrders, CoopSquadPage::Pause);
	return page && ReadCoopPausePage(page->bytes, pause);
}

void CloseMilitiaMenu() noexcept
{
	menu.step = MilitiaStep::None;
}

void SendMilitia(CoopMilitiaLine line, std::int32_t tile, std::int8_t level)
{
	CoopMilitiaOrder order;
	order.merc = menu.merc;
	order.militia = menu.militia;
	order.line = line;
	order.tile = tile;
	order.level = level;
	CoopBookWriter write;
	WriteCoopMilitiaOrder(write, order);
	if (SendCoopClientBookOrder(CoopSquadOrder::Militia, write)) CloseMilitiaMenu();
}

// Stock's menu takes the whole mouse while it is up (its screen mask).
void MilitiaMenuInput(const InputAtom& event)
{
	if (event.usEvent == RIGHT_BUTTON_UP || (event.usEvent == KEY_DOWN && event.usParam == ESC)) return CloseMilitiaMenu();
	if (event.usEvent != LEFT_BUTTON_UP) return;
	const std::int32_t at = menu.popup.lineAt(EventX(event), EventY(event));
	if (at < 0)
	{
		const FullEngineCoopClientMapPopupDrawn& box = menu.popup.drawn();
		const std::int32_t x = EventX(event), y = EventY(event);
		if (!box.shown || x < box.x || x >= box.x + box.width || y < box.y || y >= box.y + box.height) CloseMilitiaMenu();
		return;
	}
	const auto line = static_cast<CoopMilitiaLine>(at);
	if (!CoopMilitiaLineAllowed(line, menu.may)) return;
	if (line == CoopMilitiaLine::Cancel) CloseMilitiaMenu();
	else if (line == CoopMilitiaLine::MoveTo) menu.step = MilitiaStep::Tile;
	else SendMilitia(line, -1, 0);
}

bool AskMilitia(const CoopClientSquadView& view, const TacticalEntityId& militia, std::int32_t x, std::int32_t y)
{
	CoopBookWriter write;
	WriteCoopExchangeOrder(write, {view.selected, militia});
	if (!SendCoopClientBookOrder(CoopSquadOrder::MilitiaAsk, write)) return false;
	menu.step = MilitiaStep::Asked;
	menu.merc = view.selected;
	menu.militia = militia;
	// Stock opens it beside the militia (SetTacticalPopUpMilitiaControlBoxXY).
	FullEngineCoopClientActorScreenBox body;
	std::array<std::uint16_t, TacticalActorDisplayNameCodeUnits> name{};
	const bool shown = ProjectFullEngineCoopClientPresentationActor(militia, body, name);
	menu.x = shown ? body.footX + 30 : x;
	menu.y = shown ? body.top : y;
	menu.x = (std::max)(std::int32_t(0), (std::min)(menu.x, static_cast<std::int32_t>(SCREEN_WIDTH) - 130));
	menu.y = (std::max)(std::int32_t(0), menu.y + 230 > static_cast<std::int32_t>(SCREEN_HEIGHT)
		? static_cast<std::int32_t>(SCREEN_HEIGHT) - 230 : menu.y);
	return true;
}

// Stock's band picks whoever stands inside; the first of them is selected when the
// selected merc is not among them (EndRubberBanding).
void PickBand(const CoopClientSquadView& view, bool keep)
{
	std::vector<TacticalEntityId> found;
	for (const TacticalEntityId& merc : AllOwn(view))
	{
		FullEngineCoopClientActorScreenBox body;
		std::array<std::uint16_t, TacticalActorDisplayNameCodeUnits> name{};
		if (ProjectFullEngineCoopClientPresentationActor(merc, body, name) && mouse.inside(body.footX, body.footY))
			found.push_back(merc);
	}
	if (found.empty()) return;
	const TacticalEntityId first = found.front();
	for (const TacticalEntityId& merc : found)
		if (const TacticalActorSnapshot* const picked = view.snapshot->find(merc); picked && picked->life >= StandingLife)
			SayCoopClientHere(picked->profile, picked->presentation.bodyType, picked->grid);
	if (keep && OwnMerc(view, view.selected)) found.push_back(view.selected);
	group.pick(found, keep);
	if (std::find(found.begin(), found.end(), view.selected) == found.end() && hands.select) (void)hands.select(first);
}

// `who` of the last order could not. One line for each reason.
void TellResult(const CoopSquadResultPage& page)
{
	bool told = page.refused.empty();
	for (int reason = 1; reason <= static_cast<int>(CoopSquadReason::Last); ++reason)
	{
		std::wstring names;
		for (const CoopSquadRefusal& row : page.refused)
		{
			if (static_cast<int>(row.reason) != reason) continue;
			const std::wstring name = NameOf(row.merc);
			if (name.empty()) continue;
			if (!names.empty()) names += L", ";
			names += name;
		}
		if (names.empty()) continue;
		told = true;
		switch (static_cast<CoopSquadReason>(reason))
		{
			case CoopSquadReason::NoPath: Tell(Fill(words.pathBlocked, {names}).c_str()); break;
			case CoopSquadReason::NoRoom: Tell(Fill(words.noSuchStance, {names}).c_str()); break;
			case CoopSquadReason::TooFewPoints: Tell((names + L": " + (words.tooFewPoints ? words.tooFewPoints : L"")).c_str()); break;
			case CoopSquadReason::NothingToLoad: Tell((names + L": nothing to reload.").c_str()); break;
			default: Tell((names + L": not possible right now.").c_str()); break;
		}
	}
	// Whoever it was is gone from this player's picture.
	if (!told) Tell(L"That is not possible right now.");
}

void ServeResult()
{
	const CoopBookPage* const bytes = CoopClientBookPage(CoopBookChapter::SquadOrders, CoopSquadPage::Result);
	CoopSquadResultPage page;
	// A server that started again counts from the beginning.
	if (!bytes) resultTold = 0;
	if (!bytes || !ReadCoopSquadResultPage(bytes->bytes, page) || page.serial == resultTold) return;
	resultTold = page.serial;
	// Not what the server still knew from before this player came back.
	if (asked) TellResult(page);
}

void ServePause()
{
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	CoopPausePage pause;
	const bool paused = PausePage(pause) && pause.paused;
	if (paused && boxSerial != pause.serial)
	{
		boxSerial = pause.serial;
		boxSince = now;
		clickBegun = false;
	}
	if (!paused || goOnFrom != pause.serial) goOnFrom = 0;
	if (paused || now - pauseWantedAt > PauseWaits) pauseWanted = false;
	if (!pauseWanted && !goOnFrom) return;
	CoopPauseOrder order;
	order.pause = pauseWanted;
	order.serial = goOnFrom;
	CoopBookWriter write;
	WriteCoopPauseOrder(write, order);
	if (!SendCoopClientBookOrder(CoopSquadOrder::Pause, write)) return;
	pauseWanted = false;
	goOnFrom = 0;
}

void DrawBand()
{
	const std::int32_t right = static_cast<std::int32_t>(gsVIEWPORT_END_X) - 1;
	const std::int32_t bottom = static_cast<std::int32_t>(gsVIEWPORT_WINDOW_END_Y) - 1;
	const auto column = [&](std::int32_t x) { return static_cast<int>((std::max)(std::int32_t(0), (std::min)(x, right))); };
	const auto row = [&](std::int32_t y) { return static_cast<int>((std::max)(std::int32_t(0), (std::min)(y, bottom))); };
	const int x1 = column(mouse.startX()), x2 = column(mouse.endX()), y1 = row(mouse.startY()), y2 = row(mouse.endY());
	// Stock's running yellow (RenderRubberBanding): up and down its twelve shades.
	const std::uint64_t step = (FullEngineCoopClientMessageClock() / 60) % 12;
	const std::uint8_t part = static_cast<std::uint8_t>(step < 6 ? step : 11 - step);
	const PIXEL colour = Get16BPPColor(FROMRGB(185 - 13 * part, 150 - 13 * part, 0));
	UINT32 pitch = 0;
	UINT8* const screen = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (!screen) return;
	SetClippingRegionAndImageWidth(pitch, 0, 0, static_cast<int>(SCREEN_WIDTH), static_cast<int>(SCREEN_HEIGHT));
	LineDraw(TRUE, x1, y1, x2, y1, colour, screen);
	LineDraw(TRUE, x1, y2, x2, y2, colour, screen);
	LineDraw(TRUE, x1, y1, x1, y2, colour, screen);
	LineDraw(TRUE, x2, y1, x2, y2, colour, screen);
	UnLockVideoSurface(FRAME_BUFFER);
}

// Stock writes the name over everybody who is picked (DrawSelectedUIAboveGuy). The one
// under the mouse has theirs already.
void DrawGroupNames()
{
	const TacticalEntityId hovered = Hovered();
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, gsVIEWPORT_WINDOW_END_Y, FALSE);
	SetFont(TINYFONT1);
	SetFontBackground(FONT_MCOLOR_BLACK);
	SetFontForeground(FONT_MCOLOR_WHITE);
	for (const TacticalEntityId& merc : group.mercs())
	{
		FullEngineCoopClientActorScreenBox body;
		std::array<std::uint16_t, TacticalActorDisplayNameCodeUnits> units{};
		if (merc == hovered || !ProjectFullEngineCoopClientPresentationActor(merc, body, units)) continue;
		CHAR16 name[TacticalActorDisplayNameCodeUnits + 1] = {};
		for (std::size_t i = 0; i < units.size() && units[i]; ++i) name[i] = static_cast<CHAR16>(units[i]);
		const std::int32_t x = (body.left + body.right) / 2 - StringPixLength(name, TINYFONT1) / 2;
		const std::int32_t y = body.top - 8 - static_cast<std::int32_t>(GetFontHeight(TINYFONT1));
		if (x >= 0 && y >= 0 && body.right < static_cast<std::int32_t>(SCREEN_WIDTH) && y < gsVIEWPORT_WINDOW_END_Y)
			mprintf(x, y, L"%ls", name);
	}
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
}

bool DrawMilitiaMenu()
{
	if (menu.step != MilitiaStep::Menu || !words.militiaLines || !FullEngineCoopClientMapBoxesReady())
	{
		menu.popup.render(nullptr);
		return false;
	}
	FullEngineCoopClientMapPopupView view;
	view.lines = words.militiaLines;
	view.lineCount = static_cast<std::size_t>(CoopMilitiaLine::Count);
	view.centred = true;
	for (std::size_t line = 0; line < view.lineCount; ++line)
		if (!CoopMilitiaLineAllowed(static_cast<CoopMilitiaLine>(line), menu.may)) view.shaded |= std::uint64_t(1) << line;
	view.highlight = menu.popup.lineAt(gusMouseXPos, gusMouseYPos);
	if (view.highlight >= 0 && ((view.shaded >> view.highlight) & 1)) view.highlight = -1;
	view.x = menu.x;
	view.y = menu.y;
	menu.popup.render(&view);
	return true;
}

void RemovePauseBox() noexcept
{
	if (pauseBox == -1) return;
	(void)RemoveMercPopupBoxFromIndex(static_cast<UINT32>(pauseBox));
	pauseBox = -1;
	SetRenderFlags(RENDER_FLAG_FULL);
}

// Stock's pause box (CreateDestroyScreenMaskForPauseGame, RenderPausedGameBox), with the
// name of the other player's merc when it was not this player.
void DrawPauseBox()
{
	CoopPausePage pause;
	if (!PausePage(pause) || !pause.paused) return RemovePauseBox();
	const auto stock = i18n::GetCompiledTextPack().text(i18n::TextTableKey::PausedGame, 0);
	std::wstring text(stock.data(), stock.data() + stock.size());
	if (!pause.mine) text += L" (" + (pause.name.empty() ? std::wstring(L"by your teammate") : pause.name) + L")";
	if (text.size() > 120) text.resize(120);
	if (text != pauseText) RemovePauseBox();
	if (pauseBox == -1)
	{
		CHAR16 message[128] = {};
		std::copy(text.begin(), text.end(), message);
		pauseBox = PrepareMercPopupBox(-1, BASIC_MERC_POPUP_BACKGROUND, BASIC_MERC_POPUP_BORDER, message, 300, 0, 0, 0,
			&pauseWidth, &pauseHeight);
		if (pauseBox == -1) return;
		pauseText = text;
	}
	const std::int32_t x = (static_cast<std::int32_t>(SCREEN_WIDTH) - static_cast<std::int32_t>(pauseWidth)) / 2;
	const std::int32_t y = (static_cast<std::int32_t>(SCREEN_HEIGHT) - static_cast<std::int32_t>(pauseHeight)) / 2;
	// Another screen may have cleared the popup boxes: made again in the next frame.
	if (!RenderMercPopUpBoxFromIndex(pauseBox, static_cast<INT16>(x), static_cast<INT16>(y), FRAME_BUFFER)) pauseBox = -1;
}

void Serve(const CoopClientSquadView* view)
{
	ServePause();
	ServeResult();
	if (!view || view->world != world)
	{
		world = view ? view->world : 0;
		group.clear();
		mouse.drop();
		CloseMilitiaMenu();
	}
	if (!view) return;
	if (view->turnBased) group.clear();
	group.refresh(view->selected, [&](const TacticalEntityId& merc) { return OwnMerc(*view, merc) != nullptr; });
	// A release of this frame still waits among its events; one of the last frame is gone.
	if (!_LeftButtonDown && leftWasUp) mouse.lost();
	leftWasUp = !_LeftButtonDown;
	if (!view->keys) mouse.lost();
	else if (view->moveMode && !view->turnBased && _LeftButtonDown) mouse.move(gusMouseXPos, gusMouseYPos);
	const bool gone = !OwnMerc(*view, menu.merc) || !view->snapshot->find(menu.militia) || menu.merc != view->selected;
	if (menu.step != MilitiaStep::None && gone) CloseMilitiaMenu();
	if (std::exchange(lieDown, false) && exchangeMerc == view->selected) LieDown(*view);
}

// Somebody the selected merc could change places with: right beside them, up and no enemy.
bool Beside(const CoopClientSquadView& view, const TacticalEntityId& other)
{
	const TacticalActorSnapshot* const merc = OwnMerc(view, view.selected);
	const TacticalActorSnapshot* const there = merc && other.valid() && other != view.selected ? view.snapshot->find(other) : nullptr;
	const std::int32_t columns = view.snapshot ? view.snapshot->dimensions().columns : 0;
	if (!there || there->hostileToPlayerTeam || there->life < StandingLife || there->level != merc->level || columns <= 0) return false;
	const std::int32_t across = there->grid % columns - merc->grid % columns, down = there->grid / columns - merc->grid / columns;
	return across >= -1 && across <= 1 && down >= -1 && down <= 1;
}

bool Exchange(const CoopClientSquadView& view, const TacticalEntityId& other, bool clicked = false)
{
	const TacticalActorSnapshot* const there = view.snapshot->find(other);
	CoopBookWriter write;
	WriteCoopExchangeOrder(write, {view.selected, other});
	if (!there || !view.mayAct || !SendCoopClientBookOrder(CoopSquadOrder::Exchange, write)) return false;
	exchangeMerc = view.selected;
	exchangeWith = other;
	exchangeNamed = there->profile != NO_PROFILE;
	exchangeClicked = clicked;
	return true;
}

bool Keys(const InputAtom& event, const CoopClientSquadView& view)
{
	const UINT32 key = event.usParam;
	const bool shift = (event.usKeyState & SHIFT_DOWN) != 0, ctrl = (event.usKeyState & CTRL_DOWN) != 0,
		alt = (event.usKeyState & ALT_DOWN) != 0;
	const bool plain = !ctrl && !alt;
	const auto everyone = [&](CoopGroupAction action, std::uint8_t mode, std::int32_t tile = -1) {
		SendGroup(action, mode, group.ordered(view.selected), tile);
		return true;
	};
	switch (key)
	{
		case '=':
			if (!plain || view.turnBased) return false;
			// Stock's = picks everybody this player commands (HandleTBSelectAllMercs).
			group.pick(AllOwn(view), false);
			return true;
		case 's':
		case 'S':
			return plain && Grouped(view) && everyone(CoopGroupAction::Stance, CoopGroupMode::Stand);
		case 'c':
		case 'C':
			return plain && Grouped(view) && everyone(CoopGroupAction::Stance, CoopGroupMode::Crouch);
		case 'p':
		case 'P':
			return plain && Grouped(view) && everyone(CoopGroupAction::Stance, CoopGroupMode::Prone);
		case PGUP:
		case PGDN:
		{
			// Everybody the way the selected merc goes, as the picked mercs do in stock.
			const TacticalActorSnapshot* const merc = Grouped(view) ? OwnMerc(view, view.selected) : nullptr;
			if (!merc) return false;
			const bool up = key == PGUP;
			const std::uint8_t mode = merc->stance == TacticalStance::Prone ? (up ? CoopGroupMode::Crouch : CoopGroupMode::Prone) :
				merc->stance == TacticalStance::Crouched ? (up ? CoopGroupMode::Stand : CoopGroupMode::Prone) :
				up ? CoopGroupMode::Stand : CoopGroupMode::Crouch;
			return everyone(CoopGroupAction::Stance, mode);
		}
		case 'z':
		case 'Z':
			if (ctrl) return false;
			// Alt+Z: the whole squad alike, off when anybody sneaks.
			if (alt) SendGroup(CoopGroupAction::Stealth, CoopGroupMode::Alike, OwnSquad(view));
			else return Grouped(view) && everyone(CoopGroupAction::Stealth, CoopGroupMode::Each);
			return true;
		case 'w':
		case 'W':
		{
			FullEngineCoopClientPresentationClick click;
			if (!plain || !Grouped(view)) return false;
			if (GroundAt(gusMouseXPos, gusMouseYPos, click)) (void)everyone(CoopGroupAction::Look, 0, click.grid);
			return true;
		}
		case 'r':
		case 'R':
			// Stock's Shift+R loads every gun of the squad.
			if (!shift || !plain) return false;
			SendGroup(CoopGroupAction::Reload, 0, OwnSquad(view));
			return true;
		case ESC:
			return view.moveMode && Grouped(view) && everyone(CoopGroupAction::Stop, 0);
		case 'x':
		case 'X':
		{
			if (alt) return false;
			if (ctrl) return SendTurnMode(shift || key == 'X' ? CoopTurnModeOrder::ToggleSneak : CoopTurnModeOrder::StartSneaking), true;
			const TacticalEntityId other = Hovered();
			if (Beside(view, other)) return (void)Exchange(view, other), true;
			// Nobody to change with: stock's other meaning of the key.
			LieDown(view);
			return true;
		}
		case 't':
		case 'T':
			return ctrl && !alt && (SendTurnMode(CoopTurnModeOrder::ToggleForced), true);
		case 'd':
		case 'D':
			// Stock's Shift+D is another key: it never begins or ends a turn.
			if (alt || shift) return false;
			if (ctrl && view.turnBased)
			{
				if (view.mayAct && view.snapshot->turn().interruptPhase == TacticalInterruptPhase::None &&
					SendCoopClientBookOrder(CoopSquadOrder::EndTurnQuietly, CoopBookWriter{}) && hands.turnGivenAway)
					hands.turnGivenAway();
				return true;
			}
			// In real time the key begins the turns while an enemy is about.
			return !view.turnBased && (SendTurnMode(CoopTurnModeOrder::Start), true);
	}
	return false;
}

bool Input(const InputAtom& event, const CoopClientSquadView& view)
{
	if (menu.step == MilitiaStep::Menu)
	{
		MilitiaMenuInput(event);
		return true;
	}
	if (menu.step == MilitiaStep::Tile)
	{
		FullEngineCoopClientPresentationClick click;
		if (event.usEvent == LEFT_BUTTON_DOWN) return true;
		if (event.usEvent == RIGHT_BUTTON_UP || (event.usEvent == KEY_DOWN && event.usParam == ESC)) return CloseMilitiaMenu(), true;
		if (event.usEvent == LEFT_BUTTON_UP && GroundAt(EventX(event), EventY(event), click))
			return SendMilitia(CoopMilitiaLine::MoveTo, click.grid, click.level), true;
	}
	switch (event.usEvent)
	{
		case LEFT_BUTTON_DOWN:
		{
			FullEngineCoopClientPresentationClick click;
			if (view.keys && view.moveMode && GroundAt(EventX(event), EventY(event), click))
				mouse.press(EventX(event), EventY(event), !Hovered().valid());
			else mouse.drop();
			return false;
		}
		case RIGHT_BUTTON_DOWN:
			if (!view.keys || !view.moveMode || !mouse.rightPress(FullEngineCoopClientMessageClock())) return false;
			// In turns the two buttons together change between walking and running.
			if (view.turnBased && hands.toggleRunning) hands.toggleRunning();
			return true;
		case RIGHT_BUTTON_UP:
			return mouse.rightRelease();
		case LEFT_BUTTON_UP:
		{
			if (!view.turnBased) mouse.move(EventX(event), EventY(event));
			const auto what = mouse.release();
			if (what == CoopClientSquadMouse::Release::Click) return false;
			if (!view.keys || !view.moveMode || view.turnBased) return true;
			if (what == CoopClientSquadMouse::Release::Band) PickBand(view, (event.usKeyState & ALT_DOWN) != 0);
			else if (what == CoopClientSquadMouse::Release::WholeSquad)
			{
				FullEngineCoopClientPresentationClick click;
				if (!GroundAt(EventX(event), EventY(event), click)) Tell(words.cannotMoveThere);
				else SendGroup(CoopGroupAction::Move, CoopGroupMode::LeaveSleepers |
					(mouse.run() || view.running ? CoopGroupMode::Run : 0), OwnSquad(view), click.grid, click.level);
			}
			return true;
		}
		case KEY_DOWN:
			if (mouse.band() && (event.usParam == UPARROW || event.usParam == DNARROW || event.usParam == LEFTARROW ||
				event.usParam == RIGHTARROW)) return true;
			if (event.usParam == PAUSE)
			{
				AskCoopClientPause();
				return true;
			}
			return view.keys && view.snapshot && Keys(event, view);
	}
	return false;
}

bool Click(const InputAtom& event, const FullEngineCoopClientPresentationClick& click, const CoopClientSquadView& view)
{
	const bool shift = (event.usKeyState & SHIFT_DOWN) != 0, alt = (event.usKeyState & ALT_DOWN) != 0;
	if (!view.keys || !view.snapshot) return false;
	if (click.kind == FullEngineCoopClientPresentationClickKind::RosterActor)
	{
		if (shift && !view.turnBased && OwnMerc(view, click.actor) && OwnMerc(view, view.selected))
		{
			group.toggle(click.actor, view.selected);
			return true;
		}
		group.clear();
		return false;
	}
	if (click.kind != FullEngineCoopClientPresentationClickKind::WorldGrid) return false;
	if (view.look)
	{
		if (!Grouped(view)) return false;
		if (hands.putCursorAway) hands.putCursorAway();
		SendGroup(CoopGroupAction::Look, 0, group.ordered(view.selected), click.grid);
		return true;
	}
	if (!view.moveMode && !view.talk) return false;
	const TacticalEntityId there = Hovered();
	const TacticalActorSnapshot* const actor = there.valid() ? view.snapshot->find(there) : nullptr;
	if (!actor) return false;
	if (OwnMerc(view, there) && !view.talk)
	{
		if (alt && !view.turnBased && OwnMerc(view, view.selected))
		{
			group.toggle(there, view.selected);
			return true;
		}
		group.clear();
		return false;
	}
	// Stock's talk cursor over the militia opens their menu.
	if (actor->team != MilitiaTeam || actor->hostileToPlayerTeam || actor->life < StandingLife || !view.mayAct) return false;
	if (AskMilitia(view, there, EventX(event), EventY(event)) && view.talk && hands.putCursorAway) hands.putCursorAway();
	return true;
}
}

void AttachCoopClientSquadOrders(const CoopClientSquadWords& stock, const CoopClientSquadHands& screen) noexcept
{
	words = stock;
	hands = screen;
}

void ServeCoopClientSquadOrders(const CoopClientSquadView* view) noexcept
{
	try { Serve(view); }
	catch (...) {}
}

void ReloadCoopClientSquad(const CoopClientSquadView& view) noexcept
{
	try { SendGroup(CoopGroupAction::Reload, 0, OwnSquad(view)); }
	catch (...) {}
}

bool HandleCoopClientSquadInput(const InputAtom& event, const CoopClientSquadView& view) noexcept
{
	try { return Input(event, view); }
	catch (...) { return false; }
}

bool HandleCoopClientSquadClick(const InputAtom& event, const FullEngineCoopClientPresentationClick& click,
	const CoopClientSquadView& view) noexcept
{
	try { return Click(event, click, view); }
	catch (...) { return false; }
}

bool HandleCoopClientSquadMove(const InputAtom& event, const FullEngineCoopClientPresentationClick& click,
	const CoopClientSquadView& view) noexcept
{
	try
	{
		if (!Grouped(view) || !view.keys || !view.moveMode || Hovered().valid() ||
			click.kind != FullEngineCoopClientPresentationClickKind::WorldGrid) return false;
		// Stock's Shift+click, or its option, keeps the places of the picked mercs to each other.
		SendGroup(CoopGroupAction::Move, static_cast<std::uint8_t>((view.running ? CoopGroupMode::Run : 0) |
			((event.usKeyState & SHIFT_DOWN) != 0 || view.formation ? CoopGroupMode::Formation : 0)),
			group.ordered(view.selected), click.grid, click.level);
		return true;
	}
	catch (...) { return false; }
}

void RenderCoopClientSquadOrders() noexcept
{
	try
	{
		CoopPausePage pause;
		const bool paused = PausePage(pause) && pause.paused;
		const bool names = group.active(), band = mouse.band() && _LeftButtonDown && !paused;
		if (names) DrawGroupNames();
		if (band) DrawBand();
		const bool drawn = DrawMilitiaMenu() || names || band;
		// What stood over the world last frame is painted over in the next one.
		if (drawn || drewOverWorld) SetRenderFlags(RENDER_FLAG_FULL);
		drewOverWorld = drawn;
		DrawPauseBox();
	}
	catch (...) {}
}

bool CoopClientGamePaused() noexcept
{
	try
	{
		CoopPausePage pause;
		return PausePage(pause) && pause.paused;
	}
	catch (...) { return false; }
}

void AskCoopClientPause() noexcept
{
	pauseWanted = true;
	pauseWantedAt = FullEngineCoopClientMessageClock();
}

void RenderCoopClientPauseBox() noexcept
{
	try { DrawPauseBox(); }
	catch (...) {}
}

void HandleCoopClientPausedInput() noexcept
{
	InputAtom event;
	while (DequeueEvent(&event))
	{
		if (FullEngineCoopClientMessageClock() - boxSince < BoxStands) continue;
		if (event.usEvent == LEFT_BUTTON_DOWN || event.usEvent == RIGHT_BUTTON_DOWN) clickBegun = true;
		// The click ends here: a release after the box would send the merc somewhere.
		else if (event.usEvent == KEY_DOWN || (clickBegun && (event.usEvent == LEFT_BUTTON_UP || event.usEvent == RIGHT_BUTTON_UP)))
			goOnFrom = boxSerial;
	}
}

bool CoopClientBandUp() noexcept { return mouse.band(); }
bool CoopClientWholeSquadRuns() noexcept { return mouse.wholeSquad() && mouse.run(); }
bool CoopClientMilitiaMenuUp() noexcept { return menu.step == MilitiaStep::Menu; }
bool CoopClientMayExchange(const CoopClientSquadView& view, TacticalEntityId other) noexcept
{
	return Beside(view, other);
}
bool ExchangeCoopClientPlaces(const CoopClientSquadView& view, TacticalEntityId other) noexcept
{
	try { return Beside(view, other) && Exchange(view, other, true); }
	catch (...) { return false; }
}

bool CoopClientMilitiaPicksTile() noexcept { return menu.step == MilitiaStep::Tile; }

bool TakeCoopClientSquadAnswer(const CoopBookAnswer& answer)
{
	const auto reason = static_cast<CoopSquadReason>(answer.detail);
	const bool refused = answer.outcome == CoopBookOutcome::Refused;
	switch (answer.kind)
	{
		case CoopSquadOrder::Group:
			if (answer.outcome == CoopBookOutcome::Applied && askedAction == CoopGroupAction::Stealth && askedMode == CoopGroupMode::Alike)
				Tell(answer.detail ? words.squadSneaks : words.squadWalks);
			// The page beside the answer names who could not, and why.
			return refused;
		case CoopSquadOrder::Exchange:
		{
			if (!refused) return false;
			const std::wstring name = NameOf(exchangeWith);
			if (reason == CoopSquadReason::TooFewPoints) Tell(words.tooFewPoints);
			else if (reason == CoopSquadReason::Theirs) Tell(L"In a battle only your teammate moves this merc.");
			else if (reason == CoopSquadReason::NoPath && exchangeClicked) Tell(words.noPath);
			else if (reason == CoopSquadReason::NoPath) lieDown = true;
			else if (reason == CoopSquadReason::NotNow) return true; // somebody walks: stock is silent
			else if (name.empty() || !exchangeNamed) Tell(words.personRefuses);
			else Tell(Fill(words.refusesToMove, {name}).c_str());
			return true;
		}
		case CoopSquadOrder::MilitiaAsk:
		{
			const bool wanted = menu.step == MilitiaStep::Asked;
			CloseMilitiaMenu();
			if (answer.outcome == CoopBookOutcome::Applied)
			{
				if (!wanted) return true;
				menu.may = answer.detail;
				menu.step = MilitiaStep::Menu;
				return true;
			}
			if (!refused) return false;
			if (reason == CoopSquadReason::NoAnswer) Tell(Fill(words.doesNotSee, {NameOf(menu.merc)}).c_str());
			else if (reason == CoopSquadReason::Speechless) Tell(Fill(words.cannotSpeak, {NameOf(menu.militia)}).c_str());
			else if (reason == CoopSquadReason::TooFewPoints) Tell(words.tooFewPoints);
			else if (reason == CoopSquadReason::NoPath) Tell(words.noPath);
			else return reason == CoopSquadReason::TooFar; // the merc walks up to them
			return true;
		}
		case CoopSquadOrder::Militia:
			if (!refused || reason == CoopSquadReason::NotPossible) return false;
			if (reason == CoopSquadReason::NoPath) Tell(words.cannotMoveThere);
			else if (reason == CoopSquadReason::TooFewPoints) Tell(words.tooFewPoints);
			else if (reason == CoopSquadReason::Speechless) Tell(Fill(words.cannotSpeak, {NameOf(menu.militia)}).c_str());
			else if (reason == CoopSquadReason::NoAnswer || reason == CoopSquadReason::TooFar)
				Tell(L"They can't hear your merc any more.");
			else return false;
			return true;
		case CoopSquadOrder::TurnMode:
			if (!refused) return false;
			Tell(askedTurnMode == CoopTurnModeOrder::StartSneaking ? words.sneakingOff : words.noEnemies);
			return true;
	}
	return false;
}
