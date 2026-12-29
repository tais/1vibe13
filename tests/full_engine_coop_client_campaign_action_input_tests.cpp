#include <Ja2/FullEngineCoopClientCampaignActionInput.h>
#include <Ja2/FullEngineCoopClientSurrenderInput.h>
#include <Ja2/FullEngineCoopClientNpcQuestionInput.h>
#include <Ja2/FullEngineCoopClientBattleNoticeInput.h>
#include <Ja2/FullEngineCoopClientReturnToMapInput.h>
#include <Ja2/FullEngineCoopClientMapPlot.h>
#include <Ja2/FullEngineCoopClientMapEta.h>
#include <Ja2/FullEngineCoopClientMapFilters.h>
#include <Ja2/FullEngineCoopClientMapSquadBoxes.h>
#include <Ja2/FullEngineCoopClientMapMilitiaBoxes.h>
#include <Ja2/FullEngineCoopClientMapMessages.h>
#include <Ja2/FullEngineCoopClientMapTime.h>
#include <Ja2/FullEngineCoopClientMapTimeLead.h>
#include <Ja2/FullEngineCoopClientMapTravelRefusal.h>
#include <Ja2/FullEngineCoopClientMapTeam.h>
#include <Ja2/FullEngineCoopClientMapContract.h>
#include <Ja2/FullEngineCoopClientMapAssign.h>
#include <Ja2/CoopClientAssignMenu.h>
#include <Ja2/FullEngineCoopClientMapBattle.h>
#include <Ja2/FullEngineCoopClientTextWrap.h>
#include <Ja2/DedicatedCoopExitGrid.h>
#include <array>
#include <cstring>
#include <cstdio>
#include <string>

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)
struct Fixture
{
	FullEngineCoopClientCampaignActionInput input;
	CoopCampaignStatus status;
	CoopCampaignGroups groups;
	bool enabled = true, pending = false;
	Fixture()
	{
		status.sessionEpoch = 7; status.revision = 1; status.phase = CoopCampaignPhase::Strategic;
		groups.sessionEpoch = 7; groups.revision = 1; groups.available = true;
		groups.groupCount = groups.memberCount = 2;
		groups.groups[0].id = {1, 10}; groups.groups[0].x = 9; groups.groups[0].y = 1;
		groups.groups[0].memberCount = 1;
		groups.groups[1].id = {2, 20}; groups.groups[1].x = 4; groups.groups[1].y = 8;
		groups.groups[1].firstMember = groups.groups[1].memberCount = 1;
		groups.members[0].actor = {1, 1}; groups.members[1].actor = {2, 1};
	}
	// Another player leads time and both are ready (S5d's boxes).
	void led(bool ready = true)
	{
		status.timeLeader[0] = 9; status.leadershipRevision = 1;
		status.timeLeaderReady = ready; status.readyPeers = ready ? 2 : 1;
	}
	void battle(bool placement = false)
	{
		status.arrival.decision = 3; status.arrival.kind = CoopCampaignArrivalKind::Battle;
		status.arrival.stage = CoopCampaignArrivalStage::Prepared;
		status.arrival.x = 10; status.arrival.y = 1; status.arrival.pendingCount = 1;
		status.arrival.involvedMercs = 2; status.arrival.nativeEnterSector = true;
		status.arrival.nativeRetreat = true; status.arrival.nativePlacement = placement;
	}
};

// Stock's contract menu from the list's contract column (S2b).
void MapContract()
{
	using Contract = FullEngineCoopClientMapContract;
	CoopCampaignTeam team;
	team.sessionEpoch = 7; team.revision = 1; team.available = true; team.memberCount = 2;
	auto& aim = team.members[0];
	aim.actor = {3, 11}; aim.profile = 7; aim.life = 80; aim.lifeMax = 80; aim.aimMerc = true;
	aim.salary = {1000, 6000, 11000};
	auto& other = team.members[1];
	other.actor = {4, 12}; other.profile = 60; other.life = 70; other.lifeMax = 70;
	const auto shadedLines = [](const CoopCampaignTeamMember& member, bool known, std::int32_t balance) {
		unsigned mask = 0;
		for (std::uint8_t line = 0; line < Contract::LineCount; ++line)
			if (Contract::Shaded(member, line, known, balance)) mask |= 1u << line;
		return mask;
	};
	constexpr unsigned extensions = (1u << Contract::Day) | (1u << Contract::Week) | (1u << Contract::TwoWeeks);

	// CanExtendContractForCharSlot (and the dead's Remove Merc menu, not here).
	CHECK(Contract::Available(aim) && Contract::Available(other), "living mercs on the map have the menu");
	auto away = aim; away.assignment = FullEngineCoopClientMapTeam::InTransit;
	CHECK(!Contract::Available(away), "no menu in transit");
	away.assignment = FullEngineCoopClientMapTeam::Pow;
	CHECK(!Contract::Available(away), "no menu for a POW");
	away = aim; away.vehicleActor = true; away.vehiclePassengers = true;
	CHECK(!Contract::Available(away), "no menu for a vehicle carrying passengers");
	away.vehiclePassengers = false;
	CHECK(Contract::Available(away), "an empty vehicle has the menu");
	away = aim; away.life = 0;
	CHECK(!Contract::Available(away), "the dead have stock's Remove Merc menu, not this one");

	// HandleShadingOfLinesForContractMenu.
	CHECK(shadedLines(aim, true, 100000) == 0, "an AIM merc with the money in the bank: nothing shaded");
	CHECK(shadedLines(aim, true, 6000) == (1u << Contract::TwoWeeks), "a price above the balance is shaded");
	CHECK(shadedLines(aim, true, 999) == extensions, "no price within the balance");
	CHECK(shadedLines(aim, true, -5) == ((1u << Contract::Week) | (1u << Contract::TwoWeeks)),
		"in debt, stock's unsigned day comparison leaves the day unshaded");
	CHECK(shadedLines(other, true, 100000) == extensions, "only AIM contracts extend");
	auto hurt = aim; hurt.life = Contract::OkLife - 1;
	CHECK(shadedLines(hurt, true, 100000) == extensions, "a merc below OKLIFE cannot decide");
	hurt.life = Contract::OkLife;
	CHECK(shadedLines(hurt, true, 100000) == 0, "OKLIFE is enough");
	CHECK(shadedLines(aim, false, 0) == extensions, "an unknown balance shades the extensions");

	// Opening, highlight and the lines.
	Contract menu;
	CHECK(menu.state() == Contract::State::Closed && !menu.open() && !menu.confirming(), "closed at first");
	CHECK(!menu.openFor(away, 100, 200) && menu.state() == Contract::State::Closed, "no menu for the dead");
	CHECK(menu.openFor(aim, 100, 200) && menu.open() && menu.merc() == aim.actor && menu.x() == 115 && menu.y() == 200,
		"the menu opens 15 pixels right of the mouse");
	menu.hover(Contract::Week, aim, true, 100000);
	CHECK(menu.highlight() == Contract::Week, "the line under the mouse lights");
	menu.hover(Contract::Funds, aim, true, 100000);
	CHECK(menu.highlight() == -1, "the title never lights");
	menu.hover(Contract::TwoWeeks, aim, true, 6000);
	CHECK(menu.highlight() == -1, "a shaded line never lights");
	menu.hover(-1, aim, true, 100000);
	CHECK(menu.highlight() == -1, "off the lines nothing lights");
	auto choice = menu.release(Contract::TwoWeeks, false, aim, true, 6000);
	CHECK(!choice.send && menu.open(), "a shaded line does nothing");
	choice = menu.release(Contract::Funds, false, aim, true, 100000);
	CHECK(!choice.send && menu.open(), "the title does nothing");
	choice = menu.release(Contract::Week, false, aim, true, 100000);
	CHECK(choice.send && !choice.dismiss && choice.length == 2 && choice.merc == aim.actor &&
		menu.state() == Contract::State::Closed, "a week extends that merc's contract and closes the menu");
	CHECK(menu.openFor(aim, 0, 0) && !menu.release(Contract::Cancel, false, aim, true, 100000).send && !menu.open(),
		"Cancel closes the menu");
	CHECK(menu.openFor(aim, 0, 0) && !menu.release(Contract::Day, true, aim, true, 100000).send && !menu.open(),
		"a right click on a line closes the menu");
	CHECK(menu.openFor(aim, 0, 0) && !menu.release(-1, false, aim, true, 100000).send && !menu.open(),
		"a click off the menu closes it");

	// Dismiss and stock's "Are you sure?".
	CHECK(menu.openFor(other, 0, 0), "a merc from elsewhere has the menu to be dismissed");
	choice = menu.release(Contract::Dismiss, false, other, true, 0);
	CHECK(!choice.send && menu.confirming() && !menu.open() && menu.merc() == other.actor,
		"Dismiss closes the menu and asks first");
	choice = menu.release(Contract::Day, false, other, true, 0);
	CHECK(!choice.send && menu.confirming(), "the question takes no menu clicks");
	choice = menu.answer(false);
	CHECK(!choice.send && menu.state() == Contract::State::Closed, "NO fires nobody");
	(void)menu.openFor(other, 0, 0);
	(void)menu.release(Contract::Dismiss, false, other, true, 0);
	choice = menu.answer(true);
	CHECK(choice.send && choice.dismiss && choice.merc == other.actor && menu.state() == Contract::State::Closed,
		"YES dismisses exactly that merc");
	CHECK(!menu.answer(true).send, "no question, no answer");

	// The menu follows its merc on the replicated team.
	(void)menu.openFor(aim, 0, 0);
	CHECK(menu.follow(&team) == &team.members[0] && menu.open(), "the menu stays while its merc can have it");
	team.members[0].assignment = FullEngineCoopClientMapTeam::Pow;
	CHECK(!menu.follow(&team) && !menu.open(), "the menu closes once its merc can no longer have it");
	team.members[0].assignment = 0;
	(void)menu.openFor(other, 0, 0);
	(void)menu.release(Contract::Dismiss, false, other, true, 0);
	team.members[1].actor.incarnation = 13;
	CHECK(!menu.follow(&team) && menu.state() == Contract::State::Closed, "the question closes once its merc is gone");
	(void)menu.openFor(aim, 0, 0);
	CHECK(!menu.follow(nullptr) && !menu.open(), "no team, no menu");

	// The sleep and contract cells' glows (HighLightSleepLine, ContractListRegionBoxGlow).
	FullEngineCoopClientMapTeam list;
	list.tick(1000, false);
	CHECK(list.sleepLine() == -1 && list.contractLine() == -1 && list.contractGlow() == 0, "no cell glows at first");
	list.glowCells(2, 4);
	list.tick(1070, false);
	CHECK(list.sleepLine() == 2 && list.sleepGlow() == 6 && list.contractLine() == 4 && list.contractGlow() == 1,
		"the sleep glow starts from 5, the contract glow from black, each a step per 70 ms");
	list.tick(1100, false);
	CHECK(list.sleepGlow() == 6 && list.contractGlow() == 1, "no step before the glow timer runs out");
	for (std::uint64_t now = 1140; now <= 1140 + 70 * 7; now += 70) list.tick(now, false);
	CHECK(list.contractGlow() == 9, "the contract glow climbs to bright red");
	list.glowCells(3, 4);
	list.tick(2000, false);
	CHECK(list.sleepGlow() == 6 && list.contractGlow() == 10, "a new sleep row starts over; the contract glow walks on");
	list.tick(2070, false);
	CHECK(list.contractGlow() == 9, "and turns back at the top");
	list.glowCells(-1, -1);
	list.tick(2140, false);
	CHECK(list.contractGlow() == 0 && list.sleepLine() == -1, "with nothing glowing the contract glow goes black");
}

// The boxes beside stock's assignment menu whose lines the server writes.
void AssignMenuBoxes()
{
	using Kind = CoopAssignBox;
	using Act = CoopAssignAct;
	using Shade = CoopAssignShade;
	using Work = CoopAssignWork;
	const auto line = [](std::uint8_t place, Act act, std::uint8_t opens = 0, Work work = Work::None, Shade shade = Shade::Green) {
		CoopAssignLine made;
		made.place = place; made.act = act; made.opens = opens; made.work = work; made.shade = shade;
		return made;
	};
	CoopAssignMenu menu;
	menu.merc = {3, 11};
	menu.boxes = {
		{Kind::Main, 0, {line(7, Act::Open, 1), line(8, Act::Open, 3), line(11, Act::Order, 0, Work::Fortify), line(15, Act::Open, 5)}},
		{Kind::Snitch, 0, {line(0, Act::Open, 2), line(1, Act::Close)}},
		{Kind::SnitchToggle, 0, {line(0, Act::Nothing, 0, Work::None, Shade::Gray), line(1, Act::Order, 0, Work::SnitchOff), line(2, Act::Close)}},
		{Kind::Training, 0, {line(0, Act::Open, 4), line(1, Act::Order, 0, Work::TrainWorkers), line(2, Act::Close)}},
		{Kind::Attribute, 0, {line(0, Act::Order, 0, Work::TrainSelf), line(1, Act::Close)}},
		{Kind::Facility, 0, {line(0, Act::Open, 6), line(1, Act::Close)}},
		{Kind::FacilityWork, 4, {line(0, Act::Order, 0, Work::Facility, Shade::Yellow), line(1, Act::Close)}},
		{Kind::Prisoners, 0, {line(0, Act::Order, 0, Work::Interrogate), line(1, Act::Close)}},
	};
	CoopClientAssignMenu open;
	CHECK(!CoopClientAssignMenu::first(menu, 1) && CoopClientAssignMenu::first(menu, 11) && open.parentLine(menu) == -1,
		"a line the server does not list is not this menu's");
	const CoopAssignLine* order = open.clickFirst(menu, 11);
	CHECK(order && order->work == Work::Fortify && !open.open(), "a line without a box is an order");
	CHECK(!open.clickFirst(menu, 8) && open.open() == 1 && open.box(menu, 0)->kind == Kind::Training && open.parentLine(menu) == 8,
		"Train opens its box beside it and stays lit");
	CHECK(!open.clickFirst(menu, 11) && open.open() == 1, "the main box ignores clicks while another is open");
	CHECK(open.highlight(menu, 0, 0, 1) == 1 && open.highlight(menu, 0, 1, 1) == -1 && open.highlight(menu, 0, 0, -1) == -1,
		"the line under the mouse is lit");
	CHECK(!open.click(menu, 0, 0, false) && open.open() == 2 && open.box(menu, 1)->kind == Kind::Attribute &&
		open.highlight(menu, 0, 0, 1) == 0, "Practise opens the stats and stays lit");
	CHECK(!open.click(menu, 1, 0, true) && open.open() == 2, "the stats know no right button");
	order = open.click(menu, 1, 0, false);
	CHECK(order && order->work == Work::TrainSelf && open.open() == 2, "a stat is an order, and the boxes wait for its answer");
	CHECK(!open.click(menu, 0, 1, false) && open.open() == 1, "a click on the training box closes the stats first");
	order = open.click(menu, 0, 1, false);
	CHECK(order && order->work == Work::TrainWorkers, "and then it counts");
	CHECK(!open.click(menu, 0, 2, false) && !open.open(), "Cancel closes the box it is in");
	CHECK(!open.click(menu, 0, 0, false) && !open.open(), "a closed box takes no clicks");

	(void)open.clickFirst(menu, 7);
	CHECK(!open.click(menu, 0, 0, false) && open.open() == 2 && !open.click(menu, 0, 1, false) && open.open() == 2,
		"the snitch box waits for its own to close");
	CHECK(!open.click(menu, 1, 0, false) && open.highlight(menu, 1, 1, 0) == -1 && open.highlight(menu, 1, 1, 1) == 1,
		"a gray line does nothing and does not light");
	CHECK(!open.click(menu, 1, 2, false) && open.open() == 1, "its Cancel closes only that box");
	open.close();

	(void)open.clickFirst(menu, 15);
	(void)open.click(menu, 0, 0, false);
	order = open.click(menu, 1, 0, false);
	CHECK(order && order->work == Work::Facility && open.highlight(menu, 1, 1, 0) == 0, "a yellow line lights and asks the server why not");
	open.showPrisoners(menu);
	CHECK(open.open() == 3 && open.box(menu, 2)->kind == Kind::Prisoners, "the box of prisoners opens as the fourth");
	open.showPrisoners(menu);
	CHECK(open.open() == 3, "there is never a fifth");
	order = open.click(menu, 2, 0, false);
	CHECK(order && order->work == Work::Interrogate, "which prisoners is an order too");
	CoopAssignMenu chosen = menu;
	chosen.boxes[7].lines[0].shade = Shade::Gray;
	order = open.click(chosen, 2, 0, false);
	CHECK(order && order->work == Work::Interrogate && open.highlight(chosen, 2, 2, 0) == -1,
		"stock's gray line of the prisoners chosen before still takes the click");

	// The server writes the menu again: boxes are found by what they are, not by number.
	CoopAssignMenu moved = menu;
	moved.boxes.erase(moved.boxes.begin() + 1, moved.boxes.begin() + 3);
	moved.boxes[0].lines.erase(moved.boxes[0].lines.begin());
	for (CoopAssignBoxPage& box : moved.boxes)
		for (CoopAssignLine& one : box.lines)
			if (one.opens) one.opens = static_cast<std::uint8_t>(one.opens - 2);
	open.follow(moved);
	CHECK(open.open() == 3 && open.box(moved, 1)->kind == Kind::FacilityWork && open.parentLine(moved) == 15,
		"the boxes stay open when others disappear");
	moved.boxes[4].key = 5;
	open.follow(moved);
	CHECK(open.open() == 1 && open.box(moved, 0)->kind == Kind::Facility, "work at another facility is another box");
	CHECK(!open.click(moved, 0, 0, true) && open.open() == 1, "a right click on the facilities closes only what is beside them");
	open.follow(CoopAssignMenu{});
	CHECK(!open.open() && !open.box(menu, 0), "without a menu nothing is open");
}

// Stock's squad box from On Duty (S2d): CreateSquadBox,
// HandleShadingOfLinesForSquadMenu, SquadMenuMvtCallBack, SquadMenuBtnCallback.
void MapAssignSquads()
{
	using Assign = FullEngineCoopClientMapAssign;
	using Box = Assign::Box;
	using Shade = Assign::Shade;
	using Message = Assign::Message;
	namespace Menu = CoopCampaignAssignMenu;
	namespace Join = CoopCampaignSquadJoin;
	CoopCampaignTeam team;
	team.sessionEpoch = 7; team.revision = 1; team.available = true; team.memberCount = 2;
	team.squadSize = 6; team.squadLines = 8;
	auto& merc = team.members[0];
	merc.actor = {3, 11}; merc.profile = 7; merc.life = 80; merc.lifeMax = 80; merc.assignment = 0;
	merc.assignMenu = Menu::OnDuty;
	const std::uint8_t joins[] = {Join::AlreadyIn, Join::Can, Join::Full, Join::TooFar, Join::SquadMoving, Join::Vehicle,
		Join::Cannot, Join::Moving};
	for (std::size_t squad = 0; squad < 8; ++squad) merc.squadJoin[squad] = joins[squad];
	auto& escort = team.members[1];
	escort.actor = {4, 12}; escort.profile = 60; escort.life = 70; escort.lifeMax = 70; escort.epc = true;
	escort.assignMenu = Menu::OnDuty; escort.squadJoin[0] = Join::Can;
	CHECK(ValidCoopCampaignTeam(team), "the squad fixture is a valid team");

	CHECK(Assign::ShadeOf(Box::Main, merc, Assign::OnDuty) == Shade::Green &&
		Assign::ShadeOf(Box::Epc, escort, Assign::EpcOnDuty) == Shade::Green, "On Duty is green for a merc who can go on duty");
	auto unlisted = merc; unlisted.squadJoin = {};
	auto unlistedEscort = escort; unlistedEscort.squadJoin = {};
	CHECK(Assign::ShadeOf(Box::Main, unlisted, Assign::OnDuty) == Shade::Gray &&
		Assign::ShadeOf(Box::Epc, unlistedEscort, Assign::EpcOnDuty) == Shade::Gray,
		"without squads to list (the server's squad size is bad) On Duty is gray");
	CHECK(Assign::SquadLines(merc) == 8 && Assign::LineCountOf(Box::Squad, merc) == 9 && Assign::SquadLines(escort) == 1 &&
		Assign::LineCountOf(Box::Squad, escort) == 2, "the squads the box lists, then Cancel");
	CHECK(Assign::ShadeOf(Box::Squad, merc, 1) == Shade::Green && Assign::ShadeOf(Box::Squad, merc, 6) == Shade::Gray &&
		Assign::ShadeOf(Box::Squad, merc, 0) == Shade::Yellow && Assign::ShadeOf(Box::Squad, merc, 2) == Shade::Yellow &&
		Assign::ShadeOf(Box::Squad, merc, 3) == Shade::Yellow && Assign::ShadeOf(Box::Squad, merc, 4) == Shade::Yellow &&
		Assign::ShadeOf(Box::Squad, merc, 5) == Shade::Yellow && Assign::ShadeOf(Box::Squad, merc, 7) == Shade::Yellow &&
		Assign::ShadeOf(Box::Squad, merc, 8) == Shade::Green,
		"a squad the merc can join green, one stock can't explain gray, the rest yellow, Cancel green");

	Assign menu;
	CHECK(menu.openFor(merc) && !menu.release(Box::Main, Assign::OnDuty, false, merc).send() && menu.second() == Box::Squad,
		"On Duty opens the squad box");
	menu.hover(Box::Squad, 6, merc);
	CHECK(menu.highlight(Box::Main) == Assign::OnDuty && menu.highlight(Box::Squad) == -1,
		"On Duty stays lit, and a gray squad does not light");
	menu.hover(Box::Squad, 2, merc);
	CHECK(menu.highlight(Box::Squad) == 2, "a yellow squad lights");
	menu.hover(Box::Squad, 8, merc);
	CHECK(menu.highlight(Box::Squad) == 8, "Cancel lights");
	CHECK(!menu.release(Box::Main, Assign::Train, false, merc).send() && menu.second() == Box::Squad,
		"the main box ignores clicks while the squad box shows");
	CHECK(!menu.release(Box::Squad, 1, true, merc).send() && menu.second() == Box::Squad,
		"the squad box takes the left button only");
	struct Said { std::uint8_t line; Message message; };
	for (const Said said : {Said{2, Message::SquadFull}, Said{3, Message::SquadTooFar}, Said{4, Message::SquadMoving},
		Said{5, Message::SquadVehicle}, Said{6, Message::SquadCannot}, Said{7, Message::SquadCannot}})
	{
		CHECK(!menu.release(Box::Squad, said.line, false, merc).send() && menu.message() == said.message &&
			menu.messageSquad() == said.line && menu.second() == Box::Squad, "a squad the merc can't join says why, gray ones too");
		menu.hover(Box::Squad, 1, merc);
		CHECK(menu.highlight(Box::Squad) == -1, "nothing lights under the message");
		menu.answer();
		CHECK(menu.message() == Message::None && menu.second() == Box::Squad, "OK leaves the squad box");
	}
	CHECK(!menu.release(Box::Squad, 0, false, merc).send() && !menu.active(), "the merc's own squad closes the menu, no order");
	CHECK(menu.openFor(merc) && !menu.release(Box::Main, Assign::OnDuty, false, merc).send() &&
		!menu.release(Box::Squad, 8, false, merc).send() && menu.first() == Box::Main && menu.second() == Box::None,
		"Cancel closes the squad box only");
	(void)menu.release(Box::Main, Assign::OnDuty, false, merc);
	const auto joined = menu.release(Box::Squad, 1, false, merc);
	CHECK(joined.send() && joined.kind == Assign::Kind::Squad && joined.stat == 2 && joined.merc == merc.actor && !menu.active(),
		"a squad the merc can join assigns it (the squad + 1) and closes the menu");
	CHECK(menu.openFor(merc) && !menu.release(Box::Main, Assign::OnDuty, false, merc).send() &&
		!menu.release(Box::Main, Assign::Doctor, true, merc).send() && menu.first() == Box::Main && menu.second() == Box::None,
		"a right click on the main box closes the squad box");
	(void)menu.release(Box::Main, Assign::OnDuty, false, merc);
	CHECK(!menu.release(Box::Squad, 9, false, merc).send() && !menu.active(), "past the box's lines the mask closes everything");
	CHECK(menu.openFor(escort) && !menu.release(Box::Epc, Assign::EpcOnDuty, false, escort).send() && menu.second() == Box::Squad,
		"the EPC box's On Duty opens the squad box");
	menu.hover(Box::None, -1, escort);
	CHECK(menu.highlight(Box::Epc) == Assign::EpcOnDuty, "the EPC box keeps On Duty lit");
	const auto escorted = menu.release(Box::Squad, 0, false, escort);
	CHECK(escorted.send() && escorted.kind == Assign::Kind::Squad && escorted.stat == 1, "an escort joins squad 1");
	auto unfit = merc; unfit.assignMenu = 0;
	CHECK(menu.openFor(unfit) && !menu.release(Box::Main, Assign::OnDuty, false, unfit).send() && menu.second() == Box::None,
		"a gray On Duty opens nothing");
}

