#include "types.h"
#include "DedicatedCoopLaptopOrders.h"

#include "BobbyRayCart.h"
#include "CampaignAimHire.h"
#include "CoopImpOrder.h"
#include "CoopLaptopSeen.h"
#include "DedicatedCoopAimHire.h"
#include "DedicatedCoopCampaignAimQuotes.h"
#include "DedicatedCoopCampaignEconomy.h"
#include "DedicatedCoopCampaignStart.h"
#include "DedicatedCoopMercOwners.h"
#include "DedicatedCoopSections.h"
#include "email.h"
#include "files.h"
#include "finances.h"
#include "Game Clock.h"
#include "Game Event Hook.h"
#include "Game Events.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "insurance Contract.h"
#include "laptop.h"
#include "LaptopSave.h"
#include "Meanwhile.h"
#include "Merc Contract.h"
#include "Merc Hiring.h"
#include "MercGearKit.h"
#include "mercs.h"
#include "mercs Account.h"
#include "Overhead.h"
#include "PostalService.h"
#include "random.h"
#include "Soldier Profile Constants.h"
#include "Soldier Profile.h"
#include "TacticalActor.h"
#include "TacticalEntityHost.h"

#include <Multiplayer/CoopLaptopOrders.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <stdexcept>

// insurance Contract.cpp
BOOLEAN MercIsInsurable(TacticalActor* pSoldier);
INT32 CalculateSoldiersInsuranceContractLength(TacticalActor* pSoldier);
// mercs Account.cpp and mercs Files.cpp
void SettleMercAccounts();
BOOLEAN MercFilesHireMerc(UINT8 ubMercID);
extern INT32 giMercTotalContractCharge;
extern BOOLEAN gfMercPlayerDoesntHaveEnoughMoney_DisplayWarning;
extern BOOLEAN fMercBuyEquipment, fMercHireOverPlayerLimitMerc;
extern UINT8 gSelectedMercKit;
extern CPostalService gPostalService;

using namespace CoopSession;

