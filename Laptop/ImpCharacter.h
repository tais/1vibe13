#ifndef IMP_CHARACTER_H
#define IMP_CHARACTER_H

#include "types.h"

#include <array>
#include <string>
#include <vector>

class MERCPROFILESTRUCT;

// A finished I.M.P. character: what the player chose on its pages and the campaign needs to
// make the merc. A co-op client sends it to the server as one order.
struct ImpCharacter
{
	std::wstring fullName, nickname;
	bool male = true;
	// Health, agility, strength, dexterity, wisdom, leadership, marksmanship, medical,
	// mechanical, explosives.
	std::array<UINT8, 10> stats{};
	UINT8 level = 1;
	INT8 disability = 0;
	// The attitude under the old traits, the character trait under the new ones.
	INT8 character = 0;
	std::array<INT8, 30> traits{};
	UINT16 background = 0;
	// Race, nationality, appearance, refinement, whom they hate, and how much they care.
	std::array<INT8, 10> person{};
	UINT8 portrait = 0;
	UINT8 bodyType = 0;
	bool badass = false;
	UINT32 voice = 0;
	std::string hair, skin, pants, vest;
	// Only when the player chose the equipment; otherwise the campaign deals it out.
	bool choseGear = false;
	struct Gear { UINT16 item = 0; UINT8 status = 100; UINT8 count = 1; };
	std::vector<Gear> gear;
	// Read from a saved character's file: stock sends no results by mail then.
	bool saved = false;
};

// The character in the pages now, worked out as stock does when the player confirms it.
// Changes nothing of the campaign.
bool ReadFinishedImp(ImpCharacter& character);
// The same from a profile that was read from a saved character's file.
void ReadImpFromProfile(const MERCPROFILESTRUCT& profile, INT32 portrait, ImpCharacter& character);

enum class ImpHire : UINT8 { Done, Invalid, NoSlot, NoMoney, TeamFull, PriceChanged, Failed };
// Everything stock does after "yes" on the last page: profile, equipment, hiring, money,
// history and mail. Only `Failed` may have changed something already.
ImpHire HireFinishedImp(const ImpCharacter& character, INT32 price, INT32& profileId);

#endif