// Several selected mercs in several sectors: one question about all of the fees.
void MapAssignMilitiaSeveral()
{
	using Assign = FullEngineCoopClientMapAssign;
	using Box = Assign::Box;
	using Message = Assign::Message;
	using List = FullEngineCoopClientMapTeam;
	namespace Menu = CoopCampaignAssignMenu;
	CoopCampaignTeam team;
	team.sessionEpoch = 7; team.revision = 1; team.available = true; team.memberCount = 6;
	List::Names names{};
	for (std::size_t index = 0; index < team.memberCount; ++index)
	{
		auto& member = team.members[index];
		member.actor = {static_cast<std::uint16_t>(index + 1), 1};
		member.life = member.lifeMax = 80; member.y = 1; member.x = static_cast<std::uint8_t>(9 + index / 2);
		member.assignMenu = Menu::OnDuty | Menu::TrainMilitiaBasic | Menu::TrainMilitia;
		member.militiaFee = 750;
		names[index][0] = static_cast<wchar_t>(L'A' + index);
	}
	// Two of them in each of the sectors 9 and 10; in 11 one who cannot and one on the move.
	team.members[4].assignMenu = Menu::OnDuty | Menu::TrainMilitiaBasic;
	team.members[4].militiaRefusal = CoopCampaignMilitiaRefusal::Trainers;
	team.members[5].betweenSectors = true;
	constexpr List::Mine mine = [](TacticalEntityId) noexcept { return true; };
	List list;
	list.show(22);
	list.synchronize(&team, names, true);
	auto& merc = team.members[0];
	Assign menu;
	const auto train = [&](std::int32_t balance) {
		(void)menu.openFor(merc); (void)menu.follow(&team, &list);
		(void)menu.release(Box::Main, Assign::Militia, false, merc); (void)menu.follow(&team, &list);
		return menu.release(Box::Militia, Assign::MilitiaTrain, false, merc, true, balance);
	};
	CHECK(!train(5000).send() && menu.messageSectors() == 1 && menu.messageFee() == 750, "one alone: their own sector");
	list.choose(0);
	list.chooseTo(5, mine);
	CHECK(!train(5000).send() && menu.question() && menu.messageSectors() == 2 && menu.messageFee() == 1500,
		"several: each unpaid sector once, without who cannot train");
	CHECK(menu.follow(&team, &list) == &merc && menu.question(), "the question stands");
	const auto agreed = menu.answer(true);
	CHECK(agreed.kind == Assign::Kind::TrainMilitia && agreed.stat == 1 && agreed.merc == merc.actor, "one yes");
	CHECK(!train(1499).send() && menu.message() == Message::MilitiaCantAfford && menu.messageFee() == 1500, "money for one sector is not enough");
	merc.militiaFee = team.members[1].militiaFee = 0;
	CHECK(!train(5000).send() && menu.question() && menu.messageSectors() == 1 && menu.messageFee() == 750,
		"the clicked merc's sector is paid, another's is not: that one is asked for");
	list.chooseAlone();
	CHECK(menu.follow(&team, &list) == nullptr && !menu.answer(true).send(), "another selection ends the question");
	CHECK(train(5000).send(), "alone in a paid sector there is nothing to ask");
	merc.militiaFee = team.members[2].militiaFee = 0x7FFFFFFF;
	list.chooseTo(5, mine);
	CHECK(Assign::FeesOf(team, &list, merc).total == 0x7FFFFFFF, "no sum is too large");
}

void MapAssignMilitia()
{
	using Assign = FullEngineCoopClientMapAssign;
	using Box = Assign::Box;
	using Shade = Assign::Shade;
	using Message = Assign::Message;
	using Kind = Assign::Kind;
	namespace Menu = CoopCampaignAssignMenu;
	namespace Refusal = CoopCampaignMilitiaRefusal;
	CoopCampaignTeam team;
	team.sessionEpoch = 7; team.revision = 1; team.available = true; team.memberCount = 1;
	auto& merc = team.members[0];
	merc.actor = {3, 11}; merc.profile = 7; merc.life = 80; merc.lifeMax = 80; merc.assignment = 0; merc.x = 9; merc.y = 1;
	merc.assignMenu = Menu::OnDuty | Menu::TrainMilitiaBasic | Menu::TrainMilitia;
	merc.militiaFee = 750;
	CHECK(ValidCoopCampaignTeam(team), "the militia fixture is a valid team");

	// The main box's Militia line: stock's "very basic check", CanCharacterOnDuty.
	CHECK(Assign::ShadeOf(Box::Main, merc, Assign::Militia) == Shade::Green, "Militia is green for a merc who can go on duty");
	auto offDuty = merc; offDuty.assignMenu = Menu::TrainMilitiaBasic | Menu::TrainMilitia;
	CHECK(Assign::ShadeOf(Box::Main, offDuty, Assign::Militia) == Shade::Gray, "and gray for one who can't");
	// HandleShadingOfLinesForMilitiaMenu.
	auto basic = merc; basic.assignMenu = Menu::OnDuty | Menu::TrainMilitiaBasic; basic.militiaRefusal = Refusal::Loyalty;
	auto unfit = merc; unfit.assignMenu = Menu::OnDuty; unfit.militiaFee = 0;
	CHECK(Assign::LineCountOf(Box::Militia, merc) == 2 && Assign::ShadeOf(Box::Militia, merc, Assign::MilitiaTrain) == Shade::Green &&
		Assign::ShadeOf(Box::Militia, basic, Assign::MilitiaTrain) == Shade::Yellow &&
		Assign::ShadeOf(Box::Militia, unfit, Assign::MilitiaTrain) == Shade::Gray &&
		Assign::ShadeOf(Box::Militia, unfit, Assign::MilitiaCancel) == Shade::Green,
		"Train and Cancel: Train green when the merc can train now, yellow on the basic check alone, else gray");

	Assign menu;
	CHECK(menu.openFor(merc) && !menu.release(Box::Main, Assign::Militia, false, merc).send() && menu.second() == Box::Militia,
		"Militia opens the militia box");
	menu.hover(Box::Militia, Assign::MilitiaTrain, merc);
	CHECK(menu.highlight(Box::Main) == Assign::Militia && menu.highlight(Box::Militia) == Assign::MilitiaTrain,
		"Militia stays lit and Train lights");
	CHECK(!menu.release(Box::Main, Assign::Doctor, false, merc).send() && menu.second() == Box::Militia,
		"the main box ignores clicks while the militia box shows");
	CHECK(!menu.release(Box::Militia, Assign::MilitiaTrain, true, merc).send() && menu.second() == Box::Militia &&
		menu.message() == Message::None, "the militia box takes the left button only");
	CHECK(!menu.release(Box::Militia, Assign::MilitiaCancel, false, merc).send() && menu.first() == Box::Main &&
		menu.second() == Box::None, "Cancel closes the militia box only");
	CHECK(menu.openFor(unfit) && !menu.release(Box::Main, Assign::Militia, false, unfit).send() &&
		!menu.release(Box::Militia, Assign::MilitiaTrain, false, unfit).send() && menu.second() == Box::Militia &&
		menu.message() == Message::None, "a gray Train is ignored");
	menu.hover(Box::Militia, Assign::MilitiaTrain, unfit);
	CHECK(menu.highlight(Box::Militia) == -1, "a gray Train does not light");

	// CanCharacterTrainMilitiaWithErrorReport: each refusal shows its box and the menu stays.
	struct Said { std::uint8_t refusal, value; Message message; };
	for (const Said said : {Said{Refusal::Enemies, 0, Message::MilitiaEnemies},
		Said{Refusal::NoVolunteers, 0, Message::MilitiaNoVolunteers}, Said{Refusal::NoGuns, 0, Message::MilitiaNoGuns},
		Said{Refusal::Leadership, 0, Message::MilitiaLeadership}, Said{Refusal::Loyalty, 0, Message::MilitiaLoyalty},
		Said{Refusal::Full, 4, Message::MilitiaFull}, Said{Refusal::Trainers, 2, Message::MilitiaTrainers}})
	{
		auto refused = basic; refused.militiaRefusal = said.refusal; refused.militiaValue = said.value;
		CHECK(menu.openFor(refused) && !menu.release(Box::Main, Assign::Militia, false, refused).send() &&
			!menu.release(Box::Militia, Assign::MilitiaTrain, false, refused, true, 100000).send() &&
			menu.message() == said.message && menu.messageValue() == said.value && menu.second() == Box::Militia &&
			!menu.question(), "a refusal shows stock's box saying why over the menu");
		CHECK(!menu.answer().send() && menu.message() == Message::None && menu.second() == Box::Militia,
			"OK leaves the militia box");
	}
	// A green line whose error report still refuses (stock's two checks can differ) says why too.
	auto stale = merc; stale.militiaRefusal = Refusal::Trainers; stale.militiaValue = 1;
	CHECK(menu.openFor(stale) && !menu.release(Box::Main, Assign::Militia, false, stale).send() &&
		!menu.release(Box::Militia, Assign::MilitiaTrain, false, stale).send() && menu.message() == Message::MilitiaTrainers,
		"the error report decides a click, as in stock");

	// The fee (HandleInterfaceMessageForCostOfTrainingMilitia).
	auto paid = merc; paid.militiaFee = 0;
	CHECK(menu.openFor(paid) && !menu.release(Box::Main, Assign::Militia, false, paid).send(), "the militia box opens");
	const auto trained = menu.release(Box::Militia, Assign::MilitiaTrain, false, paid, true, 0);
	CHECK(trained.send() && trained.kind == Kind::TrainMilitia && trained.stat == 0 && trained.merc == paid.actor &&
		!menu.active(), "in a paid sector Train goes out at once, with no yes to a fee, and the menu closes");
	CHECK(menu.openFor(merc) && !menu.release(Box::Main, Assign::Militia, false, merc).send() &&
		!menu.release(Box::Militia, Assign::MilitiaTrain, false, merc, true, 750).send() && menu.question() &&
		menu.message() == Message::MilitiaFee && menu.messageFee() == 750 && !menu.open() && menu.active(),
		"in an unpaid sector the menu closes and stock's question asks about the fee the balance covers");
	menu.hover(Box::Militia, Assign::MilitiaTrain, merc);
	CHECK(menu.highlight(Box::Militia) == -1 && menu.follow(&team) == &team.members[0] && menu.question(),
		"the question stands alone while its merc is on the team");
	CHECK(!menu.answer(false).send() && !menu.active(), "NO sends nothing and ends it");
	(void)menu.openFor(merc); (void)menu.release(Box::Main, Assign::Militia, false, merc);
	(void)menu.release(Box::Militia, Assign::MilitiaTrain, false, merc, true, 5000);
	const auto agreed = menu.answer(true);
	CHECK(agreed.send() && agreed.kind == Kind::TrainMilitia && agreed.stat == 1 && agreed.merc == merc.actor && !menu.active(),
		"YES sends the training with the player's yes to the fee");
	(void)menu.openFor(merc); (void)menu.release(Box::Main, Assign::Militia, false, merc);
	CHECK(!menu.release(Box::Militia, Assign::MilitiaTrain, false, merc, true, 749).send() &&
		menu.message() == Message::MilitiaCantAfford && !menu.question() && menu.messageFee() == 750 && !menu.open(),
		"a balance short of the fee gets stock's \"can't afford\" box instead");
	CHECK(!menu.answer().send() && !menu.active(), "its OK ends it without an order");
	(void)menu.openFor(merc); (void)menu.release(Box::Main, Assign::Militia, false, merc);
	CHECK(!menu.release(Box::Militia, Assign::MilitiaTrain, false, merc).send() && menu.question(),
		"an unknown balance asks (the server checks the funds)");
	// The fee's boxes close once their quote no longer holds: another player
	// or the clock can change it under them, and YES must not pay a fee the
	// player was not shown.
	const auto quoteBreaks = [&](auto change, const char* what) {
		const auto before = team.members[0];
		(void)menu.openFor(merc); (void)menu.release(Box::Main, Assign::Militia, false, merc);
		(void)menu.release(Box::Militia, Assign::MilitiaTrain, false, merc, true, 5000);
		CHECK(menu.question() && menu.follow(&team) == &team.members[0] && menu.question(), "the question stands while its quote holds");
		change(team.members[0]);
		CHECK(menu.follow(&team) == nullptr && !menu.active() && !menu.answer(true).send(), what);
		team.members[0] = before;
	};
	quoteBreaks([](auto& m) { m.x = 10; }, "the merc in another sector closes the question");
	quoteBreaks([](auto& m) { m.z = 1; }, "the merc underground closes the question");
	quoteBreaks([](auto& m) { m.betweenSectors = true; }, "the merc setting off closes the question");
	quoteBreaks([](auto& m) { m.militiaFee = 1500; }, "a new fee closes the question (Train asks again)");
	quoteBreaks([](auto& m) { m.militiaFee = 0; }, "a sector paid meanwhile closes the question");
	quoteBreaks([](auto& m) { m.militiaRefusal = Refusal::Full; m.militiaValue = 1;
		m.assignMenu = static_cast<std::uint16_t>(m.assignMenu & ~Menu::TrainMilitia); },
		"a training check that now refuses closes the question");
	(void)menu.openFor(merc); (void)menu.release(Box::Main, Assign::Militia, false, merc);
	(void)menu.release(Box::Militia, Assign::MilitiaTrain, false, merc, true, 10);
	CHECK(menu.message() == Message::MilitiaCantAfford && menu.follow(&team) == &team.members[0],
		"the \"can't afford\" box stands while its quote holds");
	merc.militiaFee = 0;
	CHECK(menu.follow(&team) == nullptr && !menu.active(), "and closes as well once the quote no longer holds");
	merc.militiaFee = 750;
	(void)menu.openFor(merc); (void)menu.release(Box::Main, Assign::Militia, false, merc);
	(void)menu.release(Box::Militia, Assign::MilitiaTrain, false, merc, true, 5000);
	team.memberCount = 0;
	CHECK(menu.follow(&team) == nullptr && !menu.active(), "the question goes when its merc leaves the team");
}

void MapAssign()
{
	using Assign = FullEngineCoopClientMapAssign;
	using Box = Assign::Box;
	using Shade = Assign::Shade;
	namespace Menu = CoopCampaignAssignMenu;
	CoopCampaignTeam team;
	team.sessionEpoch = 7; team.revision = 1; team.available = true; team.memberCount = 3;
	auto& merc = team.members[0];
	merc.actor = {3, 11}; merc.profile = 7; merc.life = 80; merc.lifeMax = 80; merc.assignment = 0;
	merc.assignMenu = Menu::Doctor | Menu::Patient | Menu::Repair | Menu::RepairItems | Menu::Practise;
	merc.trainable = (1u << 3) | (1u << 5);
	auto& escort = team.members[1];
	escort.actor = {4, 12}; escort.profile = 60; escort.life = 70; escort.lifeMax = 70; escort.epc = true;
	escort.assignMenu = Menu::Patient;
	auto& kitless = team.members[2];
	kitless.actor = {5, 13}; kitless.profile = 61; kitless.life = 70; kitless.lifeMax = 70;
	kitless.assignMenu = Menu::DoctorNoKit | Menu::RepairNoKit;

	// The box stock opens (TeamListAssignmentRegionBtnCallBack).
	CHECK(Assign::FirstBox(merc) == Box::Main && Assign::FirstBox(escort) == Box::Epc, "the main box, an escort's EPC box");
	auto other = merc; other.life = 0;
	CHECK(Assign::FirstBox(other) == Box::Remove && !Assign::OnTheMove(other), "the dead get Remove Merc");
	other = merc; other.assignment = FullEngineCoopClientMapTeam::Pow;
	CHECK(Assign::FirstBox(other) == Box::Remove, "a POW gets Remove Merc");
	other = merc; other.vehicleActor = true; other.betweenSectors = true;
	CHECK(Assign::FirstBox(other) == Box::None && !Assign::OnTheMove(other), "a vehicle gets nothing, moving or not");
	other = merc; other.betweenSectors = true;
	CHECK(Assign::OnTheMove(other), "a living merc between sectors is on the move");

	// HandleShadingOfLinesFor*Menu over the server's checks.
	CHECK(Assign::ShadeOf(Box::Main, merc, Assign::Doctor) == Shade::Green &&
		Assign::ShadeOf(Box::Main, merc, Assign::Patient) == Shade::Green &&
		Assign::ShadeOf(Box::Main, merc, Assign::Repair) == Shade::Green &&
		Assign::ShadeOf(Box::Main, merc, Assign::Train) == Shade::Green &&
		Assign::ShadeOf(Box::Main, merc, Assign::Cancel) == Shade::Green, "the server's checks light their lines");
	CHECK(Assign::ShadeOf(Box::Main, merc, Assign::OnDuty) == Shade::Gray &&
		Assign::ShadeOf(Box::Main, merc, Assign::Vehicle) == Shade::Gray &&
		Assign::ShadeOf(Box::Main, merc, Assign::Facility) == Shade::Gray, "lines the client cannot assign yet are gray");
	CHECK(Assign::ShadeOf(Box::Main, kitless, Assign::Doctor) == Shade::Yellow &&
		Assign::ShadeOf(Box::Main, kitless, Assign::Repair) == Shade::Yellow, "a missing kit is yellow");
	auto both = kitless; both.assignMenu = Menu::Doctor | Menu::DoctorNoKit;
	CHECK(Assign::ShadeOf(Box::Main, both, Assign::Doctor) == Shade::Green, "green wins over the kit's yellow");
	CHECK(Assign::ShadeOf(Box::Main, kitless, Assign::Train) == Shade::Gray, "no practice, no Train");
	CHECK(Assign::ShadeOf(Box::Epc, escort, Assign::EpcPatient) == Shade::Green &&
		Assign::ShadeOf(Box::Epc, escort, Assign::EpcOnDuty) == Shade::Gray &&
		Assign::ShadeOf(Box::Epc, escort, Assign::EpcVehicle) == Shade::Gray &&
		Assign::ShadeOf(Box::Epc, escort, Assign::EpcUnescort) == Shade::Green &&
		Assign::ShadeOf(Box::Epc, escort, Assign::EpcCancel) == Shade::Green, "the EPC box");
	CHECK(Assign::ShadeOf(Box::Remove, other, Assign::RemoveMerc) == Shade::Gray &&
		Assign::ShadeOf(Box::Remove, other, Assign::RemoveCancel) == Shade::Green, "Remove Merc waits; Cancel works");
	CHECK(Assign::ShadeOf(Box::Training, merc, Assign::TrainSelf) == Shade::Green &&
		Assign::ShadeOf(Box::Training, merc, Assign::TrainTeammate) == Shade::Gray, "the training box");
	CHECK(Assign::ShadeOf(Box::Attribute, merc, 3) == Shade::Green && Assign::ShadeOf(Box::Attribute, merc, 0) == Shade::Gray &&
		Assign::ShadeOf(Box::Attribute, merc, Assign::AttributeCancel) == Shade::Green, "the attribute box: CanCharacterTrainStat");
	CHECK(Assign::ShadeOf(Box::RepairItems, merc, Assign::RepairItems) == Shade::Green &&
		Assign::ShadeOf(Box::RepairItems, kitless, Assign::RepairItems) == Shade::Gray, "the repair box's Items");

	// Opening and the boxes' hover.
	Assign menu;
	CHECK(!menu.active() && menu.first() == Box::None, "closed at first");
	other = merc; other.vehicleActor = true;
	CHECK(!menu.openFor(other) && !menu.active(), "nothing for a vehicle");
	other = merc; other.betweenSectors = true;
	CHECK(menu.openFor(other) && !menu.open() && menu.message() == Assign::Message::OnTheMove,
		"a merc on the move gets stock's can't-reassign box");
	menu.answer();
	CHECK(!menu.active(), "its OK closes it");
	CHECK(menu.openFor(merc) && menu.first() == Box::Main && menu.merc() == merc.actor, "the main box opens");
	menu.hover(Box::Main, Assign::Doctor, merc);
	CHECK(menu.highlight(Box::Main) == Assign::Doctor, "a green line lights under the mouse");
	menu.hover(Box::Main, Assign::Vehicle, merc);
	CHECK(menu.highlight(Box::Main) == -1, "a gray line never lights");
	menu.hover(Box::None, -1, merc);
	CHECK(menu.highlight(Box::Main) == -1, "off the boxes nothing lights");

	// Gray lines do nothing; Train > Practice > a stat.
	auto choice = menu.release(Box::Main, Assign::Vehicle, false, merc);
	CHECK(!choice.send() && menu.first() == Box::Main && menu.second() == Box::None, "a gray line does nothing");
	choice = menu.release(Box::Main, Assign::Train, false, merc);
	CHECK(!choice.send() && menu.second() == Box::Training, "Train opens the training box");
	menu.hover(Box::Main, Assign::Doctor, merc);
	CHECK(menu.highlight(Box::Main) == Assign::Train, "the Train line stays lit under its submenu");
	choice = menu.release(Box::Main, Assign::Doctor, false, merc);
	CHECK(!choice.send() && menu.second() == Box::Training, "the main box ignores clicks while a submenu shows");
	choice = menu.release(Box::Training, Assign::TrainSelf, false, merc);
	CHECK(!choice.send() && menu.attribute(), "Practice opens the attribute box");
	menu.hover(Box::Attribute, 3, merc);
	CHECK(menu.highlight(Box::Training) == Assign::TrainSelf && menu.highlight(Box::Attribute) == 3,
		"Practice stays lit; the stat under the mouse lights");
	choice = menu.release(Box::Attribute, 0, false, merc);
	CHECK(!choice.send() && menu.attribute(), "an untrainable stat does nothing");
	choice = menu.release(Box::Training, Assign::TrainCancel, false, merc);
	CHECK(!choice.send() && !menu.attribute() && menu.second() == Box::Training,
		"any click on the training box under the attribute box only closes the attribute box");
	(void)menu.release(Box::Training, Assign::TrainSelf, false, merc);
	choice = menu.release(Box::Attribute, Assign::AttributeCancel, false, merc);
	CHECK(!choice.send() && !menu.attribute() && menu.second() == Box::Training, "the attribute box's Cancel closes it");
	(void)menu.release(Box::Training, Assign::TrainSelf, false, merc);
	choice = menu.release(Box::Attribute, 3, false, merc);
	CHECK(choice.send() && choice.kind == Assign::Kind::TrainSelf && choice.stat == 4 && choice.merc == merc.actor &&
		!menu.active(), "a trainable stat trains it (stock's stat + 1) and closes every box");

	// The right button, Cancel and the screen mask.
	(void)menu.openFor(merc);
	(void)menu.release(Box::Main, Assign::Train, false, merc);
	(void)menu.release(Box::Training, Assign::TrainSelf, false, merc);
	choice = menu.release(Box::Training, Assign::TrainCancel, true, merc);
	CHECK(!choice.send() && !menu.attribute() && menu.second() == Box::Training, "a right click on the training box closes the attribute box");
	choice = menu.release(Box::Main, Assign::Cancel, true, merc);
	CHECK(!choice.send() && menu.first() == Box::Main && menu.second() == Box::None, "a right click on the main box closes its submenus");
	(void)menu.release(Box::Main, Assign::Train, false, merc);
	choice = menu.release(Box::Training, Assign::TrainCancel, false, merc);
	CHECK(!choice.send() && menu.second() == Box::None && menu.first() == Box::Main, "the training box's Cancel closes it");
	choice = menu.release(Box::None, -1, false, merc);
	CHECK(!choice.send() && !menu.active(), "a click off the boxes closes them all");
	(void)menu.openFor(merc);
	(void)menu.release(Box::Main, Assign::Train, false, merc);
	choice = menu.release(Box::Attribute, 3, false, merc);
	CHECK(!choice.send() && !menu.active(), "a click where no box shows is the mask's");
	(void)menu.openFor(merc);
	CHECK(!menu.release(Box::Main, Assign::Cancel, false, merc).send() && !menu.active(), "Cancel closes the menu");

	// Doctor, Patient, Repair > Items.
	(void)menu.openFor(merc);
	choice = menu.release(Box::Main, Assign::Doctor, false, merc);
	CHECK(choice.send() && choice.kind == Assign::Kind::Doctor && choice.stat == 0 && !menu.active(), "Doctor assigns");
	(void)menu.openFor(merc);
	choice = menu.release(Box::Main, Assign::Patient, false, merc);
	CHECK(choice.send() && choice.kind == Assign::Kind::Patient && !menu.active(), "Patient assigns");
	(void)menu.openFor(merc);
	choice = menu.release(Box::Main, Assign::Repair, false, merc);
	CHECK(!choice.send() && menu.second() == Box::RepairItems, "Repair opens the repair box on the surface");
	menu.hover(Box::Main, Assign::Doctor, merc);
	CHECK(menu.highlight(Box::Main) == Assign::Repair, "the Repair line stays lit under its box");
	choice = menu.release(Box::RepairItems, Assign::RepairItems, false, merc);
	CHECK(choice.send() && choice.kind == Assign::Kind::Repair && !menu.active(), "Items repairs");
	other = merc; other.z = 1;
	(void)menu.openFor(other);
	choice = menu.release(Box::Main, Assign::Repair, false, other);
	CHECK(!choice.send() && menu.second() == Box::None && menu.first() == Box::Main, "underground the repair box stays shut");
	menu.close();

	// Stock's kit messages.
	(void)menu.openFor(kitless);
	choice = menu.release(Box::Main, Assign::Doctor, false, kitless);
	CHECK(!choice.send() && menu.message() == Assign::Message::NoMedKit && menu.first() == Box::Main,
		"a yellow Doctor line shows the medical kit message; the menu stays");
	menu.hover(Box::Main, Assign::Repair, kitless);
	CHECK(menu.highlight(Box::Main) == -1, "the message box holds the mouse");
	CHECK(!menu.release(Box::Main, Assign::Repair, false, kitless).send() && menu.message() == Assign::Message::NoMedKit,
		"the menu takes no clicks under the message");
	menu.answer();
	CHECK(menu.message() == Assign::Message::None && menu.first() == Box::Main, "OK closes the message, not the menu");
	choice = menu.release(Box::Main, Assign::Repair, false, kitless);
	CHECK(!choice.send() && menu.message() == Assign::Message::NoRepairKit && menu.second() == Box::None,
		"a yellow Repair line shows the repair kit message");
	menu.close();

	// The EPC and Remove boxes.
	(void)menu.openFor(escort);
	choice = menu.release(Box::Epc, Assign::EpcPatient, false, escort);
	CHECK(choice.send() && choice.kind == Assign::Kind::Patient && choice.merc == escort.actor, "an escort's Patient assigns");
	(void)menu.openFor(escort);
	CHECK(!menu.release(Box::Epc, Assign::EpcVehicle, false, escort).send() && menu.first() == Box::Epc, "Vehicle waits");
	CHECK(!menu.release(Box::Epc, Assign::EpcUnescort, true, escort).send() && menu.first() == Box::Epc, "a right click sends nobody away");
	choice = menu.release(Box::Epc, Assign::EpcUnescort, false, escort);
	CHECK(choice.send() && static_cast<int>(choice.kind) == 9 && choice.stat == 0 && choice.merc == escort.actor && !menu.active(),
		"Unescort sends the escort away and closes the box");
	(void)menu.openFor(escort);
	CHECK(!menu.release(Box::Epc, Assign::EpcCancel, false, escort).send() && !menu.active(), "the EPC box's Cancel");
	other = merc; other.life = 0; other.assignMenu = 0; other.trainable = 0;
	(void)menu.openFor(other);
	CHECK(menu.first() == Box::Remove, "the dead have a box of their own");
	choice = menu.release(Box::Remove, Assign::RemoveMerc, false, other);
	CHECK(choice.send() && choice.kind == Assign::Kind::Remove && choice.merc == other.actor, "Remove Merc asks the server");
	(void)menu.openFor(other);
	CHECK(!menu.release(Box::Remove, Assign::RemoveCancel, true, other).send() && menu.first() == Box::Remove,
		"the Remove box takes the left button only");

	// The menu follows its merc on the replicated team.
	(void)menu.openFor(merc);
	(void)menu.release(Box::Main, Assign::Train, false, merc);
	CHECK(menu.follow(&team) == &team.members[0] && menu.second() == Box::Training, "the menu stays while nothing changed");
	team.members[0].betweenSectors = true;
	CHECK(!menu.follow(&team) && !menu.active(), "the boxes close once the merc starts moving");
	team.members[0].betweenSectors = false;
	(void)menu.openFor(kitless);
	(void)menu.release(Box::Main, Assign::Doctor, false, kitless);
	team.members[2].life = 0;
	CHECK(menu.follow(&team) == &team.members[2] && menu.message() == Assign::Message::NoMedKit && !menu.open(),
		"the boxes close once the merc needs another box; the message stays for its OK");
	team.members[2].actor.incarnation = 14;
	CHECK(!menu.follow(&team) && !menu.active(), "everything closes once the merc is gone");
	(void)menu.openFor(merc);
	CHECK(!menu.follow(nullptr) && !menu.active(), "no team, no menu");

	// HighLightAssignLine: from 5 again on each new row, a step per 70 ms.
	FullEngineCoopClientMapTeam list;
	list.tick(1000, false);
	CHECK(list.assignLine() == -1 && list.assignGlow() == 5, "no assignment cell glows at first");
	list.glowCells(-1, -1, 2);
	list.tick(1070, false);
	CHECK(list.assignLine() == 2 && list.assignGlow() == 6, "the assignment glow starts from 5");
	for (std::uint64_t now = 1140; now <= 1140 + 70 * 3; now += 70) list.tick(now, false);
	CHECK(list.assignGlow() == 10, "and climbs to bright red");
	list.tick(1500, false);
	CHECK(list.assignGlow() == 9, "then turns back");
	list.glowCells(-1, -1, 3);
	list.tick(1570, false);
	CHECK(list.assignGlow() == 6, "a new row starts over");
}