namespace
{
CoopBookAnswer Applied(std::uint32_t detail = 0) { return MakeCoopBookAnswer(CoopBookOutcome::Applied, nullptr, detail); }
CoopBookAnswer Changed() { return MakeCoopBookAnswer(CoopBookOutcome::Stale); }
CoopBookAnswer Invalid() { return MakeCoopBookAnswer(CoopBookOutcome::Invalid); }
CoopBookAnswer Refused(CoopLaptopRefusal why = CoopLaptopRefusal::Other, const wchar_t* text = nullptr)
{
	return MakeCoopBookAnswer(CoopBookOutcome::Refused, text, static_cast<std::uint32_t>(why));
}
// Something of the campaign changed, but not all of it: the server has to stop, and the
// campaign goes on from its last save.
[[noreturn]] void Broken(const char* what) { throw std::runtime_error(what); }

// The page goes on with what the order changed, or looks again at what changed before it: the
// records follow at once, and the client waits for them (CoopClientLaptopAnswered).
bool NeedsRecords(const CoopBookAnswer& answer)
{
	return answer.outcome == CoopBookOutcome::Applied || answer.outcome == CoopBookOutcome::Stale;
}

// The people and the money of the campaign change on the map and beside a sector that is
// won, as in stock; not in a battle, and not while a sector loads.
constexpr const wchar_t* NotInABattle = L"Hiring and buying has to wait until the battle is over.";
bool MayTrade(const CoopBookView& view) { return view.strategic || (view.tactical && view.securedSector); }
CoopBookAnswer TradeWaits(const CoopBookView& view)
{
	return MakeCoopBookAnswer(CoopBookOutcome::NotNow, view.tactical ? NotInABattle : nullptr);
}

template <class Order>
CoopBookAnswer Carry(const CoopBookView& view, const CoopBookOrder& order, CoopBookAnswer (*run)(const Order& asked))
{
	Order asked;
	if (!ReadCoopLaptopOrder(order.bytes, asked)) return Invalid();
	const CoopBookAnswer answer = run(asked);
	if (NeedsRecords(answer)) DedicatedCoopSectionsChanged(view, order);
	return answer;
}
template <class Order>
CoopBookAnswer CarryTrade(const CoopBookView& view, const CoopBookOrder& order, CoopBookAnswer (*run)(const Order& asked))
{
	return MayTrade(view) ? Carry(view, order, run) : TradeWaits(view);
}

// A hire: the run says whom. Whoever hires a merc owns them, and whoever still hires is not
// ready to land.
template <class Order>
CoopBookAnswer CarryHire(const CoopBookView& view, const CoopBookOrder& order,
	CoopBookAnswer (*run)(const Order& asked, std::uint8_t& hired))
{
	if (!MayTrade(view)) return TradeWaits(view);
	Order asked;
	if (!ReadCoopLaptopOrder(order.bytes, asked)) return Invalid();
	std::uint8_t hired = NO_PROFILE;
	const CoopBookAnswer answer = run(asked, hired);
	if (NeedsRecords(answer)) DedicatedCoopSectionsChanged(view, order);
	if (answer.outcome != CoopBookOutcome::Applied) return answer;
	DedicatedCoopFirstTeamHired(view.player);
	if (const TacticalActor* const merc = FindSoldierByProfileID(hired, TRUE))
		(void)ClaimDedicatedCoopHire(GetJa2TacticalEntityId(*merc), view.player);
	return answer;
}

// The way in is open: the common landing before the campaign has begun, the next flight after.
bool SomeoneCanBeHired()
{
	CampaignAimHireArrival arrival;
	return ReadCampaignAimHireArrival(arrival) == CampaignAimHireError::None;
}

bool IsProfile(std::uint8_t profile, UINT32 type)
{
	return profile < NUM_PROFILES && profile != NO_PROFILE && gMercProfiles[profile].Type == type;
}

// A profile while a hire is being tried with another kit.
class KitOnTrial
{
public:
	explicit KitOnTrial(std::uint8_t profile) : profile_(profile), before_(std::make_unique<MERCPROFILESTRUCT>(gMercProfiles[profile])) {}
	~KitOnTrial() { if (before_) gMercProfiles[profile_] = *before_; }
	KitOnTrial(const KitOnTrial&) = delete;
	KitOnTrial& operator=(const KitOnTrial&) = delete;
	void keep() noexcept { before_.reset(); }

private:
	std::uint8_t profile_;
	std::unique_ptr<MERCPROFILESTRUCT> before_;
};

bool KitMayBeChosen(std::uint8_t profile)
{
	return !(gMercProfiles[profile].ubMiscFlags & PROFILE_MISC_FLAG_ALREADY_USED_ITEMS) ||
		gGameExternalOptions.fGearKitsAlwaysAvailable;
}

CoopBookAnswer Mail(const CoopMailOrder& asked)
{
	Email* const mail = GetEmailMessage(asked.id);
	// Someone else threw it away.
	if (!mail || mail->iId != asked.id || static_cast<std::uint32_t>(mail->iDate) != asked.date) return Applied();
	if (!asked.remove) mail->fRead = TRUE;
	else if (!RemoveEmailMessage(asked.id)) return Refused();
	return Applied();
}

CoopBookAnswer FileWasRead(const CoopFileOrder& asked)
{
	MarkFileRead(asked.code, asked.date);
	return Applied();
}

CoopBookAnswer HireAim(const CoopAimHireOrder& asked, std::uint8_t& hiredProfile)
{
	if (!IsProfile(asked.profile, PROFILETYPE_AIM) || asked.kit < -1 || asked.kit >= NUM_MERCSTARTINGGEAR_KITS) return Invalid();
	KitOnTrial kit(asked.profile);
	if (asked.gear)
	{
		// Somebody bought it before this order came.
		if (!KitMayBeChosen(asked.profile)) return Changed();
		if (asked.kit >= 0)
		{
			GiveMercGearKit(asked.profile, static_cast<UINT8>(asked.kit));
			// A setting sells a new kit to who had one before; the offer below knows only the first.
			gMercProfiles[asked.profile].ubMiscFlags &= ~PROFILE_MISC_FLAG_ALREADY_USED_ITEMS;
		}
	}

	const auto economy = std::make_unique<CoopCampaignEconomy>();
	const auto quotes = std::make_unique<CoopCampaignAimQuotes>();
	if (CaptureDedicatedCoopCampaignEconomy(*economy)) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	economy->sessionEpoch = 1; economy->revision = 1;
	if (CaptureDedicatedCoopCampaignAimQuotes(*economy, *quotes)) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	quotes->sessionEpoch = 1; quotes->revision = 1; quotes->economyRevision = 1;
	const CoopCampaignAimQuote* const quote = FindCoopCampaignAimQuote(*quotes, asked.profile);
	if (!quote) return Refused();
	switch (quote->status)
	{
		case CoopCampaignAimQuoteStatus::Available: break;
		case CoopCampaignAimQuoteStatus::TeamFull: return Refused(CoopLaptopRefusal::TeamFull);
		case CoopCampaignAimQuoteStatus::AlreadyHired: return Changed();
		default: return Refused();
	}
	CoopCampaignHireRequest request;
	request.sessionEpoch = request.controlRevision = request.economyRevision = request.quoteRevision = request.requestId = 1;
	request.profile = asked.profile;
	request.days = asked.days;
	request.buyGear = asked.gear;
	// Said now, or the player would only see it when the merc comes with empty hands.
	if (asked.gear && !quote->gearAvailable)
		return (gMercProfiles[asked.profile].ubMiscFlags & PROFILE_MISC_FLAG_ALREADY_USED_ITEMS) ? Changed() :
			Refused(CoopLaptopRefusal::Other, L"This equipment cannot be delivered. Choose another kit, or none.");
	if (!ValidCoopCampaignHireRequest(request)) return Invalid();
	const std::int32_t total = quote->total[CoopCampaignHireChoiceIndex(request.days, request.buyGear)];
	if (total > asked.price) return Changed();
	if (total > economy->balance) return Refused(CoopLaptopRefusal::NoMoney);
	const DedicatedCoopAimHireResult hired = HireDedicatedCoopAimMerc(request, *economy, *quotes);
	if (hired.code != DedicatedCoopAimHireCode::Applied)
	{
		if (hired.mutationMayHaveStarted) Broken("an A.I.M. merc was hired only partly");
		return Refused();
	}
	kit.keep();
	hiredProfile = asked.profile;
	return Applied(static_cast<std::uint32_t>(quotes->arrivalMinutes));
}

CoopBookAnswer AimTalk(const CoopAimTalkOrder& asked)
{
	if (!IsProfile(asked.profile, PROFILETYPE_AIM)) return Invalid();
	MERCPROFILESTRUCT& profile = gMercProfiles[asked.profile];
	if (!asked.annoyed)
	{
		profile.ubMiscFlags3 |= PROFILE_MISC_FLAG3_PLAYER_LEFT_MSG_FOR_MERC_AT_AIM;
		return Applied();
	}
	if (profile.bMercStatus == MERC_OK) profile.bMercStatus = MERC_ANNOYED_BUT_CAN_STILL_CONTACT;
	else if (profile.bMercStatus == MERC_ANNOYED_BUT_CAN_STILL_CONTACT) profile.bMercStatus = MERC_ANNOYED_WONT_CONTACT;
	else return Applied();
	// As stock: they forget it in six to sixteen hours.
	AddStrategicEvent(EVENT_AIM_RESET_MERC_ANNOYANCE, GetWorldTotalMin() + 6 * 60 + Random(600), asked.profile);
	return Applied();
}

CoopBookAnswer SeenPages(const CoopLaptopSeenOrder& asked)
{
	if (asked.told & ~CoopLaptopSeenOrder::All) return Invalid();
	ApplyCoopLaptopSeen(asked);
	return Applied();
}

// Stock's M.E.R.C. pages keep what they do next in these; nobody looks at a page here.
class MercPages
{
public:
	~MercPages()
	{
		guiCurrentLaptopMode = mode_; gubArrivedFromMercSubSite = arrived_; gusMercVideoSpeckSpeech = speech_;
		gfMercPlayerDoesntHaveEnoughMoney_DisplayWarning = poor_; fMercHireOverPlayerLimitMerc = full_;
		fMercBuyEquipment = gear_; gSelectedMercKit = kit_; giMercTotalContractCharge = owed_;
	}

private:
	UINT32 mode_ = guiCurrentLaptopMode;
	UINT8 arrived_ = gubArrivedFromMercSubSite;
	UINT16 speech_ = gusMercVideoSpeckSpeech;
	BOOLEAN poor_ = gfMercPlayerDoesntHaveEnoughMoney_DisplayWarning, full_ = fMercHireOverPlayerLimitMerc;
	BOOLEAN gear_ = fMercBuyEquipment;
	UINT8 kit_ = gSelectedMercKit;
	INT32 owed_ = giMercTotalContractCharge;
};

CoopBookAnswer OpenMercAccount()
{
	if (LaptopSaveInfo.gubPlayersMercAccountStatus == MERC_NO_ACCOUNT)
	{
		LaptopSaveInfo.gubPlayersMercAccountStatus = MERC_ACCOUNT_VALID;
		LaptopSaveInfo.guiPlayersMercAccountNumber = Random(99999);
	}
	return Applied();
}

CoopBookAnswer PayMercs()
{
	const MercPages pages;
	giMercTotalContractCharge = static_cast<INT32>(CalculateHowMuchPlayerOwesSpeck());
	// Someone else paid.
	if (giMercTotalContractCharge <= 0) return Applied(1);
	gfMercPlayerDoesntHaveEnoughMoney_DisplayWarning = FALSE;
	SettleMercAccounts();
	if (gfMercPlayerDoesntHaveEnoughMoney_DisplayWarning) return Refused(CoopLaptopRefusal::NoMoney);
	return Applied(CalculateHowMuchPlayerOwesSpeck() == 0 ? 1 : 0);
}

// The pages show only these.
bool OnTheMercSite(std::uint8_t profile)
{
	const UINT16 count = CountAvailableMercsAtMercSite();
	for (UINT16 i = 0; i < count; ++i)
		if (GetAvailableMercIDFromMERCArray(static_cast<UINT8>(i)) == profile) return true;
	return false;
}

CoopBookAnswer HireMercFromMerc(const CoopMercHireOrder& asked, std::uint8_t& hired)
{
	// Mister Kulba's flight has its own story, which this hire does not tell.
	if (!IsProfile(asked.profile, PROFILETYPE_MERC) || asked.profile == JOHN_MERC || asked.kit >= NUM_MERCSTARTINGGEAR_KITS)
		return Invalid();
	const UINT8 account = LaptopSaveInfo.gubPlayersMercAccountStatus;
	if (account != MERC_ACCOUNT_VALID && account != MERC_ACCOUNT_VALID_FIRST_WARNING) return Refused();
	if (!OnTheMercSite(asked.profile) || !IsMercHireable(asked.profile) || gMercProfiles[asked.profile].iMercMercContractLength ||
		(asked.gear && !KitMayBeChosen(asked.profile)))
		return Changed();
	if (!SomeoneCanBeHired()) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	const MercPages pages;
	KitOnTrial kit(asked.profile);
	if (asked.gear) GiveMercGearKit(asked.profile, asked.kit);
	fMercBuyEquipment = asked.gear ? TRUE : FALSE;
	gSelectedMercKit = asked.kit;
	fMercHireOverPlayerLimitMerc = FALSE;
	if (!MercFilesHireMerc(asked.profile))
	{
		if (FindSoldierByProfileID(asked.profile, TRUE)) Broken("a M.E.R.C. merc was hired only partly");
		return Refused(fMercHireOverPlayerLimitMerc ? CoopLaptopRefusal::TeamFull : CoopLaptopRefusal::Other);
	}
	kit.keep();
	hired = asked.profile;
	return Applied(LaptopSaveInfo.sLastHiredMerc.uiArrivalTime);
}

CoopBookAnswer HireImp(const CoopImpOrder& asked, std::uint8_t& hired)
{
	if (!SomeoneCanBeHired()) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	INT32 profile = -1;
	switch (HireFinishedImp(asked.character, asked.price, profile))
	{
		case ImpHire::Done:
			hired = static_cast<std::uint8_t>(profile);
			return Applied(static_cast<std::uint32_t>(profile));
		case ImpHire::Invalid: return Invalid();
		case ImpHire::NoSlot: return Refused();
		case ImpHire::NoMoney: return Refused(CoopLaptopRefusal::NoMoney);
		case ImpHire::TeamFull: return Refused(CoopLaptopRefusal::TeamFull);
		case ImpHire::PriceChanged: return Changed();
		case ImpHire::Failed: break;
	}
	Broken("the I.M.P. character was hired only partly");
}

CoopBookAnswer Insure(const CoopInsuranceOrder& asked)
{
	if (asked.profile >= NUM_PROFILES || asked.profile == NO_PROFILE) return Invalid();
	TacticalActor* const merc = FindSoldierByProfileID(asked.profile, TRUE);
	if (!merc || !MercIsInsurable(merc)) return Changed();
	const INT32 days = CalculateSoldiersInsuranceContractLength(merc);
	const INT32 cost = CalculateInsuranceContractCost(days, asked.profile);
	if (days <= 0 || days != asked.days || cost > asked.price) return Changed();
	if (cost > LaptopSaveInfo.iCurrentBalance) return Refused(CoopLaptopRefusal::NoMoney);
	return PurchaseOrExtendInsuranceForSoldier(merc, static_cast<UINT32>(days)) ? Applied() : Refused();
}

CoopBookAnswer BuyFromBobbyRay(const CoopBobbyRayOrder& asked)
{
	if (!LaptopSaveInfo.fBobbyRSiteCanBeAccessed) return Invalid();
	// A player's own Ja2_Options.ini may allow a longer cart than the server's. Of that only the
	// first items would leave the shop.
	const std::size_t most = BobbyRayCommerceModel::PurchaseLimit(gGameExternalOptions.ubBobbyRayMaxPurchaseAmount);
	if (asked.items.size() > most)
		return Refused(CoopLaptopRefusal::Other, (L"In this game Bobby Ray packs at most " + std::to_wstring(most) +
			L" different items for one order. Take something out of the cart.").c_str());
	std::memset(BobbyRayPurchases, 0, sizeof(BobbyRayPurchases));
	for (std::size_t i = 0; i < asked.items.size(); ++i)
	{
		BobbyRayPurchaseStruct& purchase = BobbyRayPurchases[i];
		purchase.usItemIndex = asked.items[i].item;
		purchase.usBobbyItemIndex = asked.items[i].place;
		purchase.ubNumberPurchased = asked.items[i].count;
		purchase.fUsed = asked.items[i].used ? TRUE : FALSE;
	}
	switch (SellBobbyRayCart(asked.destination, asked.service, asked.price))
	{
		case BobbyRaySale::Done: return Applied();
		case BobbyRaySale::Invalid: return Invalid();
		case BobbyRaySale::Changed: return Changed();
		case BobbyRaySale::NoMoney: return Refused(CoopLaptopRefusal::NoMoney);
		case BobbyRaySale::TooMany: return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
		case BobbyRaySale::Failed: break;
	}
	Broken("Bobby Ray's parcel was packed only partly");
}

CoopBookAnswer SendFlowers(const CoopFlowerOrder& asked)
{
	if (asked.price < 0) return Invalid();
	if (asked.price > LaptopSaveInfo.iCurrentBalance) return Refused(CoopLaptopRefusal::NoMoney);
	AddTransactionToPlayersBook(PURCHASED_FLOWERS, 0, GetWorldTotalMin(), -asked.price);
	// Stock's own number for the capital in its list of towns.
	if (asked.destination == 7) HandleFlowersMeanwhileScene(asked.signedCard ? 0 : 1);
	LaptopSaveInfo.uiFlowerOrderNumber += 1 + Random(2);
	return Applied();
}
}

