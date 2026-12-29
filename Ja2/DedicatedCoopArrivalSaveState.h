#ifndef JA2_DEDICATED_COOP_ARRIVAL_SAVE_STATE_H
#define JA2_DEDICATED_COOP_ARRIVAL_SAVE_STATE_H

#include "PreBattlePreparation.h"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

// Optional native-domain extension of a dedicated co-op save: the arrival
// decisions the players still owed when the server stopped (plan item 6.5).
constexpr std::uint32_t DedicatedCoopArrivalSaveSection = 0x56525241u; // "ARRV"
constexpr std::uint32_t DedicatedCoopArrivalSaveVersion = 1;
constexpr std::size_t DedicatedCoopArrivalSaveMaximumDecisions = 256;
constexpr std::size_t DedicatedCoopArrivalSaveHeaderWords = 12;
constexpr std::size_t DedicatedCoopArrivalSaveDecisionWords = 4;
// A save with creatures about to attack has their words at the end.
constexpr std::uint32_t DedicatedCoopArrivalSaveCreaturesVersion = 2;
constexpr std::size_t DedicatedCoopArrivalSaveCreatureWords = 3;

struct DedicatedCoopArrivalSavedDecision
{
	// Native group ids: a runtime identity does not outlive the process.
	std::uint8_t kind = 0, group = 0, dialogGroup = 0, reinforcement = 0;
	std::uint8_t x = 0, y = 0, z = 0, encounterCode = 0, squad = 0;
	bool finalDestination = false, severalSquads = false, justRetreated = false;
	bool highPotentialForAmbush = false, autoAmbush = false, cantRetreat = false;
	std::uint32_t worldSeconds = 0;
};

// Creatures (or a raid) one of the decisions is about. Stock keeps them in memory only: single player
// cannot save before their battle has begun.
struct DedicatedCoopArrivalSavedCreatures
{
	static constexpr std::uint8_t PlayersBattle = 3, OthersBattle = 4, LastType = 3;
	std::uint16_t number = 0; // 0: none
	std::uint8_t sector = 0, type = 0, battleCode = 0;
	std::int16_t insertionCode = 0;
	std::int32_t insertionGridNo = 0;
};

struct DedicatedCoopArrivalSaveState
{
	// The native encounter context as it stood, which every answer checks.
	std::uint8_t encounterCode = 0;
	bool highPotentialForAmbush = false, autoAmbush = false, cantRetreat = false;
	// The first decision's battle was prepared. Its dice, morale and wake-ups
	// are in the campaign already, so a resume takes the result from here.
	bool prepared = false;
	NativePreBattlePreparation preparation{};
	std::vector<DedicatedCoopArrivalSavedDecision> decisions;
	DedicatedCoopArrivalSavedCreatures creatures{};
};

inline bool ValidDedicatedCoopArrivalSaveState(const DedicatedCoopArrivalSaveState& state) noexcept
{
	constexpr std::uint8_t battle = 2, lastKind = 3;
	if (state.decisions.empty() || state.decisions.size() > DedicatedCoopArrivalSaveMaximumDecisions) return false;
	const auto& creatures = state.creatures;
	const auto attacked = [&](const DedicatedCoopArrivalSavedDecision& decision) {
		return creatures.number && !decision.z && creatures.sector == (decision.y - 1) * 16 + decision.x - 1;
	};
	if (creatures.number ? creatures.type > DedicatedCoopArrivalSavedCreatures::LastType || creatures.insertionCode < 0 ||
			(creatures.battleCode != DedicatedCoopArrivalSavedCreatures::PlayersBattle &&
			 creatures.battleCode != DedicatedCoopArrivalSavedCreatures::OthersBattle) :
		creatures.sector || creatures.type || creatures.battleCode || creatures.insertionCode || creatures.insertionGridNo) return false;
	bool wanted = !creatures.number;
	for (const auto& decision : state.decisions) wanted = wanted || attacked(decision);
	if (!wanted) return false; // somebody has to be asked about them
	for (const auto& decision : state.decisions)
		if (decision.kind > lastKind || (!decision.group && (decision.kind != lastKind || !attacked(decision))) || decision.x < 1 || decision.x > 16 || decision.y < 1 ||
			decision.y > 16 || decision.z > 3 ||
			decision.reinforcement > static_cast<std::uint8_t>(NativePreBattleReinforcement::Accepted)) return false;
	const auto& battleState = state.preparation;
	if (!state.prepared)
		return !battleState.encounterCode && !battleState.involvedMercs && !battleState.uninvolvedMercs && !battleState.enemies &&
			!battleState.militia && !battleState.enemiesKnown && battleState.ambushRadiusModifier == 0 &&
			!battleState.actions.autoResolve && !battleState.actions.enterSector && !battleState.actions.retreat &&
			!battleState.actions.tacticalPlacement;
	return state.decisions.front().kind == battle && battleState.encounterCode == state.encounterCode &&
		battleState.involvedMercs && battleState.involvedMercs <= 256 && battleState.uninvolvedMercs <= 256 &&
		battleState.enemies <= 0xffff && (battleState.enemiesKnown || !battleState.enemies) && battleState.militia <= 0xffff &&
		std::isfinite(battleState.ambushRadiusModifier) &&
		(!battleState.actions.tacticalPlacement || battleState.actions.enterSector);
}

