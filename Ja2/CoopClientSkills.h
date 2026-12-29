#ifndef COOP_CLIENT_SKILLS_H
#define COOP_CLIENT_SKILLS_H

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>
#include <Multiplayer/CoopBook.h>

#include <cstdint>

struct InputAtom;

// The chapter Skills on the player's side (Multiplayer/CoopSkills.h): stock's skills menu
// with its boxes, the cover menu and the colours it puts on the map, the building plan and
// its box, the key for what is just ahead of the merc, and what goes into the robot.

// What the tactical screen knows this moment.
struct CoopClientSkillView
{
	const TacticalWorldSnapshot* snapshot = nullptr;
	std::uint64_t world = 0;
	TacticalEntityId selected;
	bool mayAct = false;     // the selected merc takes an order now
	bool keys = false;       // no panel, menu or question is open: stock's tactical keys work
	std::uint8_t aim = 0;    // how long the shot being chosen is aimed
	// Where a grenade is about to be thrown or a bomb laid (-1: nowhere), and how far it reaches.
	std::int32_t blastTile = -1;
	std::uint32_t explosion = 0, splinters = 0;
};
// What this file asks the screen to do.
struct CoopClientSkillHands
{
	void (*tell)(const wchar_t* text) = nullptr; // one line the way stock refuses
	void (*bandage)() = nullptr;                 // the player's own Alt+A
	void (*robotAmmunition)() = nullptr;         // stock's line about what the robot's gun takes
	const wchar_t* ok = nullptr;                 // stock's word on a button
};
void AttachCoopClientSkills(const CoopClientSkillHands& hands) noexcept;

// Once a frame, before the frame's input; null while no sector is shown.
void ServeCoopClientSkills(const CoopClientSkillView* view) noexcept;
// True when the event was this file's; before the screen reads it.
bool HandleCoopClientSkillInput(const InputAtom& event, const CoopClientSkillView& view) noexcept;
// A click with an item in the cursor on this person: true when it is a robot, which takes
// ammunition and parts and nothing else.
bool GiveCoopClientRobot(const CoopClientSkillView& view, TacticalEntityId person, std::uint16_t pocket, std::uint16_t item) noexcept;
// Stock's box with the ways to win somebody over, without the menu before it: the talk with
// them led here (the chapter WorldUse).
void AskCoopClientRecruit(TacticalEntityId merc, std::int32_t tile, std::uint8_t level) noexcept;
// Over everything else of the tactical view.
void RenderCoopClientSkills() noexcept;
// Something both players have to answer came up: it takes the mouse and the keys.
void CloseCoopClientSkillBoxes() noexcept;
// The mouse belongs to one of the boxes, or to one of CoopClientWorldUse.h's: stock's plain arrow.
bool CoopClientSkillBoxUp() noexcept;
// One of them is a box, which stock shows as a screen of its own, and not the menu over the battle.
bool CoopClientSkillQuestionUp() noexcept;

// This chapter's answers (CoopClientBook.cpp).
bool TakeCoopClientSkillAnswer(const CoopSession::CoopBookAnswer& answer);

#endif