// S5d: stock's boxes on the time controls replace T, Enter and Esc. Another
// player's click on them shows who holds them (OK) or, with that player
// offline, offers to take them (YES/NO); the leader's right click on the clock
// offers to hand them on (YES/NO). YES sends the transfer with no fields.
void MapTimeLeadBoxes()
{
	using Lead = FullEngineCoopClientMapTimeLead;
	using Box = Lead::Box;
	Fixture f; f.led();
	CHECK(ValidCoopCampaignStatus(f.status), "the led fixture is a valid observation");
	Lead lead;
	CHECK(!lead.clickClock(f.status, false, true) && !lead.shown(), "only the leader's right click on the clock asks");
	CHECK(lead.clickControl(f.status, false, true) && lead.box() == Box::Held && !lead.question(),
		"another player's click shows who holds the time controls");
	CHECK(!lead.answer(true, &f.status, false, true) && !lead.shown(), "OK closes that box and sends nothing");
	f.status.timeLeaderIdle = true;
	CHECK(lead.clickControl(f.status, false, true) && lead.box() == Box::TakeOverIdle && lead.question(),
		"when the leader has done nothing for a minute the click offers to take them over");
	f.status.timeLeaderIdle = false;
	lead.synchronize(&f.status, false, true);
	CHECK(!lead.shown(), "the question closes when the leader is back");
	f.status.timeLeaderIdle = true;
	CHECK(lead.clickControl(f.status, false, true), "asked again");
	const auto taken = lead.answer(true, &f.status, false, true);
	CHECK(taken && taken->action == CoopCampaignAction::TransferTimeLead, "YES sends the transfer");
	CHECK(!lead.clickControl(f.status, true, true), "an idle leader's own controls never ask");
	f.status.timeLeaderIdle = false;
	f.led(false);
	CHECK(lead.clickControl(f.status, false, true) && lead.box() == Box::TakeOver && lead.question(),
		"with the leader offline the click offers to take them over");
	auto request = lead.answer(true, &f.status, false, true);
	CHECK(request && request->action == CoopCampaignAction::TransferTimeLead && !request->decision &&
		!request->group.valid() && !lead.shown(), "YES sends the transfer with no fields");
	CHECK(lead.clickControl(f.status, false, true) && !lead.answer(false, &f.status, false, true) && !lead.shown(),
		"NO sends nothing");
	f.led();
	CHECK(!lead.clickControl(f.status, true, true) && !lead.shown(), "the leader's own controls never ask");
	CHECK(lead.clickClock(f.status, true, true) && lead.box() == Box::HandOver && lead.question(),
		"the leader's right click on the clock offers to hand them on");
	request = lead.answer(true, &f.status, true, true);
	CHECK(request && request->action == CoopCampaignAction::TransferTimeLead && !lead.shown(), "YES hands them on");
	f.status.readyPeers = 1;
	CHECK(!lead.clickClock(f.status, true, true) && !lead.shown(), "alone, the leader has nobody to hand them to");
	Fixture none;
	CHECK(!lead.clickControl(none.status, false, true) && !lead.clickClock(none.status, true, true),
		"without a time leader no box opens");
	Fixture busy; busy.led();
	CHECK(!lead.clickControl(busy.status, false, false) && !lead.clickClock(busy.status, true, false),
		"no box opens with a request in flight or for a player who is leaving");
	busy.status.phase = CoopCampaignPhase::Tactical;
	CHECK(!lead.clickControl(busy.status, false, true), "no box opens off the map");
}

// Stock's box that says why time cannot run (TellPlayerWhyHeCantCompressTime):
// once for each setting of this player the server refused for such a reason.
void MapTimeRefused()
{
	using Lead = FullEngineCoopClientMapTimeLead;
	using Box = Lead::Box;
	Fixture f; f.led();
	CoopCampaignTimeResult result;
	result.request.sessionEpoch = f.status.sessionEpoch;
	result.request.controlRevision = 1;
	result.request.requestId = 1;
	result.request.action = CoopCampaignTimeAction::FiveMinutes;
	result.controlRevision = 2;
	Lead lead;
	CHECK(!lead.refused(nullptr, &f.status, true, true), "no answer yet, no box");
	for (unsigned outcome = 1; outcome <= 6; ++outcome, ++result.request.requestId)
	{
		result.outcome = static_cast<CoopCampaignTimeOutcome>(outcome);
		CHECK(!lead.refused(&result, &f.status, true, true) && !lead.shown(), "stock has no sentence for the other answers");
	}
	result.outcome = CoopCampaignTimeOutcome::NoUsableMercs;
	CHECK(lead.refused(&result, &f.status, true, true) && lead.box() == Box::NoMercs && !lead.question(),
		"with nobody left to lead a squad stock's OK box says so");
	lead.synchronize(&f.status, true, true);
	CHECK(lead.shown(), "it stands until it is answered");
	CHECK(!lead.answer(true, &f.status, true, true) && !lead.shown(), "OK closes it and sends nothing");
	CHECK(!lead.refused(&result, &f.status, true, true) && !lead.shown(), "one answer opens one box");
	++result.request.requestId;
	result.outcome = CoopCampaignTimeOutcome::InfestedMine;
	CHECK(lead.refused(&result, &f.status, true, true) && lead.box() == Box::InfestedMine && !lead.question(),
		"mercs in an infested mine have their own sentence");
	lead.synchronize(&f.status, false, true);
	CHECK(!lead.shown(), "the box closes for a player who no longer leads time");
	for (unsigned fault = 0; fault < 5; ++fault)
	{
		++result.request.requestId;
		Fixture other; other.led();
		if (fault == 3) ++other.status.sessionEpoch;
		if (fault == 4) other.status.phase = CoopCampaignPhase::Tactical;
		CHECK(!lead.refused(&result, fault == 0 ? nullptr : &other.status, fault != 1, fault != 2) && !lead.shown(),
			"no box off the map, for the other player, over another box, or from another session");
		CHECK(!lead.refused(&result, &f.status, true, true), "and that answer opens none later");
	}
}

// Stock's box that says why a squad may not travel: once for each refused order,
// about the right merc, and never on top of another box.
void MapTravelRefusal()
{
	Fixture f;
	f.groups.groupCount = 1; f.groups.groups[0].memberCount = 2;
	CoopCampaignActionResult result;
	result.request.sessionEpoch = 7; result.request.requestId = 1;
	result.request.action = CoopCampaignAction::Travel; result.request.group = f.groups.groups[0].id;
	result.outcome = CoopCampaignActionOutcome::NativeRejected;
	result.controlRevision = 2; result.groupsRevision = f.groups.revision;
	result.nativeDetail = EncodeCoopCampaignTravelRefusal({33, 1});
	FullEngineCoopClientMapTravelRefusal box;
	box.synchronize(nullptr, &f.groups, true);
	CHECK(!box.shown(), "nothing was refused yet");
	CHECK(!box.told(result), "nor told");
	box.synchronize(&result, &f.groups, true);
	CHECK(box.told(result), "the box tells what the map's general line would");
	CHECK(box.shown() && box.sentence() == 33 && box.actor() == f.groups.members[1].actor, "the refusal opens stock's box about that merc");
	box.synchronize(&result, &f.groups, true);
	CHECK(box.shown(), "it stays until it is answered");
	box.close();
	box.synchronize(&result, &f.groups, true);
	CHECK(!box.shown() && box.told(result), "the same refusal does not come back after OK");
	++result.request.requestId;
	box.synchronize(&result, &f.groups, true);
	CHECK(box.shown(), "the next refused order opens it again");
	box.synchronize(&result, &f.groups, false);
	CHECK(!box.shown(), "another box or screen takes its place");
	box.synchronize(&result, &f.groups, true);
	CHECK(!box.shown(), "and it does not come back afterwards");
	for (unsigned change = 0; change < 7; ++change)
	{
		auto next = result; auto groups = f.groups;
		next.request.requestId += change + 1;
		if (change == 0) next.outcome = CoopCampaignActionOutcome::Applied;
		if (change == 1) next.nativeDetail = 1;
		if (change == 2) ++groups.revision;
		if (change == 3) groups.available = false;
		if (change == 4) ++next.request.group.incarnation;
		if (change == 5) next.nativeDetail = EncodeCoopCampaignTravelRefusal({33, 2});
		if (change == 6) groups.sessionEpoch = 8;
		box.synchronize(&next, &groups, true);
		CHECK(!box.shown() && !box.told(next), "no box without a reason, or when the squad is not the one that was refused: the line stays");
	}
}

// A box on the time controls closes once what it asks about has changed;
// an ordinary clock tick keeps it.
void MapTimeLeadStale()
{
	using Lead = FullEngineCoopClientMapTimeLead;
	for (unsigned change = 0; change < 7; ++change)
	{
		Fixture f; f.led(false);
		Lead lead;
		(void)lead.clickControl(f.status, false, true);
		bool usable = true;
		if (change == 0) ++f.status.sessionEpoch;
		if (change == 1) ++f.status.leadershipRevision;
		if (change == 2) { f.status.timeLeaderReady = true; f.status.readyPeers = 2; }
		if (change == 3) f.status.phase = CoopCampaignPhase::Tactical;
		if (change == 4) usable = false;
		if (change == 5) { f.battle(); f.status.gamePaused = true; }
		CHECK(ValidCoopCampaignStatus(f.status), "each changed observation is still valid");
		lead.synchronize(change == 6 ? nullptr : &f.status, false, usable);
		CHECK(!lead.shown() && !lead.answer(true, &f.status, false, true),
			"a changed session, leader, phase, arrival or connection, or a request in flight, closes the box");
	}
	Fixture clock; clock.led(false);
	Lead lead;
	(void)lead.clickControl(clock.status, false, true);
	++clock.status.worldSeconds; ++clock.status.revision; ++clock.status.timeControlRevision;
	lead.synchronize(&clock.status, false, true);
	CHECK(lead.answer(true, &clock.status, false, true).has_value(), "an ordinary clock tick keeps the question");
	Fixture joined; joined.led();
	Lead hand;
	(void)hand.clickClock(joined.status, true, true);
	joined.status.readyPeers = 1;
	hand.synchronize(&joined.status, true, true);
	CHECK(!hand.shown(), "the other player leaving closes the hand-over question");
	Fixture plain; plain.led();
	Lead held;
	(void)held.clickControl(plain.status, false, true);
	plain.status.timeLeaderReady = false; plain.status.readyPeers = 1;
	held.synchronize(&plain.status, false, true);
	CHECK(!held.shown(), "the leader going offline closes the OK box: a click asks again");
}

// Stock's Tactical button under the map (S3e) replaced E and Enter for
// peaceful entry: one release loads the selected squad's own sector.
void TacticalButton()
{
	Fixture f;
	const auto tactical = [&f] { return f.input.tactical(&f.status, &f.groups, f.enabled, f.pending); };
	const auto available = [&f] { return f.input.tacticalAvailable(&f.status, &f.groups, f.enabled, f.pending); };
	CHECK(available(), "Tactical works for the selected squad in its sector");
	auto request = tactical();
	CHECK(request && request->action == CoopCampaignAction::EnterSector && request->group == (StrategicGroupId{1, 10}) &&
		request->destinationX == 9 && request->destinationY == 1 && !request->decision,
		"Tactical sends the exact selected squad and its sector");
	f.input.select({2, 20});
	request = tactical();
	CHECK(request && request->group == (StrategicGroupId{2, 20}) && request->destinationX == 4 && request->destinationY == 8,
		"Tactical follows the list's selection");
	f.input.reset(); f.groups.groups[0].z = 1;
	CHECK(tactical() && f.groups.groups[0].z == 1, "an underground squad may enter its level");
	f.input.reset(); f.groups.groups[0].z = 0;
	for (int change = 0; change < 6; ++change)
	{
		Fixture g;
		if (change == 0) g.groups.groups[0].vehicle = true;
		// A valid moving squad names its next sector, and a destination both coordinates.
		if (change == 1) { g.groups.groups[0].betweenSectors = true; g.groups.groups[0].nextX = 10; g.groups.groups[0].nextY = 1; }
		if (change == 2) { g.groups.groups[0].destinationX = 10; g.groups.groups[0].destinationY = 1; }
		CHECK(change > 2 || CoopSession::ValidCoopCampaignGroups(g.groups), "the restricted squad is still a valid observation");
		if (change == 3) g.battle();
		if (change == 4) g.pending = true;
		if (change == 5) g.enabled = false;
		CHECK(!g.input.tacticalAvailable(&g.status, &g.groups, g.enabled, g.pending) &&
			!g.input.tactical(&g.status, &g.groups, g.enabled, g.pending),
			"Tactical is disabled for a vehicle, a moving squad, an arrival, a pending request or a retired player");
	}
	Fixture none;
	none.groups.available = false;
	CHECK(!none.input.tacticalAvailable(&none.status, &none.groups, true, false), "Tactical needs the replicated groups");
	CHECK(!none.input.tacticalAvailable(nullptr, nullptr, true, false), "Tactical needs the campaign status");
	Fixture battle; battle.battle();
	CHECK(!battle.input.tacticalAvailable(&battle.status, &battle.groups, true, false),
		"with a pending battle, Tactical stays disabled and the pre-battle panel answers the arrival");
}

// An arrival is answered in stock's own boxes and panel (S4a-S4c), never by
// a key; beside one, no box on the time controls opens (S5d).
void Arrival()
{
	FullEngineCoopClientMapTimeLead lead;
	Fixture f; f.led(false);
	f.status.gamePaused = true;
	f.status.arrival.decision = 1; f.status.arrival.kind = CoopCampaignArrivalKind::WildernessNpc;
	f.status.arrival.stage = CoopCampaignArrivalStage::Pending;
	f.status.arrival.x = 10; f.status.arrival.y = 1; f.status.arrival.pendingCount = 1;
	for (bool end : {false, true})
	{
		f.status.arrival.finalDestination = end;
		CHECK(ValidCoopCampaignStatus(f.status) && !lead.clickControl(f.status, false, true) &&
			!lead.clickClock(f.status, true, true), "no box on the time controls opens beside a squad's notice");
	}
	for (bool placement : {false, true})
	{
		Fixture battle; battle.led(); battle.battle(placement); battle.status.gamePaused = true;
		CHECK(!lead.clickControl(battle.status, false, true) && !lead.clickClock(battle.status, true, true) &&
			FullEngineCoopClientMapBattle::Shown(&battle.status),
			"stock's pre-battle panel answers a prepared battle, with no box on the time controls beside it");
	}
	Fixture unsupported; unsupported.battle();
	unsupported.status.arrival.stage = CoopCampaignArrivalStage::Unsupported;
	unsupported.status.arrival.involvedMercs = 0; unsupported.status.arrival.nativeEnterSector = false;
	unsupported.status.arrival.nativeRetreat = false;
	CHECK(!FullEngineCoopClientMapBattle::Shown(&unsupported.status),
		"unsupported native arrival has no invented fallback decision");
	// The reinforcement question is answered in stock's YES/NO box (S4b);
	// the pre-battle panel waits for the answer.
	Fixture asking; asking.battle();
	asking.status.arrival.stage = CoopCampaignArrivalStage::ReinforcementsRequired;
	asking.status.arrival.involvedMercs = 0; asking.status.arrival.nativeEnterSector = asking.status.arrival.nativeRetreat = false;
	CHECK(!FullEngineCoopClientMapBattle::Shown(&asking.status),
		"the pre-battle panel waits for the reinforcement question's answer");
}
// Stock's reinforcement question (S4b): when its box asks, and what YES and
// NO send.
void MapReinforcement()
{
	namespace Battle = FullEngineCoopClientMapBattle;
	Fixture idle;
	CHECK(!Battle::Asking(&idle.status) && !Battle::Asking(nullptr) && !Battle::Answer(true, &idle.status, true, false),
		"no question without a battle asking it");
	Fixture prepared; prepared.battle();
	CHECK(!Battle::Asking(&prepared.status) && !Battle::Answer(true, &prepared.status, true, false),
		"a prepared battle is the pre-battle panel's, not the question's");
	Fixture f; f.battle();
	f.status.arrival.stage = CoopCampaignArrivalStage::ReinforcementsRequired;
	f.status.arrival.involvedMercs = 0; f.status.arrival.nativeEnterSector = f.status.arrival.nativeRetreat = false;
	CHECK(Battle::Asking(&f.status) && !Battle::Shown(&f.status), "the question asks before the panel stands");
	auto request = Battle::Answer(true, &f.status, true, false);
	CHECK(request && request->action == CoopCampaignAction::AcceptReinforcements && request->decision == 3 &&
		!request->group.valid(), "YES calls the militia in for the exact decision");
	request = Battle::Answer(false, &f.status, true, false);
	CHECK(request && request->action == CoopCampaignAction::DeclineReinforcements && request->decision == 3,
		"NO fights without them");
	CHECK(!Battle::Answer(true, &f.status, false, false) && !Battle::Answer(false, &f.status, true, true),
		"no answer from a player who may not act, nor beside a request in flight");
	f.status.arrival.pendingCount = 2;
	CHECK(Battle::Answer(true, &f.status, true, false).has_value(), "another arrival waiting does not hold the answer");
	f.status.meanwhile.id = 1;
	CHECK(!Battle::Asking(&f.status), "no question under a Meanwhile scene");
	Fixture tactical; tactical.battle();
	tactical.status.arrival.stage = CoopCampaignArrivalStage::ReinforcementsRequired;
	tactical.status.phase = CoopCampaignPhase::Tactical;
	CHECK(!Battle::Asking(&tactical.status), "no question outside the strategic map");
	Fixture npc; npc.battle();
	npc.status.arrival.stage = CoopCampaignArrivalStage::ReinforcementsRequired;
	npc.status.arrival.kind = CoopCampaignArrivalKind::WildernessNpc;
	CHECK(!Battle::Asking(&npc.status), "only a battle asks it");
}

// Stock's question whether squads attack together (wall 2): when its box asks,
// and what YES and NO send.
void MapCoordination()
{
	namespace Battle = FullEngineCoopClientMapBattle;
	Fixture idle;
	CHECK(!Battle::Coordinating(&idle.status) && !Battle::Coordinating(nullptr) && !Battle::Coordinate(true, &idle.status, true, false),
		"no question without a squad waiting on it");
	Fixture f;
	f.status.arrival.decision = 5; f.status.arrival.kind = CoopCampaignArrivalKind::CoordinateAttack;
	f.status.arrival.stage = CoopCampaignArrivalStage::Pending;
	f.status.arrival.x = 9; f.status.arrival.y = 2; f.status.arrival.pendingCount = 1; f.status.arrival.severalSquads = true;
	CHECK(Battle::Coordinating(&f.status) && !Battle::Asking(&f.status) && !Battle::Noticing(&f.status) && !Battle::Shown(&f.status),
		"it is none of the other boxes");
	auto request = Battle::Coordinate(true, &f.status, true, false);
	CHECK(request && request->action == CoopCampaignAction::AcceptCoordination && request->decision == 5 && !request->group.valid() &&
		!request->sessionEpoch && !request->requestId, "YES waits for the others; the core owns the authority fields");
	request = Battle::Coordinate(false, &f.status, true, false);
	CHECK(request && request->action == CoopCampaignAction::DeclineCoordination && request->decision == 5, "NO attacks at once");
	CHECK(!Battle::Coordinate(true, &f.status, false, false) && !Battle::Coordinate(false, &f.status, true, true),
		"no answer from a player who may not act, nor beside a request in flight");
	CHECK(!Battle::Answer(true, &f.status, true, false) && !Battle::Notice(true, &f.status, true, false), "the other boxes cannot answer it");
	Fixture failed = f; failed.status.arrival.stage = CoopCampaignArrivalStage::Failed;
	Fixture scene = f; scene.status.meanwhile.id = 1;
	Fixture tactical = f; tactical.status.phase = CoopCampaignPhase::Tactical;
	Fixture battle; battle.battle();
	for (const auto* other : {&failed, &scene, &tactical, &battle})
		CHECK(!Battle::Coordinating(&other->status), "no box for a failed decision, under a scene, off the map or for a battle");
}

