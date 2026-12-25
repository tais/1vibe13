#include "CoopClientVehicles.h"

#include "CoopClientBook.h"
#include "CoopClientSayings.h"
#include "FullEngineCoopClientMapBoxes.h"
#include "FullEngineCoopClientMapHelicopter.h"
#include "FullEngineCoopClientMapTeam.h"
#include "FullEngineCoopClientRuntime.h"
#include "FullEngineCoopClientStrategicMap.h"

// GAP.H needs the sound types before it.
#include "sgp.h"
#include "soundman.h"
#include "Campaign Types.h"
#include "Encrypted File.h"
#include "FileMan.h"
#include "Font Control.h"
#include "Font.h"
#include "GAP.H"
#include "GameSettings.h"
#include "Map Screen Helicopter.h"
#include "Map Screen Interface Map.h"
#include "MercTextBox.h"
#include "Overhead Types.h"
#include "Sound Control.h"
#include "Strategic Movement.h"
#include "Strategic Path Types.h"
#include "Strategic Pathing.h"
#include "StrategicPathQuery.h"
#include "TextCatalog.h"
#include "Utilities.h"
#include "Vehicles.h"
#include "english.h"
#include "input.h"
#include "local.h"
#include "mapscreen.h"
#include "renderworld.h"
#include "strategic.h"
#include "strategicmap.h"
#include "video.h"
#include "vobject.h"
#include "vsurface.h"

#include <algorithm>
#include <cstdio>
#include <cwchar>
#include <deque>
#include <unordered_map>
#include <utility>
#include <vector>

extern UILayout_Map UI_MAP;

using namespace CoopSession;
using Assign = FullEngineCoopClientMapAssign;
using MapSector = FullEngineCoopClientMapPlot::Sector;

namespace
{
constexpr CoopBookChapter Chapter = CoopBookChapter::Vehicles;

CoopClientVehicleWords Words;
CoopVehiclesPage Page;
bool PageKnown = false;
std::uint64_t PageChanges = 0;
bool AirspaceWish = false;

const CoopHelicopter* Helicopter() noexcept
{
	return PageKnown && Page.helicopter.owned ? &Page.helicopter : nullptr;
}
std::size_t Aboard(const CoopHelicopter& heli) noexcept
{
	const CoopVehicle* const one = Page.find(heli.vehicle);
	return one ? one->aboard() : 0;
}

// A picture that is loaded when it is first needed; a missing one is told once and left out.
struct Picture
{
	const char* file;
	bool tried = false, there = false;
	UINT32 object = 0;

