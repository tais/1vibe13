#include "types.h"
#include "CoopClientLaptopOrders.h"

#include "CoopClientBook.h"
#include "CoopClientMirror.h"
#include "CoopImpOrder.h"
#include "CoopLaptopSeen.h"
#include "laptop.h"
#include "LaptopGate.h"
#include "LaptopSave.h"
#include "MessageBoxScreen.h"
#include "screenids.h"

#include <Multiplayer/CoopLaptopOrders.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace CoopSession;

namespace
{
constexpr std::size_t MostWaiting = 32;
// How long the records an order changed may take after its answer: another server may
// never send them.
constexpr std::uint64_t RecordsPatienceMilliseconds = 5000;

std::uint64_t Now()
{
	return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count());
}

// An order that was carried out or came too late, until the campaign's records have what
// changed.
struct Applied
{
	std::uint64_t order = 0, since = 0;
	bool settled() const { return CoopClientMirrorHas(order) || Now() - since > RecordsPatienceMilliseconds; }
};

struct Waiting
{
	std::uint16_t kind = 0;
	CoopBookWriter bytes;
	std::optional<CoopLaptopSeenOrder> seen;
	// No page waits for it, but the player hears when nothing came of it.
	bool told = false;
};

class ClientOrders final : public LaptopOrders
{
public:
	std::deque<Waiting> quiet;
	// The order a page waits for, and its answer once it came.
	std::optional<Waiting> asked;
	LaptopReply reply = nullptr;
	std::optional<CoopBookAnswer> answer;
	std::uint64_t answeredAt = 0;
	// The laptop closed before its page heard this.
	std::optional<CoopBookAnswer> unheard;
	// What was seen and is on the server, but not in the records here yet.
	std::vector<std::pair<Applied, CoopLaptopSeenOrder>> settling;
	// Which of the two is with the server.
	bool quietSent = false, askedSent = false;
	CoopLaptopMemory memory;
	CoopBookAnswer last;

	void readMail(INT32 id, UINT32 date) override { mail(false, id, date); }
	void deleteMail(INT32 id, UINT32 date) override { mail(true, id, date); }
	void readFile(UINT8 code, UINT32 date) override
	{
		CoopFileOrder order;
		order.code = code; order.date = date;
		push({CoopLaptopOrderKind(CoopLaptopOrder::ReadFile), WriteCoopLaptopOrder(order), {}});
	}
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
	bool sendFlowers(const LaptopFlowers& flowers, LaptopReply then) override
	{
		CoopFlowerOrder order;
		order.bouquet = flowers.bouquet; order.extras = flowers.extras; order.nextDay = flowers.nextDay;
		order.destination = flowers.destination; order.price = flowers.price;
		return ask(CoopLaptopOrder::SendFlowers, WriteCoopLaptopOrder(order), then);
	}
	bool hirePmcTeam(UINT8 regulars, UINT8 veterans, UINT8 sector, INT32 price, LaptopReply then) override
	{
		CoopPmcOrder order;
		order.regulars = regulars; order.veterans = veterans; order.sector = sector; order.price = price;
		return ask(CoopLaptopOrder::HirePmcTeam, WriteCoopLaptopOrder(order), then);
	}
	bool buyIntelScan(UINT8 region, bool advanced, INT32 price, LaptopReply then) override
	{
		CoopIntelOrder order;
		order.what = advanced ? CoopIntelOrder::AdvancedScan : CoopIntelOrder::Scan;
		order.number = region; order.price = price;
		return ask(CoopLaptopOrder::BuyIntel, WriteCoopLaptopOrder(order), then);
	}
	bool buyIntelOffer(const LaptopIntelOffer& offer, LaptopReply then) override
	{
		CoopIntelOrder order;
		order.what = CoopIntelOrder::Line;
		order.number = static_cast<std::uint8_t>(offer.number); order.text = offer.text; order.price = offer.price;
		return ask(CoopLaptopOrder::BuyIntel, WriteCoopLaptopOrder(order), then);
	}
	bool handInPhoto(UINT8 photo, LaptopReply then) override
	{
		CoopPhotoOrder order;
		order.photo = photo;
		return ask(CoopLaptopOrder::HandInPhoto, WriteCoopLaptopOrder(order), then);
	}
	bool subscribeWho(bool subscribe, INT32 price, LaptopReply then) override
	{
		CoopWhoOrder order;
		order.subscribe = subscribe; order.price = price;
		return ask(CoopLaptopOrder::SubscribeWho, WriteCoopLaptopOrder(order), then);
	}
	void switchFactories(const std::vector<LaptopFactorySwitch>& lines) override
	{
		CoopFactoriesOrder order;
		for (const LaptopFactorySwitch& line : lines)
			if (order.lines.size() < CoopFactoriesOrder::MaximumLines)
				order.lines.push_back({line.sector, line.facility, line.line, line.on});
		quiet.push_back({CoopLaptopOrderKind(CoopLaptopOrder::SwitchFactories), WriteCoopLaptopOrder(order), {}, true});
	}
	bool dismissMilitia(UINT32 militia, LaptopReply then) override
	{
		CoopMilitiaDismissOrder order;
		order.militia = militia;
		return ask(CoopLaptopOrder::DismissMilitia, WriteCoopLaptopOrder(order), then);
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
	if (orders.answer && orders.answer->outcome != CoopBookOutcome::Applied) orders.unheard = std::move(orders.answer);
	orders.answer.reset();
	if (!orders.askedSent) orders.asked.reset();
}

bool CoopClientLaptopAnswered() noexcept
{
	const ClientOrders& orders = TheOrders();
	if (!orders.answer) return false;
	const bool changed = orders.answer->outcome == CoopBookOutcome::Applied || orders.answer->outcome == CoopBookOutcome::Stale;
	return !changed || Applied{orders.answer->number, orders.answeredAt}.settled();
}

void TellCoopClientLaptopAnswer()
{
	ClientOrders& orders = TheOrders();
	if (!CoopClientLaptopAnswered()) return;
	orders.last = std::move(*orders.answer);
	orders.answer.reset();
	const LaptopReply reply = std::exchange(orders.reply, nullptr);
	if (reply) reply(PageAnswer(orders.last), static_cast<INT32>(orders.last.detail));
}

void CoopClientLaptopLoaded()
{
	ClientOrders& orders = TheOrders();
	orders.settling.erase(std::remove_if(orders.settling.begin(), orders.settling.end(),
		[](const auto& seen) { return seen.first.settled(); }), orders.settling.end());
	for (const auto& seen : orders.settling) ApplyCoopLaptopSeen(seen.second);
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
		orders.answeredAt = Now();
		return true;
	}
	if (orders.quietSent)
	{
		orders.quietSent = false;
		// The connection broke before the server saw it: once more.
		if (answer.outcome == CoopBookOutcome::Lost || orders.quiet.empty()) return true;
		if (answer.outcome == CoopBookOutcome::Applied && orders.quiet.front().seen)
			orders.settling.push_back({{answer.number, Now()}, std::move(*orders.quiet.front().seen)});
		const bool told = orders.quiet.front().told && answer.outcome != CoopBookOutcome::Applied;
		orders.quiet.pop_front();
		if (told) return false;
	}
	return true;
}

bool TakeUnheardCoopClientLaptopAnswer(CoopBookAnswer& answer)
{
	ClientOrders& orders = TheOrders();
	if (!orders.unheard) return false;
	answer = std::move(*orders.unheard);
	orders.unheard.reset();
	return true;
}