// Stock's notice that a squad has noticed someone (S4c): when its box stands,
// and what OK, Continue and Stop send.
void MapNotice()
{
	namespace Battle = FullEngineCoopClientMapBattle;
	Fixture idle;
	CHECK(!Battle::Noticing(&idle.status) && !Battle::Noticing(nullptr) && !Battle::Notice(true, &idle.status, true, false),
		"no notice without a squad noticing someone");
	Fixture f;
	f.status.arrival.decision = 4; f.status.arrival.kind = CoopCampaignArrivalKind::WildernessNpc;
	f.status.arrival.stage = CoopCampaignArrivalStage::Pending;
	f.status.arrival.x = 9; f.status.arrival.y = 2; f.status.arrival.pendingCount = 1; f.status.arrival.squad = 1;
	CHECK(Battle::Noticing(&f.status) && !Battle::Asking(&f.status) && !Battle::Shown(&f.status),
		"the notice is neither the reinforcement question nor the pre-battle panel");
	auto request = Battle::Notice(true, &f.status, true, false);
	CHECK(request && request->action == CoopCampaignAction::AcknowledgeArrival && request->decision == 4 &&
		!request->group.valid() && !request->sessionEpoch && !request->requestId && !request->controlRevision &&
		!request->groupsRevision, "Continue goes on for the exact decision; the core owns the authority fields");
	request = Battle::Notice(false, &f.status, true, false);
	CHECK(request && request->action == CoopCampaignAction::StopArrival && request->decision == 4, "Stop ends the route there");
	f.status.arrival.finalDestination = true;
	request = Battle::Notice(true, &f.status, true, false);
	CHECK(request && request->action == CoopCampaignAction::AcknowledgeArrival && request->decision == 4,
		"OK acknowledges where the route ends");
	CHECK(!Battle::Notice(false, &f.status, true, false), "the OK box has no Stop");
	CHECK(!Battle::Notice(true, &f.status, false, false) && !Battle::Notice(true, &f.status, true, true),
		"no answer from a player who may not act, nor beside a request in flight");
	f.status.arrival.pendingCount = 2;
	CHECK(Battle::Notice(true, &f.status, true, false).has_value(), "another arrival waiting does not hold the answer");
	f.status.meanwhile.id = 1;
	CHECK(!Battle::Noticing(&f.status), "no notice under a Meanwhile scene");
	Fixture failed = f; failed.status.meanwhile.id = 0;
	failed.status.arrival.stage = CoopCampaignArrivalStage::Failed;
	CHECK(!Battle::Noticing(&failed.status) && !Battle::Notice(true, &failed.status, true, false), "a failed decision offers no box");
	Fixture tactical = f; tactical.status.meanwhile.id = 0; tactical.status.phase = CoopCampaignPhase::Tactical;
	CHECK(!Battle::Noticing(&tactical.status), "no notice outside the strategic map");
	Fixture battle; battle.battle();
	CHECK(!Battle::Noticing(&battle.status), "only a wilderness notice shows the box");
}

// Stock's pre-battle panel (S4a): when it stands, which of its buttons work
// and what they send, its header and labels, and its two lists.
void MapBattle()
{
	namespace Battle = FullEngineCoopClientMapBattle;
	using Button = Battle::Button;
	Fixture idle;
	CHECK(!Battle::Shown(&idle.status) && !Battle::Shown(nullptr), "no panel without a prepared battle");
	for (bool placement : {false, true})
	{
		Fixture f; f.battle(placement);
		CHECK(Battle::Shown(&f.status), "a prepared battle on the map shows the panel");
		const auto enabled = Battle::Enabled(&f.status, true, false);
		CHECK(!enabled[0] && enabled[1] && enabled[2], "Go to Sector and Retreat work; Autoresolve only when stock offers it");
		f.status.arrival.nativeAutoResolve = true;
		CHECK(Battle::Enabled(&f.status, true, false)[0] && !Battle::Enabled(&f.status, false, false)[0] &&
			!Battle::Enabled(&f.status, true, true)[0], "stock's offer enables Autoresolve for a player who may act");
		CHECK(!Battle::Press(Button::AutoResolve, &f.status, true, false),
			"Autoresolve is no campaign action: it goes over the shared book");
		auto request = Battle::Press(Button::GoToSector, &f.status, true, false);
		CHECK(request && request->decision == 3 && request->action == (placement ? CoopCampaignAction::EnterArrivalSpread
			: CoopCampaignAction::EnterArrivalForced) && !request->group.valid() && !request->sessionEpoch &&
			!request->requestId && !request->controlRevision && !request->groupsRevision,
			"Go to Sector enters the exact battle with stock's deployment; the core owns the authority fields");
		request = Battle::Press(Button::Retreat, &f.status, true, false);
		CHECK(request && request->decision == 3 && request->action == CoopCampaignAction::RetreatArrival,
			"Retreat retreats from the exact battle, at once as in stock");
		++f.status.arrival.decision;
		request = Battle::Press(Button::Retreat, &f.status, true, false);
		CHECK(request && request->decision == 4, "a click answers the battle the panel shows when it is made");
		CHECK(!Battle::Press(Button::GoToSector, &f.status, false, false) &&
			!Battle::Press(Button::GoToSector, &f.status, true, true) &&
			Battle::Enabled(&f.status, false, false) == (std::array<bool, Battle::Buttons>{}) &&
			Battle::Enabled(&f.status, true, true) == (std::array<bool, Battle::Buttons>{}),
			"a retired player or a request in flight disables every button");
		f.status.arrival.nativeRetreat = false;
		CHECK(!Battle::Enabled(&f.status, true, false)[2] && !Battle::Press(Button::Retreat, &f.status, true, false),
			"stock's retreat prohibition disables Retreat");
		f.status.arrival.nativeEnterSector = false;
		CHECK(!Battle::Enabled(&f.status, true, false)[1] && !Battle::Press(Button::GoToSector, &f.status, true, false),
			"stock's entry prohibition disables Go to Sector");
	}
	for (int change = 0; change < 5; ++change)
	{
		Fixture f; f.battle();
		if (change == 0) f.status.arrival.pendingCount = 2;
		if (change == 1) f.status.phase = CoopCampaignPhase::Tactical;
		if (change == 2) f.status.meanwhile.id = 5;
		if (change == 3) f.status.arrival.stage = CoopCampaignArrivalStage::Pending;
		if (change == 4) f.status.arrival.kind = CoopCampaignArrivalKind::WildernessNpc;
		CHECK((change == 0) == Battle::Shown(&f.status) && !Battle::Press(Button::GoToSector, &f.status, true, false),
			"two waiting encounters disable the buttons; other states show no panel");
	}
	using Header = Battle::Header;
	using Foes = Battle::Foes;
	namespace Code = Battle::Code;
	CHECK(Battle::HeaderOf(Code::Invasion) == Header::Invasion && Battle::HeaderOf(Code::Encounter) == Header::Encounter &&
		Battle::HeaderOf(Code::TransportIntercept) == Header::Encounter &&
		Battle::HeaderOf(Code::ConcealInsertion) == Header::Encounter && Battle::HeaderOf(Code::Ambush) == Header::Ambush &&
		Battle::HeaderOf(Code::AmbushDeployment) == Header::Ambush &&
		Battle::HeaderOf(Code::EnteringEnemySector) == Header::EnteringEnemySector &&
		Battle::HeaderOf(Code::CreatureAttack) == Header::CreatureAttack &&
		Battle::HeaderOf(Code::BloodcatAmbush) == Header::BloodcatAmbush &&
		Battle::HeaderOf(Code::EnteringBloodcatLair) == Header::EnteringBloodcatLair &&
		Battle::HeaderOf(Code::InvasionAirdrop) == Header::InvasionAirdrop &&
		Battle::HeaderOf(Code::BloodcatAttack) == Header::BloodcatRaid &&
		Battle::HeaderOf(Code::ZombieAttack) == Header::ZombieRaid && Battle::HeaderOf(Code::BanditAttack) == Header::BanditRaid &&
		Battle::HeaderOf(0) == Header::None && Battle::HeaderOf(8) == Header::None, "RenderPBHeader's header per encounter");
	CHECK(Battle::Blinks(Header::Ambush) && Battle::Blinks(Header::CreatureAttack) && Battle::Blinks(Header::BloodcatAmbush) &&
		Battle::Blinks(Header::BloodcatRaid) && Battle::Blinks(Header::ZombieRaid) && Battle::Blinks(Header::BanditRaid) &&
		!Battle::Blinks(Header::Invasion) && !Battle::Blinks(Header::Encounter) &&
		!Battle::Blinks(Header::EnteringEnemySector) && !Battle::Blinks(Header::EnteringBloodcatLair) &&
		!Battle::Blinks(Header::InvasionAirdrop), "stock blinks the header for ambushes, attacks and raids");
	CHECK(Battle::BlinkWhite(0) && Battle::BlinkWhite(666) && !Battle::BlinkWhite(667) && !Battle::BlinkWhite(999) &&
		Battle::BlinkWhite(1000), "white for two thirds of each second");
	CHECK(Battle::FoesOf(Code::Ambush) == Foes::Enemies && Battle::FoesOf(Code::CreatureAttack) == Foes::Creatures &&
		Battle::FoesOf(Code::BloodcatAmbush) == Foes::Bloodcats && Battle::FoesOf(Code::EnteringBloodcatLair) == Foes::Bloodcats &&
		Battle::FoesOf(Code::BloodcatAttack) == Foes::Bloodcats && Battle::FoesOf(Code::ZombieAttack) == Foes::Zombies &&
		Battle::FoesOf(Code::BanditAttack) == Foes::Bandits, "the foes' label names the encounter's foes");
	// The lists: two in the battle, one elsewhere, a vehicle and a dead merc left out.
	Fixture f; f.battle();
	f.status.arrival.involvedMercs = 2; f.status.arrival.uninvolvedMercs = 1;
	CoopCampaignTeam team;
	team.sessionEpoch = f.status.sessionEpoch; team.available = true; team.memberCount = 5;
	for (std::size_t index = 0; index < 5; ++index) { team.members[index].life = 40; team.members[index].lifeMax = 80; }
	team.members[0].involved = true;
	team.members[1].vehicleActor = true;
	team.members[2].life = 0;
	team.members[4].involved = true;
	auto lists = Battle::ListsOf(&f.status, &team);
	CHECK(lists.known && lists.involvedCount == 2 && lists.involved[0] == 0 && lists.involved[1] == 4 &&
		lists.uninvolvedCount == 1 && lists.uninvolved[0] == 3, "the living mercs split as the server placed them, in slot order");
	f.status.arrival.uninvolvedMercs = 2;
	lists = Battle::ListsOf(&f.status, &team);
	CHECK(!lists.known && !lists.involvedCount && !lists.uninvolvedCount, "a team that disagrees with the battle lists nobody");
	f.status.arrival.uninvolvedMercs = 1; team.sessionEpoch = 99;
	CHECK(!Battle::ListsOf(&f.status, &team).known && !Battle::ListsOf(&f.status, nullptr).known,
		"another session's team, or none, lists nobody");
	CHECK(Battle::HealthPercent(team.members[0]) == 50 && Battle::HealthPercent(CoopCampaignTeamMember{}) == 0,
		"GetSoldierConditionInfo's HP percentage");
	// The uninvolved block sits at the bottom of the room unless the battle's rows need it.
	CHECK(Battle::UninvolvedStart(2, 1, 526) == 488 && Battle::UninvolvedStart(2, 0, 526) == 488 &&
		Battle::UninvolvedStart(2, 3, 526) == 468 && Battle::UninvolvedStart(50, 1, 526) == 500 &&
		Battle::UninvolvedStart(48, 2, 528) == 480, "stock's list layout");
}

void BattleNoticeConfirmation()
{
	using K = FullEngineCoopClientBattleNoticeInput::Key;
	Fixture f; FullEngineCoopClientBattleNoticeInput input;
	f.status.phase = CoopCampaignPhase::Tactical;
	f.status.battleNotice = {11, CoopCampaignBattleNoticeKind::Defeated, 9, 1, 0};
	auto key = [&](K k, bool down = true, bool up = false) { return input.handle(k, down, up, &f.status, &f.groups, f.enabled, f.pending); };
	CHECK(!key(K::None), "no key, no answer");
	const auto answer = key(K::Continue);
	CHECK(answer && answer->action == CoopCampaignAction::AcknowledgeBattleNotice && answer->decision == 11 &&
		!answer->requestId && !answer->sessionEpoch && !answer->controlRevision,
		"stock's OK answers on the press with only the displayed notice; core supplies authenticated request lineage");
	CHECK(!key(K::Continue), "a held key cannot replay the acknowledgement");
	for (unsigned change = 0; change != 4; ++change)
	{
		Fixture changed; FullEngineCoopClientBattleNoticeInput fresh;
		changed.status.phase = CoopCampaignPhase::Tactical; changed.status.battleNotice = f.status.battleNotice;
		if (change == 0) changed.status.battleNotice = {};
		if (change == 1) ++changed.groups.sessionEpoch;
		if (change == 2) changed.enabled = false;
		if (change == 3) changed.pending = true;
		CHECK(!fresh.handle(K::Continue, true, false, &changed.status, &changed.groups, changed.enabled, changed.pending),
			"no notice, another session's groups, a blocked input or a request in flight cannot acknowledge");
	}
	FullEngineCoopClientBattleNoticeInput held;
	(void)held.handle(K::Continue, true, false, &f.status, &f.groups, true, true);
	CHECK(!held.handle(K::Continue, true, false, &f.status, &f.groups, true, false), "a key held from before cannot acknowledge");
	(void)held.handle(K::Continue, false, true, &f.status, &f.groups, true, false);
	CHECK(held.handle(K::Continue, true, false, &f.status, &f.groups, true, false).has_value(), "its fresh press acknowledges");
}

void ReturnToMapConfirmation()
{
	using K = FullEngineCoopClientReturnToMapInput::Key;
	Fixture f; FullEngineCoopClientReturnToMapInput input;
	f.status.phase = CoopCampaignPhase::Tactical;
	f.status.securedSector = 4;
	auto key = [&](K k, bool down = true, bool up = false) { return input.handle(k, down, up, &f.status, &f.groups, f.enabled, f.pending); };
	CHECK(!key(K::Confirm), "Enter alone cannot leave a secured sector");
	CHECK(!key(K::Arm) && input.armed(), "W arms the return but does not submit it");
	CHECK(!key(K::Arm) && input.armed(), "held W cannot submit or toggle the choice");
	(void)key(K::Confirm, false, true);
	const auto answer = key(K::Confirm);
	CHECK(answer && answer->action == CoopCampaignAction::ReturnToMap && answer->decision == 4 &&
		!answer->requestId && !answer->sessionEpoch && !answer->controlRevision && !input.armed(),
		"separate Enter submits only the displayed secured sector; core supplies request lineage");
	CHECK(!key(K::Confirm), "held Enter cannot replay the return");
	for (unsigned change = 0; change != 11; ++change)
	{
		Fixture changed; FullEngineCoopClientReturnToMapInput confirm;
		changed.status.phase = CoopCampaignPhase::Tactical; changed.status.securedSector = 4;
		(void)confirm.handle(K::Arm, true, false, &changed.status, &changed.groups, true, false);
		if (change == 0) ++changed.status.timeControlRevision;
		if (change == 1) ++changed.groups.revision;
		if (change == 2) ++changed.status.securedSector;
		if (change == 3) ++changed.status.sessionEpoch;
		if (change == 4) changed.status.securedSector = 0;
		if (change == 5) changed.enabled = false;
		if (change == 6) changed.pending = true;
		if (change == 7) confirm.reset();
		if (change == 8) changed.status.surrenderOffer = 9;
		if (change == 9) changed.status.battleNotice = {11, CoopCampaignBattleNoticeKind::Defeated, 9, 1, 0};
		if (change == 10) { changed.status.phase = CoopCampaignPhase::Strategic; changed.status.securedSector = 0; }
		const auto confirmed = confirm.handle(K::Confirm, true, false, &changed.status, &changed.groups, changed.enabled, changed.pending);
		if (change < 2)
			CHECK(confirmed && confirmed->action == CoopCampaignAction::ReturnToMap && confirmed->decision == 4,
				"what the teammate or another squad does leaves the box and its answer as they were");
		else CHECK(!confirmed && !confirm.armed(),
			"stale sector, reconnect, pending request or another decision cannot confirm the retained return");
	}
	input.reset(); (void)key(K::Arm); (void)key(K::Cancel);
	CHECK(!key(K::Confirm), "Esc removes the return choice");
	f.status.securedSector = 0; input.reset();
	CHECK(!key(K::Arm) && !input.armed() && !input.enabled(), "an unsecured encounter offers no return");
}

void ExitGridConfirmation()
{
	using K = FullEngineCoopClientReturnToMapInput::Key;
	Fixture f; FullEngineCoopClientReturnToMapInput input;
	f.status.phase = CoopCampaignPhase::Tactical; f.status.securedSector = 4;
	const StrategicGroupId squad{1, 10};
	auto key = [&](K k, StrategicGroupId group = {}, bool down = true, bool up = false) {
		return input.handle(k, down, up, &f.status, &f.groups, f.enabled, f.pending, group); };
	CHECK(!key(K::ArmExit, StrategicGroupId{7, 7}) && !input.exitArmed(), "an unknown group cannot arm the exit");
	(void)key(K::ArmExit, {}, false, true);
	CHECK(!key(K::ArmExit, squad) && input.exitArmed() && !input.armed() && input.exitGroup() == squad,
		"U arms the exit for the selected merc's group without returning to the map");
	const auto answer = key(K::Confirm);
	CHECK(answer && answer->action == CoopCampaignAction::TakeExitGrid && answer->decision == 4 &&
		answer->group == squad && !input.exitArmed(), "Enter takes the exit for exactly that group and sector");
	(void)key(K::Confirm, {}, false, true);
	(void)key(K::ArmExit, {}, false, true); (void)key(K::ArmExit, squad); (void)key(K::Arm);
	CHECK(input.armed() && !input.exitArmed(), "W replaces an armed exit with the map return");
	const auto returned = key(K::Confirm);
	CHECK(returned && returned->action == CoopCampaignAction::ReturnToMap, "the later choice is the one confirmed");
	(void)key(K::Confirm, {}, false, true); (void)key(K::ArmExit, {}, false, true);
	(void)key(K::ArmExit, squad); f.groups.groups[0].betweenSectors = true;
	CHECK(!key(K::Confirm) && !input.exitArmed(), "a group that starts travelling cannot take the retained exit");
	f.groups.groups[0].betweenSectors = false; ++f.groups.revision;
	(void)key(K::Confirm, {}, false, true);
	CHECK(!key(K::Confirm) && !input.exitArmed(), "a new group observation disarms the exit");
}

// 1.3: stock's exit arrow at a map edge arms leaving across it with the
// selected merc's group; the confirmation names the sector across that edge.
void MapEdgeConfirmation()
{
	using K = FullEngineCoopClientReturnToMapInput::Key;
	Fixture f; FullEngineCoopClientReturnToMapInput input;
	f.status.phase = CoopCampaignPhase::Tactical; f.status.securedSector = 4;
	const StrategicGroupId squad{1, 10}; // in (9,1)
	auto key = [&](K k, StrategicGroupId group = {}, std::uint8_t x = 0, std::uint8_t y = 0, std::uint8_t edge = 0) {
		return input.handle(k, true, false, &f.status, &f.groups, f.enabled, f.pending, group, x, y, edge); };
	auto release = [&](K k) { (void)input.handle(k, false, true, &f.status, &f.groups, f.enabled, f.pending); };
	CHECK(!key(K::ArmEdge, squad, 11, 1, 2) && !input.edgeArmed(), "a sector two edges away cannot be armed");
	release(K::ArmEdge);
	CHECK(!key(K::ArmEdge, squad, 10, 2, 2) && !input.edgeArmed(), "a diagonal sector is not across one edge");
	release(K::ArmEdge);
	CHECK(!key(K::ArmEdge, StrategicGroupId{7, 7}, 10, 1, 2) && !input.edgeArmed(), "an unknown group cannot arm an edge");
	release(K::ArmEdge);
	CHECK(!key(K::ArmEdge, squad, 10, 1, 2) && input.edgeArmed() && !input.armed() && !input.exitArmed() &&
		input.edgeX() == 10 && input.edgeY() == 1 && input.edge() == 2, "the exit arrow arms the sector across that edge");
	const auto answer = key(K::Confirm);
	CHECK(answer && answer->action == CoopCampaignAction::ExitSector && answer->decision == 4 && answer->group == squad &&
		answer->destinationX == 10 && answer->destinationY == 1 && !input.edgeArmed(),
		"the confirmation leaves across that edge with exactly that group from that secured sector");
	release(K::Confirm); release(K::ArmEdge);
	(void)key(K::ArmEdge, squad, 9, 2, 4); release(K::ArmEdge); (void)key(K::ArmExit, squad);
	CHECK(input.exitArmed() && !input.edgeArmed(), "an exit grid replaces an armed edge");
	release(K::ArmExit); (void)key(K::ArmEdge, squad, 9, 2, 4);
	CHECK(input.edgeArmed() && !input.exitArmed(), "an edge replaces an armed exit grid");
	release(K::ArmEdge); (void)key(K::Arm);
	CHECK(input.armed() && !input.edgeArmed(), "M replaces an armed edge with the map return");
	release(K::Arm); (void)key(K::ArmEdge, squad, 9, 2, 4); release(K::ArmEdge); (void)key(K::Cancel);
	CHECK(!input.edgeArmed(), "Esc disarms the edge");
	release(K::Cancel); (void)key(K::ArmEdge, squad, 9, 2, 4);
	++f.groups.revision; release(K::ArmEdge);
	CHECK(input.edgeArmed(), "another squad's arrival leaves the question as it was");
	f.groups.groups[0].vehicle = true; ++f.groups.revision;
	(void)key(K::Cancel); release(K::Cancel); (void)key(K::ArmEdge, squad, 9, 2, 4); release(K::ArmEdge);
	CHECK(input.edgeArmed(), "a car drives across an edge like a squad");
	f.groups.groups[0].vehicle = false; ++f.groups.revision;
	f.groups.groups[0].x = 11; ++f.groups.revision;
	CHECK(!key(K::Confirm) && !input.edgeArmed(), "a squad that is somewhere else disarms the edge");
	release(K::Confirm);
	f.groups.groups[0].x = 9; f.groups.groups[0].z = 1; ++f.groups.revision;
	CHECK(!key(K::ArmEdge, squad, 9, 2, 4) && input.edgeArmed(), "underground the arrow arms the edge too: the way to a lair");
	const auto below = key(K::Confirm);
	CHECK(below && below->action == CoopCampaignAction::ExitSector && below->group == squad &&
		below->destinationX == 9 && below->destinationY == 2, "and the confirmation crosses it");
}

// The same arrow in a battle mercs may walk out of: only an exit arms, and the
// confirmation names the battle.
void RetreatConfirmation()
{
	using K = FullEngineCoopClientReturnToMapInput::Key;
	Fixture f; FullEngineCoopClientReturnToMapInput input;
	f.status.phase = CoopCampaignPhase::Tactical;
	const StrategicGroupId squad{1, 10}; // in (9,1)
	std::uint64_t battle = 88;
	auto key = [&](K k, StrategicGroupId group = {}, std::uint8_t x = 0, std::uint8_t y = 0, std::uint8_t edge = 0) {
		const auto answer = input.handle(k, true, false, &f.status, &f.groups, f.enabled, f.pending, group, x, y, edge, battle);
		(void)input.handle(k, false, true, &f.status, &f.groups, f.enabled, f.pending, {}, 0, 0, 0, battle);
		return answer; };
	CHECK(!key(K::Arm) && !input.armed() && !key(K::ArmBandage) && !input.bandageArmed(),
		"a battle has no way back to the map and no auto-bandage");
	CHECK(!key(K::ArmExit, squad) && input.exitArmed() && input.retreats(), "stairs lead out of it");
	const auto stairs = key(K::Confirm);
	CHECK(stairs && stairs->action == CoopCampaignAction::TakeExitGrid && stairs->group == squad && !input.exitArmed(),
		"for exactly that squad");
	CHECK(!key(K::ArmEdge, squad, 11, 1, 2) && !input.edgeArmed(), "a sector two edges away cannot be armed");
	CHECK(!key(K::ArmEdge, squad, 10, 1, 2) && input.edgeArmed() && input.retreats(), "the exit arrow arms the retreat");
	const auto answer = key(K::Confirm);
	CHECK(answer && answer->action == CoopCampaignAction::RetreatFromSector && answer->decision == 88 && answer->group == squad &&
		answer->destinationX == 10 && answer->destinationY == 1 && !input.edgeArmed(), "it names the battle, the squad and the sector across");
	(void)key(K::ArmEdge, squad, 10, 1, 2); battle = 0;
	CHECK(!key(K::Confirm) && !input.edgeArmed() && !input.enabled(), "the enemies' turn takes the question away");
	battle = 88; (void)key(K::ArmEdge, squad, 10, 1, 2); battle = 89;
	CHECK(!key(K::Confirm) && !input.edgeArmed(), "another battle is another question");
	(void)key(K::ArmEdge, squad, 10, 1, 2); f.status.securedSector = 89;
	CHECK(!key(K::Confirm) && !input.edgeArmed() && !input.retreats(), "so is the won sector, whatever its number");
	(void)key(K::ArmEdge, squad, 10, 1, 2);
	const auto peaceful = key(K::Confirm);
	CHECK(peaceful && peaceful->action == CoopCampaignAction::ExitSector && peaceful->decision == 89, "there the squad leaves peacefully");
	f.status.securedSector = 0; (void)key(K::ArmEdge, squad, 10, 1, 2); (void)key(K::Cancel);
	CHECK(!input.edgeArmed(), "Esc disarms the retreat");
	f.groups.groups[0].z = 1; ++f.groups.revision;
	CHECK(!key(K::ArmEdge, squad, 10, 1, 2) && input.edgeArmed(), "underground the arrow leads out of a battle as well");
}