	HVOBJECT get() noexcept
	{
		if (!tried)
		{
			tried = true;
			try
			{
				VOBJECT_DESC wanted{};
				wanted.fCreateFlags = VOBJECT_CREATE_FROMFILE;
				FilenameForBPP(const_cast<STR>(file), wanted.ImageFile);
				there = AddVideoObject(&wanted, &object) != FALSE;
			}
			catch (...) {}
			if (!there)
			{
				std::fprintf(stderr, "[co-op client] stock's picture %s could not be loaded\n", file);
				std::fflush(stderr);
			}
		}
		HVOBJECT picture = nullptr;
		return there && GetVideoObject(&picture, object) && picture && picture->pETRLEObject && picture->usNumberOfObjects
			? picture : nullptr;
	}
};
Picture Figures{"INTERFACE\\pos2.sti"}, FiguresAlternate{"INTERFACE\\pos2_alternate.sti"};
Picture SpeechPanel{"INTERFACE\\communicationpopup_2.sti"};
Picture Hilite640{"INTERFACE\\hilite.sti"}, Hilite800{"INTERFACE\\hilite_800x600.sti"}, Hilite1024{"INTERFACE\\hilite_1024x768.sti"};

template <std::size_t Units>
void Copy(const wchar_t* text, CHAR16 (&output)[Units]) noexcept
{
	const std::size_t length = text ? (std::min)(std::wcslen(text), Units - 1) : 0;
	if (length) std::copy(text, text + length, output);
	output[length] = L'\0';
}
// Stock's words with a name in place of their one %s.
std::wstring Named(const wchar_t* format, const wchar_t* name)
{
	std::wstring text = format ? format : L"";
	const std::size_t at = text.find(L"%s");
	if (at != std::wstring::npos) text.replace(at, 2, name ? name : L"");
	return text;
}
void Note(const wchar_t* text) noexcept
{
	if (text && *text) BeginFullEngineCoopClientMapNote(text, FullEngineCoopClientMessageClock());
}

// ---- The voices.

CoopClientSayings Heard;
std::uint64_t HeardChanges = 0;
bool HeardKnown = false;
std::deque<CoopVehicleSaying> Answers;   // what Skyrider answers to this player alone

struct Voice
{
	bool speaking = false, drawn = false;
	CoopVehicleSaying line;
	UINT32 sound = NO_SAMPLE;
	std::uint64_t since = 0;
	INT32 box = -1;
	UINT16 boxWidth = 0, boxHeight = 0;
	UINT32 face = 0;
	int faceOf = -1;
	bool faceLoaded = false;
	std::int32_t x = 0, y = 0, width = 0, height = 0;
};
Voice Talk;
// Tactical/Dialogue Control.cpp: a record of the quotes, and how long words without a sound stay.
constexpr UINT32 QuoteRecord = 480, MillisecondsPerLetter = 60, ShortestLine = 2000;

void EndTalk() noexcept
{
	if (Talk.sound != NO_SAMPLE && SoundIsPlaying(Talk.sound)) (void)SoundStop(Talk.sound);
	if (Talk.box != -1) (void)RemoveMercPopupBoxFromIndex(static_cast<UINT32>(Talk.box));
	Talk.sound = NO_SAMPLE;
	Talk.box = -1;
	Talk.speaking = Talk.drawn = false;
}

void BeginTalk(CoopVehicleSaying line)
{
	EndTalk();
	Talk.line = std::move(line);
	Talk.speaking = true;
	Talk.since = FullEngineCoopClientMessageClock();
	if (!gGameSettings.fOptions[TOPTION_SPEECH]) return;
	CHAR8 wanted[64] = {}, found[164] = {};
	std::snprintf(wanted, sizeof(wanted), "NPC_SPEECH\\%03u_%03u", unsigned(Talk.line.voice), unsigned(Talk.line.quote));
	if (SoundFileExists(wanted, found)) Talk.sound = PlayJA2GapSample(found, RATE_11025, HIGHVOLUME, 1, MIDDLEPAN, nullptr);
}

bool TalkOver() noexcept
{
	if (Talk.sound != NO_SAMPLE) return !SoundIsPlaying(Talk.sound);
	const std::uint64_t stays = (std::max)(std::uint64_t{ShortestLine}, Talk.line.text.size() * std::uint64_t{MillisecondsPerLetter});
	return FullEngineCoopClientMessageClock() >= Talk.since + stays;
}

// Skyrider answers the player who plots for him; the other player hears nothing of it.
void Skyrider(std::uint16_t quote)
{
	const CoopHelicopter* const heli = Helicopter();
	if (!heli) return;
	CoopVehicleSaying line;
	line.quote = quote;
	line.voice = heli->pilotVoice;
	line.face = heli->pilotFace;
	line.name = heli->pilotName;
	CHAR8 file[64] = {};
	std::snprintf(file, sizeof(file), "NPCDATA\\%03u.EDT", unsigned(line.voice));
	CHAR16 words[QuoteRecord / 2 + 1] = {};
	if (FileExists(file) && LoadEncryptedDataFromFile(file, words, quote * QuoteRecord, QuoteRecord)) line.text = words;
	// He does not say the same thing twice in a row.
	if (Talk.speaking && Talk.line.quote == quote && Talk.line.voice == line.voice) return;
	Answers.clear();
	Answers.push_back(std::move(line));
}

// ---- The message box.

FullEngineCoopClientMapMessage Box;
std::wstring OwnWords;                  // why the helicopter does not fly, with OK
std::uint32_t Answered = 0, Shown = 0;  // the question just answered, and the one on screen
std::int32_t Pressed = -1;
bool BoxWholeScreen = false;

const CoopVehicleQuestion* Question() noexcept
{
	return PageKnown && Page.question.number && Page.question.number != Answered ? &Page.question : nullptr;
}

std::wstring QuestionWords(const CoopVehicleQuestion& question)
{
	if (question.kind != CoopVehicleQuestionKind::WaldoRepair) return Words.kickOut ? Words.kickOut : L"";
	// "Do you want %s to start repairs? It will cost $%d, ... for around %d hour(s)."
	std::wstring text = Named(Words.repairOffer, question.who.c_str());
	for (const std::uint32_t value : {question.price, std::uint32_t(question.hours)})
	{
		const std::size_t at = text.find(L"%d");
		if (at != std::wstring::npos) text.replace(at, 2, std::to_wstring(value));
	}
	return text;
}

void AnswerBox(bool yes) noexcept
{
	Pressed = -1;
	if (!Shown)
	{
		OwnWords.clear();
		return;
	}
	CoopBookWriter order;
	// An order that can't leave now keeps the box.
	if (WriteCoopVehicleAnswer(Shown, yes, order) && SendCoopClientBookOrder(CoopVehicleAnswerOrder, order)) Answered = Shown;
}

// ---- The plot for the helicopter.

FullEngineCoopClientMapHelicopter Plot;
using Say = FullEngineCoopClientMapHelicopter::Say;
using Way = FullEngineCoopClientMapHelicopter::Way;
std::uint64_t LastStart = 0;

// A search each, so they are kept until the airspace changes.
std::unordered_map<std::uint32_t, Way> Legs;
std::array<std::uint8_t, 32> LegsAir{};

bool Leg(CoopVehicleSector from, CoopVehicleSector to, Way& way)
{
	const std::uint32_t key = std::uint32_t(from.x) << 24 | std::uint32_t(from.y) << 16 | std::uint32_t(to.x) << 8 | to.y;
	auto found = Legs.find(key);
	if (found == Legs.end())
	{
		if (Legs.size() > 4096) Legs.clear();
		// Stock's own search for somebody who flies: it goes round the enemy's air where that is shorter.
		GROUP group{};
		group.ubGroupID = 1;
		group.usGroupTeam = OUR_TEAM;
		group.fVehicle = TRUE;
		group.ubTransportationMask = AIR;
		group.ubSectorX = from.x;
		group.ubSectorY = from.y;
		StrategicPathDirections path;
		Way leg;
		if (QueryStrategicPathWithoutUi(group, to.x, to.y, path))
			for (std::size_t step = 0; step < path.count; ++step)
			{
				switch (path.directions[step])
				{
					case 0: --from.y; break;
					case 2: ++from.x; break;
					case 4: ++from.y; break;
					case 6: --from.x; break;
					default: from = {}; break;
				}
				if (!from.valid()) break;
				leg.push_back(from);
			}
		if (leg.empty() || leg.back() != to) leg.clear();
		found = Legs.emplace(key, std::move(leg)).first;
	}
	way = found->second;
	return !way.empty();
}

// The client's own airspace, which the search asks.
void TakeAirspace(const CoopHelicopter& heli)
{
	if (heli.enemyAir == LegsAir && !Legs.empty()) return;
	Legs.clear();
	LegsAir = heli.enemyAir;
	for (std::uint8_t y = 1; y <= 16; ++y)
		for (std::uint8_t x = 1; x <= 16; ++x)
		{
			auto& air = StrategicMap[CALCULATE_STRATEGIC_INDEX(x, y)].usAirType;
			if (heli.unsafe({x, y})) air |= AIRSPACE_ENEMY_ACTIVE;
			else air &= ~AIRSPACE_ENEMY_ACTIVE;
		}
}

// ExplainWhySkyriderCantFly.
void Explain(const CoopHelicopter& heli)
{
	using Why = CoopHelicopterGrounded;
	switch (heli.grounded)
	{
		case Why::OwedMoney: Skyrider(OWED_MONEY_TO_SKYRIDER); break;
		case Why::ReturningToBase: Skyrider(RETURN_TO_BASE); break;
		case Why::EnemiesInSector: Skyrider(CHOPPER_NOT_ACCESSIBLE); break;
		case Why::DrassenDisloyal: Skyrider(DOESNT_WANT_TO_FLY); break;
		case Why::UnderRepair: OwnWords = Words.repairing ? Words.repairing : L""; break;
		case Why::TooDamaged: Skyrider(HELI_TOO_DAMAGED_TO_FLY); break;
		case Why::OutOfFuel: OwnWords = Words.outOfRange ? Words.outOfRange : L""; break;
		case Why::No:
		case Why::Unavailable: break;
	}
}

void Take(const FullEngineCoopClientMapHelicopter::Answer& answer)
{
	const CoopHelicopter* const heli = Helicopter();
	const bool silent = gGameSettings.fOptions[TOPTION_SILENT_SKYRIDER] != FALSE;
	switch (answer.say)
	{
		case Say::Nothing: break;
		case Say::EmptyHelp: OwnWords = Words.emptyHelp ? Words.emptyHelp : L""; break;
		case Say::Hi: if (!silent) Skyrider(SKYRIDER_SAYS_HI); break;
		case Say::WhyNot: if (heli) Explain(*heli); break;
		case Say::ClickAgain: Note(Words.clickAgain); break;
		case Say::EnemyAirspace:
			if (!silent) Skyrider(HELI_PATH_THROUGH_ENEMEY_AIRSPACE);
			Note(Words.clickAgain);
			break;
		case Say::TooFar: Skyrider(DESTINATION_TOO_FAR); break;
		case Say::Unchanged: Note(Words.unchanged); break;
		case Say::Canceled: Note(Words.canceled); break;
		case Say::Shortened: Note(Words.shortened); break;
	}
	if (answer.order.empty()) return;
	CoopBookWriter order;
	// He confirms the way himself, once the server has let him fly it.
	if (!WriteCoopHelicopterFlight(answer.order, order) || !SendCoopClientBookOrder(CoopHelicopterFlyOrder, order))
		Note(Words.unchanged);
}

// Stock's arrows (TracePathRoute).
void DrawWay(const Way& way)
{
	if (way.size() < 2) return;
	std::vector<PathSt> nodes(way.size());
	for (std::size_t step = 0; step < way.size(); ++step)
	{
		nodes[step] = PathSt{};
		nodes[step].uiSectorId = CALCULATE_STRATEGIC_INDEX(way[step].x, way[step].y);
		nodes[step].fSpeed = NORMAL_MVT;
		nodes[step].pPrev = step ? &nodes[step - 1] : nullptr;
		nodes[step].pNext = step + 1 < way.size() ? &nodes[step + 1] : nullptr;
	}
	TracePathRoute(FALSE, TRUE, nodes.data());
}

// HandleBlitOfSectorLocatorIcon in red.
void DrawPointed(CoopVehicleSector sector)
{
	const bool large = isWidescreenUI() || iResolution >= _1024x768;
	HVOBJECT const picture = (large ? Hilite1024 : iResolution >= _800x600 ? Hilite800 : Hilite640).get();
	constexpr std::uint64_t Frames = 13, FrameTime = 80;
	if (!picture || picture->usNumberOfObjects < Frames) return;
	INT16 x = 0, y = 0;
	GetScreenXYFromMapXY(sector.x, sector.y, &x, &y);
	(void)BltVideoObject(FRAME_BUFFER, picture, static_cast<UINT16>(FullEngineCoopClientMessageClock() / FrameTime % Frames),
		(std::max)(int(x), int(UI_MAP.GridSize.iX)), (std::max)(y - 1, int(UI_MAP.GridSize.iY)), VO_BLT_SRCTRANSPARENCY, nullptr);
}

// DisplayDistancesForHelicopter.
void DrawFigures(const CoopHelicopter& heli, const FullEngineCoopClientMapHelicopter::Figures& figures, MapSector mouse,
	const std::int32_t* balance)
{
	HVOBJECT const picture = (heli.slowRefuel ? FiguresAlternate : Figures).get();
	if (!picture) return;
	const UINT16 frame = isWidescreenUI() || iResolution >= _1024x768 ? 2 : iResolution >= _800x600 ? 1 : 0;
	if (frame >= picture->usNumberOfObjects) return;
	const int left = UI_MAP.HeliETA.PopupBox.x;
	const int top = mouse.valid() && mouse.y >= 13 ? UI_MAP.HeliETA.Upper_Popup_Y : UI_MAP.HeliETA.PopupBox.y;
	(void)BltVideoObject(FRAME_BUFFER, picture, frame, left, top, VO_BLT_SRCTRANSPARENCY, nullptr);
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	SetFont(MAP_FONT);
	SetFontBackground(FONT_BLACK);
	const auto& texts = i18n::GetCompiledTextPack();
	const auto unit = [&texts](std::size_t which) { return std::wstring(texts.text(i18n::TextTableKey::TimeUnits, which)); };
	const bool tooDear = balance && std::int64_t(figures.cost) > *balance;
	const bool stranded = figures.fuel < figures.refuel;
	const std::array<std::wstring, 8> values{std::to_wstring(figures.sectors), std::to_wstring(figures.safe),
		std::to_wstring(figures.unsafe), Words.money ? Words.money(static_cast<std::int32_t>(figures.cost)) : std::to_wstring(figures.cost),
		std::to_wstring(figures.minutes / 60) + unit(0) + L" " + std::to_wstring(figures.minutes % 60) + unit(1),
		std::to_wstring(Aboard(heli)), std::to_wstring(figures.fuel), std::to_wstring(figures.refuel)};
	const int line = GetFontHeight(MAP_FONT);
	for (std::size_t row = 0; row < values.size(); ++row)
	{
		const int y = top + 5 + static_cast<int>(row) * line;
		CHAR16 text[64];
		SetFontForeground(FONT_LTGREEN);
		Copy(Words.figures[row], text);
		mprintf(left + 5, y, L"%ls", text);
		Copy(values[row].c_str(), text);
		INT16 x = 0, unused = 0;
		FindFontRightCoordinates(static_cast<INT16>(left + 5), static_cast<INT16>(y), static_cast<INT16>(UI_MAP.HeliETA.PopupBox.width),
			0, text, MAP_FONT, &x, &unused);
		if ((row == 3 && tooDear) || (row >= 6 && stranded)) SetFontForeground(FONT_LTRED);
		mprintf(x, y, L"%ls", text);
	}
	SetFontForeground(FONT_LTGREEN);
}

// ---- The Vehicle line of the assignment menu.

constexpr auto VehicleBox = static_cast<Assign::Box>(200);   // no box of the menu's own
TacticalEntityId MenuOf{};                                   // whose box of vehicles is open
std::vector<std::uint8_t> MenuVehicles;
std::vector<std::wstring> MenuLines;
std::uint8_t Ordered = 0;

// The menu's line for vehicles, or -1 where stock has none.
std::int32_t VehicleLine(Assign::Box box) noexcept
{
	return box == Assign::Box::Main ? std::int32_t(Assign::Vehicle) : box == Assign::Box::Epc ? std::int32_t(Assign::EpcVehicle) : -1;
}
const wchar_t* VehicleName(std::uint8_t type) noexcept
{
	return type < NUM_PROFILES ? gNewVehicle[type].NewVehicleStrings : L"";
}
// CanCharacterVehicle and IsThisVehicleAccessibleToSoldier: what stands ready where the merc is.
std::vector<std::uint8_t> Reachable(const CoopCampaignTeamMember& member)
{
	using Team = FullEngineCoopClientMapTeam;
	std::vector<std::uint8_t> ids;
	const int assignment = member.assignment;
	if (!PageKnown || member.vehicleActor || member.life < 15 || member.betweenSectors || member.z || assignment == Team::Pow ||
		assignment == Team::InTransit || assignment == Team::Dead || assignment == Team::Concealed || assignment == Team::GatherIntel ||
		assignment == Team::MiniEvent || assignment == Team::RebelCommand) return ids;
	for (const CoopVehicle& one : Page.vehicles)
		if (one.usable && !one.destroyed && !one.between && !one.z && one.x == member.x && one.y == member.y) ids.push_back(one.id);
	return ids;
}
}

