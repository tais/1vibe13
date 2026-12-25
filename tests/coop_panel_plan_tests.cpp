// What stock's panels show on the co-op client, and what their buttons ask for. No stock
// code and no session behind it.
#include <Ja2/CoopClientPanelOrders.h>
#include <Ja2/CoopClientPanelPlan.h>
#include <Ja2/FullEngineCoopClientPresentationInventory.h>

#include <array>
#include <cstdio>
#include <initializer_list>
#include <utility>
#include <variant>
#include <vector>

namespace
{
int Failures = 0;

#define CHECK(condition, message) do { \
	if (!(condition)) { \
		std::printf("FAIL %d: %s\n", __LINE__, message); \
		++Failures; \
	} \
} while (false)

using Order = CoopClientPanelOrder;
using Action = TacticalPanelAction;

constexpr TacticalEntityId Id(std::uint16_t slot) { return {slot, 1}; }

bool Same(const std::vector<TacticalEntityId>& mercs, std::initializer_list<std::uint16_t> slots)
{
	if (mercs.size() != slots.size()) return false;
	std::size_t at = 0;
	for (const std::uint16_t slot : slots)
		if (mercs[at++] != Id(slot)) return false;
	return true;
}

void SquadInThePanel()
{
	// Squad 0: two of mine and one of the teammate's; squad 3: one of mine; nobody's squad:
	// my doctor and the teammate's.
	const std::vector<CoopClientPanelMember> team{{Id(7), -1, false}, {Id(4), 3, true}, {Id(2), 0, false},
		{Id(1), 0, true}, {Id(6), -1, true}, {Id(3), 0, true}};
	CHECK(Same(ChooseCoopClientPanelSquad(team, Id(3), 6).mercs, {1, 2, 3}),
		"the squad of the selected merc, a teammate's merc among them, in stock's order");
	CHECK(Same(ChooseCoopClientPanelSquad(team, Id(4), 6).mercs, {4}), "another merc, another squad");
	CHECK(Same(ChooseCoopClientPanelSquad(team, Id(6), 6).mercs, {6}), "my mercs in no squad stand together, not the teammate's");
	CHECK(Same(ChooseCoopClientPanelSquad(team, {}, 6).mercs, {1, 2, 3}), "with nobody selected the squad of my first merc");
	CHECK(ChooseCoopClientPanelSquad({}, Id(1), 6).mercs.empty() && ChooseCoopClientPanelSquad(team, Id(1), 0).mercs.empty(),
		"no team, or no place in the panel");
	std::vector<CoopClientPanelMember> many;
	for (std::uint16_t slot = 0; slot < 10; ++slot) many.push_back({Id(slot), 2, slot % 2 == 0});
	CHECK(Same(ChooseCoopClientPanelSquad(many, Id(5), 6).mercs, {0, 1, 2, 3, 4, 5}) &&
		Same(ChooseCoopClientPanelSquad(many, Id(6), 6).mercs, {6, 7, 8, 9}), "with more than fit, the part with the selected one");
}

void SquadButton()
{
	const std::vector<CoopClientPanelMember> team{{Id(1), 0, true}, {Id(2), 1, false}, {Id(3), 4, true},
		{Id(4), -1, true}, {Id(5), 4, true}};
	CHECK(NextCoopClientPanelSquadMerc(team, Id(1)) == Id(3), "the next squad with a merc of mine; the teammate's is passed over");
	CHECK(NextCoopClientPanelSquadMerc(team, Id(5)) == Id(4), "after the last squad whoever is in none");
	CHECK(NextCoopClientPanelSquadMerc(team, Id(4)) == Id(1), "and then the first squad again");
	CHECK(NextCoopClientPanelSquadMerc(team, {}) == Id(1), "nobody selected: the first squad");
	CHECK(!NextCoopClientPanelSquadMerc({{Id(1), 0, true}, {Id(2), 1, false}}, Id(1)).valid(), "nowhere to go");
}

