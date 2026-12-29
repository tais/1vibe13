#include "CoopTacticalPreview.h"
#include <cstdio>

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

CoopTacticalPreviewRequest Request()
{
	CoopTacticalPreviewRequest value;
	value.sessionEpoch = 7; value.worldGeneration = 3; value.requestId = 41;
	value.shooter = {1, 2}; value.target = {40, 9}; value.aim = 2;
	return value;
}

void RequestCodec()
{
	const auto request = Request();
	CoopTacticalPreviewRequestBytes bytes{};
	CHECK(EncodeCoopTacticalPreviewRequest(request, bytes) && bytes[0] == 'J' && bytes[2] == 'P' && bytes[3] == 'Q' &&
		bytes[6] == 1 && bytes[7] == 2 && bytes[8] == 7 && bytes[16] == 3 && bytes[24] == 41 && bytes[32] == 1 &&
		bytes[34] == 2 && bytes[38] == 40 && bytes[40] == 9, "fixed little-endian request layout");
	CoopTacticalPreviewRequest decoded;
	CHECK(DecodeCoopTacticalPreviewRequest(bytes.data(), bytes.size(), decoded) &&
		SameCoopTacticalPreviewRequest(decoded, request), "the request roundtrips exactly");
	for (std::size_t size : {std::size_t(0), CoopTacticalPreviewRequestWireSize - 1, CoopTacticalPreviewRequestWireSize + 1})
		CHECK(!DecodeCoopTacticalPreviewRequest(bytes.data(), size, decoded), "only the exact width decodes");
	for (std::size_t at : {std::size_t(3), std::size_t(4), std::size_t(6), std::size_t(44)})
	{
		auto bad = bytes; bad[at] ^= 0x5a;
		CHECK(!DecodeCoopTacticalPreviewRequest(bad.data(), bad.size(), decoded), "magic, version, kind and reserved bytes are checked");
	}
	auto self = request; self.target = self.shooter;
	CHECK(!EncodeCoopTacticalPreviewRequest(self, bytes), "a shooter never aims at itself");
	auto wide = request; wide.aim = MaximumCoopTacticalPreviewAim + 1;
	CHECK(!EncodeCoopTacticalPreviewRequest(wide, bytes), "aim is a small count");
	auto anonymous = request; anonymous.requestId = 0;
	CHECK(!EncodeCoopTacticalPreviewRequest(anonymous, bytes), "every request has an id");
}

// 10.10: a move preview names a tile instead of a target actor; the movement
// mode travels in the aim byte and the tile in the bytes a shot leaves zero.
CoopTacticalPreviewRequest MoveRequest()
{
	CoopTacticalPreviewRequest value;
	value.sessionEpoch = 7; value.worldGeneration = 3; value.requestId = 42;
	value.shooter = {1, 2}; value.kind = CoopTacticalPreviewKind::Move; value.aim = 6;
	value.destination = 0x0102a3;
	return value;
}

