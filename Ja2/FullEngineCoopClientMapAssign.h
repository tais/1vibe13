#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_ASSIGN_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_ASSIGN_H

#include "FullEngineCoopClientMapTeam.h"

#include <Multiplayer/CoopCampaignTeam.h>

#include <cstddef>
#include <cstdint>

// Stock's assignment menu on the co-op client's team list (S2c), as a pure
// model (mapscreen.cpp TeamListAssignmentRegionBtnCallBack; Assignments.cpp
// CreateAssignmentsBox, CreateEPCBox, CreateMercRemoveAssignBox,
// HandleShadingOfLinesForAssignmentMenus, AssignmentMenuMvtCallBack,
// AssignmentMenuBtnCallback, the training, attribute and repair boxes with
// their shading and callbacks, AssignmentScreenMaskBtnCallback):
// - a left click in a merc's Assignment column opens stock's box beside the
//   list at the merc's row: the main box, an escorted civilian's EPC box, or
//   for the dead and POWs the Remove Merc box. A living merc on the move gets
//   stock's "can't reassign" box instead, a vehicle nothing;
// - the lines shade as stock's do, from the server's own checks in the
//   replicated team: gray can't, yellow could but for the kit. Lines whose
//   assignments the server can't apply yet are gray (Militia until its box
//   comes, and the rest);
// - On Duty (the main or the EPC box's) opens stock's squad box beside it
//   (S2d; CreateSquadBox, HandleShadingOfLinesForSquadMenu,
//   SquadMenuBtnCallback): a squad the merc can join assigns, the merc's own
//   squad closes the menu, any other squad, gray ones too, shows stock's box
//   saying why;
// - Doctor and Patient assign; Train opens the training box, whose Practice
//   opens the attribute box, whose stats assign self-training; Repair (on the
//   surface) opens the repair box, whose Items assigns. A yellow Doctor or
//   Repair line shows stock's "doesn't have a kit" box and the menu stays;
// - a box's Cancel closes it (the main box's closes them all); a right click
//   on the main box closes its submenus, on the training box the attribute
//   box; any click off the boxes, and Esc, close them all.
// The server decides: every assignment is a campaign action it checks again.
// Unlike stock, the menu does not pause the shared clock, so it closes by
// itself when its merc leaves the team, starts moving or changes box.
class FullEngineCoopClientMapAssign
{
public:
	using Member = CoopSession::CoopCampaignTeamMember;
	using Team = CoopSession::CoopCampaignTeam;
	// Stock's ASSIGN_MENU_* lines.
	enum Line : std::uint8_t
	{
		OnDuty, Doctor, Disease, Patient, Vehicle, Repair, RadioScan, Snitch, Train, Militia, MoveItems, Fortify, Spy,
		Administration, Exploration, Facility, Cancel, LineCount
	};
	// Stock's EPC_MENU_*, REMOVE_MERC_* and TRAIN_MENU_* lines; the repair box
	// as the client shows it (stock's Items and Cancel; its vehicle, SAM site
	// and robot lines are not here).
	enum EpcLine : std::uint8_t { EpcOnDuty, EpcPatient, EpcVehicle, EpcUnescort, EpcCancel, EpcLineCount };
	enum RemoveLine : std::uint8_t { RemoveMerc, RemoveCancel, RemoveLineCount };
	enum TrainLine : std::uint8_t { TrainSelf, TrainWorkers, TrainTeammate, TrainByOther, TrainCancel, TrainLineCount };
	enum RepairLine : std::uint8_t { RepairItems, RepairCancel, RepairLineCount };
	// The attribute box: stock's HEALTH..MEDICAL, then Cancel.
	static constexpr std::uint8_t AttributeCancel = CoopSession::CoopCampaignTrainableStats;
	static constexpr std::uint8_t AttributeLineCount = AttributeCancel + 1;
	// The boxes: the first column (main, EPC or Remove), the second (squad,
	// training or repair) and the third (attribute).
	enum class Box : std::uint8_t { None, Main, Epc, Remove, Training, RepairItems, Attribute, Squad };
	// Stock's line colours: FONT_LTGREEN, the secondary FONT_YELLOW, the shaded FONT_GRAY7.
	enum class Shade : std::uint8_t { Green, Yellow, Gray };
	// Stock's OK boxes: pMapErrorString[41], zMarksMapScreenText[19] and [18];
	// the squad box's pMapErrorString[36], [37], [20], [19] and [38].
	enum class Message : std::uint8_t
	{
		None, OnTheMove, NoMedKit, NoRepairKit, SquadMoving, SquadVehicle, SquadTooFar, SquadFull, SquadCannot
	};
	// What a click asks the Screen to send (the server's assignment kinds).
	enum class Kind : std::uint8_t { None = 0, Squad = 1, Doctor = 2, Patient = 3, Repair = 4, TrainSelf = 5 };
	struct Choice
	{
		Kind kind = Kind::None;
		std::uint8_t stat = 0;  // TrainSelf: stock's stat + 1; Squad: the squad + 1
		TacticalEntityId merc{};
		bool send() const noexcept { return kind != Kind::None; }
	};