const CoopVehiclesPage* CoopClientVehicles() noexcept
{
	return PageKnown ? &Page : nullptr;
}

bool TakeCoopClientAirspaceWish() noexcept
{
	return std::exchange(AirspaceWish, false);
}

void ServeCoopClientVehicles(const CoopClientVehicleWords& words) noexcept
{
	try
	{
		Words = words;
		const CoopBookPage* const page = CoopClientBookPage(Chapter, 0);
		const std::uint64_t changes = CoopClientBookChanges(Chapter);
		if (changes != PageChanges || PageKnown != (page != nullptr))
		{
			PageChanges = changes;
			const bool pointed = !Page.helicopter.pointed.empty();
			CoopVehiclesPage read;
			PageKnown = page && ReadCoopVehiclesPage(page->bytes, read);
			Page = PageKnown ? std::move(read) : CoopVehiclesPage{};
			AirspaceWish = !Page.helicopter.pointed.empty() && (AirspaceWish || !pointed);
			if (!page) Answered = 0;
		}
		const CoopHelicopter* const heli = Helicopter();
		if (heli) TakeAirspace(*heli);
		else OwnWords.clear();
		if (Plot.follow(heli)) EndFullEngineCoopClientMapNote(FullEngineCoopClientMapNoteEnd::Input);

		const CoopBookPage* const sayings = CoopClientBookPage(Chapter, 1);
		if (!sayings)
		{
			Heard.follow(nullptr);
			HeardKnown = false;
		}
		else if (!HeardKnown || HeardChanges != changes)
		{
			std::vector<CoopVehicleSaying> lines;
			if (ReadCoopVehicleSayings(sayings->bytes, lines)) Heard.follow(&lines);
			HeardKnown = true;
			HeardChanges = changes;
		}
		if (Talk.speaking && TalkOver()) EndTalk();
		// What he answers now goes before what somebody said a while ago.
		CoopVehicleSaying next;
		if (!Answers.empty())
		{
			next = std::move(Answers.front());
			Answers.pop_front();
			BeginTalk(std::move(next));
		}
		else if (!Talk.speaking && Heard.take(next)) BeginTalk(std::move(next));
	}
	catch (...) {}
}