inline bool EncodeDedicatedCoopArrivalSaveState(const DedicatedCoopArrivalSaveState& state,
	std::vector<std::uint8_t>& bytes)
{
	if (!ValidDedicatedCoopArrivalSaveState(state)) return false;
	const auto bit = [](bool value, unsigned at) { return value ? 1u << at : 0u; };
	std::uint32_t radius = 0;
	static_assert(sizeof radius == sizeof state.preparation.ambushRadiusModifier, "the radius is stored as its exact bits");
	std::memcpy(&radius, &state.preparation.ambushRadiusModifier, sizeof radius);
	const auto& actions = state.preparation.actions;
	const auto& creatures = state.creatures;
	std::vector<std::uint32_t> words{creatures.number ? DedicatedCoopArrivalSaveCreaturesVersion : DedicatedCoopArrivalSaveVersion,
		static_cast<std::uint32_t>(state.decisions.size()),
		state.encounterCode, bit(state.highPotentialForAmbush, 0) | bit(state.autoAmbush, 1) | bit(state.cantRetreat, 2) |
			bit(state.prepared, 3),
		state.preparation.encounterCode, state.preparation.involvedMercs, state.preparation.uninvolvedMercs,
		state.preparation.enemies, state.preparation.militia, bit(state.preparation.enemiesKnown, 0), radius,
		bit(actions.autoResolve, 0) | bit(actions.enterSector, 1) | bit(actions.retreat, 2) | bit(actions.tacticalPlacement, 3)};
	for (const auto& decision : state.decisions)
	{
		words.push_back(decision.kind | decision.group << 8 | decision.dialogGroup << 16 |
			static_cast<std::uint32_t>(decision.reinforcement) << 24);
		words.push_back(decision.x | decision.y << 8 | decision.z << 16 |
			static_cast<std::uint32_t>(decision.encounterCode) << 24);
		words.push_back(decision.squad | bit(decision.finalDestination, 8) | bit(decision.severalSquads, 9) |
			bit(decision.justRetreated, 10) | bit(decision.highPotentialForAmbush, 11) | bit(decision.autoAmbush, 12) |
			bit(decision.cantRetreat, 13));
		words.push_back(decision.worldSeconds);
	}
	if (creatures.number)
	{
		words.push_back(creatures.number | static_cast<std::uint32_t>(creatures.sector) << 16 |
			static_cast<std::uint32_t>(creatures.type) << 24 | static_cast<std::uint32_t>(creatures.battleCode) << 28);
		words.push_back(static_cast<std::uint16_t>(creatures.insertionCode));
		words.push_back(static_cast<std::uint32_t>(creatures.insertionGridNo));
	}
	bytes.clear();
	bytes.reserve(words.size() * 4);
	for (const auto word : words)
		for (unsigned byte = 0; byte < 4; ++byte) bytes.push_back(static_cast<std::uint8_t>(word >> (byte * 8)));
	return true;
}