	// The box stock opens for a merc: none for a vehicle, the Remove box for
	// the dead and POWs, the EPC box for an escorted civilian, else the main box.
	static Box FirstBox(const Member& member) noexcept
	{
		if (member.vehicleActor) return Box::None;
		if (member.life == 0 || member.assignment == FullEngineCoopClientMapTeam::Dead ||
			member.assignment == FullEngineCoopClientMapTeam::Pow) return Box::Remove;
		return member.epc ? Box::Epc : Box::Main;
	}
	// TeamListAssignmentRegionBtnCallBack refuses a living merc between sectors.
	static bool OnTheMove(const Member& member) noexcept
	{
		return !member.vehicleActor && member.life > 0 && member.assignment != FullEngineCoopClientMapTeam::Dead &&
			member.betweenSectors;
	}
	// The squads the squad box lists for the merc (GetLastSquadListedInSquadMenu
	// + 1: the server's results run that far), before its Cancel line.
	static std::uint8_t SquadLines(const Member& member) noexcept
	{
		std::uint8_t lines = 0;
		while (lines < member.squadJoin.size() && member.squadJoin[lines] != CoopSession::CoopCampaignSquadJoin::NotListed)
			++lines;
		return lines;
	}
	static std::uint8_t LineCountOf(Box box, const Member& member) noexcept
	{
		switch (box)
		{
			case Box::Main: return LineCount;
			case Box::Epc: return EpcLineCount;
			case Box::Remove: return RemoveLineCount;
			case Box::Training: return TrainLineCount;
			case Box::RepairItems: return RepairLineCount;
			case Box::Attribute: return AttributeLineCount;
			case Box::Squad: return static_cast<std::uint8_t>(SquadLines(member) + 1);
			default: return 0;
		}
	}
	// The shading functions over the server's checks
	// (HandleShadingOfLinesForAssignmentMenus, ...ForTrainingMenu,
	// ...ForAttributeMenus, ...ForRepairMenu's Items line, ...ForSquadMenu:
	// a squad the merc can join green, one stock can't explain gray, the
	// rest yellow).
	static Shade ShadeOf(Box box, const Member& member, std::uint8_t line) noexcept
	{
		namespace Menu = CoopSession::CoopCampaignAssignMenu;
		const auto has = [&member](std::uint16_t bit) noexcept { return (member.assignMenu & bit) != 0; };
		const auto green = [](bool yes) noexcept { return yes ? Shade::Green : Shade::Gray; };
		switch (box)
		{
			case Box::Main:
				switch (line)
				{
					// CanCharacterOnDuty, and squads to list (none: a bad squad size).
					case OnDuty: return green(has(Menu::OnDuty) && SquadLines(member) > 0);
					case Doctor: return has(Menu::Doctor) ? Shade::Green : has(Menu::DoctorNoKit) ? Shade::Yellow : Shade::Gray;
					case Patient: return green(has(Menu::Patient));
					case Repair: return has(Menu::Repair) ? Shade::Green : has(Menu::RepairNoKit) ? Shade::Yellow : Shade::Gray;
					case Train: return green(has(Menu::Practise));
					case Cancel: return Shade::Green;
					default: return Shade::Gray;
				}
			case Box::Epc:
				if (line == EpcOnDuty) return green(has(Menu::OnDuty) && SquadLines(member) > 0);
				if (line == EpcPatient) return green(has(Menu::Patient));
				return green(line == EpcCancel);
			case Box::Remove: return green(line == RemoveCancel);
			case Box::Training:
				if (line == TrainSelf) return green(has(Menu::Practise));
				return green(line == TrainCancel);
			case Box::RepairItems:
				if (line == RepairItems) return green(has(Menu::RepairItems));
				return green(line == RepairCancel);
			case Box::Attribute:
				if (line == AttributeCancel) return Shade::Green;
				return green(line < AttributeCancel && (member.trainable & (1u << line)) != 0);
			case Box::Squad:
			{
				namespace Join = CoopSession::CoopCampaignSquadJoin;
				const std::uint8_t squads = SquadLines(member);
				if (line == squads) return Shade::Green;
				if (line > squads) return Shade::Gray;
				const std::uint8_t join = member.squadJoin[line];
				return join == Join::Can ? Shade::Green : join == Join::Cannot ? Shade::Gray : Shade::Yellow;
			}
			default: return Shade::Gray;
		}
	}