void CloseCoopClientVehicleMenu() noexcept
{
	MenuOf = {};
}

void ShowCoopClientVehicleMenu(const Assign& menu, const CoopCampaignTeamMember& member, const FullEngineCoopClientMapAssignHit& mouse,
	FullEngineCoopClientMapAssignView& view) noexcept
{
	try
	{
		const std::int32_t line = VehicleLine(menu.first());
		auto ids = Reachable(member);
		if (line < 0 || ids.empty() || !(MenuOf == member.actor) || menu.second() != Assign::Box::None) MenuOf = {};
		if (line < 0 || ids.empty()) return;
		auto& first = view.boxes[0];
		first.shaded &= ~(std::uint64_t{1} << line);
		if (mouse.box == menu.first() && mouse.line == line && menu.second() == Assign::Box::None) first.highlight = line;
		if (!MenuOf.valid()) return;
		auto& box = view.boxes[1];
		if (ids.size() + 1 > box.lines.size()) ids.resize(box.lines.size() - 1);
		MenuVehicles = std::move(ids);
		MenuLines.clear();
		for (const std::uint8_t id : MenuVehicles) MenuLines.push_back(VehicleName(Page.find(id)->type));
		MenuLines.push_back(Words.cancel ? Words.cancel : L"");
		box = {};
		box.kind = VehicleBox;
		box.lineCount = MenuLines.size();
		for (std::size_t at = 0; at < MenuLines.size(); ++at) box.lines[at] = MenuLines[at].c_str();
		box.highlight = mouse.box == VehicleBox ? mouse.line : -1;
		view.parentLine = line;
		first.highlight = line;
	}
	catch (...)
	{
		MenuOf = {};
	}
}