// 5.6: stock's Alt+A arms auto-bandage and Enter answers stock's question;
// while it runs only its stop (stock's Esc) is offered.
void AutoBandageConfirmation()
{
	using K = FullEngineCoopClientReturnToMapInput::Key;
	Fixture f; FullEngineCoopClientReturnToMapInput input;
	f.status.phase = CoopCampaignPhase::Tactical; f.status.securedSector = 4;
	auto key = [&](K k) { return input.handle(k, true, false, &f.status, &f.groups, f.enabled, f.pending); };
	auto release = [&](K k) { (void)input.handle(k, false, true, &f.status, &f.groups, f.enabled, f.pending); };
	CHECK(!key(K::ArmBandage) && input.bandageArmed() && !input.armed() && !input.exitArmed() && !input.edgeArmed(),
		"Alt+A raises stock's question and sends nothing");
	const auto answer = key(K::Confirm);
	CHECK(answer && answer->action == CoopCampaignAction::AutoBandage && answer->decision == 4 &&
		!answer->group.valid() && !input.bandageArmed(), "Enter starts auto-bandage in exactly that secured sector");
	release(K::Confirm); release(K::ArmBandage);
	(void)key(K::ArmBandage); release(K::ArmBandage); (void)key(K::Cancel);
	CHECK(!input.bandageArmed(), "Esc answers no");
	release(K::Cancel); (void)key(K::ArmBandage); release(K::ArmBandage); (void)key(K::Arm);
	CHECK(input.armed() && !input.bandageArmed(), "M replaces the question with the map return");
	release(K::Arm);
	CHECK(!key(K::StopBandage), "there is nothing to stop before auto-bandage runs");
	release(K::StopBandage);
	(void)key(K::ArmBandage); release(K::ArmBandage);
	f.status.autoBandage = true;
	CHECK(!key(K::Arm) && !input.armed() && !input.bandageArmed(),
		"once it runs every question is gone and nothing else arms (stock masks the rest)");
	release(K::Arm);
	const auto stop = key(K::StopBandage);
	CHECK(stop && stop->action == CoopCampaignAction::StopAutoBandage && stop->decision == 4,
		"Esc stops it in exactly that secured sector");
}

// Alt+A does nothing before the sector is won: the player is told so, once
// per press, and nothing is armed or sent.
void RefusedBeforeWon()
{
	using K = FullEngineCoopClientReturnToMapInput::Key;
	for (const auto k : {K::ArmBandage})
		for (const std::uint64_t battle : {std::uint64_t(0), std::uint64_t(77)})
		{
			Fixture f; FullEngineCoopClientReturnToMapInput input;
			f.status.phase = CoopCampaignPhase::Tactical;
			CHECK(input.refusedBeforeWon(k, f.status), "Alt+A in a sector with enemies is answered");
			CHECK(!input.handle(k, true, false, &f.status, &f.groups, true, false, {}, 0, 0, 0, battle) &&
				!input.armed() && !input.bandageArmed(), "and arm nothing");
			CHECK(!input.refusedBeforeWon(k, f.status), "a held key is answered once");
			(void)input.handle(k, false, true, &f.status, &f.groups, true, false, {}, 0, 0, 0, battle);
			CHECK(input.refusedBeforeWon(k, f.status), "the next press again");
			auto won = f.status; won.securedSector = 4;
			CHECK(!input.refusedBeforeWon(k, won), "a won sector takes the order instead");
			auto map = f.status; map.phase = CoopCampaignPhase::Strategic;
			CHECK(!input.refusedBeforeWon(k, map), "the map has its own answers");
			auto offer = f.status; offer.surrenderOffer = 9;
			auto notice = f.status; notice.battleNotice = {11, CoopCampaignBattleNoticeKind::Defeated, 9, 1, 0};
			auto question = f.status; question.npcQuestion = question.gamePaused = true;
			CHECK(!input.refusedBeforeWon(k, offer) && !input.refusedBeforeWon(k, notice) &&
				!input.refusedBeforeWon(k, question), "a question that stands takes the key");
		}
	Fixture f; const FullEngineCoopClientReturnToMapInput input;
	f.status.phase = CoopCampaignPhase::Tactical;
	for (const auto k : {K::None, K::Arm, K::Confirm, K::Cancel, K::ArmExit, K::ArmEdge, K::StopBandage, K::Count})
		CHECK(!input.refusedBeforeWon(k, f.status), "no other key is answered here");
}

// What the tactical view says about an order the server turned down.
void SectorOrderRefusals()
{
	using Action = CoopCampaignAction;
	using Outcome = CoopCampaignActionOutcome;
	auto text = [](Action action, Outcome outcome, std::uint16_t detail = 0) {
		CoopCampaignActionResult result;
		result.request.action = action; result.outcome = outcome; result.nativeDetail = detail;
		const wchar_t* const words = FullEngineCoopClientSectorOrderRefusalText(result);
		return words != nullptr ? std::wstring(words) : std::wstring();
	};
	for (const auto action : {Action::ReturnToMap, Action::TakeExitGrid, Action::ExitSector, Action::RetreatFromSector,
			Action::HandOverMerc, Action::AutoBandage})
	{
		CHECK(text(action, Outcome::Applied).empty(), "an order that was carried out needs no words");
		for (const auto outcome : {Outcome::NotReady, Outcome::Unauthorized, Outcome::Stale, Outcome::Unavailable,
				Outcome::NativeRejected, Outcome::Unsupported, Outcome::Failed})
			CHECK(!text(action, outcome).empty(), "every refusal has some");
	}
	CHECK(text(Action::HandOverMerc, Outcome::NativeRejected, 3) == L"There is no other player in this sector.",
		"a merc with nobody to take them");
	CHECK(text(Action::HandOverMerc, Outcome::NativeRejected, 2) == L"That merc cannot be handed over right now.",
		"or not to be given");
	// The number is the server's own.
	constexpr auto notAtEdge = static_cast<std::uint16_t>(DedicatedCoopExitGridCode::NotAtEdge);
	for (const auto action : {Action::RetreatFromSector, Action::ExitSector})
		CHECK(text(action, Outcome::NativeRejected, notAtEdge) ==
			L"Bring everyone in the squad who can walk to that edge first." &&
			text(action, Outcome::NativeRejected, 5) != text(action, Outcome::NativeRejected, notAtEdge),
			"a squad that is not at the edge");
	for (std::uint16_t detail = 1; detail <= 4; ++detail)
		CHECK(text(Action::AutoBandage, Outcome::NativeRejected, detail).empty(), "stock's box names those reasons");
	for (const auto action : {Action::Travel, Action::AcknowledgeBattleNotice, Action::DeclineSurrender,
			Action::TransferTimeLead, Action::EnterSector})
		CHECK(text(action, Outcome::NativeRejected).empty(), "other orders are answered in their own place");
}

void NoSquadWords()
{
	CoopCampaignGroups groups;
	const std::wstring waiting = FullEngineCoopClientNoSquadText(nullptr);
	CHECK(waiting.find(L"Waiting") == 0 && FullEngineCoopClientNoSquadText(&groups) == waiting,
		"without the server's list the map waits for it");
	groups.available = true;
	CHECK(std::wstring(FullEngineCoopClientNoSquadText(&groups)).find(L"None of your mercs") == 0,
		"an empty list means nobody is in the country");
	groups.groupCount = 1;
	CHECK(FullEngineCoopClientNoSquadText(&groups) == waiting, "with a squad somewhere the map picks one");
}

void SurrenderConfirmation()
{
	using K = FullEngineCoopClientSurrenderInput::Key;
	for (const auto choice : {K::Fight, K::Surrender})
	{
		Fixture f; FullEngineCoopClientSurrenderInput input;
		f.status.phase = CoopCampaignPhase::Tactical; f.status.surrenderOffer = 11;
		auto key = [&](K k, bool down = true, bool up = false) { return input.handle(k, down, up, &f.status, &f.groups, f.enabled, f.pending); };
		CHECK(!key(K::None), "no key, no answer");
		const auto answer = key(choice);
		CHECK(answer && answer->decision == 11 && answer->action == (choice == K::Fight ?
			CoopCampaignAction::DeclineSurrender : CoopCampaignAction::AcceptSurrender) &&
			!answer->sessionEpoch && !answer->controlRevision && !answer->requestId,
			"stock's YES/NO answers on the press with only the displayed offer; Client owns request lineage");
		CHECK(!key(choice), "a held key cannot replay the answer");
	}
	for (unsigned change = 0; change != 4; ++change)
	{
		Fixture f; FullEngineCoopClientSurrenderInput input;
		f.status.phase = CoopCampaignPhase::Tactical; f.status.surrenderOffer = 11;
		if (change == 0) f.status.surrenderOffer = 0;
		if (change == 1) ++f.groups.sessionEpoch;
		if (change == 2) f.enabled = false;
		if (change == 3) f.pending = true;
		CHECK(!input.handle(K::Fight, true, false, &f.status, &f.groups, f.enabled, f.pending) &&
			!input.handle(K::Surrender, true, false, &f.status, &f.groups, f.enabled, f.pending),
			"no offer, another session's groups, a blocked input or a request in flight cannot answer");
	}
}

// What somebody in the sector asks: the status says that a question stands, the
// talk record which one. Either may arrive first.
void NpcQuestionBox()
{
	using Input = FullEngineCoopClientNpcQuestionInput;
	using K = Input::Key;
	Fixture f;
	f.status.phase = CoopCampaignPhase::Tactical; f.status.npcQuestion = true;
	f.status.gamePaused = true; f.status.compressionActive = false;
	CoopConversation asked;
	asked.sessionEpoch = f.status.sessionEpoch; asked.revision = 2; asked.question = 6;
	asked.npcProfile = 60; asked.npc = {40, 9}; asked.quoteLength = 1; asked.quote[0] = u'?';
	CHECK(Input::standing(&f.status, &asked) == 6, "both records speak of one question");
	auto early = f.status; early.npcQuestion = false;
	auto closed = asked; closed = {}; closed.sessionEpoch = asked.sessionEpoch; closed.revision = 3;
	auto elsewhere = asked; ++elsewhere.sessionEpoch;
	CHECK(!Input::standing(&early, &asked) && !Input::standing(&f.status, &closed) && !Input::standing(&f.status, &elsewhere) &&
		!Input::standing(nullptr, &asked) && !Input::standing(&f.status, nullptr), "one of them alone shows no box");
	for (const auto choice : {K::No, K::Yes})
	{
		Input input;
		const auto key = [&](bool down) { return input.handle(choice, down, !down, &f.status, &f.groups, f.enabled, f.pending); };
		CHECK(!key(true), "no question, no answer");
		(void)key(false);
		input.ask(6);
		const auto answer = key(true);
		CHECK(answer && answer->decision == 6 && answer->action == (choice == K::Yes ? CoopCampaignAction::AnswerNpcYes :
			CoopCampaignAction::AnswerNpcNo) && !answer->sessionEpoch && !answer->requestId,
			"a press answers exactly the question on the screen");
		input.ask(7);
		CHECK(!key(true), "a key held from before does not answer the next one");
		(void)key(false);
		CHECK(key(true).value_or(CoopCampaignActionRequest{}).decision == 7, "a fresh press does");
		(void)key(false);
		CHECK(!input.handle(choice, true, false, &early, &f.groups, true, false), "a question the server has closed takes no answer");
		(void)key(false);
		CHECK(!input.handle(choice, true, false, &f.status, &f.groups, true, true), "nor does one with a request under way");
	}
}

}

// The strategic map's route plot (S1, slice 20): a plot starts from the move box or the
// list, with the way the squad has; clicks add to it, a right click cuts it off, and a
// click on its end sends it.
void MapPlot()
{
	using Plot = FullEngineCoopClientMapPlot;
	using Sector = Plot::Sector;
	using Answer = Plot::Answer;
	Fixture f;
	Plot plot;
	const Sector a9{9, 1}, a10{10, 1}, a11{11, 1}, b10{10, 2}, b11{11, 2}, d13{13, 4}, nowhere{3, 3};
	const StrategicGroupId squad{1, 10};
	// The server's way to a clicked sector: `minutes` for every step but the first.
	const auto answer = [&](std::initializer_list<Sector> route, std::uint32_t minutes) {
		std::uint32_t legs[Plot::MostSectors]{};
		for (std::size_t i = 1; i < route.size(); ++i) legs[i] = minutes;
		plot.segment(route.begin(), legs, route.size());
	};
	const auto click = [&](Sector sector) { return plot.leftClick(&f.groups, sector, true); };

	CHECK(click(a9).answer == Answer::None && !plot.plotting(), "a click on the map starts nothing by itself");
	CHECK(plot.start(&f.groups, squad, false) == Answer::None && plot.start(nullptr, squad, true) == Answer::None &&
		plot.start(&f.groups, {9, 99}, true) == Answer::None && !plot.plotting(),
		"no plot while the map is disabled, without groups, or for a squad that is not there");
	CHECK(plot.start(&f.groups, squad, true) == Answer::Started && plot.plotting() && !plot.confirming() &&
		plot.group() == squad && plot.from() == a9 && plot.end() == a9 && !plot.segmentStart().valid(), "the plot starts where the squad is");
	CHECK(plot.routeEnd(d13) == d13 && !plot.routeEnd(a9).valid() && !plot.routeEnd({}).valid(),
		"while plotting, the route runs to the sector under the mouse, not the squad's own");
	CHECK(click(a9).answer == Answer::None && plot.plotting() && !plot.confirming() && !plot.confirms(a9),
		"a click on the squad's own sector plots nothing");
	CHECK(click(a10).answer == Answer::Plotted && plot.confirming() && plot.asking() && plot.pending() &&
		plot.destination() == a10 && plot.routeEnd(d13) == a10, "a click plots the route and asks for a second click");
	const auto at_once = click(a10);
	CHECK(at_once.answer == Answer::Send && at_once.simple && at_once.group == squad && at_once.destination == a10 &&
		at_once.from == a9 && !at_once.onTheRoad && at_once.stopCount == 1 && at_once.stops[0] == a10 && !plot.plotting(),
		"the second click may come before the server's way");

	// Waypoints: every click lengthens the route, as stock's PlotPathForCharacter does.
	(void)plot.start(&f.groups, squad, true);
	(void)click(b10);
	answer({a10, b10}, 60);
	CHECK(plot.pending() && plot.wayCount() == 1, "a way that starts elsewhere is not taken");
	answer({a9, a10, b10}, 60);
	CHECK(!plot.pending() && plot.wayCount() == 3 && plot.end() == b10 && plot.segmentStart() == b10 && plot.minutes(0) == 120 &&
		plot.destination() == b10 && !plot.routeEnd(d13).valid(), "the server's way becomes the route, and the mouse shows no other");
	CHECK(click(a11).answer == Answer::Plotted && plot.routeEnd({}) == a11 && plot.destination() == a11,
		"a click elsewhere goes on from there");
	answer({b10, b11, a11}, 90);
	const auto route = click(a11);
	CHECK(route.answer == Answer::Send && !route.simple && !route.hadRoute && route.stopCount == 4 && route.stops[0] == a10 &&
		route.stops[1] == b10 && route.stops[2] == b11 && route.stops[3] == a11, "a route with a waypoint goes whole");

	// Clicks faster than the server answers.
	(void)plot.start(&f.groups, squad, true);
	(void)click(b10); (void)click(a11);
	CHECK(plot.pending() && plot.routeEnd({}) == b10 && plot.lastClicked() == a11, "the first is asked about first");
	answer({a9, a10, b10}, 60);
	CHECK(plot.pending() && plot.routeEnd({}) == a11 && plot.segmentStart() == b10, "then the next, from there");
	const auto fast = click(a11);
	CHECK(fast.answer == Answer::Send && !fast.simple && fast.stopCount == 3 && fast.stops[2] == a11,
		"a sector whose way is not known yet is left to the server");
	(void)plot.start(&f.groups, squad, true);
	(void)click(b10); (void)click(a11);
	CHECK(click(b10).answer == Answer::Plotted && plot.lastClicked() == b10 && plot.routeEnd({}) == b10, "back on the first sector: the second is dropped");
	const auto once = click(b10);
	CHECK(once.answer == Answer::Send && once.stopCount == 1 && once.stops[0] == b10, "and the order names it once");

	// No way leads there.
	(void)plot.start(&f.groups, squad, true);
	(void)click(d13);
	plot.segmentRefused();
	CHECK(plot.plotting() && !plot.confirming() && !plot.pending() && plot.wayCount() == 1, "a sector no way leads to changes nothing");
	(void)click(a10);
	const auto after = click(a10);
	CHECK(after.answer == Answer::Send && after.simple, "and the next one is the first");
	(void)plot.start(&f.groups, squad, true);
	(void)click(a10); answer({a9, a10}, 60);
	(void)click(d13); plot.segmentRefused();
	CHECK(plot.confirming() && plot.destination() == a10 && plot.wayCount() == 2, "after a waypoint the route stays as it was");

	// The right click.
	Plot none;
	CHECK(none.rightClick(a9).answer == Answer::None, "a right click with no plot does nothing");
	CHECK(plot.rightClick(nowhere).answer == Answer::Cancelled && !plot.plotting(), "beside the route it cancels");
	(void)plot.start(&f.groups, squad, true);
	(void)click(b11); answer({a9, a10, b10, b11}, 60);
	CHECK(plot.rightClick(a10).answer == Answer::Shortened && plot.plotting() && plot.wayCount() == 2 && plot.end() == a10 &&
		plot.minutes(0) == 60 && plot.confirms(a10) && !plot.asking(), "on the route it cuts the rest off");
	const auto shorter = click(a10);
	CHECK(shorter.answer == Answer::Send && !shorter.simple && shorter.stopCount == 1 && shorter.stops[0] == a10, "and that can be sent");
	(void)plot.start(&f.groups, squad, true);
	(void)click(a10);
	const auto unmade = plot.rightClick(a9);
	CHECK(unmade.answer == Answer::Cleared && !unmade.hadRoute && !plot.plotting(), "on the squad's own sector the plot ends");
	(void)plot.start(&f.groups, squad, true);
	CHECK(plot.rightClick(a9).answer == Answer::Cancelled && !plot.plotting(), "without any route there is nothing to take away");

	// A squad with a route: the plot takes it up.
	CoopRouteSquad present;
	present.group = squad;
	present.way = {{{9, 1}, 0}, {{10, 1}, 70}, {{10, 2}, 80}};
	f.groups.groups[0].destinationX = 10; f.groups.groups[0].destinationY = 2;
	CHECK(plot.start(&f.groups, squad, true, &present) == Answer::Started && plot.wayCount() == 3 && plot.minutes(0) == 150 &&
		!plot.confirming() && plot.confirms(b10) && plot.routeEnd(b11) == b11, "the plot goes on from the end of the present route");
	const auto same = click(b10);
	CHECK(same.answer == Answer::Send && same.hadRoute && !same.simple && same.stopCount == 2, "a click on its end sends it again");
	(void)plot.start(&f.groups, squad, true, &present);
	(void)click(b11); answer({b10, b11}, 60);
	CHECK(click(b11).stopCount == 3, "and it can be lengthened");
	(void)plot.start(&f.groups, squad, true, &present);
	const auto ended = plot.rightClick(a9);
	CHECK(ended.answer == Answer::Cleared && ended.hadRoute && ended.group == squad && ended.stopCount == 0,
		"a right click on the squad ends the route it had");
	present.way[0].sector = {8, 1};
	(void)plot.start(&f.groups, squad, true, &present);
	CHECK(plot.wayCount() == 1 && plot.rightClick(a9).hadRoute, "a way that no longer fits the squad is left out");
	present.way.clear();
	f.groups.groups[0].destinationX = f.groups.groups[0].destinationY = 0;

	// On the road it goes on from the next sector, stops there, or turns round there.
	auto& road = f.groups.groups[0];
	road.betweenSectors = true; road.nextX = 10; road.nextY = 1; road.traverseMinutes = 80; road.arrivalMinutes = 1000;
	road.destinationX = 13; road.destinationY = 4;
	CHECK(plot.start(&f.groups, squad, true) == Answer::Started && plot.onTheRoad() && plot.wayCount() == 2 && plot.end() == a10 &&
		plot.minutes(970) == 30 && plot.minutes(1200) == 0, "a squad on the road takes a new route from the next sector");
	const auto halt = click(a10);
	CHECK(halt.answer == Answer::Send && halt.onTheRoad && halt.stopCount == 1 && halt.stops[0] == a10 && !halt.simple,
		"and may be told to stop there");
	(void)plot.start(&f.groups, squad, true);
	CHECK(click(a9).answer == Answer::Plotted && plot.routeEnd({}) == a9, "it may come back");
	answer({a10, a9}, 80);
	const auto round = click(a9);
	CHECK(round.answer == Answer::Send && round.stopCount == 2 && round.stops[1] == a9, "by way of the next sector");
	{
		// Walking back to the sector it left, without a route of its own.
		CoopRouteSquad back;
		back.group = squad; back.onTheRoad = true;
		back.way = {{{9, 1}, 0}};
		road.destinationX = road.destinationY = 0;
		CHECK(plot.start(&f.groups, squad, true, &back) == Answer::Started && plot.wayCount() == 2 && plot.end() == a10,
			"a squad that only walks to the next sector may be plotted");
		const auto stays = plot.rightClick(a9);
		CHECK(stays.answer == Answer::Cancelled && !stays.hadRoute, "but it has no route a right click could take away");
		(void)plot.start(&f.groups, squad, true, &back);
		(void)click(a11);
		const auto onward = click(a11);
		CHECK(onward.answer == Answer::Send && !onward.simple && onward.onTheRoad && onward.stopCount == 2 && onward.stops[0] == a10 &&
			onward.stops[1] == a11, "and a new one goes on from there");
		road.destinationX = 13; road.destinationY = 4;
	}
	(void)plot.start(&f.groups, squad, true);
	road.arrivalMinutes = 1010;
	plot.synchronize(&f.groups, true);
	CHECK(plot.plotting() && plot.minutes(1000) == 10, "the time left follows the record");
	road.nextX = 9; road.nextY = 2;
	plot.synchronize(&f.groups, true);
	CHECK(!plot.plotting(), "the plot ends when the squad turned elsewhere");
	road.nextX = 10; road.nextY = 1;
	(void)plot.start(&f.groups, squad, true);
	road.betweenSectors = false; road.nextX = road.nextY = 0; road.destinationX = road.destinationY = 0;
	road.arrivalMinutes = road.traverseMinutes = 0;
	plot.synchronize(&f.groups, true);
	CHECK(!plot.plotting(), "the plot ends when the squad arrives");

	(void)plot.start(&f.groups, squad, true);
	plot.synchronize(&f.groups, false);
	CHECK(!plot.plotting(), "the plot ends when the map stops taking orders");
	{
		auto car = f.groups;
		car.groups[0].vehicle = true; car.groups[0].transportationMask = 2;
		CHECK(plot.start(&car, squad, true) == Answer::None, "a vehicle nobody sits in cannot be sent");
		car.members[car.groups[0].firstMember].assignment = 43;
		CHECK(plot.start(&car, squad, true) == Answer::Started && plot.group() == squad,
			"a vehicle with somebody in it takes a route as a squad does");
		CHECK(plot.drives(), "under stock's cursor for a car");
		car.members[car.groups[0].firstMember].assignment = 0;
		plot.synchronize(&car, true);
		CHECK(!plot.plotting() && !plot.drives(), "and the plot ends when everybody got out");
		CHECK(plot.start(&f.groups, squad, true) == Answer::Started && !plot.drives(), "a squad walks");
		car.members[car.groups[0].firstMember].assignment = 43;
		car.groups[0].transportationMask = 0x10;
		CHECK(plot.start(&car, squad, true) == Answer::None, "Skyrider's helicopter is plotted apart");
	}
	road.z = 1;
	CHECK(plot.start(&f.groups, squad, true) == Answer::None, "nor a squad underground");
	road.z = 0;
	// Two in one sector: a patient left behind, and the squad.
	{
		auto both = f.groups;
		const StrategicGroupId patient = both.groups[0].id, walkers = both.groups[1].id;
		both.groups[1].x = 9; both.groups[1].y = 1;
		both.members[0].assignment = std::int8_t(CoopCampaignSquads + 3); both.members[1].assignment = 0;
		FullEngineCoopClientCampaignActionInput fresh;
		fresh.synchronize(&f.status, &both, true, false);
		CHECK(fresh.selected() == walkers, "a client that connects again starts with the squad, not the patient");
		both.members[1].assignment = std::int8_t(CoopCampaignSquads + 3);
		fresh.reset(); fresh.synchronize(&f.status, &both, true, false);
		CHECK(fresh.selected() == patient, "and with the first group when there is no squad");
	}
	(void)plot.start(&f.groups, squad, true);
	road.x = 10;
	plot.synchronize(&f.groups, true);
	CHECK(!plot.plotting(), "the plot ends when the squad left the sector it started from");
	road.x = 9;

	// The longest route: a way that does not fit is refused, and nothing is written past the end.
	{
		(void)plot.start(&f.groups, squad, true);
		for (int turn = 0; turn < 60; ++turn)
		{
			const Sector to = turn % 2 ? a9 : a10, back = turn % 2 ? a10 : a9;
			if (click(to).answer != Answer::Plotted) break;
			answer({back, to}, 5);
		}
		CHECK(plot.wayCount() == 61 && click(d13).answer == Answer::Plotted, "a route may be long");
		answer({a9, a10, a11, b11, {12, 2}, d13}, 5);
		CHECK(plot.wayCount() == 61 && !plot.pending() && plot.destination() == a9, "but not longer than an order can say");
	}

	// Route indices: stock's x + 18 * y, one per direction (0 N, 2 E, 4 S, 6 W).
	std::uint32_t out[8]{};
	const std::uint16_t east[] = {2, 2, 4};
	CHECK(FullEngineCoopClientRouteIndices(a9, east, 3, out, 8) == 4 && out[0] == 9 + 18 && out[1] == 10 + 18 &&
		out[2] == 11 + 18 && out[3] == 11 + 36, "a route lists its sectors from the squad's");
	const std::uint16_t north[] = {0};
	CHECK(FullEngineCoopClientRouteIndices(a9, north, 1, out, 8) == 0, "a route off the map is none");
	const std::uint16_t odd[] = {1};
	CHECK(FullEngineCoopClientRouteIndices(a9, odd, 1, out, 8) == 0, "a diagonal direction is none");
	CHECK(FullEngineCoopClientRouteIndices(a9, east, 3, out, 3) == 0, "a route that does not fit is none");
	CHECK(FullEngineCoopClientRouteIndices({}, east, 3, out, 8) == 0, "no start, no route");
}