void MoveRequestCodec()
{
	const auto request = MoveRequest();
	CoopTacticalPreviewRequestBytes bytes{};
	CHECK(EncodeCoopTacticalPreviewRequest(request, bytes) && bytes[6] == 2 && bytes[7] == 6 && bytes[38] == 0xff &&
		bytes[39] == 0xff && bytes[40] == 0 && bytes[43] == 0 && bytes[44] == 0xa3 && bytes[45] == 0x02 &&
		bytes[46] == 0x01 && bytes[47] == 0,
		"a move request carries its mode and tile, and the empty target");
	CoopTacticalPreviewRequest decoded;
	CHECK(DecodeCoopTacticalPreviewRequest(bytes.data(), bytes.size(), decoded) &&
		SameCoopTacticalPreviewRequest(decoded, request) && decoded.destination == 0x0102a3 && !decoded.target.valid(),
		"the move request roundtrips exactly");
	auto targeted = request; targeted.target = {40, 9};
	CHECK(!EncodeCoopTacticalPreviewRequest(targeted, bytes), "a move names no target actor");
	auto halfEmpty = request; halfEmpty.target = {40, 0};
	CHECK(!EncodeCoopTacticalPreviewRequest(halfEmpty, bytes), "a move's empty target has one encoding");
	auto nowhere = request; nowhere.destination = -1;
	CHECK(!EncodeCoopTacticalPreviewRequest(nowhere, bytes), "a move names a tile");
	auto shot = Request(); shot.destination = 5;
	CHECK(!EncodeCoopTacticalPreviewRequest(shot, bytes), "a shot names no tile");
	EncodeCoopTacticalPreviewRequest(request, bytes);
	auto negative = bytes; negative[47] = 0x80;
	CHECK(!DecodeCoopTacticalPreviewRequest(negative.data(), negative.size(), decoded), "a negative tile never decodes");
	auto unknown = bytes; unknown[6] = 3;
	CHECK(!DecodeCoopTacticalPreviewRequest(unknown.data(), unknown.size(), decoded), "only known kinds decode");
	auto shotWithTile = bytes; shotWithTile[6] = 1; shotWithTile[38] = 40; shotWithTile[40] = 9;
	CHECK(!DecodeCoopTacticalPreviewRequest(shotWithTile.data(), shotWithTile.size(), decoded),
		"a shot's reserved bytes stay zero");
	CoopTacticalPreviewResult result;
	result.request = request;
	result.outcome = CoopTacticalPreviewOutcome::Refused;
	result.computed = true; result.actionPoints = 30; result.availablePoints = 22; result.turnSerial = 5;
	CoopTacticalPreviewResultBytes answer{};
	CoopTacticalPreviewResult answered;
	CHECK(EncodeCoopTacticalPreviewResult(result, answer) && DecodeCoopTacticalPreviewResult(answer.data(), answer.size(), answered) &&
		SameCoopTacticalPreviewRequest(answered.request, request) && answered.actionPoints == 30 &&
		answered.availablePoints == 22 && answered.outcome == CoopTacticalPreviewOutcome::Refused,
		"a move the merc can't pay for now still carries its price");
	auto aimed = result; aimed.aim = 1;
	CHECK(!EncodeCoopTacticalPreviewResult(aimed, answer), "a move has no aim");
}

void ResultCodec()
{
	CoopTacticalPreviewResult result;
	result.request = Request();
	result.outcome = CoopTacticalPreviewOutcome::Ready;
	result.computed = true; result.chance = 63; result.maximumAim = 4;
	result.actionPoints = 8; result.availablePoints = 22; result.turnSerial = 5;
	CoopTacticalPreviewResultBytes bytes{};
	CHECK(EncodeCoopTacticalPreviewResult(result, bytes) && bytes[3] == 'R' && bytes[24] == 41 && bytes[48] == 1 &&
		bytes[49] == 1 && bytes[50] == 63 && bytes[51] == 4 && bytes[52] == 8 && bytes[54] == 22 && bytes[56] == 5,
		"fixed little-endian result layout echoing the request");
	CoopTacticalPreviewResult decoded;
	CHECK(DecodeCoopTacticalPreviewResult(bytes.data(), bytes.size(), decoded) &&
		SameCoopTacticalPreviewRequest(decoded.request, result.request) && decoded.chance == 63 &&
		decoded.actionPoints == 8 && decoded.availablePoints == 22 && decoded.turnSerial == 5,
		"the result roundtrips exactly");
	{
		// A shot that starts at the highest aim the merc can pay: the answer says which one.
		auto starting = result;
		starting.request.aim = CoopTacticalPreviewHighestAim;
		starting.aim = 3;
		CHECK(EncodeCoopTacticalPreviewResult(starting, bytes) && bytes[88] == 3 &&
			DecodeCoopTacticalPreviewResult(bytes.data(), bytes.size(), decoded) && decoded.aim == 3 &&
			decoded.request.aim == CoopTacticalPreviewHighestAim, "the aim of the numbers comes with them");
		auto wild = bytes; wild[88] = MaximumTacticalFirearmAimTime + 1;
		CHECK(!DecodeCoopTacticalPreviewResult(wild.data(), wild.size(), decoded), "no shot has nine levels");
		starting.computed = false; starting.outcome = CoopTacticalPreviewOutcome::Refused;
		starting.chance = 0; starting.maximumAim = 0; starting.actionPoints = 0; starting.availablePoints = 0;
		CHECK(!EncodeCoopTacticalPreviewResult(starting, bytes), "without numbers there is no aim");
	}
	auto refused = result; refused.outcome = CoopTacticalPreviewOutcome::Refused;
	CHECK(EncodeCoopTacticalPreviewResult(refused, bytes), "a refused shot can still carry its numbers");
	auto blind = result; blind.outcome = CoopTacticalPreviewOutcome::Ready; blind.computed = false;
	blind.chance = 0; blind.maximumAim = 0; blind.actionPoints = 0; blind.availablePoints = 0;
	CHECK(!EncodeCoopTacticalPreviewResult(blind, bytes), "a ready shot always has its numbers");
	auto stale = blind; stale.outcome = CoopTacticalPreviewOutcome::Stale;
	CHECK(EncodeCoopTacticalPreviewResult(stale, bytes), "a stale answer has no numbers");
	auto leaking = result; leaking.outcome = CoopTacticalPreviewOutcome::NotYours;
	CHECK(!EncodeCoopTacticalPreviewResult(leaking, bytes), "an answer for another player's merc never carries numbers");
	auto sure = result; sure.chance = 101;
	CHECK(!EncodeCoopTacticalPreviewResult(sure, bytes), "a chance is a percentage");
	EncodeCoopTacticalPreviewResult(result, bytes);
	auto flag = bytes; flag[49] = 2;
	CHECK(!DecodeCoopTacticalPreviewResult(flag.data(), flag.size(), decoded), "the computed flag is a strict boolean");
	auto outcome = bytes; outcome[48] = 6;
	CHECK(!DecodeCoopTacticalPreviewResult(outcome.data(), outcome.size(), decoded), "only known outcomes decode");
}
}

