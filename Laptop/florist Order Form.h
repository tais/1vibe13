#ifndef __FLORIST_ORDER_FORM_H
#define __FLORIST_ORDER_FORM_H

void GameInitFloristOrderForm();
BOOLEAN EnterFloristOrderForm();
void ExitFloristOrderForm();
void HandleFloristOrderForm();
void RenderFloristOrderForm();


void InitFloristOrderForm();

void InitFloristOrderFormVariables();

struct LaptopFlowers;
// What the form asks for these flowers, whatever price they carry; -1 when there is no
// such bouquet or destination.
INT32 FlowersPrice( const LaptopFlowers& flowers );
// Paid and sent. Queen Deidranna answers the first ones that go to Meduna.
void SendFlowers( const LaptopFlowers& flowers, INT32 price );

#endif