// Stock's team list (S2a): order, selection, colours, Departure, glow, flashes.
void MapTeam()
{
	using List = FullEngineCoopClientMapTeam;
	using Shade = List::Departure::Shade;
	using Kind = List::Departure::Kind;
	List::Team team;
	List::Names names{};
	team.sessionEpoch = 7; team.revision = 1; team.available = true; team.memberCount = 5;
	const wchar_t* const nicknames[] = {L"Ira", L"Dimitri", L"Barry", L"Fox", L"Ivan"};
	const std::int8_t assignments[] = {1, 0, 1, 0, 1};
	for (std::size_t index = 0; index < 5; ++index)
	{
		auto& member = team.members[index];
		member.actor = {static_cast<std::uint16_t>(index + 1), 1};
		member.profile = static_cast<std::uint16_t>(50 + index);
		member.assignment = assignments[index];
		member.x = 9; member.y = 1; member.life = member.lifeMax = 80;
		std::wcsncpy(names[index].data(), nicknames[index], names[index].size() - 1);
	}
	const auto slots = [&](const List& list)
	{
		unsigned value = 0;
		for (std::size_t row = 0; row < list.count(); ++row) value = value * 10 + list.actor(row).slot;
		return value;
	};
	List list;
	list.show(22);
	list.synchronize(&team, names, false);
	CHECK(list.count() == 5 && slots(list) == 32415 && list.selectedRow() == 0 && list.selected() == (TacticalEntityId{3, 1}),
		"a new team lists in slot order sorted by name, and the first row is selected");
	list.sortBy(1, false, &team, names);
	CHECK(list.method() == List::Sort::Assignment && list.ascending() && slots(list) == 31524,
		"another button keeps stock's order flag: its first sort runs reversed (assignment, high first)");
	list.sortBy(1, false, &team, names);
	CHECK(!list.ascending() && slots(list) == 24531,
		"the same button again flips it; stock's exchange loop leaves equal assignments 5, 3, 1, not 3, 1, 5");
	list.synchronize(&team, names, false);
	CHECK(slots(list) == 24531, "an unchanged team keeps the order, even when a key changes");
	list.synchronize(&team, names, true);
	CHECK(slots(list) == 24315 && list.selected() == (TacticalEntityId{3, 1}),
		"the map opening rebuilds from slot order, unreversed, and keeps the selected merc");
	team.members[2].actor.incarnation = 2;
	list.synchronize(&team, names, false);
	CHECK(slots(list) == 24315 && list.selected() == (TacticalEntityId{2, 1}) && list.selectedRow() == 0,
		"a team change rebuilds; the selected merc gone, the first row is selected");
	list.sortBy(0, true, &team, names);
	CHECK(list.method() == List::Sort::Id && !list.ascending() && slots(list) == 12345,
		"Alt with the name button sorts by soldier id, in the order flag's direction");

	// Stock's merc keys (S5b): Left and Right wrap around, PgUp and PgDn take
	// the ends, and with nobody selected Right takes the first, Left the last.
	using Step = List::Step;
	const std::int32_t kept = list.selectedRow();
	list.choose(0);
	CHECK(list.stepped(Step::Next) == 1 && list.stepped(Step::Previous) == 4 && list.stepped(Step::First) == 0 &&
		list.stepped(Step::Last) == 4, "from the first row: Right the next, Left wraps to the last, PgUp and PgDn the ends");
	list.choose(2);
	CHECK(list.stepped(Step::Next) == 3 && list.stepped(Step::Previous) == 1 && list.stepped(Step::First) == 0 &&
		list.stepped(Step::Last) == 4, "from a middle row: one each way");
	list.choose(4);
	CHECK(list.stepped(Step::Next) == 0 && list.stepped(Step::Previous) == 3, "from the last row: Right wraps to the first");
	static TacticalEntityId hidden{};
	hidden = list.actor(0);
	bool (*const may)(TacticalEntityId) noexcept = [](TacticalEntityId merc) noexcept { return merc != hidden; };
	bool (*const none)(TacticalEntityId) noexcept = [](TacticalEntityId) noexcept { return false; };
	CHECK(list.stepped(Step::Next, may) == 1 && list.stepped(Step::First, may) == 1 && list.stepped(Step::Last, may) == 4 &&
		list.stepped(Step::Next, none) == -1, "whoever may not be shown is passed over");
	list.choose(1);
	CHECK(list.stepped(Step::Previous, may) == 4, "also around the end");
	list.choose(-1);
	CHECK(list.selectedRow() == -1 && list.stepped(Step::Next) == 0 && list.stepped(Step::Previous) == 4 &&
		list.stepped(Step::First) == 0 && list.stepped(Step::Last) == 4,
		"with nobody selected Right takes the first merc and Left the last");
	const List empty;
	CHECK(empty.stepped(Step::Next) == -1 && empty.stepped(Step::Previous) == -1 && empty.stepped(Step::First) == -1 &&
		empty.stepped(Step::Last) == -1, "an empty list steps to nobody");
	list.choose(kept);

	// The keyed sorts read the moving entry's key once: an insertion, stable.
	std::uint16_t order[] = {0, 1, 2, 3, 4};
	team.members[0].x = 9; team.members[1].x = 10; team.members[2].y = 2; team.members[3].x = 9;
	team.members[4].z = 1;
	List::SortList(order, 5, List::Sort::Location, false, team, names);
	CHECK(order[0] == 0 && order[1] == 3 && order[2] == 1 && order[3] == 2 && order[4] == 4,
		"location: stock's sector byte plus 1000 a level, equal keys keep their order");
	team.members[1].assignment = List::Pow;
	CHECK(List::LocationKey(team.members[1]) == 0 && List::LocationKey(team.members[4]) == 1008,
		"a POW's location sorts as 0");
	team.members[1].assignment = 0;
	team.members[0].destinationX = 13; team.members[0].destinationY = 4; team.members[0].destinationFromPath = true;
	team.members[1].destinationX = 13; team.members[1].destinationY = 4;
	CHECK(List::DestinationKey(team.members[0]) == 13 + 72 && List::DestinationKey(team.members[1]) == 9999,
		"only a path's end sorts as a destination");
	team.members[0].contractSortTimed = true; team.members[0].contractEnd = 500;
	CHECK(List::ExpiryKey(team.members[0]) == 500 && List::ExpiryKey(team.members[1]) == 999999,
		"untimed contracts sort as never ending");
	std::uint16_t vehicles[] = {0, 1};
	team.members[0].assignment = team.members[1].assignment = List::Vehicle;
	team.members[0].vehicle = 3; team.members[1].vehicle = 2;
	List::SortList(vehicles, 2, List::Sort::Assignment, false, team, names);
	CHECK(vehicles[0] == 1 && vehicles[1] == 0, "passengers sort by their vehicle's id");
	std::uint16_t sleepers[] = {0, 1, 2};
	team.members[0].asleep = true; team.members[1].asleep = false; team.members[2].asleep = true;
	List::SortList(sleepers, 3, List::Sort::Sleep, false, team, names);
	CHECK(sleepers[0] == 1 && sleepers[1] == 0 && sleepers[2] == 2, "the awake first, then the sleepers");

	// Selection and the selected sector (TeamListInfoRegionBtnCallBack, ChangeSelectedMapSector).
	List pick;
	for (std::size_t index = 0; index < 5; ++index)
	{
		team.members[index].assignment = 0; team.members[index].x = static_cast<std::uint8_t>(index + 1);
		team.members[index].y = 2; team.members[index].z = 0;
	}
	pick.show(2);
	pick.synchronize(&team, names, false);
	pick.defaultSector({9, 1, 0});
	CHECK(pick.selectedSector().x == 9 && pick.selectedSector().y == 1, "the map opens on stock's arrival sector");
	pick.clickName(team, 4, false);
	CHECK(pick.selectedRow() == 4 && pick.first() == 3 && pick.selectedSector().x == pick.member(team, 4)->x &&
		pick.selectedSector().y == 2, "a click selects the merc and his sector; the window follows");
	CHECK(pick.shownRow(pick.actor(4)) == 1 && pick.shownRow(pick.actor(3)) == 0 && pick.shownRow(pick.actor(2)) == -1 &&
		pick.shownRow(TacticalEntityId{}) == -1, "a merc's place among the rows shown (the menus' anchor)");
	pick.defaultSector({9, 1, 0});
	CHECK(pick.selectedSector().y == 2, "the default never replaces a selection");
	auto* dead = const_cast<List::Member*>(pick.member(team, 0));
	dead->life = 0;
	pick.clickName(team, 0, false);
	CHECK(pick.selectedRow() == 0 && pick.first() == 0 && pick.selectedSector().y == 2 &&
		pick.selectedSector().x != dead->x, "a dead merc is selected without his sector");
	dead->life = 80; dead->assignment = List::RebelCommand;
	pick.clickName(team, 0, false);
	CHECK(pick.selectedSector().x != dead->x, "nor a merc away on rebel command");
	pick.rightClickName(team, 0, false);
	CHECK(pick.selectedSector().x == dead->x, "a right click selects that one's sector (stock's test)");
	dead->assignment = 0;
	pick.selectSector({4, 4, 11}, false);
	CHECK(pick.selectedSector().x == 4 && pick.selectedSector().z == 1, "a spy's level shows less 10");
	pick.selectSector({5, 5, 1}, true);
	CHECK(pick.selectedSector().x == 4, "no level change while plotting");
	pick.selectSector({0, 5, 0}, false);
	CHECK(pick.selectedSector().x == 4, "no sector off the map");
	pick.choose(0);
	pick.sortBy(0, false, &team, names);
	CHECK(pick.selectedRow() == 0 && pick.first() == 0, "the name button's first click keeps stock's A to Z");
	pick.sortBy(0, false, &team, names);
	pick.show(2);
	CHECK(pick.selectedRow() == 4 && pick.first() == 3, "Z to A: the selected row below the window brings it down");
	pick.sortBy(0, false, &team, names);
	pick.show(2);
	CHECK(pick.selectedRow() == 0 && pick.first() == 0,
		"A to Z again: the sort re-selects him (ChangeSelectedInfoChar) and the window goes back up to his row");
	pick.sortBy(0, false, &team, names);
	pick.synchronize(&team, names, true);
	CHECK(pick.selectedRow() == 0 && pick.first() == 0, "the map opening rebuilds A to Z and the window follows him up too");

	// Stock's map screen entry: nobody hired, the default arrival sector; a
	// sector loaded (the client: its last tactical sector), that sector; else
	// the selection stays.
	pick.selectSector({4, 4, 0}, false);
	pick.enterMap({}, {9, 1, 0}, true);
	CHECK(pick.selectedSector().x == 4 && pick.selectedSector().y == 4, "no loaded sector: the selection stays");
	pick.enterMap({13, 4, 0}, {9, 1, 0}, true);
	CHECK(pick.selectedSector().x == 13 && pick.selectedSector().y == 4, "the loaded sector is selected");
	pick.enterMap({13, 4, 0}, {9, 1, 0}, false);
	CHECK(pick.selectedSector().x == 9 && pick.selectedSector().y == 1, "nobody hired: the default arrival sector");

	// Row colours (DisplayCharacterList) and the Departure column.
	List::Member merc;
	merc.life = 50; merc.x = 9; merc.y = 1; merc.assignment = 3;
	const List::Sector a9{9, 1, 0}, b9{9, 2, 0};
	CHECK(List::RowColour(merc, true, true, a9) == List::Colour::Highlight &&
		List::RowColour(merc, false, true, a9) == List::Colour::Plotted &&
		List::RowColour(merc, false, false, a9) == List::Colour::SectorMobile &&
		List::RowColour(merc, false, false, b9) == List::Colour::Away, "hovered, plotted, in the sector, elsewhere");
	merc.assignment = List::OnDuty + 1;
	CHECK(List::RowColour(merc, false, false, a9) == List::Colour::SectorStatic, "on an assignment there: dark yellow");
	merc.assignment = List::Vehicle;
	CHECK(List::RowColour(merc, false, false, a9) == List::Colour::SectorMobile, "in a vehicle: mobile");
	merc.life = 0;
	CHECK(List::RowColour(merc, false, true, a9) == List::Colour::Dead, "the dead before the plotted");
	merc.life = 50; merc.assignment = 0;
	auto departure = List::DepartureOf(merc, 0, false);
	CHECK(departure.kind == Kind::NotApplicable && departure.shade == Shade::Row, "no timed contract: N/A in the row's colour");
	merc.timedContract = true; merc.contractEnd = 10080;
	departure = List::DepartureOf(merc, 0, true);
	CHECK(departure.kind == Kind::Days && departure.value == 7 && departure.shade == Shade::Green, "three days or more: days, green");
	merc.contractEnd = 4319;
	departure = List::DepartureOf(merc, 0, true);
	CHECK(departure.kind == Kind::Hours && departure.value == 72 && departure.shade == Shade::Red, "less: hours rounded up, red");
	merc.contractEnd = 1240;
	departure = List::DepartureOf(merc, 1000, true);
	CHECK(departure.value == 4 && departure.shade == Shade::White, "the last four hours flash white");
	departure = List::DepartureOf(merc, 1000, false);
	CHECK(departure.shade == Shade::Red, "and red");
	merc.contractEnd = 1241;
	CHECK(List::DepartureOf(merc, 1000, true).shade == Shade::Red && List::DepartureOf(merc, 1000, true).value == 5,
		"a minute more does not flash");
	merc.contractEnd = 1005;
	CHECK(List::DepartureOf(merc, 1000, true).value == 0, "five minutes or less: 0 hours");
	merc.contractEnd = 900;
	CHECK(List::DepartureOf(merc, 1000, true).value == 0 && List::DepartureOf(merc, 1000, false).shade == Shade::Red,
		"an ended contract: 0 hours");
	merc.assignment = List::InTransit; merc.contractDays = 1; merc.contractEnd = 99999;
	departure = List::DepartureOf(merc, 0, false);
	CHECK(departure.kind == Kind::Hours && departure.value == 24, "in transit: no more than the contract's length");
	merc.life = 0;
	CHECK(List::DepartureOf(merc, 0, false).kind == Kind::NotApplicable, "the dead: N/A");

	// The destination glow (70 ms steps from 5, bouncing at 0 and 10) and the flashes (500 ms).
	List glow;
	glow.synchronize(&team, names, false);
	glow.hover(2, 2, false);
	glow.tick(1000, false);
	CHECK(glow.glow() == 6 && glow.contractFlash() && !glow.assignmentFlash(), "a new line starts at 5 and steps");
	glow.tick(1050, true);
	CHECK(glow.glow() == 6 && glow.contractFlash() && !glow.assignmentFlash(), "nothing before 70 and 500 ms");
	for (std::uint64_t at = 1070; at <= 1350; at += 70) glow.tick(at, true);
	CHECK(glow.glow() == 9, "up to 10, then down");
	glow.tick(1500, true);
	CHECK(!glow.contractFlash() && glow.assignmentFlash(), "an assignment done flashes");
	glow.tick(2000, false);
	CHECK(!glow.assignmentFlash(), "a flash left on turns off");
	glow.hover(3, 3, false);
	glow.tick(2070, false);
	CHECK(glow.glow() == 6, "another line starts over");
	glow.hover(-1, -1, true);
	CHECK(glow.destinationLine() == 3, "leaving the column keeps the line while plotting");
	glow.hover(-1, -1, false);
	CHECK(glow.destinationLine() == -1 && glow.hovered() == -1, "and drops it otherwise");

	// The rows getting a route plotted and the arrows: the squad while plotting.
	CoopCampaignGroups groups;
	groups.sessionEpoch = 7; groups.revision = 1; groups.available = true; groups.groupCount = 1; groups.memberCount = 2;
	groups.groups[0].id = {1, 10}; groups.groups[0].memberCount = 2;
	groups.members[0].actor = glow.actor(1); groups.members[1].actor = glow.actor(3);
	const StrategicGroupId squad{1, 10};
	CHECK(glow.plotted(1, &groups, squad) && glow.plotted(3, &groups, squad) && !glow.plotted(0, &groups, squad) &&
		glow.arrow(3, &groups, squad) && glow.arrow(0, &groups, squad) && !glow.arrow(2, &groups, squad),
		"while plotting: the squad glows and has arrows, beside the selected merc's");
	glow.hover(2, 2, false);
	CHECK(glow.plotted(2, &groups, {}) && !glow.plotted(1, &groups, {}) && glow.arrow(0, &groups, {}) &&
		!glow.arrow(1, &groups, {}), "otherwise the hovered destination glows; the selected merc has the arrow");
	// A plot started on the map lights its squad's first row; the glow walks there.
	glow.hover(-1, -1, true);
	glow.plotStarted(1);
	CHECK(glow.destinationLine() == 1, "a started plot's row is the destination line");
	glow.plotStarted(9);
	CHECK(glow.destinationLine() == 1, "a row past the list changes nothing");
	glow.hover(-1, -1, false);

	// The selected sector's box: yellow, and under the mouse yellow and white by turns every 300 ms.
	List cursor;
	CHECK(cursor.sectorYellow(1000, false), "yellow away from the mouse");
	CHECK(cursor.sectorYellow(1000, true) && cursor.sectorYellow(1200, true) && !cursor.sectorYellow(1301, true) &&
		!cursor.sectorYellow(1500, true) && cursor.sectorYellow(1602, true), "under the mouse it flashes every 300 ms");
	CHECK(cursor.sectorYellow(1700, false) && cursor.sectorYellow(1800, true), "the flash keeps its phase");

	// The map opening stops the assignment flash, as stock's map screen entry does.
	List flash;
	team.available = true;
	flash.synchronize(&team, names, true);
	flash.tick(500, true);
	CHECK(flash.assignmentFlash(), "an idle merc flashes his assignment");
	flash.synchronize(&team, names, false);
	CHECK(flash.assignmentFlash(), "the same team keeps the flash");
	flash.synchronize(&team, names, true);
	CHECK(!flash.assignmentFlash(), "the map opening stops it");

	// The team leaving the map's view keeps nothing.
	team.available = false;
	glow.synchronize(&team, names, false);
	CHECK(glow.count() == 0 && !glow.member(team, 0), "an unavailable team shows no rows");

	// The destination column starts the squad's plot; the list selects the keys' squad.
	Fixture f;
	FullEngineCoopClientMapPlot plot;
	CHECK(plot.start(&f.groups, {1, 10}, true) == FullEngineCoopClientMapPlot::Answer::Started && plot.plotting() &&
		plot.from().x == 9 && plot.from().y == 1, "a routable squad starts its plot");
	CHECK(plot.start(&f.groups, {9, 9}, true) == FullEngineCoopClientMapPlot::Answer::None && plot.plotting() &&
		plot.group() == (StrategicGroupId{1, 10}), "an unknown squad starts nothing; the plot stays");
	CHECK(plot.start(&f.groups, {1, 10}, false) == FullEngineCoopClientMapPlot::Answer::None && !plot.plotting(),
		"nothing while disabled, and the plot ends");
	f.input.synchronize(&f.status, &f.groups, true, false);
	f.input.select({2, 20});
	f.input.synchronize(&f.status, &f.groups, true, false);
	CHECK(f.input.selected() == (StrategicGroupId{2, 20}), "the keys follow the list's merc's squad");
}

// Several mercs selected on the map's team list, and the contract menu for them.
void MapTeamSeveral()
{
	using List = FullEngineCoopClientMapTeam;
	using Contract = FullEngineCoopClientMapContract;
	List::Team team;
	team.sessionEpoch = 7; team.revision = 1; team.available = true; team.memberCount = 7;
	List::Names names{};
	for (std::size_t index = 0; index < 7; ++index)
	{
		auto& member = team.members[index];
		member.actor = {static_cast<std::uint16_t>(index + 1), 1};
		member.assignment = 0;
		member.x = 9; member.y = 1; member.life = member.lifeMax = 80;
		member.aimMerc = true;
		member.salary = {{100, 600, 1100}};
		names[index][0] = static_cast<wchar_t>(L'A' + index);
	}
	// Two more squads, one of them elsewhere, and the teammate's merc in the first.
	team.members[3].assignment = team.members[4].assignment = 1;
	team.members[5].assignment = 2; team.members[5].x = 10;
	constexpr std::uint16_t Theirs = 7;
	constexpr List::Mine mine = [](TacticalEntityId merc) noexcept { return merc.slot != Theirs; };
	constexpr List::Ask ask = [](TacticalEntityId merc) noexcept { return List::About{merc.slot != Theirs, 0, 0}; };
	List list;
	list.show(22);
	list.synchronize(&team, names, true);
	const auto chosen = [&] {
		unsigned value = 0;
		for (std::size_t row = 0; row < list.count(); ++row) if (list.chosen(list.actor(row))) value = value * 10 + list.actor(row).slot;
		return value;
	};
	CHECK(chosen() == 1 && !list.several() && list.selectedRow() == 0, "the first merc alone");
	list.toggle(2, mine);
	CHECK(chosen() == 13 && list.several() && list.selectedRow() == 0, "Ctrl adds one, and the panel stays");
	list.toggle(2, mine);
	CHECK(chosen() == 1, "and takes them away again");
	list.toggle(6, mine);
	CHECK(chosen() == 1, "never the other player's merc");
	list.chooseTo(4, mine);
	CHECK(chosen() == 12345, "Shift takes everybody from the panel's merc on");
	std::array<TacticalEntityId, 3> others{};
	CHECK(list.othersThan({2, 1}, others.data(), others.size()) == 3 && others[0].slot == 1 && others[1].slot == 3 && others[2].slot == 4,
		"an order for one goes to the others too, no more than fit");
	CHECK(list.othersThan({6, 1}, others.data(), others.size()) == 0, "but not an order for somebody else");
	list.chooseAmong(1);
	CHECK(chosen() == 12345 && list.selectedRow() == 1, "a click on one of them shows that one and keeps the others");
	list.chooseAmong(5);
	CHECK(chosen() == 6 && list.selectedRow() == 5, "a click on anybody else is a new selection");
	list.choose(0);
	CHECK(chosen() == 1, "a click on a name always is");
	list.chooseSquadOf(team, 3, ask);
	CHECK(chosen() == 45 && list.selectedRow() == 3, "the right button on an assignment takes the squad");
	list.chooseSquadOf(team, 0, ask);
	CHECK(chosen() == 123, "without the other player's merc in it");
	list.toggleAlike(team, 4, ask);
	CHECK(chosen() == 12345, "with Ctrl or Shift the same squad joins the selected");
	list.toggleAlike(team, 0, ask);
	CHECK(chosen() == 45, "or leaves them");
	CHECK(list.chooseSquad(team, 2, ask, false) && chosen() == 6 && list.selectedSector().x == 10, "a squad's number shows where it is");
	CHECK(!list.chooseSquad(team, 9, ask, false) && chosen() == 6, "an empty squad's changes nothing");
	list.choose(0);
	list.chooseTo(5, mine);
	list.keepWhoTravelsWith(team, 0, ask);
	CHECK(chosen() == 12345, "whoever is elsewhere cannot come along");
	list.chooseAlone();
	CHECK(chosen() == 1 && list.selectedRow() == 0, "Esc leaves the panel's merc");
	// The other player's panel may show, but orders for several never name their merc.
	list.choose(6);
	list.toggle(1, mine);
	CHECK(chosen() == 2 && list.selectedRow() == 6, "Ctrl from the other player's merc");
	list.choose(6);
	list.chooseTo(4, mine);
	CHECK(chosen() == 56 && list.selectedRow() == 6, "Shift from the other player's merc");
	list.chooseSquadOf(team, 6, ask);
	CHECK(chosen() == 123 && list.selectedRow() == 6, "the right button on the other player's merc takes this player's of the squad");
	list.choose(6);
	list.toggleAlike(team, 0, ask);
	CHECK(chosen() == 123, "and so with Ctrl or Shift");
	list.choose(0);
	list.chooseTo(2, mine);
	list.sortBy(5, false, &team, names);
	CHECK(list.several() && list.chosen({1, 1}) && list.chosen({2, 1}) && list.chosen({3, 1}), "another order of the list keeps them");
	list.sortBy(0, false, &team, names);
	team.memberCount = 2;
	list.synchronize(&team, names, false);
	CHECK(list.chosenCount() == 2 && !list.chosen({3, 1}), "whoever left the team is not selected any more");
	team.memberCount = 7;
	list.synchronize(&team, names, false);

	// The menu for several: the sums, one of A.I.M. is enough, and nobody is dismissed.
	std::int32_t first = 0;
	while (first < 6 && list.actor(static_cast<std::size_t>(first)).slot != 1) ++first;
	list.choose(first);
	list.toggle(static_cast<std::size_t>(first == 0 ? 1 : first - 1), mine);
	CHECK(list.several(), "two selected");
	team.members[1].aimMerc = false;
	const auto& clicked = team.members[0];
	Contract menu;
	CHECK(menu.openFor(clicked, 10, 10) && menu.together(team, list, clicked)->salary[1] == 1200 && menu.several(), "a week costs both");
	const CoopCampaignTeamMember* const sum = menu.together(team, list, clicked);
	CHECK(!menu.shaded(*sum, Contract::Week, true, 1200) && menu.shaded(*sum, Contract::Week, true, 1199) &&
		menu.shaded(*sum, Contract::Dismiss, true, 100000) && !menu.shaded(*sum, Contract::Cancel, true, 0), "what they can pay for");
	CHECK(!menu.release(Contract::Dismiss, false, *sum, true, 100000).send && menu.open() && !menu.confirming(), "a shaded Dismiss does nothing");
	const auto choice = menu.release(Contract::Week, false, *sum, true, 1200);
	CHECK(choice.send && choice.length == 2 && choice.merc == clicked.actor && !menu.open(), "one choice for all of them");
	list.chooseAlone();
	CHECK(menu.openFor(clicked, 10, 10) && menu.together(team, list, clicked) == &clicked && !menu.several() &&
		!menu.shaded(clicked, Contract::Dismiss, true, 0), "one alone has the usual menu");
	team.members[0].salary = {{0x7FFFFFFF, 0x7FFFFFFF, 0x7FFFFFFF}};
	list.toggle(static_cast<std::size_t>(first == 0 ? 1 : first - 1), mine);
	CHECK(menu.together(team, list, clicked)->salary[0] == 0x7FFFFFFF, "no sum is too large");
}

