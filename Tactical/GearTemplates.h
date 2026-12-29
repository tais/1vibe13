#ifndef GEAR_TEMPLATES_H
#define GEAR_TEMPLATES_H

#include "types.h"

#include <string>
#include <vector>

class TacticalActor;

// Flugente: gear templates. A template is a file with a line for each slot: what goes into it,
// the ammunition a gun has loaded, and what is attached.
class GEAR_NODE
{
public:
	GEAR_NODE(INT8 a, UINT16 b, UINT16 c) :
		slot( a ), item( b ), ammoitem(c){}

	GEAR_NODE() :
		slot( -1 ), item( 0 ), ammoitem(0) {}

	INT8 slot;
	UINT16 item;
	UINT16 ammoitem;

	std::vector<UINT16>	attachments;
};

// The files of this computer, by name.
extern std::vector<std::string> gTemplateVector;
void GetEquipmentTemplates();
std::vector<GEAR_NODE> LoadEquipmentTemplate( std::string aName );
void WriteEquipmentTemplate(TacticalActor* pSoldier, STR16 name);

// Gives a merc what a template says, as far as it lies in the opened sector inventory
// (pInventoryPoolList). What cannot be done is said on the screen, or kept in `notes`. Returns
// the sound that goes with it, 0 for none.
UINT32 EquipFromTemplate( TacticalActor* pSoldier, std::vector<GEAR_NODE> vec, std::vector<std::wstring>* notes = nullptr );

#endif
