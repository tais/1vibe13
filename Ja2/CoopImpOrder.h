#ifndef COOP_IMP_ORDER_H
#define COOP_IMP_ORDER_H

#include <Multiplayer/CoopLaptopOrders.h>

#include "ImpCharacter.h"

// The finished I.M.P. character on its way to the server (Laptop/ImpCharacter.h). An order
// holds 2048 bytes; the largest character needs a third of that.
struct CoopImpOrder
{
	std::int32_t price = 0;
	ImpCharacter character;
	static constexpr std::size_t MaximumGear = 80;

	template <class Self, class Fields> static void fields(Self& self, Fields& f)
	{
		auto& c = self.character;
		f(self.price);
		f.text(c.fullName, 29); f.text(c.nickname, 9);
		f(c.male); f(c.stats); f(c.level); f(c.disability); f(c.character); f(c.traits); f(c.background); f(c.person);
		f(c.portrait); f(c.bodyType); f(c.badass); f(c.voice);
		f.text(c.hair, 29); f.text(c.skin, 29); f.text(c.pants, 29); f.text(c.vest, 29);
		f(c.choseGear);
		f.rows(c.gear, 4, MaximumGear, [](auto& row, auto& item) { row(item.item); row(item.status); row(item.count); });
		f(c.saved);
	}
};

#endif
