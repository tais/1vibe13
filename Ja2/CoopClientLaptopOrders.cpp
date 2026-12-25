#include "types.h"
#include "CoopClientLaptopOrders.h"

#include "CoopClientBook.h"
#include "CoopImpOrder.h"
#include "CoopLaptopSeen.h"
#include "laptop.h"
#include "LaptopGate.h"
#include "LaptopSave.h"
#include "MessageBoxScreen.h"
#include "screenids.h"

#include <Multiplayer/CoopLaptopOrders.h>

#include <deque>
#include <optional>
#include <string>
#include <utility>

using namespace CoopSession;

namespace
{
constexpr std::size_t MostWaiting = 32;

struct Waiting
{
	std::uint16_t kind = 0;
	CoopBookWriter bytes;
	std::optional<CoopLaptopSeenOrder> seen;
};

class ClientOrders final : public LaptopOrders
{
public:
	std::deque<Waiting> quiet;
	// The order a page waits for, and its answer once it came.
	std::optional<Waiting> asked;
	LaptopReply reply = nullptr;
	std::optional<CoopBookAnswer> answer;
	// Which of the two is with the server.
	bool quietSent = false, askedSent = false;
	CoopLaptopMemory memory;
	CoopBookAnswer last;

	void readMail(INT32 id, UINT32 date) override { mail(false, id, date); }
	void deleteMail(INT32 id, UINT32 date) override { mail(true, id, date); }
	void leaveAimMessage(UINT8 profile) override { talk(false, profile); }
	void annoyAimMerc(UINT8 profile) override { talk(true, profile); }
	bool hireAim(const LaptopAimHire& hire, LaptopReply then) override
	{
		CoopAimHireOrder order;
		order.profile = hire.profile; order.days = hire.days; order.gear = hire.gear;
		order.kit = hire.kit; order.price = hire.price;
		return ask(CoopLaptopOrder::HireAim, WriteCoopLaptopOrder(order), then);
	}
	bool openMercAccount(LaptopReply then) override { return ask(CoopLaptopOrder::OpenMercAccount, {}, then); }
	bool payMercs(LaptopReply then) override { return ask(CoopLaptopOrder::PayMercs, {}, then); }
	bool hireMerc(UINT8 profile, bool gear, UINT8 kit, LaptopReply then) override
	{
		CoopMercHireOrder order;
		order.profile = profile; order.gear = gear; order.kit = kit;
		return ask(CoopLaptopOrder::HireMerc, WriteCoopLaptopOrder(order), then);
	}
	bool hireImp(const ImpCharacter& character, INT32 price, LaptopReply then) override
	{
		CoopImpOrder order;
		order.price = price; order.character = character;
		return ask(CoopLaptopOrder::HireImp, WriteCoopLaptopOrder(order), then);
	}
	bool insure(UINT8 profile, INT32 days, INT32 price, LaptopReply then) override
	{
		CoopInsuranceOrder order;
		order.profile = profile; order.days = days; order.price = price;
		return ask(CoopLaptopOrder::Insure, WriteCoopLaptopOrder(order), then);
	}
	bool orderFromBobbyRay(UINT16 destination, UINT8 service, INT32 price, LaptopReply then) override
	{
		CoopBobbyRayOrder order;
		order.destination = destination; order.service = service; order.price = price;
		for (const BobbyRayPurchaseStruct& purchase : BobbyRayPurchases)
			if (purchase.ubNumberPurchased)
				order.items.push_back({purchase.usItemIndex, purchase.usBobbyItemIndex, purchase.ubNumberPurchased,
					purchase.fUsed != FALSE});
		return ask(CoopLaptopOrder::BuyFromBobbyRay, WriteCoopLaptopOrder(order), then);
	}
	bool sendFlowers(UINT16 destination, INT32 price, bool signedCard, LaptopReply then) override
	{
		CoopFlowerOrder order;
		order.destination = destination; order.price = price; order.signedCard = signedCard;
		return ask(CoopLaptopOrder::SendFlowers, WriteCoopLaptopOrder(order), then);
	}
	void explain(LaptopAnswer) override
	{
		const wchar_t* const text = CoopClientBookAnswerText(last);
		if (!text) return;
		std::wstring words(text);
		DoLapTopMessageBox(MSG_BOX_LAPTOP_DEFAULT, words.data(), LAPTOP_SCREEN, MSG_BOX_FLAG_OK, nullptr);
	}