bool ClickCoopClientVehicleMenu(const Assign& menu, const CoopCampaignTeamMember& member, const FullEngineCoopClientMapAssignHit& hit,
	bool right, bool& done) noexcept
{
	done = false;
	try
	{
		if (MenuOf.valid() && MenuOf == member.actor)
		{
			if (hit.box == VehicleBox && hit.line >= 0)
			{
				// VehicleMenuBtnCallback takes the left button only.
				if (right) return true;
				const auto at = static_cast<std::size_t>(hit.line);
				if (at >= MenuVehicles.size())
				{
					MenuOf = {};
					return true;
				}
				const CoopVehicle* const one = PageKnown ? Page.find(MenuVehicles[at]) : nullptr;
				if (!one) return true;
				if (one->aboard() >= one->seats && one->seatOf(member.actor) == CoopVehicle::NoSeat)
				{
					Note(Named(Words.full, VehicleName(one->type)).c_str());
					done = true;
				}
				else
				{
					CoopBookWriter order;
					done = WriteCoopVehicleBoarding({member.actor, one->id}, order) && SendCoopClientBookOrder(CoopVehicleBoardOrder, order);
					if (done) Ordered = one->type;
				}
				return true;
			}
			if (hit.box == menu.first() && hit.line >= 0)
			{
				// The first box waits under this one; its right button closes this one.
				if (right) MenuOf = {};
				return true;
			}
			MenuOf = {};
			return false;
		}
		const std::int32_t line = VehicleLine(menu.first());
		if (right || line < 0 || hit.box != menu.first() || hit.line != line || menu.second() != Assign::Box::None ||
			Reachable(member).empty()) return false;
		MenuOf = member.actor;
		return true;
	}
	catch (...)
	{
		return false;
	}
}