void BarAtTheTop()
{
	using Bar = CoopClientTurnBar;
	TacticalTurnSnapshot turn;
	CHECK(ReadCoopClientPanelTurn(turn, true).bar == Bar::None, "no bar while the clock runs");
	turn.turnBased = turn.inCombat = true;
	auto read = ReadCoopClientPanelTurn(turn, false);
	CHECK(read.bar == Bar::Players && read.turnBased && read.inCombat && !read.interrupted, "the players' turn");
	turn.interruptPhase = TacticalInterruptPhase::Resolving;
	CHECK(ReadCoopClientPanelTurn(turn, false).bar == Bar::Keep, "who has an interrupt is being worked out: the bar stays");
	turn.interruptPhase = TacticalInterruptPhase::Active;
	turn.activeTeam = 1;
	read = ReadCoopClientPanelTurn(turn, true);
	CHECK(read.bar == Bar::Interrupt && read.interrupted && read.team == 0, "my interrupt in the enemy's turn: my team acts");
	CHECK(ReadCoopClientPanelTurn(turn, false).bar == Bar::TeamInterrupt, "the teammate's interrupt");
	turn.interruptPhase = TacticalInterruptPhase::None;
	read = ReadCoopClientPanelTurn(turn, true);
	CHECK(read.bar == Bar::Others && read.team == 1 && !read.interrupted, "the enemy's turn");
}

TacticalActorSnapshot Actor(std::uint16_t slot, TacticalStance stance)
{
	TacticalActorSnapshot actor;
	actor.id = Id(slot);
	actor.profile = slot;
	actor.grid = 1000 + slot;
	actor.direction = 2;
	actor.stance = stance;
	actor.actionPoints = 20;
	actor.life = actor.maximumLife = 80;
	actor.breath = actor.maximumBreath = 100;
	actor.active = actor.inSector = true;
	return actor;
}

struct Battle
{
	TacticalWorldSnapshot snapshot;
	std::array<TacticalEntityId, 2> own{{Id(1), Id(2)}};
	CoopSession::CoopOwnerInventorySnapshot first, second;
	std::array<const CoopSession::CoopOwnerInventorySnapshot*, 2> owners{};

	explicit Battle(TacticalStance stance = TacticalStance::Crouched)
	{
		TacticalTurnSnapshot turn;
		turn.turnBased = turn.inCombat = true;
		std::vector<TacticalActorSnapshot> actors{Actor(1, stance), Actor(2, TacticalStance::Standing)};
		CHECK(TacticalWorldSnapshot::create(11, {160, 160}, {9, 2, 0, true, TacticalMapAssetKey{{"A9.dat"}}}, turn,
			std::move(actors), std::vector<TacticalDoorSnapshot>{}, snapshot) == TacticalSnapshotCreateError::None,
			"the battle of this test is a battle");
		first.sessionEpoch = 31;
		first.worldGeneration = 11;
		first.baselineId = 41;
		first.inventoryRevision = 51;
		first.owner[0] = 1;
		first.actor = Id(1);
		first.usesNewInventory = true;
		for (std::uint16_t slot = 0; slot < 55; ++slot)
			first.slots.push_back({slot, 0, 0, 0, CoopSession::CoopInventorySlotSupport::Empty});
		second = first;
		second.actor = Id(2);
		first.slots[5] = {5, 24, 1, 91, CoopSession::CoopInventorySlotSupport::OrdinarySwappable};
		first.slots[14] = {14, 45, 2, 99, CoopSession::CoopInventorySlotSupport::OrdinarySwappable};
		owners = {&first, &second};
	}
	FullEngineCoopClientControllerView view() const
	{
		FullEngineCoopClientControllerView result{&snapshot, own.data(), own.size(), 0, false};
		result.ownerInventories = owners.data();
		return result;
	}
};

template<typename Intent>
const Intent* Asked(const CoopClientPanelAnswer& answer)
{
	return answer.order == Order::Request && answer.request ? std::get_if<Intent>(&answer.request.payload) : nullptr;
}