// 11.22: stock's door menu: a door tile and no target or aim; the answer's
// `chance` is a byte of availability bits, not a percentage.
void DoorMenuCodec()
{
	CoopTacticalPreviewRequest request;
	request.sessionEpoch = 7; request.worldGeneration = 3; request.requestId = 43;
	request.shooter = {1, 2}; request.kind = CoopTacticalPreviewKind::DoorMenu;
	request.destination = 0x01a4;
	CoopTacticalPreviewRequestBytes bytes{};
	CoopTacticalPreviewRequest decoded;
	CHECK(EncodeCoopTacticalPreviewRequest(request, bytes) && bytes[6] == 3 && bytes[7] == 0 && bytes[44] == 0xa4 &&
		bytes[45] == 0x01 && DecodeCoopTacticalPreviewRequest(bytes.data(), bytes.size(), decoded) &&
		SameCoopTacticalPreviewRequest(decoded, request), "a door-menu request carries its door tile and roundtrips");
	auto aimed = request; aimed.aim = 1;
	auto targeted = request; targeted.target = {40, 9};
	auto nowhere = request; nowhere.destination = -1;
	CHECK(!EncodeCoopTacticalPreviewRequest(aimed, bytes) && !EncodeCoopTacticalPreviewRequest(targeted, bytes) &&
		!EncodeCoopTacticalPreviewRequest(nowhere, bytes), "a door menu has no aim, no target and needs its door");
	CoopTacticalPreviewResult result;
	result.request = request;
	result.outcome = CoopTacticalPreviewOutcome::Ready;
	result.computed = true;
	result.chance = 0xff;
	result.availablePoints = 40;
	CoopTacticalPreviewResultBytes answer{};
	CoopTacticalPreviewResult back;
	CHECK(ValidCoopTacticalPreviewResult(result) && EncodeCoopTacticalPreviewResult(result, answer) &&
		DecodeCoopTacticalPreviewResult(answer.data(), answer.size(), back) && back.chance == 0xff &&
		back.availablePoints == 40, "every availability bit fits the answer");
	auto priced = result; priced.actionPoints = 4;
	auto aimedAnswer = result; aimedAnswer.maximumAim = 2;
	CHECK(!ValidCoopTacticalPreviewResult(priced) && !ValidCoopTacticalPreviewResult(aimedAnswer),
		"a door-menu answer carries no price or aim");
}