bool CoopClientHelicopterPlotting() noexcept { return Plot.plotting(); }
bool CoopClientHelicopterConfirming() noexcept { return Plot.confirming(); }
MapSector CoopClientHelicopterEnd() noexcept
{
	const CoopVehicleSector end = Plot.end();
	return {end.x, end.y};
}

void CancelCoopClientHelicopterPlot() noexcept
{
	if (!Plot.plotting()) return;
	Plot.cancel();
	EndFullEngineCoopClientMapNote(FullEngineCoopClientMapNoteEnd::Input);
}

bool ClickCoopClientHelicopter(MapSector sector, bool right, bool airspace) noexcept
{
	try
	{
		const CoopHelicopter* const heli = Helicopter();
		const CoopVehicleSector clicked{sector.x, sector.y};
		if (!heli) return false;
		if (!Plot.plotting())
		{
			if (right || !airspace || clicked != FullEngineCoopClientMapHelicopter::Over(*heli)) return false;
			// As stock, a quick second click on him is none.
			const std::uint64_t now = FullEngineCoopClientMessageClock();
			if (LastStart && now < LastStart + 400) return true;
			LastStart = now;
			Take(Plot.start(heli, Aboard(*heli)));
			return true;
		}
		if (!right && !IsTheCursorAllowedToHighLightThisSector(sector.x, sector.y)) return true;
		const auto answer = right ? Plot.rightClick(*heli, clicked) : Plot.leftClick(*heli, clicked, Leg);
		if (!Plot.plotting()) EndFullEngineCoopClientMapNote(FullEngineCoopClientMapNoteEnd::Input);
		Take(answer);
		return answer.taken;
	}
	catch (...)
	{
		return Plot.plotting();
	}
}