	Box first() const noexcept { return first_; }
	Box second() const noexcept { return second_; }
	bool attribute() const noexcept { return attribute_; }
	Message message() const noexcept { return message_; }
	// The squad a squad box message names.
	std::uint8_t messageSquad() const noexcept { return messageSquad_; }
	bool open() const noexcept { return first_ != Box::None; }
	bool active() const noexcept { return open() || message_ != Message::None; }
	TacticalEntityId merc() const noexcept { return merc_; }
	// The highlighted line of a box (-1 none).
	std::int32_t highlight(Box box) const noexcept
	{
		if (box == Box::None) return -1;
		if (box == first_) return firstHighlight_;
		if (box == second_) return secondHighlight_;
		return box == Box::Attribute && attribute_ ? attributeHighlight_ : -1;
	}

	// A left click in the merc's Assignment column. False when nothing opens (a vehicle).
	bool openFor(const Member& member) noexcept
	{
		close();
		if (!member.actor.valid()) return false;
		merc_ = member.actor;
		if (OnTheMove(member))
		{
			message_ = Message::OnTheMove;
			return true;
		}
		first_ = FirstBox(member);
		if (first_ == Box::None) merc_ = {};
		return first_ != Box::None;
	}
	void close() noexcept { *this = {}; }

	// Follows the replicated team: everything closes once the merc is gone,
	// the boxes once the merc starts moving or no longer gets the open box.
	// Returns the merc's record while anything shows.
	const Member* follow(const Team* team) noexcept
	{
		if (!active()) return nullptr;
		const Member* member = team != nullptr && team->available ? CoopSession::FindCoopCampaignTeamMember(*team, merc_) : nullptr;
		if (member == nullptr)
		{
			close();
			return nullptr;
		}
		if (first_ != Box::None && (OnTheMove(*member) || FirstBox(*member) != first_)) closeBoxes();
		if (!active())
		{
			close();
			return nullptr;
		}
		return member;
	}

	// The movement callbacks: the line under the mouse lights unless gray
	// (the squad box's Cancel always); a box whose submenu is open keeps that
	// submenu's line lit (HandleAssignmentExpansionAndHighLightFor{Assign,
	// Training}Menu). Stock's message box holds the mouse while it shows.
	void hover(Box box, std::int32_t line, const Member& member) noexcept
	{
		firstHighlight_ = secondHighlight_ = attributeHighlight_ = -1;
		if (!open() || message_ != Message::None) return;
		const auto lit = [&](Box which) noexcept -> std::int32_t {
			if (box != which || line < 0 || line >= LineCountOf(which, member)) return -1;
			return ShadeOf(which, member, static_cast<std::uint8_t>(line)) != Shade::Gray ? line : -1;
		};
		if (second_ == Box::Training) firstHighlight_ = Train;
		else if (second_ == Box::RepairItems) firstHighlight_ = Repair;
		else if (second_ == Box::Squad) firstHighlight_ = first_ == Box::Epc ? std::int32_t(EpcOnDuty) : std::int32_t(OnDuty);
		else firstHighlight_ = lit(first_);
		if (second_ != Box::None) secondHighlight_ = attribute_ ? std::int32_t(TrainSelf) : lit(second_);
		if (attribute_) attributeHighlight_ = lit(Box::Attribute);
	}

