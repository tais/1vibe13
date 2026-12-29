#ifndef COOP_CLIENT_WORLD_USE_H
#define COOP_CLIENT_WORLD_USE_H

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>
#include <Multiplayer/CoopBook.h>
#include <Multiplayer/CoopWorldUse.h>

#include <cstdint>
#include <vector>

struct InputAtom;

// The chapter WorldUse on the player's side (Multiplayer/CoopWorldUse.h): the use of
// computers, taps and machines, the empty hand, the jump, stock's boxes about a surrender,
// a fight in the ring and a surgery, the function menu, the range key and the people the
// X-ray device shows.

// What the tactical screen knows this moment.
struct CoopClientUseView
{
	const TacticalWorldSnapshot* snapshot = nullptr;
	std::uint64_t world = 0;
	TacticalEntityId selected;
	bool mayAct = false; // the selected merc takes an order now
	bool keys = false;   // no panel, menu or question is open: stock's tactical keys work
};
// What this file asks the screen to do.
struct CoopClientUseHands
{
	void (*tell)(const wchar_t* text) = nullptr; // one line the way stock refuses
	// Stock's box with the ways to win this person over, for this merc.
	void (*recruit)(TacticalEntityId merc, std::int32_t tile, std::uint8_t level) = nullptr;
};
// Stock's words. The screen has them; this file must not add another user of the table.
struct CoopClientUseWords
{
	const wchar_t* yes = nullptr;
	const wchar_t* no = nullptr;
	// The function menu.
	const wchar_t* functions = nullptr;
	const wchar_t* canteens = nullptr;
	const wchar_t* takeOffClothes = nullptr;
	const wchar_t* takeOffDisguise = nullptr;
	const wchar_t* improveGear = nullptr;
	const wchar_t* militiaDrop = nullptr;
	const wchar_t* militiaPickUp = nullptr;
	const wchar_t* testDisguise = nullptr;
	const wchar_t* unused = nullptr;
	// The talk with somebody who can be captured.
	const wchar_t* surrender = nullptr;
	const wchar_t* demand = nullptr;
	const wchar_t* giveUp = nullptr;
	const wchar_t* distract = nullptr;
	const wchar_t* recruit = nullptr;
	const wchar_t* talk = nullptr;
	const wchar_t* abandonFight = nullptr;
	// The surgery: %s the patient, %d what it heals, and with a blood bag. First: they bleed.
	const wchar_t* surgery = nullptr;
	const wchar_t* surgeryFirst = nullptr;
	const wchar_t* surgeryBlood = nullptr;
	const wchar_t* surgeryBloodFirst = nullptr;
	const wchar_t* withBlood = nullptr;
	const wchar_t* withoutBlood = nullptr;
	const wchar_t* noSurgery = nullptr;
	// Refusals; the first three name the patient, the fourth the medic.
	const wchar_t* needsRest = nullptr;
	const wchar_t* noNeed = nullptr;
	const wchar_t* cannotTreat = nullptr;
	const wchar_t* noMedicalSkill = nullptr;
	const wchar_t* tooFewPoints = nullptr;
	const wchar_t* noPath = nullptr;
	const wchar_t* escorted = nullptr;
	const wchar_t* unavailable = nullptr;
	const wchar_t* tile = nullptr;
};
void AttachCoopClientWorldUse(const CoopClientUseWords& words, const CoopClientUseHands& hands) noexcept;

// Once a frame, before the frame's input; null while no sector is shown.
void ServeCoopClientWorldUse(const CoopClientUseView* view) noexcept;
// True when the event was this file's; before the screen reads it.
bool HandleCoopClientWorldUseInput(const InputAtom& event, const CoopClientUseView& view) noexcept;
// Over everything else of the tactical view.
void RenderCoopClientWorldUse() noexcept;
// The mouse belongs to one of the boxes: stock's plain arrow.
bool CoopClientWorldUseBoxUp() noexcept;
// Something else takes the mouse and the keys; a question that still stands comes back.
void CloseCoopClientWorldUseBox() noexcept;

// What there is to use on a tile of the ground (stock's INTERACTIVE_STRUCTURE_...), 0:
// nothing, and whether the merc knows how.
std::uint8_t CoopClientPlaceAt(std::int32_t tile) noexcept;
bool CoopClientKnowsPlace(TacticalEntityId merc, std::uint8_t action) noexcept;

// The orders; the answer says what became of them. False: the merc takes no order now, and
// nobody has told the player.
bool OrderCoopClientPlace(const CoopClientUseView& view, std::int32_t tile, std::uint8_t level) noexcept;
bool OrderCoopClientSearch(const CoopClientUseView& view, std::int32_t tile, std::uint8_t level) noexcept;
bool OrderCoopClientJump(const CoopClientUseView& view, std::int32_t tile, std::uint8_t level, bool held) noexcept;
bool OrderCoopClientSteal(const CoopClientUseView& view, TacticalEntityId person) noexcept;
bool OrderCoopClientAid(const CoopClientUseView& view, TacticalEntityId patient) noexcept;
bool OrderCoopClientPutAway(const CoopClientUseView& view) noexcept;

// Whoever a merc of this player's holds, with more than one thing to take: null without
// one, or once it is answered. No slots: the thief lets go.
const CoopSession::CoopStealQuestion* CoopClientStealAsked(std::uint32_t number = 0) noexcept;
void AnswerCoopClientSteal(const CoopSession::CoopStealQuestion& question, const std::vector<std::uint8_t>& slots) noexcept;

// Whom the X-ray device shows and nobody sees.
const std::vector<CoopSession::CoopXRayPerson>& CoopClientXRay() noexcept;

// This chapter's answers (CoopClientBook.cpp).
bool TakeCoopClientWorldUseAnswer(const CoopSession::CoopBookAnswer& answer);

#endif