const std::vector<CoopBookOrderRow>& DedicatedCoopLaptopOrders()
{
	using View = const CoopBookView&;
	using Order = const CoopBookOrder&;
	static const std::vector<CoopBookOrderRow> rows{
		{CoopLaptopOrderKind(CoopLaptopOrder::Mail), [](View view, Order order) { return Carry(view, order, &Mail); }},
		{CoopLaptopOrderKind(CoopLaptopOrder::HireAim), [](View view, Order order) { return CarryHire(view, order, &HireAim); }},
		{CoopLaptopOrderKind(CoopLaptopOrder::AimTalk), [](View view, Order order) { return Carry(view, order, &AimTalk); }},
		{CoopLaptopOrderKind(CoopLaptopOrder::Seen), [](View view, Order order) { return Carry(view, order, &SeenPages); }},
		{CoopLaptopOrderKind(CoopLaptopOrder::OpenMercAccount), [](View view, Order order) {
			if (!order.bytes.empty()) return Invalid();
			DedicatedCoopSectionsChanged(view, order);
			return OpenMercAccount();
		}},
		{CoopLaptopOrderKind(CoopLaptopOrder::PayMercs), [](View view, Order order) {
			if (!order.bytes.empty()) return Invalid();
			if (!MayTrade(view)) return TradeWaits(view);
			DedicatedCoopSectionsChanged(view, order);
			return PayMercs();
		}},
		{CoopLaptopOrderKind(CoopLaptopOrder::HireMerc), [](View view, Order order) { return CarryHire(view, order, &HireMercFromMerc); }},
		{CoopLaptopOrderKind(CoopLaptopOrder::HireImp), [](View view, Order order) { return CarryHire(view, order, &HireImp); }},
		{CoopLaptopOrderKind(CoopLaptopOrder::Insure), [](View view, Order order) { return CarryTrade(view, order, &Insure); }},
		{CoopLaptopOrderKind(CoopLaptopOrder::BuyFromBobbyRay), [](View view, Order order) { return CarryTrade(view, order, &BuyFromBobbyRay); }},
		{CoopLaptopOrderKind(CoopLaptopOrder::SendFlowers), [](View view, Order order) { return CarryTrade(view, order, &SendFlowers); }},
		{CoopLaptopOrderKind(CoopLaptopOrder::ReadFile), [](View view, Order order) { return Carry(view, order, &FileWasRead); }},
	};
	return rows;
}