// Slice 10: stock's first-aid cursor: the patient as the target (the medic
// itself for self-aid), no tile and no aim; the answer's `chance` is the
// click's refusal in stock's order, and Ready carries the cursor's number.
void FirstAidCodec()
{
	using Refusal = CoopTacticalFirstAidRefusal;
	CoopTacticalPreviewRequest request;
	request.sessionEpoch = 7; request.worldGeneration = 3; request.requestId = 44;
	request.shooter = {1, 2}; request.target = {40, 9}; request.kind = CoopTacticalPreviewKind::FirstAid;
	CoopTacticalPreviewRequestBytes bytes{};
	CoopTacticalPreviewRequest decoded;
	CHECK(EncodeCoopTacticalPreviewRequest(request, bytes) && bytes[6] == 5 && bytes[7] == 0 && bytes[38] == 40 &&
		bytes[44] == 0 && bytes[47] == 0 && DecodeCoopTacticalPreviewRequest(bytes.data(), bytes.size(), decoded) &&
		SameCoopTacticalPreviewRequest(decoded, request), "a first-aid request names its patient and roundtrips");
	auto self = request; self.target = self.shooter;
	CHECK(EncodeCoopTacticalPreviewRequest(self, bytes) &&
		DecodeCoopTacticalPreviewRequest(bytes.data(), bytes.size(), decoded) && decoded.target == decoded.shooter,
		"self-aid names the medic as its own patient");
	auto aimed = request; aimed.aim = 1;
	auto tiled = request; tiled.destination = 12;
	auto nobody = request; nobody.target = {};
	CHECK(!EncodeCoopTacticalPreviewRequest(aimed, bytes) && !EncodeCoopTacticalPreviewRequest(tiled, bytes) &&
		!EncodeCoopTacticalPreviewRequest(nobody, bytes), "first aid has no aim and no tile, and needs a patient");
	EncodeCoopTacticalPreviewRequest(request, bytes);
	auto tileBytes = bytes; tileBytes[44] = 1;
	auto throwKind = bytes; throwKind[6] = 4;
	CHECK(!DecodeCoopTacticalPreviewRequest(tileBytes.data(), tileBytes.size(), decoded) &&
		!DecodeCoopTacticalPreviewRequest(throwKind.data(), throwKind.size(), decoded),
		"a first-aid request's tile bytes stay zero, and the free kind 4 never decodes");
	CoopTacticalPreviewResult result;
	result.request = request;
	result.outcome = CoopTacticalPreviewOutcome::Ready;
	result.computed = true;
	result.actionPoints = 9;
	result.availablePoints = 22;
	CoopTacticalPreviewResultBytes answer{};
	CoopTacticalPreviewResult back;
	CHECK(EncodeCoopTacticalPreviewResult(result, answer) && answer[50] == 0 && answer[52] == 9 &&
		DecodeCoopTacticalPreviewResult(answer.data(), answer.size(), back) && back.actionPoints == 9 &&
		back.availablePoints == 22 && back.chance == 0, "a first aid stock begins carries the cursor's number");
	for (Refusal refusal : {Refusal::CannotTreat, Refusal::NoMedicalSkill, Refusal::NeedsRest, Refusal::NoNeed,
			Refusal::TooFewPoints})
	{
		auto refused = result; refused.chance = static_cast<std::uint8_t>(refusal);
		CHECK(EncodeCoopTacticalPreviewResult(refused, answer) &&
			DecodeCoopTacticalPreviewResult(answer.data(), answer.size(), back) && back.chance == refused.chance &&
			back.actionPoints == 9, "stock's cursor shows its number even where the click is refused");
	}
	auto pricedNoWay = result; pricedNoWay.chance = static_cast<std::uint8_t>(Refusal::NoWay);
	CHECK(!ValidCoopTacticalPreviewResult(pricedNoWay), "a priced answer has its tile");
	auto noWay = result; noWay.outcome = CoopTacticalPreviewOutcome::Refused; noWay.actionPoints = 0;
	noWay.chance = static_cast<std::uint8_t>(Refusal::NoWay);
	auto robotNoWay = noWay; robotNoWay.chance = static_cast<std::uint8_t>(Refusal::CannotTreat);
	CHECK(EncodeCoopTacticalPreviewResult(noWay, answer) && EncodeCoopTacticalPreviewResult(robotNoWay, answer),
		"no tile is no price, under the refusal that stands first");
	auto pricedNoTile = noWay; pricedNoTile.actionPoints = 3;
	auto unrefused = noWay; unrefused.chance = 0;
	auto poorNoTile = noWay; poorNoTile.chance = static_cast<std::uint8_t>(Refusal::TooFewPoints);
	CHECK(!ValidCoopTacticalPreviewResult(pricedNoTile) && !ValidCoopTacticalPreviewResult(unrefused) &&
		!ValidCoopTacticalPreviewResult(poorNoTile), "without a tile there is no price, and a refusal always stands");
	auto unknown = result; unknown.chance = MaximumCoopTacticalFirstAidRefusal + 1;
	auto aimedAnswer = result; aimedAnswer.maximumAim = 1;
	CHECK(!ValidCoopTacticalPreviewResult(unknown) && !ValidCoopTacticalPreviewResult(aimedAnswer),
		"only stock's refusals, and no aim, in a first-aid answer");
}