bool CoopClientHelicopterCarries(TacticalEntityId merc) noexcept
{
	const CoopHelicopter* const heli = Helicopter();
	const CoopVehicle* const aboard = heli ? Page.carrying(merc) : nullptr;
	return aboard && aboard->id == heli->vehicle;
}

bool StartCoopClientHelicopterPlot(TacticalEntityId merc) noexcept
{
	try
	{
		if (!CoopClientHelicopterCarries(merc)) return false;
		const CoopHelicopter* const heli = Helicopter();
		const CoopVehicle* const aboard = Page.carrying(merc);
		Take(Plot.start(heli, aboard->aboard()));
		return true;
	}
	catch (...)
	{
		return false;
	}
}

void RenderCoopClientHelicopter(MapSector mouse, bool airspace, const std::int32_t* balance) noexcept
{
	const CoopHelicopter* const heli = Helicopter();
	if (!heli) return;
	try
	{
		ClipBlitsToMapViewRegion();
		for (const CoopVehicleSector sector : heli->pointed) DrawPointed(sector);
		if (!Plot.plotting())
		{
			if (airspace) DrawWay(heli->way);
			RestoreClipRegionToFullScreen();
			return;
		}
		const CoopVehicleSector over = mouse.valid() && IsTheCursorAllowedToHighLightThisSector(mouse.x, mouse.y)
			? CoopVehicleSector{mouse.x, mouse.y} : CoopVehicleSector{};
		const auto figures = Plot.figures(*heli, over, Leg);
		DrawWay(figures.way);
		RestoreClipRegionToFullScreen();
		DrawFigures(*heli, figures, mouse, balance);
	}
	catch (...)
	{
		RestoreClipRegionToFullScreen();
	}
}

void RenderCoopClientVehicleBox(bool wholeScreen) noexcept
{
	try
	{
		const CoopVehicleQuestion* const question = Question();
		// A new question needs a press of its own.
		if (Shown != (question ? question->number : 0)) Pressed = -1;
		Shown = question ? question->number : 0;
		const std::wstring words = question ? QuestionWords(*question) : OwnWords;
		if (words.empty())
		{
			if (!Box.drawn().shown) return;
			Box.render(nullptr);
			// Redraw the tactical world it stood over.
			if (BoxWholeScreen) SetRenderFlags(RENDER_FLAG_FULL);
			return;
		}
		FullEngineCoopClientMapMessageView view;
		view.text = words.c_str();
		view.buttons = {question ? Words.yes : Words.ok, question ? Words.no : nullptr};
		view.buttonCount = question ? 2 : 1;
		view.pressed = Pressed;
		view.wholeScreen = wholeScreen;
		Box.render(&view);
		BoxWholeScreen = wholeScreen;
	}
	catch (...) {}
}

bool CoopClientVehicleBoxShown() noexcept
{
	return Box.drawn().shown;
}

void AnswerCoopClientVehicleBox(const InputAtom& event) noexcept
{
	if (!Box.drawn().shown) return;
	if (event.usEvent == KEY_DOWN)
	{
		const UINT32 key = event.usParam;
		if (key == ENTER || (Shown ? key == 'y' : key == 'o')) AnswerBox(true);
		else if (key == ESC || key == 'n') AnswerBox(false);
		return;
	}
	const std::int32_t button = Box.buttonAt(static_cast<std::int32_t>(_EvMouseX(&event)), static_cast<std::int32_t>(_EvMouseY(&event)));
	if (event.usEvent == LEFT_BUTTON_DOWN) Pressed = button;
	else if (event.usEvent == LEFT_BUTTON_UP)
	{
		const std::int32_t pressed = Pressed;
		Pressed = -1;
		if (button >= 0 && button == pressed) AnswerBox(button == 0);
	}
}