	void remember(CoopLaptopSeenOrder seen)
	{
		Waiting order{CoopLaptopOrderKind(CoopLaptopOrder::Seen), WriteCoopLaptopOrder(seen), {}};
		order.seen = std::move(seen);
		push(std::move(order));
	}

private:
	void push(Waiting&& order) { if (quiet.size() < MostWaiting) quiet.push_back(std::move(order)); }
	void mail(bool remove, INT32 id, UINT32 date)
	{
		CoopMailOrder order;
		order.remove = remove; order.id = id; order.date = date;
		push({CoopLaptopOrderKind(CoopLaptopOrder::Mail), WriteCoopLaptopOrder(order), {}});
	}
	void talk(bool annoyed, UINT8 profile)
	{
		CoopAimTalkOrder order;
		order.annoyed = annoyed; order.profile = profile;
		push({CoopLaptopOrderKind(CoopLaptopOrder::AimTalk), WriteCoopLaptopOrder(order), {}});
	}
	bool ask(CoopLaptopOrder kind, CoopBookWriter bytes, LaptopReply then)
	{
		if (asked || answer || bytes.size() > MaximumCoopBookOrderBytes) return false;
		asked = Waiting{CoopLaptopOrderKind(kind), std::move(bytes), {}};
		reply = then;
		return true;
	}
};

ClientOrders& TheOrders()
{
	static ClientOrders orders;
	return orders;
}

LaptopAnswer PageAnswer(const CoopBookAnswer& answer)
{
	switch (answer.outcome)
	{
		case CoopBookOutcome::Applied: return LaptopAnswer::Done;
		case CoopBookOutcome::Stale: return LaptopAnswer::Changed;
		case CoopBookOutcome::NotNow: return LaptopAnswer::NotNow;
		case CoopBookOutcome::Lost: return LaptopAnswer::Lost;
		case CoopBookOutcome::Refused:
			if (answer.detail == static_cast<std::uint32_t>(CoopLaptopRefusal::NoMoney)) return LaptopAnswer::NoMoney;
			if (answer.detail == static_cast<std::uint32_t>(CoopLaptopRefusal::TeamFull)) return LaptopAnswer::TeamFull;
			break;
		default: break;
	}
	return LaptopAnswer::Refused;
}
}

void OpenCoopClientLaptopOrders() noexcept { gLaptopGate.orders = &TheOrders(); }

void CloseCoopClientLaptopOrders() noexcept
{
	ClientOrders& orders = TheOrders();
	gLaptopGate.orders = nullptr;
	// The answer is still taken, but its page is gone.
	orders.reply = nullptr;
	orders.answer.reset();
	if (!orders.askedSent) orders.asked.reset();
}

bool CoopClientLaptopAnswered() noexcept { return TheOrders().answer.has_value(); }

void TellCoopClientLaptopAnswer()
{
	ClientOrders& orders = TheOrders();
	if (!orders.answer) return;
	orders.last = std::move(*orders.answer);
	orders.answer.reset();
	const LaptopReply reply = std::exchange(orders.reply, nullptr);
	if (reply) reply(PageAnswer(orders.last), static_cast<INT32>(orders.last.detail));
}

void CoopClientLaptopLoaded()
{
	ClientOrders& orders = TheOrders();
	for (const Waiting& order : orders.quiet)
		if (order.seen) ApplyCoopLaptopSeen(*order.seen);
	orders.memory = RememberCoopLaptop();
}

void LookAtCoopClientLaptop()
{
	ClientOrders& orders = TheOrders();
	CoopLaptopSeenOrder seen = CoopLaptopSeenSince(orders.memory);
	if (seen.empty()) return;
	orders.remember(std::move(seen));
	orders.memory = RememberCoopLaptop();
}

void ServeCoopClientLaptopOrders()
{
	ClientOrders& orders = TheOrders();
	if (orders.askedSent || orders.quietSent || CoopClientBookOrderPending()) return;
	// What the player waits for goes first.
	if (orders.asked) orders.askedSent = SendCoopClientBookOrder(orders.asked->kind, orders.asked->bytes);
	else if (!orders.quiet.empty())
		orders.quietSent = SendCoopClientBookOrder(orders.quiet.front().kind, orders.quiet.front().bytes);
}

bool TakeCoopClientLaptopAnswer(const CoopBookAnswer& answer)
{
	ClientOrders& orders = TheOrders();
	if (orders.askedSent)
	{
		orders.askedSent = false;
		orders.asked.reset();
		// Nobody waits any more: a refusal is told in the usual line.
		if (!orders.reply) return false;
		orders.answer = answer;
		return true;
	}
	if (orders.quietSent)
	{
		orders.quietSent = false;
		// The connection broke before the server saw it: once more.
		if (answer.outcome != CoopBookOutcome::Lost && !orders.quiet.empty()) orders.quiet.pop_front();
	}
	return true;
}