// Stock's cursor for the item in hand: a tile and the level in view, no target;
// a price only where there is something to use it on.
void HandItemCodec()
{
	CoopTacticalPreviewRequest request;
	request.sessionEpoch = 7; request.worldGeneration = 3; request.requestId = 44;
	request.shooter = {1, 2}; request.kind = CoopTacticalPreviewKind::HandItem;
	request.destination = 0x0102a3; request.aim = 1;
	CoopTacticalPreviewRequestBytes bytes{};
	CoopTacticalPreviewRequest decoded;
	CHECK(EncodeCoopTacticalPreviewRequest(request, bytes) && bytes[6] == 6 && bytes[7] == 1 && bytes[38] == 0xff &&
		bytes[40] == 0 && bytes[44] == 0xa3 && bytes[45] == 0x02 && bytes[46] == 0x01 && bytes[47] == 0 &&
		DecodeCoopTacticalPreviewRequest(bytes.data(), bytes.size(), decoded) &&
		SameCoopTacticalPreviewRequest(decoded, request), "a hand-item request carries its tile and level and roundtrips");
	auto third = request; third.aim = 2;
	auto targeted = request; targeted.target = {40, 9};
	auto nowhere = request; nowhere.destination = -1;
	CHECK(!EncodeCoopTacticalPreviewRequest(third, bytes) && !EncodeCoopTacticalPreviewRequest(targeted, bytes) &&
		!EncodeCoopTacticalPreviewRequest(nowhere, bytes), "ground or roof, a tile, and nobody as the target");
	CoopTacticalPreviewResult result;
	result.request = request;
	result.outcome = CoopTacticalPreviewOutcome::Ready;
	result.computed = true; result.actionPoints = 14; result.availablePoints = 9;
	CoopTacticalPreviewResultBytes answer{};
	CoopTacticalPreviewResult back;
	CHECK(EncodeCoopTacticalPreviewResult(result, answer) &&
		DecodeCoopTacticalPreviewResult(answer.data(), answer.size(), back) && back.actionPoints == 14 &&
		back.availablePoints == 9, "the walk and the use have one price, affordable or not");
	auto nothing = result; nothing.outcome = CoopTacticalPreviewOutcome::Refused;
	CHECK(!ValidCoopTacticalPreviewResult(nothing), "nothing to use it on has no price");
	nothing.actionPoints = 0;
	CHECK(ValidCoopTacticalPreviewResult(nothing), "nothing to use it on is an answer");
	auto chance = result; chance.chance = 1;
	auto aimed = result; aimed.maximumAim = 1;
	auto negative = result; negative.actionPoints = -1;
	CHECK(!ValidCoopTacticalPreviewResult(chance) && !ValidCoopTacticalPreviewResult(aimed) &&
		!ValidCoopTacticalPreviewResult(negative), "no chance, no aim and no negative price in it");
}