void RenderCoopClientSpeech(bool shown) noexcept
{
	if (!shown || !Talk.speaking)
	{
		Talk.drawn = false;
		return;
	}
	try
	{
		HVOBJECT const panel = SpeechPanel.get();
		if (!panel) return;
		// HandleExternNPCSpeechFace and RenderFaceOverlay: the panel, the name and the small face.
		Talk.x = Talk.line.x + xResOffset;
		Talk.y = Talk.line.y + yResOffset;
		Talk.width = panel->pETRLEObject[0].usWidth;
		Talk.height = panel->pETRLEObject[0].usHeight;
		(void)BltVideoObject(FRAME_BUFFER, panel, 0, Talk.x, Talk.y, VO_BLT_SRCTRANSPARENCY, nullptr);
		SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
		SetFont(BLOCKFONT2);
		SetFontBackground(FONT_MCOLOR_BLACK);
		SetFontForeground(FONT_MCOLOR_LTGRAY);
		CHAR16 name[MaximumCoopSayingName + 1];
		Copy(Talk.line.name.c_str(), name);
		mprintf(Talk.x + 9 + (73 - StringPixLength(name, BLOCKFONT2)) / 2, Talk.y + 55 + (9 - GetFontHeight(BLOCKFONT2)) / 2, L"%ls", name);
		if (Talk.faceOf != Talk.line.face)
		{
			if (Talk.faceLoaded) (void)DeleteVideoObjectFromIndex(Talk.face);
			VOBJECT_DESC wanted{};
			wanted.fCreateFlags = VOBJECT_CREATE_FROMFILE;
			char file[32];
			std::snprintf(file, sizeof(file), "FACES\\%02u.sti", unsigned(Talk.line.face));
			FilenameForBPP(file, wanted.ImageFile);
			Talk.faceOf = Talk.line.face;
			Talk.faceLoaded = false;
			Talk.faceLoaded = AddVideoObject(&wanted, &Talk.face) != FALSE;
		}
		HVOBJECT face = nullptr;
		if (Talk.faceLoaded && GetVideoObject(&face, Talk.face) && face && face->usNumberOfObjects)
			(void)BltVideoObject(FRAME_BUFFER, face, 0, Talk.x + 14, Talk.y + 6, VO_BLT_SRCTRANSPARENCY, nullptr);
		Talk.drawn = true;
		if (!gGameSettings.fOptions[TOPTION_SUBTITLES] || Talk.line.text.empty()) return;
		// DisplayTextForExternalNPC: the words beside the panel.
		if (Talk.box == -1)
		{
			CHAR16 words[MaximumCoopSayingText + 3];
			Copy((L"\"" + Talk.line.text + L"\"").c_str(), words);
			Talk.box = PrepareMercPopupBox(-1, BASIC_MERC_POPUP_BACKGROUND, BASIC_MERC_POPUP_BORDER, words, 200, 0, 0, 0, &Talk.boxWidth,
				&Talk.boxHeight);
		}
		if (Talk.box == -1) return;
		if (!RenderMercPopUpBoxFromIndex(Talk.box, static_cast<INT16>(Talk.x + 97), static_cast<INT16>(Talk.y), FRAME_BUFFER))
		{
			// Another screen released the popup boxes: prepare it again next frame.
			Talk.box = -1;
			return;
		}
		Talk.width = 97 + Talk.boxWidth;
		Talk.height = (std::max)(Talk.height, std::int32_t(Talk.boxHeight));
	}
	catch (...) {}
}

bool ClickCoopClientSpeech(const InputAtom& event) noexcept
{
	const bool release = event.usEvent == LEFT_BUTTON_UP || event.usEvent == RIGHT_BUTTON_UP;
	if (!Talk.drawn || (!release && event.usEvent != LEFT_BUTTON_DOWN && event.usEvent != RIGHT_BUTTON_DOWN)) return false;
	const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	if (x < Talk.x || x >= Talk.x + Talk.width || y < Talk.y || y >= Talk.y + Talk.height) return false;
	if (release) EndTalk();
	return true;
}

bool TakeCoopClientVehicleAnswer(const CoopBookAnswer& answer)
{
	// The question stands again when the answer never got there.
	if (answer.kind == CoopVehicleAnswerOrder && answer.outcome != CoopBookOutcome::Applied) Answered = 0;
	if (answer.outcome != CoopBookOutcome::Refused) return false;
	const auto why = static_cast<CoopVehicleRefusal>(answer.detail);
	const CoopHelicopter* const heli = Helicopter();
	if (answer.kind == CoopVehicleBoardOrder && why == CoopVehicleRefusal::Full)
	{
		Note(Named(Words.full, VehicleName(Ordered)).c_str());
		return true;
	}
	if (answer.kind != CoopHelicopterFlyOrder || !heli) return false;
	if (why == CoopVehicleRefusal::TooFar)
	{
		Skyrider(DESTINATION_TOO_FAR);
		return true;
	}
	if (why != CoopVehicleRefusal::Grounded || heli->grounded == CoopHelicopterGrounded::No) return false;
	Explain(*heli);
	return true;
}
