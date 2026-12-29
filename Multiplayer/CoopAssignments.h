#ifndef MULTIPLAYER_COOP_ASSIGNMENTS_H
#define MULTIPLAYER_COOP_ASSIGNMENTS_H

#include "CoopBook.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// The chapter Assignments of the shared book (CoopBook.h): what stock's assignment
// menu offers a merc now, line by line as the server works it out, and the questions
// stock asks the player about assignments later on.
//
// Page 0 holds the questions that wait for an answer, the oldest first. Every page
// after it holds one merc's menu. The two orders are a line of the menu (CoopAssignOrder)
// and the answer to a question (CoopAssignReply).
namespace CoopSession
{
// Stock's boxes. Main and Epc carry only the lines this chapter decides about; the
// squad, militia and remove boxes are not here.
enum class CoopAssignBox : std::uint8_t
{
	None = 0, Main, Epc, Training, Attribute, Repair, Snitch, SnitchToggle, SnitchSector, Spy, MoveItems,
	Facility, FacilityWork, Prisoners, Disease, Vehicle,
	Last = Vehicle
};
// Stock's line colours: usable, could but for something, can't.
enum class CoopAssignShade : std::uint8_t { Green = 0, Yellow, Gray, Last = Gray };
enum class CoopAssignAct : std::uint8_t
{
	Nothing = 0,
	// Closes the box the line is in.
	Close,
	// Opens the box with the number `opens` beside it.
	Open,
	Order,
	Last = Order
};

// What a line asks the server for. a, b and c say which.
enum class CoopAssignWork : std::uint8_t
{
	None = 0,
	Doctor, Patient,
	RepairItems,
	RepairVehicle,    // a: the vehicle
	RepairSam, RepairRobot,
	TrainSelf,        // a: stock's stat
	TrainWorkers,
	TrainTeammate,    // a: stock's stat
	TrainByOther,     // a: stock's stat
	RadioScan,
	SnitchOn, SnitchOff, SnitchCalmOn, SnitchCalmOff,
	Propaganda, Rumours,
	SpyConceal, SpyIntel,
	MoveItems,        // a: the sector they come from (0 to 255), b: 1 leaves militia gear
	Fortify, Administration, Exploration,
	Facility,         // a: the facility, b: stock's FAC_ work, c: the vehicle + 1 to repair
	Interrogate,      // a: stock's PRISONER_MENU_ line
	Diagnose, TreatSector, Bury,
	// Not on a menu: the YES to what the server asked.
	PayFacilityDebt,
	Operate,          // a: 1 = on this patient, 0 = by this doctor on everybody; b: 1 = with a blood bag
	BoardVehicle,     // a: the vehicle
	Last = BoardVehicle
};

struct CoopAssignLine
{
	// The line's number in stock's box: only the main and the EPC box leave lines out.
	std::uint8_t place = 0;
	CoopAssignShade shade = CoopAssignShade::Gray;
	CoopAssignAct act = CoopAssignAct::Nothing;
	std::uint8_t opens = 0;
	CoopAssignWork work = CoopAssignWork::None;
	std::uint8_t a = 0, b = 0, c = 0;
	// Stock's words; empty in the main and the EPC box.
	std::wstring text;

	bool operator==(const CoopAssignLine& other) const
	{
		return place == other.place && shade == other.shade && act == other.act && opens == other.opens &&
			work == other.work && a == other.a && b == other.b && c == other.c && text == other.text;
	}
};

struct CoopAssignBoxPage
{
	CoopAssignBox kind = CoopAssignBox::None;
	// Tells two boxes of one kind apart: the facility, or whose stats they are.
	std::uint8_t key = 0;
	std::vector<CoopAssignLine> lines;

	bool operator==(const CoopAssignBoxPage& other) const
	{
		return kind == other.kind && key == other.key && lines == other.lines;
	}
};

struct CoopAssignMenu
{
	TacticalEntityId merc{};
	std::uint8_t x = 0, y = 0, z = 0;
	// The first is the main or the EPC box.
	std::vector<CoopAssignBoxPage> boxes;

