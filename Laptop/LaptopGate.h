#ifndef LAPTOP_GATE_H
#define LAPTOP_GATE_H

#include "types.h"

#include <array>
#include <bitset>
#include <vector>

struct ImpCharacter;

// How the server answered what a page asked for.
enum class LaptopAnswer : UINT8
{
	Done = 0,
	NoMoney,
	TeamFull,
	// A price, a stock or a merc is not as the page showed it.
	Changed,
	Refused,
	// Hiring and buying wait until the squads are out of the sector.
	NotNow,
	// The connection broke before the server saw it.
	Lost
};
// What a page does with the answer, between two frames. `detail` is the order's own.
using LaptopReply = void (*)(LaptopAnswer answer, INT32 detail);

struct LaptopAimHire
{
	UINT8 profile = 0, days = 0;
	bool gear = false;
	// The kit the player picked, or -1: the one the merc came with.
	INT8 kit = -1;
	INT32 price = 0;
};

// The florist's form.
struct LaptopFlowers
{
	UINT8 bouquet = 0;
	// Crushed, black roses, wilted, fruit cake: a bit each, in the order of the form.
	UINT8 extras = 0;
	bool nextDay = false;
	// The place in the postal service's list.
	UINT16 destination = 0;
	INT32 price = 0;
};

// One line of the intel market's list of things to buy.
struct LaptopIntelOffer
{
	// As GetIntelInfoOfferings counts them: -2 = no such line, -1 = bought already.
	INT16 number = -2;
	// Which of stock's texts tells what it is (szIntelText).
	UINT8 text = 0;
	INT32 price = 0;
};
inline constexpr std::size_t LaptopIntelOffers = 2;

// A line of a factory, switched on or off.
struct LaptopFactorySwitch
{
	UINT8 sector = 0, facility = 0, line = 0;
	bool on = false;
};

// What stock's pages ask of the server instead of doing it. An order that wants a reply is
// refused quietly (false) while another one is under way, as a click on a busy page.
class LaptopOrders
{
public:
	virtual ~LaptopOrders() = default;
	virtual void readMail(INT32 id, UINT32 date) = 0;
	virtual void deleteMail(INT32 id, UINT32 date) = 0;
	virtual void readFile(UINT8 code, UINT32 date) = 0;
	// A.I.M.: a word on the answering machine, and a merc who had to wait too long.
	virtual void leaveAimMessage(UINT8 profile) = 0;
	virtual void annoyAimMerc(UINT8 profile) = 0;
	virtual bool hireAim(const LaptopAimHire& hire, LaptopReply reply) = 0;
	virtual bool openMercAccount(LaptopReply reply) = 0;
	// Everything the page shows as owed, as far as the money goes.
	virtual bool payMercs(LaptopReply reply) = 0;
	virtual bool hireMerc(UINT8 profile, bool gear, UINT8 kit, LaptopReply reply) = 0;
	virtual bool hireImp(const ImpCharacter& character, INT32 price, LaptopReply reply) = 0;
	virtual bool insure(UINT8 profile, INT32 days, INT32 price, LaptopReply reply) = 0;
	// The cart is BobbyRayPurchases.
	virtual bool orderFromBobbyRay(UINT16 destination, UINT8 service, INT32 price, LaptopReply reply) = 0;
	virtual bool sendFlowers(const LaptopFlowers& flowers, LaptopReply reply) = 0;
	virtual bool hirePmcTeam(UINT8 regulars, UINT8 veterans, UINT8 sector, INT32 price, LaptopReply reply) = 0;
	// The intel market: a look at a part of the map from above, a line of the list, and a
	// photo handed in.
	virtual bool buyIntelScan(UINT8 region, bool advanced, INT32 price, LaptopReply reply) = 0;
	virtual bool buyIntelOffer(const LaptopIntelOffer& offer, LaptopReply reply) = 0;
	virtual bool handInPhoto(UINT8 photo, LaptopReply reply) = 0;
	// The World Health Organization's data, or no longer.
	virtual bool subscribeWho(bool subscribe, INT32 price, LaptopReply reply) = 0;
	// As stock: when the player leaves the page, so nobody waits for the answer there.
	virtual void switchFactories(const std::vector<LaptopFactorySwitch>& lines) = 0;
	virtual bool dismissMilitia(UINT32 militia, LaptopReply reply) = 0;
	// The words for an answer the page has none for, in stock's box.
	virtual void explain(LaptopAnswer answer) = 0;
};

// Stock's laptop on a co-op client. The campaign it shows there is a copy of the
// server's (Ja2/CoopClientMirror.h): it may be read freely, but what a page would change
// in it has to be ordered from the server. Everywhere else `mirror` is false, `orders` is
// null, and stock's laptop works as it always did.
struct LaptopGate
{
	bool mirror = false;
	LaptopOrders* orders = nullptr;
	// What the finances page works out from sectors, towns and mines, which a client
	// does not have: the server's numbers.
	INT32 projectedIncome = 0;
	INT32 projectedExpenses = 0;
	// Where the private military company can land its people, and what the intel market
	// offers this hour.
	std::vector<UINT8> pmcSectors;
	std::array<LaptopIntelOffer, LaptopIntelOffers> intelOffers;
	// The sectors where militia may be dismissed.
	std::bitset<256> militiaMayLeave;
	// Goes up with every new copy of the militia's roster.
	UINT32 roster = 0;
	// Goes up when the copy changed: a page that keeps a list of its own fills it again.
	UINT32 records = 0;
};
extern LaptopGate gLaptopGate;

#endif