inline bool DecodeDedicatedCoopArrivalSaveState(const std::vector<std::uint8_t>& bytes,
	DedicatedCoopArrivalSaveState& output)
{
	if (bytes.size() % 4 || bytes.size() < DedicatedCoopArrivalSaveHeaderWords * 4) return false;
	const auto word = [&](std::size_t at) {
		return static_cast<std::uint32_t>(bytes[at * 4]) | static_cast<std::uint32_t>(bytes[at * 4 + 1]) << 8 |
			static_cast<std::uint32_t>(bytes[at * 4 + 2]) << 16 | static_cast<std::uint32_t>(bytes[at * 4 + 3]) << 24;
	};
	const std::uint32_t count = word(1);
	const bool creatures = word(0) == DedicatedCoopArrivalSaveCreaturesVersion;
	if ((word(0) != DedicatedCoopArrivalSaveVersion && !creatures) || !count || count > DedicatedCoopArrivalSaveMaximumDecisions ||
		bytes.size() != (DedicatedCoopArrivalSaveHeaderWords + count * DedicatedCoopArrivalSaveDecisionWords +
			(creatures ? DedicatedCoopArrivalSaveCreatureWords : 0)) * 4 ||
		word(2) > 0xff || word(3) > 0xf || word(4) > 0xff || word(9) > 1 || word(11) > 0xf) return false;
	DedicatedCoopArrivalSaveState state;
	state.encounterCode = static_cast<std::uint8_t>(word(2));
	state.highPotentialForAmbush = word(3) & 1; state.autoAmbush = word(3) & 2;
	state.cantRetreat = word(3) & 4; state.prepared = word(3) & 8;
	state.preparation.encounterCode = static_cast<std::uint8_t>(word(4));
	state.preparation.involvedMercs = word(5); state.preparation.uninvolvedMercs = word(6);
	state.preparation.enemies = word(7); state.preparation.militia = word(8);
	state.preparation.enemiesKnown = word(9) != 0;
	const std::uint32_t radius = word(10);
	std::memcpy(&state.preparation.ambushRadiusModifier, &radius, sizeof radius);
	state.preparation.actions = {(word(11) & 1) != 0, (word(11) & 2) != 0, (word(11) & 4) != 0, (word(11) & 8) != 0};
	state.decisions.reserve(count);
	for (std::uint32_t i = 0; i < count; ++i)
	{
		const std::size_t at = DedicatedCoopArrivalSaveHeaderWords + i * DedicatedCoopArrivalSaveDecisionWords;
		const std::uint32_t who = word(at), where = word(at + 1), facts = word(at + 2);
		if (facts > 0x3fff) return false;
		DedicatedCoopArrivalSavedDecision decision;
		decision.kind = static_cast<std::uint8_t>(who); decision.group = static_cast<std::uint8_t>(who >> 8);
		decision.dialogGroup = static_cast<std::uint8_t>(who >> 16); decision.reinforcement = static_cast<std::uint8_t>(who >> 24);
		decision.x = static_cast<std::uint8_t>(where); decision.y = static_cast<std::uint8_t>(where >> 8);
		decision.z = static_cast<std::uint8_t>(where >> 16); decision.encounterCode = static_cast<std::uint8_t>(where >> 24);
		decision.squad = static_cast<std::uint8_t>(facts);
		decision.finalDestination = facts & 0x100; decision.severalSquads = facts & 0x200;
		decision.justRetreated = facts & 0x400; decision.highPotentialForAmbush = facts & 0x800;
		decision.autoAmbush = facts & 0x1000; decision.cantRetreat = facts & 0x2000;
		decision.worldSeconds = word(at + 3);
		state.decisions.push_back(decision);
	}
	if (creatures)
	{
		const std::size_t at = DedicatedCoopArrivalSaveHeaderWords + count * DedicatedCoopArrivalSaveDecisionWords;
		const std::uint32_t who = word(at), from = word(at + 1);
		if (!(who & 0xffff) || from > 0x7fff) return false;
		state.creatures = {static_cast<std::uint16_t>(who), static_cast<std::uint8_t>(who >> 16), static_cast<std::uint8_t>(who >> 24 & 0xf),
			static_cast<std::uint8_t>(who >> 28), static_cast<std::int16_t>(from), static_cast<std::int32_t>(word(at + 2))};
	}
	if (!ValidDedicatedCoopArrivalSaveState(state)) return false;
	output = std::move(state);
	return true;
}

#endif