	bool operator==(const CoopAssignMenu& other) const
	{
		return merc == other.merc && x == other.x && y == other.y && z == other.z && boxes == other.boxes;
	}
};

inline constexpr std::uint8_t CoopAssignQuestionPage = 0;
inline constexpr std::uint8_t CoopAssignFirstMenuPage = 1;
inline constexpr std::size_t MaximumCoopAssignBoxes = 32;
// A popup box takes 64 lines (a bit per line).
inline constexpr std::size_t MaximumCoopAssignLines = 64;
inline constexpr std::size_t MaximumCoopAssignLineText = 80;

inline void WriteCoopAssignMenu(CoopBookWriter& page, const CoopAssignMenu& menu)
{
	page.u16(menu.merc.slot);
	page.u32(menu.merc.incarnation);
	page.u8(menu.x); page.u8(menu.y); page.u8(menu.z);
	page.u16(static_cast<std::uint16_t>(menu.boxes.size()));
	for (const CoopAssignBoxPage& box : menu.boxes)
	{
		page.u8(static_cast<std::uint8_t>(box.kind));
		page.u8(box.key);
		page.u16(static_cast<std::uint16_t>(box.lines.size()));
		for (const CoopAssignLine& line : box.lines)
		{
			page.u8(line.place);
			page.u8(static_cast<std::uint8_t>(line.shade));
			page.u8(static_cast<std::uint8_t>(line.act));
			page.u8(line.opens);
			page.u8(static_cast<std::uint8_t>(line.work));
			page.u8(line.a); page.u8(line.b); page.u8(line.c);
			page.text(line.text.c_str(), MaximumCoopAssignLineText);
		}
	}
}

// False when the bytes are not a menu, or one whose lines lead nowhere.
inline bool ReadCoopAssignMenu(const std::vector<std::uint8_t>& bytes, CoopAssignMenu& output)
{
	CoopBookReader read(bytes);
	CoopAssignMenu menu;
	menu.merc.slot = read.u16();
	menu.merc.incarnation = read.u32();
	menu.x = read.u8(); menu.y = read.u8(); menu.z = read.u8();
	const std::size_t boxes = read.count(4);
	if (!read.ok() || !menu.merc.valid() || !boxes || boxes > MaximumCoopAssignBoxes) return false;
	menu.boxes.resize(boxes);
	for (std::size_t at = 0; at < boxes; ++at)
	{
		CoopAssignBoxPage& box = menu.boxes[at];
		const std::uint8_t kind = read.u8();
		box.key = read.u8();
		const std::size_t lines = read.count(10);
		if (!read.ok() || !kind || kind > static_cast<std::uint8_t>(CoopAssignBox::Last) || lines > MaximumCoopAssignLines)
			return false;
		box.kind = static_cast<CoopAssignBox>(kind);
		// The first box is the merc's own, and no other is.
		if ((at == 0) != (box.kind == CoopAssignBox::Main || box.kind == CoopAssignBox::Epc)) return false;
		for (std::size_t before = 0; before < at; ++before)
			if (menu.boxes[before].kind == box.kind && menu.boxes[before].key == box.key) return false;
		box.lines.resize(lines);
		for (CoopAssignLine& line : box.lines)
		{
			line.place = read.u8();
			const std::uint8_t shade = read.u8(), act = read.u8();
			line.opens = read.u8();
			const std::uint8_t work = read.u8();
			line.a = read.u8(); line.b = read.u8(); line.c = read.u8();
			line.text = read.text(MaximumCoopAssignLineText);
			if (!read.ok() || line.place >= MaximumCoopAssignLines ||
				shade > static_cast<std::uint8_t>(CoopAssignShade::Last) || act > static_cast<std::uint8_t>(CoopAssignAct::Last) ||
				work > static_cast<std::uint8_t>(CoopAssignWork::Last)) return false;
			line.shade = static_cast<CoopAssignShade>(shade);
			line.act = static_cast<CoopAssignAct>(act);
			line.work = static_cast<CoopAssignWork>(work);
			if ((line.act == CoopAssignAct::Order) != (line.work != CoopAssignWork::None)) return false;
			if (line.act == CoopAssignAct::Open ? line.opens <= at || line.opens >= boxes : line.opens != 0) return false;
		}
	}
	if (!read.done()) return false;
	output = std::move(menu);
	return true;
}

// The order to carry out a line. The sector is the one the player saw the merc in.
struct CoopAssignOrder
{
	TacticalEntityId merc{};
	std::uint8_t x = 0, y = 0, z = 0;
	CoopAssignWork work = CoopAssignWork::None;
	std::uint8_t a = 0, b = 0, c = 0;
	// 0, or the sum the server named in its question plus one: the player agrees to it.
	std::uint32_t agreed = 0;
};
inline constexpr std::uint16_t CoopAssignWorkOrder = CoopBookOrderKind(CoopBookChapter::Assignments, 0);
inline constexpr std::uint16_t CoopAssignReplyOrder = CoopBookOrderKind(CoopBookChapter::Assignments, 1);

inline void WriteCoopAssignOrder(CoopBookWriter& output, const CoopAssignOrder& order)
{
	output.u16(order.merc.slot);
	output.u32(order.merc.incarnation);
	output.u8(order.x); output.u8(order.y); output.u8(order.z);
	output.u8(static_cast<std::uint8_t>(order.work));
	output.u8(order.a); output.u8(order.b); output.u8(order.c);
	output.u32(order.agreed);
}

inline bool ReadCoopAssignOrder(const std::vector<std::uint8_t>& bytes, CoopAssignOrder& output)
{
	CoopBookReader read(bytes);
	CoopAssignOrder order;
	order.merc.slot = read.u16();
	order.merc.incarnation = read.u32();
	order.x = read.u8(); order.y = read.u8(); order.z = read.u8();
	const std::uint8_t work = read.u8();
	order.a = read.u8(); order.b = read.u8(); order.c = read.u8();
	order.agreed = read.u32();
	if (!read.done() || !order.merc.valid() || !work || work > static_cast<std::uint8_t>(CoopAssignWork::Last)) return false;
	order.work = static_cast<CoopAssignWork>(work);
	output = order;
	return true;
}

// What the answer to an order asks next (CoopBookAnswer::detail); its text is stock's
// question then. The sum in it goes back with the YES.
enum class CoopAssignAsk : std::uint8_t
{
	None = 0,
	// "Pay the whole debt?": YES sends PayFacilityDebt.
	FacilityDebt,
	// "It costs so much per hour": YES sends the same order again.
	FacilityCost,
	// The surgery before the assignment starts, which the merc already has: YES sends Operate.
	Surgery,
	// The same with stock's four buttons, the first with a blood bag, the second without.
	SurgeryBloodBag,
	// The interrogator's box of prisoners opens, as in stock.
	Prisoners,
	Last = Prisoners
};
inline constexpr std::uint32_t MaximumCoopAssignSum = 0xFFFFFFu;

constexpr std::uint32_t PackCoopAssignAsk(CoopAssignAsk ask, std::uint32_t sum = 0) noexcept
{
	return static_cast<std::uint32_t>(ask) | ((sum > MaximumCoopAssignSum ? MaximumCoopAssignSum : sum) << 8);
}
constexpr std::uint32_t CoopAssignAskSum(std::uint32_t detail) noexcept { return detail >> 8; }
constexpr CoopAssignAsk CoopAssignAskOf(std::uint32_t detail) noexcept
{
	return (detail & 0xFFu) > static_cast<std::uint32_t>(CoopAssignAsk::Last) ? CoopAssignAsk::None :
		static_cast<CoopAssignAsk>(detail & 0xFFu);
}

// The box with a blood bag has words of its own on its buttons: they follow the question.
inline constexpr wchar_t CoopAssignButtonMark = L'\x1F';
inline std::vector<std::wstring> SplitCoopAssignWords(const std::wstring& text)
{
	std::vector<std::wstring> parts(1);
	for (const wchar_t letter : text)
		if (letter == CoopAssignButtonMark) parts.emplace_back();
		else parts.back().push_back(letter);
	return parts;
}

// A question of stock's for either player, in the same box as in the single-player game.
struct CoopAssignQuestion
{
	std::uint32_t number = 0;
	std::wstring text;
	// None: YES (1) or NO (0). Else the entries of the box's drop-down list, and the
	// answer is the number of one.
	std::vector<std::wstring> choices;