// Cars and lessons in the selection: with a car go who rides in it, with a teacher who
// teaches the same.
void MapTeamCars()
{
	using List = FullEngineCoopClientMapTeam;
	List::Team team;
	team.sessionEpoch = 7; team.revision = 1; team.available = true; team.memberCount = 12;
	List::Names names{};
	for (std::size_t index = 0; index < team.memberCount; ++index)
	{
		auto& member = team.members[index];
		member.actor = {static_cast<std::uint16_t>(index + 1), 1};
		member.x = 9; member.y = 1; member.life = member.lifeMax = 80;
		names[index][0] = static_cast<wchar_t>(L'A' + index);
	}
	// 1 on foot; 4 a car of the second squad with 2, 3 and the other player's 7 in it; 5 in
	// another car; 6 in one whose number nobody told; 8 to 11 give lessons or have them;
	// 12 on foot in the car's squad, elsewhere.
	const auto rides = [&](std::size_t slot, std::uint8_t car) {
		team.members[slot - 1].assignment = List::Vehicle;
		team.members[slot - 1].vehicle = car;
	};
	rides(2, 4); rides(3, 4); rides(7, 4); rides(5, 5); rides(6, 0);
	team.members[3].vehicleActor = true;
	team.members[3].assignment = team.members[11].assignment = 1;
	team.members[7].assignment = team.members[9].assignment = team.members[10].assignment = List::TrainTeammate;
	team.members[8].assignment = List::TrainByOther;
	team.members[11].x = 10;
	constexpr List::Mine mine = [](TacticalEntityId merc) noexcept { return merc.slot != 7; };
	constexpr List::Ask ask = [](TacticalEntityId merc) noexcept {
		return List::About{merc.slot != 7, static_cast<std::uint8_t>(merc.slot == 4 ? 4 : 0),
			static_cast<std::uint8_t>(merc.slot == 11 ? 3 : merc.slot >= 8 && merc.slot <= 10 ? 2 : 0)};
	};
	List list;
	list.show(22);
	list.synchronize(&team, names, true);
	const auto row = [&](std::uint16_t slot) {
		std::size_t at = 0;
		while (at < list.count() && list.actor(at).slot != slot) ++at;
		return at;
	};
	const auto chosen = [&] {
		unsigned long long value = 0;
		for (std::uint16_t slot = 1; slot <= 12; ++slot) if (list.chosen({slot, 1})) value = value * 100 + slot;
		return value;
	};
	list.chooseSquadOf(team, row(4), ask);
	CHECK(chosen() == 2030412, "the right button on a car takes who rides in it, and its squad");
	list.chooseSquadOf(team, row(3), ask);
	CHECK(list.chosen({2, 1}) && list.chosen({3, 1}) && list.chosen({4, 1}) && !list.chosen({5, 1}) && !list.chosen({7, 1}),
		"and on a rider the car with the others");
	list.chooseSquadOf(team, row(6), ask);
	CHECK(chosen() == 6, "a car nobody told the number of is like no other");
	list.chooseSquadOf(team, row(8), ask);
	CHECK(chosen() == 8, "lessons are no squad");
	list.choose(static_cast<std::int32_t>(row(1)));
	list.toggleAlike(team, row(4), ask);
	CHECK(chosen() == 1020304, "with Ctrl or Shift a car joins with who rides in it");
	list.toggleAlike(team, row(2), ask);
	CHECK(!list.chosen({2, 1}) && !list.chosen({3, 1}) && list.chosen({1, 1}), "and a rider leaves with the other riders");
	list.choose(static_cast<std::int32_t>(row(1)));
	list.toggleAlike(team, row(8), ask);
	CHECK(chosen() == 10810, "of the teachers those of the same stat");
	CHECK(list.chooseSquad(team, 1, ask, false) && chosen() == 2030412, "a squad's number takes who rides in its car too");

	const auto everybody = [&](std::uint16_t clicked) {
		list.choose(static_cast<std::int32_t>(row(1)));
		list.chooseTo(row(12), mine);
		CHECK(list.chosenCount() == 11, "everybody of this player's");
		list.keepWhoTravelsWith(team, row(clicked), ask);
		return chosen();
	};
	CHECK(everybody(1) == 1, "nobody on foot travels with a car, a teacher or somebody elsewhere");
	CHECK(everybody(2) == 20304 && everybody(4) == 20304, "a car travels with who rides in it");
	CHECK(everybody(5) == 5 && everybody(6) == 6, "and never with another car");
}

// Stock's map time controls over the replicated clock (S3).
void MapMessages()
{
	FullEngineCoopClientMapMessages list;
	list.observe(1, 0, 0, 9);
	CHECK(list.first() == 0 && list.count() == 0 && !list.scrolls() && !list.upEnabled() && !list.downEnabled() &&
		list.sliderOffset(48) == -1, "empty: nothing shows, no arrows, no slider");
	list.observe(1, 5, 5, 9);
	CHECK(list.first() == 0 && list.count() == 5 && !list.scrolls() && !list.upEnabled() && !list.downEnabled(),
		"fewer rows than the list holds: all show, no scrolling");

	// More rows than fit: stock moves to the end for each new message.
	list.observe(1, 14, 14, 9);
	CHECK(list.first() == 5 && list.count() == 9 && list.upEnabled() && !list.downEnabled() &&
		list.sliderOffset(48) == 48, "a new message shows the end, the slider at the bottom");
	list.up(1);
	CHECK(list.first() == 4 && list.downEnabled() && list.sliderOffset(48) == 38, "a line up");
	list.up(100);
	CHECK(list.first() == 0 && !list.upEnabled() && list.downEnabled() && list.sliderOffset(48) == 0,
		"up stops at the top");
	list.down(9);
	CHECK(list.first() == 5 && !list.downEnabled(), "a page down stops at the end");
	list.top();
	CHECK(list.first() == 0, "Home");
	list.bottom();
	CHECK(list.first() == 5, "End");

	// The slider bar: its top and bottom half-slider jump to the ends;
	// elsewhere the row whose slider sits centred there, halves rounded up.
	list.barAt(2, 59, 11);
	CHECK(list.first() == 0, "the bar's top");
	list.barAt(58, 59, 11);
	CHECK(list.first() == 5, "the bar's bottom");
	list.barAt(29, 59, 11);
	CHECK(list.first() == 3, "the bar's middle: (24 * 5 + 24) / 48");
	list.barAt(59, 59, 11);
	CHECK(list.first() == 3, "a press below the bar changes nothing");

	// The same history keeps the place; a new message moves to the end; a
	// new session starts over.
	list.up(2);
	list.observe(1, 14, 14, 9);
	CHECK(list.first() == 1, "no new message: the place stays");
	list.observe(1, 15, 15, 9);
	CHECK(list.first() == 6, "a new message: the end");
	list.observe(2, 3, 3, 9);
	CHECK(list.first() == 0 && list.count() == 3 && !list.scrolls(), "a new session");
}

// Stock's map filters (S6a): InitMapScreenFlags' defaults, each toggle's
// exclusions, the airspace cycle, the plot answers and the map click's rule.
void MapFilters()
{
	using Filters = FullEngineCoopClientMapFilters;
	using Filter = FullEngineCoopClientMapFilter;
	using Colour = Filters::Colour;
	const auto shows = [](const Filters& filters, bool towns, bool mines, bool teams, bool militia, bool items) {
		return filters.on(Filter::Towns) == towns && filters.on(Filter::Mines) == mines &&
			filters.on(Filter::Teams) == teams && filters.on(Filter::Militia) == militia &&
			filters.on(Filter::Items) == items;
	};
	Filters filters;
	CHECK(shows(filters, true, false, true, false, false) && filters.colour() == Colour::Normal &&
		!filters.on(Filter::Airspace), "stock's defaults: Towns and Teams on");
	CHECK(!filters.press(Filter::Towns) && shows(filters, false, false, true, false, false), "Towns off");
	CHECK(!filters.press(Filter::Mines) && shows(filters, false, true, true, false, false), "Mines on");
	CHECK(!filters.press(Filter::Towns) && shows(filters, true, false, true, false, false), "Towns on turns Mines off");
	CHECK(!filters.press(Filter::Mines) && shows(filters, false, true, true, false, false), "Mines on turns Towns off");
	CHECK(filters.press(Filter::Militia) && shows(filters, false, true, false, true, false),
		"Militia on turns Teams off and ends a plot");
	CHECK(!filters.press(Filter::Teams) && shows(filters, false, true, true, false, false),
		"Teams on turns Militia off");
	CHECK(!filters.press(Filter::Teams) && shows(filters, false, true, false, false, false),
		"Teams off turns nothing on");
	CHECK(filters.press(Filter::Items) && shows(filters, false, false, false, false, true),
		"Items on turns every other filter off and ends a plot");
	CHECK(!filters.press(Filter::Towns) && shows(filters, true, false, false, false, false), "Towns on turns Items off");
	(void)filters.press(Filter::Items);
	CHECK(!filters.press(Filter::Teams) && shows(filters, false, false, true, false, false), "Teams on turns Items off");
	(void)filters.press(Filter::Items);
	CHECK(filters.press(Filter::Militia) && shows(filters, false, false, false, true, false),
		"Militia on turns Items off and ends a plot");
	CHECK(!filters.press(Filter::Militia) && shows(filters, false, false, false, false, false),
		"Militia off turns nothing on and leaves a plot");
	(void)filters.press(Filter::Militia);
	(void)filters.press(Filter::Items);
	CHECK(!filters.press(Filter::Mines) && shows(filters, false, true, false, false, false), "Mines on turns Items off");
	CHECK(filters.press(Filter::Items) && filters.on(Filter::Items), "Items on again");
	CHECK(!filters.press(Filter::Items) && shows(filters, false, false, false, false, false),
		"Items off turns nothing on");

	// Airspace: three presses go airspace, coloured SAM sites, normal; the
	// first two end a plot; Towns, Mines and Items go off, Teams and Militia stay.
	filters.reset();
	(void)filters.press(Filter::Mines);
	(void)filters.press(Filter::Militia);
	CHECK(shows(filters, false, true, false, true, false), "airspace fixture");
	CHECK(filters.press(Filter::Airspace) && filters.colour() == Colour::Airspace && filters.on(Filter::Airspace) &&
		shows(filters, false, false, false, true, false), "the first press: airspace; Mines off, Militia stays");
	(void)filters.press(Filter::Teams);
	(void)filters.press(Filter::Towns);
	CHECK(filters.press(Filter::Airspace) && filters.colour() == Colour::AirspaceSams &&
		shows(filters, false, false, true, false, false), "the second press: coloured SAM sites; Towns off, Teams stays");
	CHECK(!filters.press(Filter::Airspace) && filters.colour() == Colour::Normal && !filters.on(Filter::Airspace) &&
		shows(filters, false, false, true, false, false), "the third press: normal again, nothing else changes");

	// Disease, Weather and Intel colour the whole map: everything else goes off and a plot
	// ends; the others may go on again, one colour takes the place of another.
	for (const Filter filter : {Filter::Disease, Filter::Weather, Filter::Intel})
	{
		filters.reset();
		CHECK(filters.press(filter) && filters.on(filter) && !filters.on(Filter::Airspace) &&
			Filters::coloursTheMap(filters.colour()) && shows(filters, false, false, false, false, false),
			"a map of its own, with every filter off");
		(void)filters.press(Filter::Towns);
		filters.plotStartedFromList();
		CHECK(filters.on(filter) && filters.mapClickMayPlot() && shows(filters, true, false, true, false, false),
			"Towns goes over it, and so does a plot");
		CHECK(!filters.press(filter) && !filters.on(filter) && filters.colour() == Colour::Normal &&
			shows(filters, true, false, true, false, false), "the second press takes only the colours away");
		(void)filters.press(filter);
		CHECK(filters.press(Filter::Airspace) && filters.on(Filter::Airspace) && !filters.on(filter), "Airspace takes its place");
		CHECK(filters.press(filter) && filters.on(filter) && !filters.on(Filter::Airspace), "and it takes the airspace's");
	}

	// Plot starts, the battle panel and the map click.
	filters.reset();
	(void)filters.press(Filter::Militia);
	CHECK(!filters.mapClickMayPlot(), "with Militia on a map click gives militia orders, not a route");
	filters.plotStartedOnMap();
	CHECK(shows(filters, true, false, true, false, false) && filters.mapClickMayPlot(),
		"a plot from the map turns Teams on and Militia off");
	(void)filters.press(Filter::Airspace);
	CHECK(!filters.mapClickMayPlot(), "in airspace a map click is the helicopter's");
	filters.plotStartedOnMap();
	CHECK(filters.colour() == Colour::Airspace, "a plot from the map leaves the colours");
	filters.plotStartedFromList();
	CHECK(filters.colour() == Colour::Normal && filters.on(Filter::Teams) && filters.mapClickMayPlot(),
		"a plot from the team list turns airspace off");
	(void)filters.press(Filter::Items);
	CHECK(!filters.mapClickMayPlot(), "with Items on a map click opens the sector's items");
	filters.battleShown();
	CHECK(shows(filters, false, false, true, false, false), "the pre-battle panel turns Teams on and Items off");

	// Frames (CreateButtonsForMapBorder: off, on).
	CHECK(Filters::frame(Filter::Towns, false) == 5 && Filters::frame(Filter::Towns, true) == 14 &&
		Filters::frame(Filter::Mines, false) == 4 && Filters::frame(Filter::Mines, true) == 13 &&
		Filters::frame(Filter::Teams, false) == 3 && Filters::frame(Filter::Teams, true) == 12 &&
		Filters::frame(Filter::Militia, false) == 8 && Filters::frame(Filter::Militia, true) == 17 &&
		Filters::frame(Filter::Airspace, false) == 2 && Filters::frame(Filter::Airspace, true) == 11 &&
		Filters::frame(Filter::Items, false) == 1 && Filters::frame(Filter::Items, true) == 10 &&
		Filters::frame(Filter::Disease, false) == 31 && Filters::frame(Filter::Disease, true) == 32 &&
		Filters::frame(Filter::Weather, false) == 37 && Filters::frame(Filter::Weather, true) == 38 &&
		Filters::frame(Filter::Intel, false) == 39 && Filters::frame(Filter::Intel, true) == 40,
		"stock's button frames");

	// Stock's keys: lower case only, with its modifier rules.
	Filter key = Filter::Count;
	CHECK(Filters::key('t', true, true, false, key) && key == Filter::Teams, "t with any modifier");
	CHECK(Filters::key('m', true, false, false, key) && key == Filter::Mines, "m with any modifier");
	CHECK(Filters::key('i', false, true, false, key) && key == Filter::Items, "i with any modifier");
	CHECK(Filters::key('z', true, false, false, key) && key == Filter::Militia && !Filters::key('z', false, true, false, key),
		"z with Alt, not with Ctrl");
	CHECK(Filters::key('w', false, false, false, key) && key == Filter::Towns && !Filters::key('w', true, false, false, key) &&
		!Filters::key('w', false, true, false, key), "w only without Alt and Ctrl");
	CHECK(Filters::key('a', false, false, false, key) && key == Filter::Airspace &&
		!Filters::key('a', true, false, false, key) && !Filters::key('a', false, true, false, key) &&
		!Filters::key('a', false, false, true, key), "a only without Alt and Ctrl, and not over the pre-battle panel");
	CHECK(Filters::key('d', true, false, true, key) && key == Filter::Disease && Filters::key('q', false, true, true, key) &&
		key == Filter::Intel && Filters::key('r', false, false, false, key) && key == Filter::Weather &&
		!Filters::key('r', false, false, true, key), "d and q with any modifier, r not over the pre-battle panel");
	CHECK(!Filters::key('T', false, false, false, key) && !Filters::key('W', false, false, false, key) &&
		!Filters::key('x', false, false, false, key), "upper case and other letters are no filter keys");

	// Sessions: the same session keeps the filters, a new one starts at the defaults.
	filters.synchronize(7);
	(void)filters.press(Filter::Teams);
	filters.synchronize(7);
	CHECK(!filters.on(Filter::Teams), "the same session keeps the filters");
	filters.synchronize(8);
	CHECK(shows(filters, true, false, true, false, false) && filters.colour() == Colour::Normal,
		"a new session starts at stock's defaults");
}

void SquadBoxes()
{
	using Boxes = FullEngineCoopClientMapSquadBoxes;
	using Kind = Boxes::Kind;
	using Team = FullEngineCoopClientMapTeam;
	CoopCampaignTeam team;
	team.available = true;
	const auto add = [&team](std::uint8_t x, std::uint8_t y, std::int8_t assignment) -> CoopCampaignTeamMember& {
		CoopCampaignTeamMember& member = team.members[team.memberCount++];
		member = {};
		member.x = x; member.y = y; member.assignment = assignment; member.life = 50;
		return member;
	};
	Boxes::Map map;
	const auto kinds = [&map](std::uint8_t x, std::uint8_t y, unsigned onDuty, unsigned assigned, unsigned vehicles) {
		const auto& counts = map[x + Boxes::Stride * y].kinds;
		return counts[0] == onDuty && counts[1] == assigned && counts[2] == vehicles;
	};
	add(9, 1, 0); add(9, 1, 1); add(9, 1, Team::OnDuty - 1);
	add(9, 1, Team::OnDuty);                                   // ON_DUTY is already an assignment
	add(9, 1, Team::Vehicle).vehicleType = 1;                  // riding a car: on duty
	add(9, 1, Team::Vehicle).vehicleType = Boxes::HelicopterType;   // in the helicopter: neither
	add(9, 1, 0).vehicleActor = true;                          // the car itself: a vehicle
	add(9, 1, 0).life = 0;                                     // dead: nothing
	add(9, 1, 0).betweenSectors = true;                        // in motion: nothing
	add(9, 1, Team::InTransit); add(9, 1, Team::Pow); add(9, 1, Team::MiniEvent); add(9, 1, Team::RebelCommand);
	add(9, 1, 0).z = 1;                                        // underground: not on the surface
	add(9, 1, Team::Concealed).z = 10;                         // a spy: shown on the surface
	add(9, 1, Team::GatherIntel).z = 10;
	add(9, 1, Team::OnDuty + 1).z = 10;                        // no spy: not 10 levels down
	add(0, 0, 0); add(17, 1, 0);                               // no sector
	Boxes::count(team, 0, map);
	CHECK(kinds(9, 1, 4, 3, 1), "A9: four on duty (squads and the car's riders), three assigned (one plus two spies), one car");
	CHECK(kinds(9, 1, 4, 3, 1) && map[0].kinds[0] == 0, "no sector, no box");
	Boxes::count(team, 1, map);
	CHECK(kinds(9, 1, 1, 0, 0), "underground level 1: only the merc there");
	team.available = false;
	Boxes::count(team, 0, map);
	CHECK(kinds(9, 1, 0, 0, 0), "an unavailable team draws no box");

	Boxes::Counts counts;
	Boxes::Frames frames{};
	counts.kinds = {3, 1, 0};
	CHECK(Boxes::frames(counts, frames) == 4 && frames[0] == 0 && frames[2] == 0 && frames[3] == 2,
		"three yellow boxes, then a dull yellow one");
	counts.kinds = {12, 10, 11};
	CHECK(Boxes::frames(counts, frames) == 6 && frames[0] == 12 && frames[1] == 0 && frames[2] == 0 &&
		frames[3] == 13 && frames[4] == 14 && frames[5] == 4, "a 10x box per ten, then a box per one, kind by kind");
	counts.kinds = {29, 0, 3};
	CHECK(Boxes::frames(counts, frames) == 14 && frames[1] == 12 && frames[10] == 0 && frames[11] == 4 &&
		frames[13] == 4, "places run on across the kinds");
	counts.kinds = {9, 9, 9};
	CHECK(Boxes::frames(counts, frames) == 27, "nine of each kind fit");
	counts.kinds = {9, 9, 19};
	CHECK(Boxes::frames(counts, frames) == 28 && frames[18] == 14, "a 10x vehicle box first");
	counts.kinds = {9, 9, 99};
	CHECK(Boxes::frames(counts, frames) == Boxes::Places && frames[26] == 14 && frames[27] == 4 && frames[29] == 4,
		"stock draws nothing from place 30 on");
	CHECK(Boxes::kindOf(0) == Kind::OnDuty && Boxes::kindOf(12) == Kind::OnDuty && Boxes::kindOf(2) == Kind::Assigned &&
		Boxes::kindOf(13) == Kind::Assigned && Boxes::kindOf(4) == Kind::Vehicle && Boxes::kindOf(14) == Kind::Vehicle,
		"each frame's kind");
}

// Stock's militia boxes on the map (M1b, DrawTownMilitiaForcesOnMap) and the
// note ToggleShowMilitiaMode puts up when Militia turns on.
void MapMilitiaBoxes()
{
	using Militia = FullEngineCoopClientMapMilitiaBoxes;
	using Rank = Militia::Rank;
	Militia::Counts counts{};
	Militia::Frames frames{};
	CHECK(Militia::frames(counts, frames) == 0, "no militia, no box");
	counts = {10, 0, 0};
	CHECK(Militia::frames(counts, frames) == 1 && frames[0] == 14, "ten greens: one green 10x box");
	counts = {3, 12, 25};
	const std::uint16_t mixed[] = {16, 16, 7, 7, 7, 7, 7, 15, 6, 6, 5, 5, 5};
	bool same = Militia::frames(counts, frames) == 13;
	for (std::size_t place = 0; same && place < 13; ++place) same = frames[place] == mixed[place];
	CHECK(same, "elites first, then regulars, then greens, a 10x box per ten, then a box per one");
	counts = {0, 0, 299};
	same = Militia::frames(counts, frames) == Militia::Places && frames[29] == 7;
	for (std::size_t place = 0; same && place < 29; ++place) same = frames[place] == 16;
	CHECK(same, "29 elite 10x boxes, then one elite box at the last place");
	counts = {0, 0, 65535};
	same = Militia::frames(counts, frames) == Militia::Places;
	for (std::size_t place = 0; same && place < Militia::Places; ++place) same = frames[place] == 16;
	counts = {29, 19, 19};
	CHECK(same && Militia::frames(counts, frames) == Militia::Places && frames[0] == 16 && frames[10] == 15 &&
		frames[20] == 14 && frames[22] == 5 && frames[29] == 5, "no place from 30 on");
	CHECK(Militia::rankOf(5) == Rank::Green && Militia::rankOf(14) == Rank::Green &&
		Militia::rankOf(6) == Rank::Regular && Militia::rankOf(15) == Rank::Regular &&
		Militia::rankOf(7) == Rank::Elite && Militia::rankOf(16) == Rank::Elite &&
		Militia::frame(Rank::Green, false) == 5 && Militia::frame(Rank::Elite, true) == 16, "each frame's rank");

	using Note = Militia::Note;
	CoopCampaignMap map;
	CHECK(Militia::note(nullptr) == Note::None && Militia::note(&map) == Note::None,
		"no note without the session's record or with an unavailable one");
	map.available = true;
	CHECK(Militia::note(&map) == Note::NoMilitia, "no militia and nobody training: stock's no-militia line");
	map.militiaTraining = true;
	CHECK(Militia::note(&map) == Note::Training, "nobody trained yet but someone training: stock's training line");
	map.anyMilitia = true;
	CHECK(Militia::note(&map) == Note::None, "with militia stock puts up no note");

	// S1: Militia on during a merc's plot ends the plot; the Screen then
	// begins no note (stock's abort ends it in the same frame).
	FullEngineCoopClientMapFilters filters;
	CHECK(filters.press(FullEngineCoopClientMapFilter::Militia) && !filters.press(FullEngineCoopClientMapFilter::Militia),
		"Militia on ends a plot, Militia off does not");
}