void ButtonsBecomeOrders()
{
	const Battle battle;
	const auto view = battle.view();
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	const auto before = battle.snapshot.actors();
	const auto press = [&](Action action, TacticalEntityId merc = Id(1)) {
		return DispatchCoopClientPanelPress(controller, view, {action, merc}, Id(2));
	};
	CHECK(controller.openInventory(view) && !controller.endTurn(view), "the merc panel is up, and under the mouse it holds back the world");

	const auto up = press(Action::StanceUp), down = press(Action::StanceDown);
	const auto* standing = Asked<CoopSession::StanceTacticalIntent>(up);
	const auto* prone = Asked<CoopSession::StanceTacticalIntent>(down);
	CHECK(standing && prone && standing->stance == CoopSession::TacticalIntentStance::Standing &&
		prone->stance == CoopSession::TacticalIntentStance::Prone && up.request.actor == Id(1), "one stance up, one down");
	CHECK(Asked<CoopSession::TraverseTacticalIntent>(press(Action::Climb)), "the climb button climbs, as stock's J");
	CHECK(press(Action::Stealth).order == Order::Request, "stealth");
	CHECK(press(Action::EndTurn, {}).order == Order::EndTurn && press(Action::Map).order == Order::Map &&
		press(Action::Options).order == Order::Options && press(Action::Pause, {}).order == Order::Pause &&
		press(Action::ViewLevel).order == Order::ViewLevel, "what the screen does as for the key");
	CHECK(press(Action::Look).order == Order::Look && press(Action::Talk).order == Order::Talk &&
		press(Action::HandCursor).order == Order::Hand, "the three cursors");
	CHECK(press(Action::DropPack).order == Order::NotYet && press(Action::Zipper).order == Order::NotYet &&
		press(Action::Mute).order == Order::NotYet, "what co-op has no order for is said, not swallowed");
	CHECK(press(Action::None).order == Order::None, "no button, nothing");
	CHECK(press(Action::Climb, Id(2)).order == Order::None && press(Action::Climb, {1, 2}).order == Order::None,
		"a button of a merc who is not selected any more, or of somebody new in his place, does nothing");
	CHECK(controller.inventoryShown() && !controller.inventoryAside() && controller.selectedActor() == Id(1),
		"the panel stays as it was after each of them");

	CHECK(press(Action::NextMerc).order == Order::Selected && controller.selectedActor() == Id(2) &&
		controller.inventoryShown() && controller.inventoryDisplayActor() == Id(2), "the arrow goes to the next merc, his panel up");
	CHECK(press(Action::PreviousMerc, Id(2)).order == Order::Selected && controller.selectedActor() == Id(1) &&
		controller.inventoryShown(), "and back");
	CHECK(press(Action::Squads, {}).order == Order::Selected && controller.selectedActor() == Id(2), "the squad button");
	CHECK(DispatchCoopClientPanelPress(controller, view, {Action::Squads, {}}, {}).order == Order::None, "with one squad it goes nowhere");
	CHECK(battle.snapshot.actors() == before, "no button changed anything here");

	Battle lying(TacticalStance::Prone);
	FullEngineCoopClientController other;
	other.synchronize(lying.view());
	CHECK(DispatchCoopClientPanelPress(other, lying.view(), {Action::StanceDown, Id(1)}, {}).order == Order::None &&
		DispatchCoopClientPanelPress(other, lying.view(), {Action::StanceUp, Id(1)}, {}).order == Order::Request,
		"nobody goes lower than prone");
}

void ItemOnTheCursor()
{
	const Battle battle;
	const auto view = battle.view();
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.openInventory(view) && controller.selectInventorySource(view, 14), "an item hangs on the cursor");
	for (const Action action : {Action::EndTurn, Action::Map, Action::Climb, Action::Stealth, Action::Look, Action::Squads})
		CHECK(DispatchCoopClientPanelPress(controller, view, {action, Id(1)}, Id(2)).order == Order::None,
			"with an item on the cursor stock's other buttons are dead");
	CHECK(DispatchCoopClientPanelPress(controller, view, {Action::NextMerc, Id(1)}, {}).order == Order::None &&
		controller.selectedActor() == Id(1) && controller.inventorySourceSlot() == 14 &&
		controller.inventoryDisplayActor() == Id(2), "the arrow shows who may take it; the merc who holds it stays selected");
}

void HandsAreSwapped()
{
	const Battle battle;
	const auto view = battle.view();
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	const auto request = SwapCoopClientHands(controller, view);
	const auto* swap = std::get_if<CoopSession::SwapInventorySlotsTacticalIntent>(&request.payload);
	CHECK(request && request.actor == Id(1) && swap && swap->sourceSlot == 5 && swap->destinationSlot == 6 &&
		!controller.inventoryShown() && controller.inventorySourceSlot() == FullEngineCoopClientInventoryNoSlot,
		"what is in the first hand goes to the second, and no panel stays open");
	CHECK(controller.selectActor(view, Id(2)) && !SwapCoopClientHands(controller, view) && !controller.inventoryShown(),
		"empty hands swap nothing");
}
}

int main()
{
	SquadInThePanel();
	SquadButton();
	BarAtTheTop();
	ButtonsBecomeOrders();
	ItemOnTheCursor();
	HandsAreSwapped();
	if (Failures == 0) std::puts("co-op panel plan tests passed");
	return Failures == 0 ? 0 : 1;
}