	bool operator==(const CoopAssignQuestion& other) const
	{
		return number == other.number && text == other.text && choices == other.choices;
	}
};
inline constexpr std::size_t MaximumCoopAssignQuestions = 8;
// Stock's drop-down shows eight entries without scrolling.
inline constexpr std::size_t MaximumCoopAssignChoices = 8;

inline void WriteCoopAssignQuestions(CoopBookWriter& page, const std::vector<CoopAssignQuestion>& questions)
{
	page.u16(static_cast<std::uint16_t>(questions.size()));
	for (const CoopAssignQuestion& question : questions)
	{
		page.u32(question.number);
		page.text(question.text.c_str(), MaximumCoopBookAnswerText);
		page.u16(static_cast<std::uint16_t>(question.choices.size()));
		for (const std::wstring& choice : question.choices) page.text(choice.c_str(), MaximumCoopAssignLineText);
	}
}

inline bool ReadCoopAssignQuestions(const std::vector<std::uint8_t>& bytes, std::vector<CoopAssignQuestion>& output)
{
	CoopBookReader read(bytes);
	const std::size_t count = read.count(8);
	if (!read.ok() || count > MaximumCoopAssignQuestions) return false;
	std::vector<CoopAssignQuestion> questions(count);
	for (CoopAssignQuestion& question : questions)
	{
		question.number = read.u32();
		question.text = read.text(MaximumCoopBookAnswerText);
		const std::size_t choices = read.count(2);
		if (!read.ok() || !question.number || question.text.empty() || choices > MaximumCoopAssignChoices) return false;
		for (std::size_t at = 0; at < choices; ++at) question.choices.push_back(read.text(MaximumCoopAssignLineText));
	}
	if (!read.done()) return false;
	output = std::move(questions);
	return true;
}

struct CoopAssignReply
{
	std::uint32_t question = 0;
	std::uint8_t choice = 0;
};

inline void WriteCoopAssignReply(CoopBookWriter& output, const CoopAssignReply& reply)
{
	output.u32(reply.question);
	output.u8(reply.choice);
}

inline bool ReadCoopAssignReply(const std::vector<std::uint8_t>& bytes, CoopAssignReply& output)
{
	CoopBookReader read(bytes);
	CoopAssignReply reply;
	reply.question = read.u32();
	reply.choice = read.u8();
	if (!read.done() || !reply.question) return false;
	output = reply;
	return true;
}
}

#endif