void MapTime()
{
	using Time = FullEngineCoopClientMapTime;
	using Control = FullEngineCoopClientMapTime::Control;
	using Action = CoopSession::CoopCampaignTimeAction;
	CoopSession::CoopCampaignStatus status;
	status.sessionEpoch = 7;
	status.phase = CoopSession::CoopCampaignPhase::Strategic;
	status.timeLeaderReady = true;
	status.gamePaused = true;
	Time time;
	time.observe(status);

	// Stopped: "faster" starts over at 5 minutes, "slower" is grayed and does
	// nothing, the toggle resumes at 5 minutes; the speed text says paused.
	CHECK(Time::fasterEnabled(status, true) && !Time::slowerEnabled(status, true), "stopped: only faster works");
	CHECK(time.request(Control::Faster, status, true) == Action::FiveMinutes, "stopped: faster starts at 5 minutes");
	CHECK(!time.request(Control::Slower, status, true), "stopped: slower does nothing");
	CHECK(time.request(Control::Toggle, status, true) == Action::FiveMinutes, "stopped: the toggle resumes at 5 minutes");
	CHECK(Time::speedText(status) == 0, "stopped: the paused text");
	CHECK(!Time::speedTextWhite(status, 0) && Time::speedTextWhite(status, 500) && !Time::speedTextWhite(status, 1000),
		"stopped: the speed text flashes every 500 ms");

	// Running at 30 minutes: one step either way, the toggle stops.
	status.gamePaused = false;
	status.compressionActive = true;
	status.compressionMode = Time::ThirtyMinutes;
	time.observe(status);
	CHECK(time.request(Control::Faster, status, true) == Action::SixtyMinutes, "30 -> 60");
	CHECK(time.request(Control::Slower, status, true) == Action::FiveMinutes, "30 -> 5");
	CHECK(time.request(Control::Toggle, status, true) == Action::Pause, "running: the toggle stops");
	CHECK(Time::speedText(status) == 3 && !Time::speedTextWhite(status, 500), "running: the level's text, steady");

	// At the top speed "faster" is grayed; at 5 minutes "slower" stops time.
	status.compressionMode = Time::SixtyMinutes;
	time.observe(status);
	CHECK(!Time::fasterEnabled(status, true) && !time.request(Control::Faster, status, true), "60: no faster");
	CHECK(time.request(Control::Slower, status, true) == Action::ThirtyMinutes, "60 -> 30");
	status.compressionMode = Time::FiveMinutes;
	CHECK(time.request(Control::Slower, status, true) == Action::Pause, "5 -> stop");

	// The server's pause forgets the level (X0): the toggle resumes at the
	// last running speed seen. A native stop that kept the level resumes there.
	status.compressionActive = false;
	status.gamePaused = true;
	status.compressionMode = 0;
	time.observe(status);
	CHECK(time.request(Control::Toggle, status, true) == Action::SixtyMinutes, "resume at the last running speed");
	status.compressionMode = Time::ThirtyMinutes;
	CHECK(time.request(Control::Toggle, status, true) == Action::ThirtyMinutes, "resume at a kept level");
	status.compressionMode = 0;
	status.sessionEpoch = 8;
	time.observe(status);
	CHECK(time.request(Control::Toggle, status, true) == Action::FiveMinutes, "a new session forgets the speed");

	// A tactical visit forgets it too, as stock's X1 and map entry do; a
	// strategic stop without one (autoresolve kept the level) does not.
	status.gamePaused = false;
	status.compressionActive = true;
	status.compressionMode = Time::SixtyMinutes;
	time.observe(status);
	status.compressionActive = false;
	status.gamePaused = true;
	status.compressionMode = 0;
	time.observe(status);
	CHECK(time.request(Control::Toggle, status, true) == Action::SixtyMinutes, "a strategic stop keeps the speed");
	status.phase = CoopSession::CoopCampaignPhase::Tactical;
	status.gamePaused = false;
	status.compressionMode = 1;
	time.observe(status);
	status.phase = CoopSession::CoopCampaignPhase::Strategic;
	status.gamePaused = true;
	status.compressionMode = 0;
	time.observe(status);
	CHECK(time.request(Control::Toggle, status, true) == Action::FiveMinutes, "after tactical the toggle resumes at 5");

	// Not allowed: nothing works.
	CHECK(!Time::fasterEnabled(status, false) && !Time::slowerEnabled(status, false) &&
		!time.request(Control::Faster, status, false) && !time.request(Control::Toggle, status, false) &&
		!time.request(Control::Pause, status, false),
		"not allowed: grayed and silent");

	// Stock's Pause key and the clock (HandlePlayerPauseUnPauseOfGame, S5a,
	// S5c): running or stopped, they ask for the player's pause, where the
	// toggle would start a stopped clock; while that pause stands, every
	// control asks for the player's unpause (stock's any key and click).
	{
		CoopSession::CoopCampaignStatus pausing;
		pausing.sessionEpoch = 9;
		pausing.phase = CoopSession::CoopCampaignPhase::Strategic;
		pausing.timeLeaderReady = true;
		pausing.gamePaused = false;
		pausing.compressionActive = true;
		pausing.compressionMode = Time::SixtyMinutes;
		Time pauseTime;
		pauseTime.observe(pausing);
		CHECK(pauseTime.request(Control::Pause, pausing, true) == Action::PlayerPause, "Pause: running time pauses");
		pausing.compressionActive = false;
		CHECK(pauseTime.request(Control::Pause, pausing, true) == Action::PlayerPause &&
			pauseTime.request(Control::Toggle, pausing, true) == Action::SixtyMinutes,
			"Pause: a native stop pauses, where Space would resume");
		pausing.gamePaused = true;
		pausing.compressionMode = 0;
		pauseTime.observe(pausing);
		CHECK(pauseTime.request(Control::Pause, pausing, true) == Action::PlayerPause,
			"Pause: a stopped (Space) clock pauses too, as stock's Pause key on a stopped clock");
		pausing.playerPaused = true;
		pauseTime.observe(pausing);
		for (const Control control : {Control::Pause, Control::Toggle, Control::Faster, Control::Slower})
			CHECK(pauseTime.request(control, pausing, true) == Action::PlayerUnpause,
				"the player's pause: every control unpauses, as stock's any key and the pause's mask");
		CHECK(!pauseTime.request(Control::Pause, pausing, false), "Pause: not for a player who may not lead time");
		CHECK(Time::speedText(pausing) == 0, "the player's pause shows stock's stopped speed text");
	}

	// A stop pressed before the answer to the last order is here waits for it.
	{
		CoopSession::CoopCampaignStatus runs;
		runs.sessionEpoch = 9;
		runs.phase = CoopSession::CoopCampaignPhase::Strategic;
		runs.timeLeaderReady = true;
		runs.compressionActive = true;
		runs.compressionMode = Time::SixtyMinutes;
		Time kept;
		kept.keepStop(Control::Toggle, runs);
		CHECK(!kept.keptStop(runs, false, true) && kept.keptStop(runs, true, false) == Action::Pause &&
			!kept.keptStop(runs, true, false), "Space on a running clock stops it once the way is free, and only once");
		kept.keepStop(Control::Pause, runs);
		CHECK(kept.keptStop(runs, true, false) == Action::PlayerPause, "the Pause key keeps its own pause");
		for (const Control control : {Control::Faster, Control::Slower})
		{
			kept.keepStop(Control::Toggle, runs); kept.keepStop(control, runs);
			CHECK(!kept.keptStop(runs, true, false), "another control pressed since takes the stop's place");
		}
		kept.keepStop(Control::Toggle, runs); kept.dropStop();
		CHECK(!kept.keptStop(runs, true, false), "a player who no longer leads time stops nothing");
		kept.keepStop(Control::Toggle, runs);
		CHECK(!kept.keptStop(runs, false, false) && !kept.keptStop(runs, true, false), "a stop that is not allowed is not kept for later");
		auto stopped = runs; stopped.compressionActive = false; stopped.compressionMode = 0; stopped.gamePaused = true;
		kept.keepStop(Control::Toggle, runs);
		CHECK(!kept.keptStop(stopped, true, false) && !kept.keptStop(runs, true, false), "time that stopped meanwhile is not started");
		kept.keepStop(Control::Toggle, stopped);
		CHECK(!kept.keptStop(runs, true, false), "a second Space on a stopped clock does not undo the first");
	}

	// Allowed only for the ready leader with nothing holding the clock.
	CHECK(FullEngineCoopClientMapTimeAllowed(status, true, false, false), "the ready leader may");
	CHECK(!FullEngineCoopClientMapTimeAllowed(status, false, false, false), "another player may not");
	CHECK(!FullEngineCoopClientMapTimeAllowed(status, true, true, false), "not while a request is in flight");
	CHECK(!FullEngineCoopClientMapTimeAllowed(status, true, false, true), "not while plotting a route");
	const auto held = [&](auto change) { auto copy = status; change(copy); return !FullEngineCoopClientMapTimeAllowed(copy, true, false, false); };
	CHECK(held([](auto& value) { value.timeLeaderReady = false; }), "not while the leader is offline");
	CHECK(held([](auto& value) { value.pauseLocked = true; }), "not while a native pause lock holds the clock (a merc's quote)");
	CHECK(held([](auto& value) { value.phase = CoopSession::CoopCampaignPhase::Tactical; }), "only on the strategic map");
	CHECK(held([](auto& value) { value.arrival.decision = 3; }), "not during an arrival decision");
	CHECK(held([](auto& value) { value.meanwhile.id = 3; }), "not during a Meanwhile scene");
	CHECK(held([](auto& value) { value.contractsDue = 1; }), "not while contracts are due");
	CHECK(held([](auto& value) { value.battleNotice.id = 3; }), "not during a notice");
	CHECK(held([](auto& value) { value.surrenderOffer = 3; }), "not during a surrender offer");
	CHECK(held([](auto& value) { value.campaignComplete = true; }), "not after the campaign is won");
}

// The status column's word wrap: 6 px per character.
void TextWrap()
{
	const auto measure = [](const wchar_t*, std::size_t count) { return static_cast<int>(count) * 6; };
	const wchar_t* text = L"abc def ghi";
	const std::size_t length = std::wcslen(text);
	CHECK(FullEngineCoopClientWrapCount(text, length, 66, measure) == length, "a line that fits stays whole");
	CHECK(FullEngineCoopClientWrapCount(text, length, 42, measure) == 7, "a long line breaks after the last space that fits");
	CHECK(FullEngineCoopClientWrapCount(text, length, 20, measure) == 3, "one word per line when only one fits");
	CHECK(FullEngineCoopClientWrapCount(text, length, 10, measure) == 1, "a word wider than the line breaks where it must");
	CHECK(FullEngineCoopClientWrapCount(text, length, 0, measure) == 1, "at least one character, so the caller advances");
	CHECK(FullEngineCoopClientWrapCount(text, 0, 42, measure) == 0, "an empty line takes nothing");
	CHECK(FullEngineCoopClientWrapCount(nullptr, 3, 42, measure) == 0, "no text takes nothing");
}

// Map E1: stock's ETA box while a route is plotted. The minutes come from the
// server's travel preview; the client waits stock's 200 ms on a new sector,
// asks once, and shows only the answer for the route it asked about.
CoopCampaignTravelPreviewResult EtaAnswer(std::uint64_t requestId, FullEngineCoopClientMapPlot::Sector end,
	std::uint32_t perLeg = 90)
{
	CoopCampaignTravelPreviewResult answer;
	answer.request.sessionEpoch = 7; answer.request.groupsRevision = 3; answer.request.requestId = requestId;
	answer.request.group = {1, 10}; answer.request.destinationX = end.x; answer.request.destinationY = end.y;
	answer.outcome = CoopCampaignTravelPreviewOutcome::Planned;
	answer.groupsRevision = 3;
	// A9 east along row A, then south to the end.
	std::uint8_t x = 9, y = 1;
	answer.sectors[answer.sectorCount++] = {x, y, 0};
	while (x != end.x || y != end.y)
	{
		if (x != end.x) x = static_cast<std::uint8_t>(x < end.x ? x + 1 : x - 1);
		else y = static_cast<std::uint8_t>(y < end.y ? y + 1 : y - 1);
		answer.sectors[answer.sectorCount++] = {x, y, perLeg};
		answer.totalMinutes += perLeg;
	}
	return answer;
}

void MapEta()
{
	using Eta = FullEngineCoopClientMapEta;
	using Sector = FullEngineCoopClientMapPlot::Sector;
	using Outcome = CoopCampaignTravelPreviewOutcome;
	const Sector b10{10, 2}, d13{13, 4}, c12{12, 3};
	Eta eta;
	CoopCampaignTravelPreviewRequest ask;
	const CoopCampaignTravelPreviewResult none{};
	Eta::Frame frame;
	frame.sessionEpoch = 7; frame.groupsRevision = 3; frame.teamRevision = 4; frame.group = {1, 10};
	frame.nowMs = 1000;
	CHECK(!eta.update(frame, none, ask) && !eta.plotting() && eta.minutes() == 0, "no box without a plot");
	frame.plotting = true; frame.end = d13;
	CHECK(!eta.update(frame, none, ask) && eta.plotting() && eta.end() == d13 && eta.minutes() == 0 && !eta.pending(),
		"a new sector under the mouse reads 0 and asks nothing yet");
	frame.nowMs = 1200;
	CHECK(!eta.update(frame, none, ask) && eta.minutes() == 0, "still 0 at stock's 200 ms");
	frame.nowMs = 1201;
	CHECK(eta.update(frame, none, ask) && ask.group == frame.group && ask.destinationX == 13 && ask.destinationY == 4,
		"past stock's wait it asks the server about the route to the mouse");
	eta.asked(5, 3, 4, 1201);
	CHECK(eta.pending() && !eta.answered() && eta.minutes() == 0 && !eta.update(frame, none, ask),
		"one request in flight, the box still at 0");
	auto other = EtaAnswer(5, d13); other.request.destinationY = 5;
	other.sectors[other.sectorCount++] = {13, 5, 90}; other.totalMinutes += 90;
	auto late = EtaAnswer(4, d13);
	auto elsewhere = EtaAnswer(5, d13); elsewhere.request.sessionEpoch = 8;
	auto stranger = EtaAnswer(5, d13); stranger.request.group = {2, 20};
	for (const auto* wrong : {&other, &late, &elsewhere, &stranger})
	{
		frame.nowMs += 10;
		CHECK(!eta.update(frame, *wrong, ask) && eta.pending() && eta.minutes() == 0,
			"only the answer to the request in flight, for this route, counts");
	}
	const auto answer = EtaAnswer(5, d13);
	frame.nowMs = 1300;
	CHECK(!eta.update(frame, answer, ask) && !eta.pending() && eta.answered() && eta.minutes() == 7 * 90 &&
		eta.routeKnown() && eta.routeCount() == 8 && eta.route()[0] == (Sector{9, 1}) && eta.route()[7] == d13 &&
		eta.legMinutes()[1] == 90 && eta.outcome() == static_cast<std::uint8_t>(Outcome::Planned),
		"the answer gives the box its minutes and the map the server's route");
	frame.nowMs = 5000;
	CHECK(!eta.update(frame, answer, ask) && eta.minutes() == 630, "the same records ask nothing more");
	frame.teamRevision = 5;
	frame.nowMs = 5000;
	CHECK(eta.update(frame, answer, ask) && ask.destinationX == 13, "a new team record asks again");
	eta.asked(6, 3, 5, 5000);
	frame.nowMs = 5100;
	CHECK(!eta.update(frame, answer, ask) && eta.minutes() == 630 && eta.pending(),
		"the last answer stays shown while the next is in flight");
	const auto slower = EtaAnswer(6, d13, 120);
	CHECK(!eta.update(frame, slower, ask) && eta.minutes() == 7 * 120, "and the new answer replaces it");
	frame.groupsRevision = 4;
	frame.nowMs = 5150;
	CHECK(!eta.update(frame, slower, ask), "a new groups record waits 200 ms after the last request");
	frame.nowMs = 5200;
	CHECK(eta.update(frame, slower, ask), "then asks again");
	eta.asked(7, 4, 5, 5300);
	auto stale = EtaAnswer(7, d13);
	stale.request.groupsRevision = 4; stale.outcome = Outcome::Stale; stale.groupsRevision = 5;
	stale.sectorCount = 0; stale.totalMinutes = 0; stale.sectors = {};
	frame.nowMs = 5400;
	CHECK(!eta.update(frame, stale, ask) && !eta.pending() && eta.minutes() == 840,
		"a stale answer keeps the last minutes");
	frame.nowMs = 9000;
	CHECK(!eta.update(frame, stale, ask), "and asks nothing until the client has the newer groups");
	frame.groupsRevision = 5;
	CHECK(eta.update(frame, stale, ask), "which then asks again");
	eta.asked(8, 5, 5, 9000);
	frame.nowMs = 9999;
	CHECK(!eta.update(frame, none, ask), "an unanswered request is given a second");
	frame.nowMs = 10000;
	CHECK(eta.update(frame, none, ask) && ask.destinationX == 13, "then asked again");
	eta.asked(9, 5, 5, 10000);
	auto refused = EtaAnswer(9, d13);
	refused.request.groupsRevision = 5; refused.groupsRevision = 5; refused.outcome = Outcome::Refused;
	refused.planCode = 8; refused.sectorCount = 0; refused.totalMinutes = 0; refused.sectors = {};
	frame.nowMs = 10050;
	CHECK(!eta.update(frame, refused, ask) && eta.minutes() == 0 && !eta.routeKnown() && eta.routeCount() == 0 &&
		eta.outcome() == static_cast<std::uint8_t>(Outcome::Refused), "a refused route reads 0 and has no route");

	// A new sector starts over: 0, stock's wait, one new request; a late
	// answer for the old sector is ignored.
	frame.end = c12;
	frame.nowMs = 20000;
	CHECK(!eta.update(frame, none, ask) && eta.end() == c12 && eta.minutes() == 0 && !eta.answered() &&
		!eta.pending(), "a new sector under the mouse reads 0 again");
	frame.nowMs = 20201;
	CHECK(eta.update(frame, EtaAnswer(9, d13), ask) && ask.destinationX == 12 && ask.destinationY == 3 &&
		eta.minutes() == 0, "and asks after the wait, ignoring the old sector's answer");
	eta.asked(10, 5, 5, 20201);
	auto c12Answer = EtaAnswer(10, c12); c12Answer.request.groupsRevision = 5; c12Answer.groupsRevision = 5;
	CHECK(!eta.update(frame, c12Answer, ask) && eta.minutes() == 5 * 90, "its own answer shows");

	// Off the map the last route and time stay, and nothing is asked.
	frame.end = {}; frame.offMap = true;
	frame.nowMs = 30000;
	CHECK(!eta.update(frame, c12Answer, ask) && eta.end() == c12 && eta.minutes() == 450 && eta.routeKnown(),
		"with the mouse off the map the route and time stay");
	// Over the squad's own sector there is no route.
	frame.offMap = false;
	CHECK(!eta.update(frame, c12Answer, ask) && !eta.end().valid() && eta.minutes() == 0 && !eta.routeKnown(),
		"over the squad's own sector the box reads 0");
	frame.nowMs = 40000;
	CHECK(!eta.update(frame, none, ask), "and never asks");

	// A squad on the road may be sent back to the sector it left: the server's
	// route goes through the next sector and home again.
	const Sector a9{9, 1};
	frame.end = a9;
	frame.nowMs = 41000;
	(void)eta.update(frame, none, ask);
	frame.nowMs = 41201;
	CHECK(eta.update(frame, none, ask) && ask.destinationX == 9 && ask.destinationY == 1, "the way back is asked too");
	eta.asked(13, 5, 5, 41201);
	auto turned = EtaAnswer(13, a9);
	turned.request.groupsRevision = 5; turned.groupsRevision = 5;
	turned.sectors = {}; turned.sectorCount = 3;
	turned.sectors[0] = {9, 1, 0}; turned.sectors[1] = {10, 1, 25}; turned.sectors[2] = {9, 1, 90};
	turned.totalMinutes = 115;
	CHECK(!eta.update(frame, turned, ask) && eta.minutes() == 115 && eta.routeCount() == 3 &&
		eta.route()[1] == (Sector{10, 1}) && eta.route()[2] == a9,
		"a squad that turns round has its arrival time and its route");

	// A short visit to a sector before leaving the map: stock's wait does not
	// run off the map, and finishes at once on the way back.
	frame.end = b10;
	frame.nowMs = 50000;
	(void)eta.update(frame, none, ask);
	frame.end = {}; frame.offMap = true;
	frame.nowMs = 50100;
	CHECK(!eta.update(frame, none, ask) && eta.end() == b10, "off the map within the wait the end stays");
	frame.nowMs = 50900;
	CHECK(!eta.update(frame, none, ask) && eta.minutes() == 0, "but nothing is asked from off the map");
	frame.end = b10; frame.offMap = false;
	frame.nowMs = 51000;
	CHECK(eta.update(frame, none, ask) && ask.destinationX == 10 && ask.destinationY == 2,
		"back on the same sector it asks at once");
	eta.asked(11, 5, 5, 51000);

	// While confirming the end is the destination wherever the mouse is.
	frame.end = d13; frame.offMap = true;
	frame.nowMs = 60000;
	CHECK(!eta.update(frame, none, ask) && eta.end() == d13 && !eta.pending(), "a confirmed destination is a new route");
	frame.nowMs = 60201;
	CHECK(eta.update(frame, none, ask) && ask.destinationX == 13, "asked after the wait even with the mouse away");
	eta.asked(12, 5, 5, 60201);
	auto confirmed = EtaAnswer(12, d13); confirmed.request.groupsRevision = 5; confirmed.groupsRevision = 5;
	CHECK(!eta.update(frame, confirmed, ask) && eta.minutes() == 630, "and answered the same way");

	CHECK(!eta.update(frame, none, ask) && eta.minutes() == 630, "the answer stays once the client drops it");
	eta.asked(0, 5, 5, 60300);
	CHECK(!eta.pending(), "a request without an id is no request");

	// The way the plot has already counts, and the question starts at its end.
	frame.start = {10, 1}; frame.wayMinutes = 45;
	frame.end = d13; frame.offMap = false;
	frame.nowMs = 70000;
	CHECK(!eta.update(frame, confirmed, ask) && eta.minutes() == 45 && !eta.routeKnown(), "the box counts the way before it");
	frame.nowMs = 70201;
	CHECK(eta.update(frame, none, ask) && ask.fromX == 10 && ask.fromY == 1 && ask.destinationX == 13, "and asks from its end");
	eta.asked(13, 5, 5, 70201);
	auto onward = EtaAnswer(13, d13); onward.request.groupsRevision = 5; onward.groupsRevision = 5;
	CHECK(!eta.update(frame, onward, ask) && eta.pending() && eta.minutes() == 45, "an answer from the squad's own sector is not this one");
	onward.request.fromX = 10; onward.request.fromY = 1;
	onward.totalMinutes -= onward.sectors[1].minutesFromPrevious;
	for (std::size_t index = 1; index < onward.sectorCount; ++index) onward.sectors[index - 1] = onward.sectors[index];
	onward.sectors[--onward.sectorCount] = {}; onward.sectors[0].minutesFromPrevious = 0;
	CHECK(!eta.update(frame, onward, ask) && eta.minutes() == 45 + 6 * 90 && eta.route()[0] == (Sector{10, 1}), "both parts together");
	frame.wayMinutes = 40;
	CHECK(!eta.update(frame, onward, ask) && eta.minutes() == 40 + 6 * 90, "the way before it grows shorter as time goes on");
	frame.end = {};
	CHECK(!eta.update(frame, onward, ask) && eta.minutes() == 40 && !eta.routeKnown(), "without a new part only the way counts");
	frame.start = {}; frame.wayMinutes = 0;
	frame.sessionEpoch = 8;
	CHECK(!eta.update(frame, confirmed, ask) && eta.minutes() == 0 && !eta.answered(), "a new session starts over");
	frame.plotting = false;
	CHECK(!eta.update(frame, confirmed, ask) && !eta.plotting() && eta.minutes() == 0 && !eta.end().valid(),
		"the plot's end clears the box");
}

int main() { MapTimeRefused(); MapTravelRefusal(); MapPlot(); MapEta(); MapFilters(); SquadBoxes(); MapMilitiaBoxes(); MapTime(); MapMessages(); MapTeam(); MapTeamSeveral(); MapTeamCars(); MapAssignMilitiaSeveral(); TextWrap(); BattleNoticeConfirmation(); ReturnToMapConfirmation(); ExitGridConfirmation(); MapEdgeConfirmation(); RetreatConfirmation(); AutoBandageConfirmation(); RefusedBeforeWon(); SectorOrderRefusals(); NoSquadWords(); SurrenderConfirmation(); NpcQuestionBox(); MapContract(); MapAssign(); MapAssignSquads(); MapAssignMilitia(); MapTimeLeadBoxes(); TacticalButton(); MapTimeLeadStale(); Arrival(); MapReinforcement(); MapCoordination(); MapNotice(); MapBattle(); AssignMenuBoxes(); return failures ? 1 : 0; }