	// A mouse release while the boxes show, on a box's line (Box::None or -1:
	// off the lines, where stock's screen mask closes every box). The message
	// box takes the input while it shows (answer()).
	Choice release(Box box, std::int32_t line, bool right, const Member& member) noexcept
	{
		Choice choice;
		if (!open() || message_ != Message::None) return choice;
		if (box == Box::None || line < 0 || line >= LineCountOf(box, member) ||
			(box != first_ && box != second_ && !(box == Box::Attribute && attribute_)))
		{
			close();
			return choice;
		}
		const auto at = static_cast<std::uint8_t>(line);
		const Shade shade = ShadeOf(box, member, at);
		if (right)
		{
			// AssignmentMenuBtnCallback's right button closes the submenus;
			// TrainingMenuBtnCallback's the attribute box. The others (the
			// squad box's too) take the left button only.
			if (box == first_ && box != Box::Remove)
			{
				second_ = Box::None;
				attribute_ = false;
			}
			else if (box == Box::Training) attribute_ = false;
			return choice;
		}
		if (box == first_)
		{
			// Stock ignores the first box while a submenu shows.
			if (second_ != Box::None || shade == Shade::Gray) return choice;
			if (box == Box::Remove || box == Box::Epc)
			{
				if (at == (box == Box::Remove ? std::uint8_t(RemoveCancel) : std::uint8_t(EpcCancel))) close();
				else if (box == Box::Epc && at == EpcPatient) return assign(Kind::Patient, 0);
				else if (box == Box::Epc && at == EpcOnDuty) second_ = Box::Squad;
				return choice;
			}
			switch (at)
			{
				case OnDuty: second_ = Box::Squad; break;
				case Doctor:
					if (shade == Shade::Yellow) message_ = Message::NoMedKit;
					else return assign(Kind::Doctor, 0);
					break;
				case Patient: return assign(Kind::Patient, 0);
				case Repair:
					if (shade == Shade::Yellow) message_ = Message::NoRepairKit;
					// Stock's repair box opens on the surface only.
					else if (member.z == 0) second_ = Box::RepairItems;
					break;
				case Train: second_ = Box::Training; break;
				case Cancel: close(); break;
				default: break;
			}
			return choice;
		}
		if (box == Box::Squad)
		{
			// SquadMenuBtnCallback takes every line, gray ones too: Cancel
			// closes the box; a squad the merc can join assigns; the merc's
			// own squad closes the menu; any other squad keeps the menu up
			// under stock's box saying why.
			namespace Join = CoopSession::CoopCampaignSquadJoin;
			if (at == SquadLines(member))
			{
				second_ = Box::None;
				return choice;
			}
			switch (member.squadJoin[at])
			{
				case Join::Can: return assign(Kind::Squad, static_cast<std::uint8_t>(at + 1));
				case Join::AlreadyIn: close(); return choice;
				case Join::SquadMoving: message_ = Message::SquadMoving; break;
				case Join::Vehicle: message_ = Message::SquadVehicle; break;
				case Join::TooFar: message_ = Message::SquadTooFar; break;
				case Join::Full: message_ = Message::SquadFull; break;
				default: message_ = Message::SquadCannot; break;
			}
			messageSquad_ = at;
			return choice;
		}
		if (box == second_)
		{
			// TrainingMenuBtnCallback: with the attribute box up, any click on
			// the training box only closes it.
			if (box == Box::Training && attribute_)
			{
				attribute_ = false;
				return choice;
			}
			if (shade == Shade::Gray) return choice;
			if (box == Box::Training)
			{
				if (at == TrainSelf) attribute_ = true;
				else if (at == TrainCancel) second_ = Box::None;
			}
			else if (at == RepairItems) return assign(Kind::Repair, 0);
			else if (at == RepairCancel) second_ = Box::None;
			return choice;
		}
		// The attribute box.
		if (shade == Shade::Gray) return choice;
		if (at == AttributeCancel) attribute_ = false;
		else return assign(Kind::TrainSelf, static_cast<std::uint8_t>(at + 1));
		return choice;
	}

	// Stock's OK box: its button, Enter, Esc, n or o. The menu under a kit or
	// squad message stays open.
	void answer() noexcept
	{
		if (message_ == Message::OnTheMove) close();
		else message_ = Message::None;
	}

private:
	Choice assign(Kind kind, std::uint8_t stat) noexcept
	{
		Choice choice;
		choice.kind = kind;
		choice.stat = stat;
		choice.merc = merc_;
		close();
		return choice;
	}
	void closeBoxes() noexcept
	{
		first_ = second_ = Box::None;
		attribute_ = false;
		firstHighlight_ = secondHighlight_ = attributeHighlight_ = -1;
	}

	Box first_ = Box::None, second_ = Box::None;
	bool attribute_ = false;
	Message message_ = Message::None;
	std::uint8_t messageSquad_ = 0;
	TacticalEntityId merc_{};
	std::int32_t firstHighlight_ = -1, secondHighlight_ = -1, attributeHighlight_ = -1;
};

#endif