// What stock's cursor adds to a shot: the rounds of full auto, the aimed body
// part and, without a target, a tile with its level; and in the answer the
// rounds the price is for, one step of the cursor up and down, and its bars.
void FireControlCodec()
{
	auto request = Request();
	request.rounds = 12; request.bodyPart = 3;
	CoopTacticalPreviewRequestBytes bytes{};
	CoopTacticalPreviewRequest decoded;
	CHECK(EncodeCoopTacticalPreviewRequest(request, bytes) && bytes.size() == 56 && bytes[48] == 12 && bytes[49] == 3 &&
		bytes[50] == 0 && DecodeCoopTacticalPreviewRequest(bytes.data(), bytes.size(), decoded) &&
		SameCoopTacticalPreviewRequest(decoded, request) && decoded.rounds == 12 && decoded.bodyPart == 3,
		"a shot names its rounds and the aimed body part");
	for (std::size_t at = 51; at < 56; ++at)
	{
		auto bad = bytes; bad[at] = 1;
		CHECK(!DecodeCoopTacticalPreviewRequest(bad.data(), bad.size(), decoded), "the spare bytes stay zero");
	}
	auto other = request; other.rounds = 13;
	CHECK(!SameCoopTacticalPreviewRequest(other, request), "other rounds are another request");
	auto tooMany = request; tooMany.rounds = MaximumTacticalAutofireRounds + 1;
	auto noPart = request; noPart.bodyPart = MaximumTacticalAimedBodyPart + 1;
	auto leveled = request; leveled.level = 1;
	CHECK(!EncodeCoopTacticalPreviewRequest(tooMany, bytes) && !EncodeCoopTacticalPreviewRequest(noPart, bytes) &&
		!EncodeCoopTacticalPreviewRequest(leveled, bytes),
		"a shot has at most a magazine of rounds, stock's body parts and no level of its own beside a target");

	auto tile = Request();
	tile.target = {}; tile.destination = 0x0102a3; tile.level = 1; tile.rounds = 6;
	CHECK(EncodeCoopTacticalPreviewRequest(tile, bytes) && bytes[38] == 0xff && bytes[44] == 0xa3 && bytes[46] == 1 &&
		bytes[48] == 6 && bytes[50] == 1 && DecodeCoopTacticalPreviewRequest(bytes.data(), bytes.size(), decoded) &&
		SameCoopTacticalPreviewRequest(decoded, tile) && decoded.destination == 0x0102a3 && decoded.level == 1,
		"a shot at a tile names it and its level instead of a target");
	auto partOfNobody = tile; partOfNobody.bodyPart = 1;
	auto nowhere = tile; nowhere.destination = -1;
	auto sky = tile; sky.level = 2;
	CHECK(!EncodeCoopTacticalPreviewRequest(partOfNobody, bytes) && !EncodeCoopTacticalPreviewRequest(nowhere, bytes) &&
		!EncodeCoopTacticalPreviewRequest(sky, bytes), "a tile has no body, and is on the map or on a roof");
	auto roundsOfAMove = MoveRequest(); roundsOfAMove.rounds = 1;
	CHECK(!EncodeCoopTacticalPreviewRequest(roundsOfAMove, bytes), "only a shot has rounds");

	CoopTacticalPreviewResult result;
	result.request = request;
	result.outcome = CoopTacticalPreviewOutcome::Ready;
	result.computed = true; result.chance = 63; result.maximumAim = 4;
	result.actionPoints = 24; result.availablePoints = 40;
	result.rounds = 11; result.moreRounds = 14; result.moreIsLast = true; result.fewerRounds = 9;
	result.loadedRounds = 28; result.chanceCount = 2; result.chances = {63, 20};
	CoopTacticalPreviewResultBytes answer{};
	CoopTacticalPreviewResult back;
	CHECK(EncodeCoopTacticalPreviewResult(result, answer) && answer.size() == 89 && answer[64] == 12 && answer[65] == 3 &&
		answer[72] == 11 && answer[73] == 14 && answer[74] == 1 && answer[75] == 9 && answer[76] == 28 && answer[77] == 2 &&
		answer[78] == 63 && answer[79] == 20 && answer[87] == 0 &&
		DecodeCoopTacticalPreviewResult(answer.data(), answer.size(), back) &&
		SameCoopTacticalPreviewRequest(back.request, request) && back.rounds == 11 && back.moreRounds == 14 &&
		back.moreIsLast && back.fewerRounds == 9 && back.loadedRounds == 28 && back.chanceCount == 2 &&
		back.chances == result.chances, "the answer carries the rounds, the steps of the cursor and its bars");
	auto flag = answer; flag[74] = 2;
	auto stray = answer; stray[80] = 1;
	CHECK(!DecodeCoopTacticalPreviewResult(flag.data(), flag.size(), back) &&
		!DecodeCoopTacticalPreviewResult(stray.data(), stray.size(), back),
		"the last step is a strict boolean, and there is no chance behind the counted ones");
	auto less = result; less.moreRounds = 10;
	auto more = result; more.fewerRounds = 12;
	auto none = result; none.fewerRounds = 0;
	auto single = result; single.moreRounds = 0;
	auto bars = result; bars.chanceCount = MaximumCoopTacticalPreviewChances + 1;
	auto sure = result; sure.chances[1] = 101;
	CHECK(!ValidCoopTacticalPreviewResult(less) && !ValidCoopTacticalPreviewResult(more) &&
		!ValidCoopTacticalPreviewResult(none) && !ValidCoopTacticalPreviewResult(single) &&
		!ValidCoopTacticalPreviewResult(bars) && !ValidCoopTacticalPreviewResult(sure),
		"steps go up and down, belong to full auto, and chances are at most ten percentages");
	auto stale = result; stale.outcome = CoopTacticalPreviewOutcome::Stale; stale.computed = false;
	stale.chance = 0; stale.maximumAim = 0; stale.actionPoints = 0; stale.availablePoints = 0;
	CHECK(!ValidCoopTacticalPreviewResult(stale), "an answer without numbers has no rounds either");
}

int main()
{
	RequestCodec();
	FireControlCodec();
	MoveRequestCodec();
	ResultCodec();
	DoorMenuCodec();
	FirstAidCodec();
	HandItemCodec();
	if (failures) return 1;
	std::printf("coop tactical preview tests passed\n");
	return 0;
}
