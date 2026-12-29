#include <Engine/Adapters/JA2/MemoryTacticalSimulation.h>
#include <Engine/Adapters/JA2/SimulationCommandCodec.h>
#include <Engine/Core/CommandStream.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <vector>

namespace
{
void Require(bool condition, const char* message)
{
	if (condition) return;
	std::cerr << "FAIL: " << message << '\n';
	std::exit(1);
}

SystemWorldObjectInteractionCommand AiFixture()
{
	SystemWorldObjectInteractionCommand command{};
	command.soldier = TacticalEntityId{2, 0x11111111u};
	command.object = TacticalWorldObjectId{123, 0x1234};
	command.direction = 2;
	command.operation = TacticalWorldObjectOperation::Open;
	command.source = SimulationCommandSource::System;
	command.origin = TacticalWorldObjectOrigin::AiAction;
	command.continuation = TacticalWorldObjectContinuation::None;
	command.eventPolicy = TacticalEventPolicy::Replicated;
	command.expectedGrid = 120;
	command.expectedLevel = 0;
	command.expectedAnimationState = 6;
	command.expectedStateFingerprint = 0x0102030405060708ull;
	command.expectedObjectFingerprint = 0x1112131415161718ull;
	return command;
}

bool SameCommand(
	const SystemWorldObjectInteractionCommand& left,
	const SystemWorldObjectInteractionCommand& right)
{
	return left.soldier == right.soldier &&
		left.object.grid == right.object.grid &&
		left.object.structureId == right.object.structureId &&
		left.direction == right.direction &&
		left.operation == right.operation && left.source == right.source &&
		left.origin == right.origin &&
		left.continuation == right.continuation &&
		left.eventPolicy == right.eventPolicy &&
		left.unlockBeforeInteraction == right.unlockBeforeInteraction &&
		left.expectedGrid == right.expectedGrid &&
		left.expectedDestinationGrid == right.expectedDestinationGrid &&
		left.expectedLevel == right.expectedLevel &&
		left.expectedAnimationState == right.expectedAnimationState &&
		left.movementMode == right.movementMode &&
		left.expectedPathIndex == right.expectedPathIndex &&
		left.expectedPathSize == right.expectedPathSize &&
		left.expectedPathDirection == right.expectedPathDirection &&
		left.expectedStateFingerprint == right.expectedStateFingerprint &&
		left.expectedObjectFingerprint == right.expectedObjectFingerprint &&
		left.expectedActionPointCost == right.expectedActionPointCost &&
		left.expectedBreathPointCost == right.expectedBreathPointCost;
}

AuthoritativeDoorOpenCloseCommand AuthoritativeDoorFixture()
{
	AuthoritativeDoorOpenCloseCommand command{};
	command.soldier = TacticalEntityId{2, 0x11111111u};
	command.object = TacticalWorldObjectId{123, 0x1234};
	command.operation = TacticalWorldObjectOperation::Close;
	command.direction = 2;
	command.source = SimulationCommandSource::NetworkPeer;
	command.authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
	command.expectedWorldGeneration = 0x0102030405060708ull;
	command.expectedTurnSerial = 0x1112131415161718ull;
	command.expectedActorGrid = 120;
	command.expectedActorLevel = 0;
	command.expectedAnimationState = 6;
	command.expectedActorStateFingerprint = 0x2122232425262728ull;
	command.expectedObjectFingerprint = 0x3132333435363738ull;
	command.expectedActionPointCost = 5;
	command.expectedBreathPointCost = -6;
	return command;
}

bool SameAuthoritativeDoorCommand(
	const AuthoritativeDoorOpenCloseCommand& left,
	const AuthoritativeDoorOpenCloseCommand& right)
{
	return left.soldier == right.soldier &&
		left.object.grid == right.object.grid &&
		left.object.structureId == right.object.structureId &&
		left.operation == right.operation && left.direction == right.direction &&
		left.source == right.source && left.authority == right.authority &&
		left.expectedWorldGeneration == right.expectedWorldGeneration &&
		left.expectedTurnSerial == right.expectedTurnSerial &&
		left.expectedActorGrid == right.expectedActorGrid &&
		left.expectedActorLevel == right.expectedActorLevel &&
		left.expectedAnimationState == right.expectedAnimationState &&
		left.expectedActorStateFingerprint ==
			right.expectedActorStateFingerprint &&
		left.expectedObjectFingerprint == right.expectedObjectFingerprint &&
		left.expectedActionPointCost == right.expectedActionPointCost &&
		left.expectedBreathPointCost == right.expectedBreathPointCost;
}
}

int main()
{
	const SystemWorldObjectInteractionCommand ai = AiFixture();
	SystemWorldObjectInteractionCommand path = ai;
	path.origin = TacticalWorldObjectOrigin::PathTraversal;
	path.continuation =
		TacticalWorldObjectContinuation::ResumePathAndCloseDoor;
	path.expectedDestinationGrid = 130;
	path.movementMode = 7;
	path.expectedPathIndex = 1;
	path.expectedPathSize = 4;
	path.expectedPathDirection = 2;
	SystemWorldObjectInteractionCommand pending = ai;
	pending.origin = TacticalWorldObjectOrigin::PendingAction;
	pending.expectedActionPointCost = 5;
	pending.expectedBreathPointCost = 6;
	SystemWorldObjectInteractionCommand dialogue = ai;
	dialogue.origin = TacticalWorldObjectOrigin::Dialogue;
	dialogue.continuation =
		TacticalWorldObjectContinuation::MarkDialogueActionPending;
	dialogue.expectedDestinationGrid = 120;
	dialogue.unlockBeforeInteraction = true;
	SystemWorldObjectInteractionCommand dialogueApproach = dialogue;
	dialogueApproach.continuation =
		TacticalWorldObjectContinuation::MarkDialogueApproachPending;
	dialogueApproach.expectedDestinationGrid = 119;
	dialogueApproach.movementMode = 7;
	Require(
		IsStructurallyValidSimulationCommand(SimulationCommand{ai}) &&
		IsStructurallyValidSimulationCommand(SimulationCommand{path}) &&
		IsStructurallyValidSimulationCommand(SimulationCommand{pending}) &&
		IsStructurallyValidSimulationCommand(SimulationCommand{dialogue}) &&
		IsStructurallyValidSimulationCommand(
			SimulationCommand{dialogueApproach}),
		"AI, path, pending, and dialogue use explicit closed command shapes");

	SystemWorldObjectInteractionCommand local = ai;
	local.source = SimulationCommandSource::LocalPlayer;
	SystemWorldObjectInteractionCommand hiddenPath = ai;
	hiddenPath.expectedPathIndex = 0;
	SystemWorldObjectInteractionCommand pathWithoutRoute = path;
	pathWithoutRoute.expectedPathSize =
		TacticalWorldObjectNoExpectedPathValue;
	SystemWorldObjectInteractionCommand pendingWithoutCost = pending;
	pendingWithoutCost.expectedActionPointCost =
		TacticalWorldObjectNoExpectedPointCost;
	SystemWorldObjectInteractionCommand aiUnlockSideEffect = ai;
	aiUnlockSideEffect.unlockBeforeInteraction = true;
	SystemWorldObjectInteractionCommand immediateWithMovement = dialogue;
	immediateWithMovement.movementMode = 7;
	SystemWorldObjectInteractionCommand immediateAtDifferentGrid = dialogue;
	immediateAtDifferentGrid.expectedDestinationGrid = 121;
	SystemWorldObjectInteractionCommand approachAlreadyAtGrid =
		dialogueApproach;
	approachAlreadyAtGrid.expectedDestinationGrid =
		approachAlreadyAtGrid.expectedGrid;
	SystemWorldObjectInteractionCommand diagonalPath = path;
	diagonalPath.direction = 1;
	diagonalPath.expectedPathDirection = 1;
	SystemWorldObjectInteractionCommand negativeObjectGrid = ai;
	negativeObjectGrid.object.grid = -1;
	SystemWorldObjectInteractionCommand localOnlyPolicy = ai;
	localOnlyPolicy.eventPolicy = TacticalEventPolicy::LocalOnly;
	Require(
		!IsStructurallyValidSimulationCommand(SimulationCommand{local}) &&
		!IsStructurallyValidSimulationCommand(
			SimulationCommand{hiddenPath}) &&
		!IsStructurallyValidSimulationCommand(
			SimulationCommand{pathWithoutRoute}) &&
		!IsStructurallyValidSimulationCommand(
			SimulationCommand{pendingWithoutCost}) &&
		!IsStructurallyValidSimulationCommand(
			SimulationCommand{aiUnlockSideEffect}) &&
		!IsStructurallyValidSimulationCommand(
			SimulationCommand{immediateWithMovement}) &&
		!IsStructurallyValidSimulationCommand(
			SimulationCommand{immediateAtDifferentGrid}) &&
		!IsStructurallyValidSimulationCommand(
			SimulationCommand{approachAlreadyAtGrid}) &&
		!IsStructurallyValidSimulationCommand(
			SimulationCommand{diagonalPath}) &&
		!IsStructurallyValidSimulationCommand(
			SimulationCommand{negativeObjectGrid}) &&
		!IsStructurallyValidSimulationCommand(
			SimulationCommand{localOnlyPolicy}),
		"each origin rejects state owned by a different continuation");

	SystemWorldObjectInteractionCommand replayPath = path;
	replayPath.source = SimulationCommandSource::Replay;
	Require(IsStructurallyValidSimulationCommand(
			SimulationCommand{replayPath}),
		"captured automatic interaction remains executable Replay work");

	const std::vector<RecordedSimulationCommand> records{
		RecordedSimulationCommand{17, 23, CommandJournalStatus::Applied,
			SimulationCommand{ai}}};
	std::vector<std::uint8_t> encoded;
	Require(EncodeSimulationCommandJournal(records, 5, encoded),
		"automatic interaction journal encoding succeeds");
	const std::vector<std::uint8_t> expectedWire{
		0x53, 0x4d, 0x43, 0x31, 0x01, 0x00,
		0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x01, 0x00, 0x00, 0x00,
		0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x17, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x01, 0x1e, 0x02, 0x00, 0x11, 0x11, 0x11, 0x11,
		0x7b, 0x00, 0x00, 0x00, 0x34, 0x12,
		0x02, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00,
		0x78, 0x00, 0x00, 0x00,
		0xff, 0xff, 0xff, 0xff,
		0x00, 0x06, 0x00,
		0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x08,
		0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01,
		0x18, 0x17, 0x16, 0x15, 0x14, 0x13, 0x12, 0x11,
		0x00, 0x80, 0x00, 0x80};
	Require(encoded == expectedWire,
		"tag 30 has one literal pointer-free little-endian layout");

	std::vector<RecordedSimulationCommand> decoded;
	std::uint64_t dropped = 0;
	Require(DecodeSimulationCommandJournal(encoded, decoded, dropped) ==
			SimulationCommandJournalDecodeResult::Success &&
		decoded.size() == 1 && dropped == 5 &&
		SameCommand(
			std::get<SystemWorldObjectInteractionCommand>(
				decoded[0].command), ai),
		"tag 30 round-trips every selected result and precondition");

	std::vector<SystemWorldObjectInteractionCommand> legalCommands;
	const auto addBothSources = [&legalCommands](
		SystemWorldObjectInteractionCommand command) {
		legalCommands.push_back(command);
		command.source = SimulationCommandSource::Replay;
		legalCommands.push_back(command);
	};
	for (const TacticalWorldObjectOperation operation : {
			TacticalWorldObjectOperation::Open,
			TacticalWorldObjectOperation::Close,
			TacticalWorldObjectOperation::Unlock,
			TacticalWorldObjectOperation::Lock})
	{
		SystemWorldObjectInteractionCommand command = ai;
		command.operation = operation;
		addBothSources(command);
	}
	for (const TacticalWorldObjectOperation operation : {
			TacticalWorldObjectOperation::Open,
			TacticalWorldObjectOperation::Close})
	{
		for (const TacticalWorldObjectContinuation continuation : {
				TacticalWorldObjectContinuation::None,
				TacticalWorldObjectContinuation::ResumePathAndCloseDoor})
		{
			SystemWorldObjectInteractionCommand command = path;
			command.operation = operation;
			command.continuation = continuation;
			addBothSources(command);
		}
		SystemWorldObjectInteractionCommand pendingCommand = pending;
		pendingCommand.operation = operation;
		addBothSources(pendingCommand);
	}
	for (const bool unlock : {false, true})
	{
		SystemWorldObjectInteractionCommand immediate = dialogue;
		immediate.unlockBeforeInteraction = unlock;
		addBothSources(immediate);
		SystemWorldObjectInteractionCommand approach = dialogueApproach;
		approach.unlockBeforeInteraction = unlock;
		addBothSources(approach);
	}
	std::vector<RecordedSimulationCommand> allShapes;
	for (std::size_t index = 0; index < legalCommands.size(); ++index)
	{
		Require(IsStructurallyValidSimulationCommand(
				SimulationCommand{legalCommands[index]}),
			"every enumerated automatic interaction shape is legal");
		allShapes.push_back(RecordedSimulationCommand{
			18 + index, 24 + index, CommandJournalStatus::Applied,
			SimulationCommand{legalCommands[index]}});
	}
	std::vector<std::uint8_t> allShapesWire;
	std::vector<RecordedSimulationCommand> allShapesDecoded;
	std::uint64_t allShapesDropped = 0;
	Require(legalCommands.size() == 28 &&
		EncodeSimulationCommandJournal(
			allShapes, 7, allShapesWire) &&
		DecodeSimulationCommandJournal(
			allShapesWire, allShapesDecoded, allShapesDropped) ==
			SimulationCommandJournalDecodeResult::Success &&
		allShapesDecoded.size() == allShapes.size() &&
		allShapesDropped == 7,
		"all 28 legal origin/provenance shapes encode and decode");
	for (std::size_t index = 0; index < legalCommands.size(); ++index)
		Require(allShapesDecoded[index].tick == 18 + index &&
			allShapesDecoded[index].sequence == 24 + index &&
			allShapesDecoded[index].status == CommandJournalStatus::Applied &&
			std::holds_alternative<SystemWorldObjectInteractionCommand>(
				allShapesDecoded[index].command) &&
			SameCommand(
				std::get<SystemWorldObjectInteractionCommand>(
					allShapesDecoded[index].command),
				legalCommands[index]),
			"every legal origin/provenance shape round-trips exactly");

	constexpr std::size_t OperationOffset = 49;
	constexpr std::size_t OriginOffset = 51;
	constexpr std::size_t ContinuationOffset = 52;
	constexpr std::size_t EventPolicyOffset = 53;
	constexpr std::size_t UnlockOffset = 54;
	constexpr std::size_t SourceOffset = 50;
	constexpr std::size_t ExpectedLevelOffset = 63;
	constexpr std::size_t PathDirectionOffset = 72;
	Require(encoded.size() == 93 && encoded[35] == 30,
		"tag 30 owns a bounded 58-byte command payload");
	std::vector<RecordedSimulationCommand> sentinel = decoded;
	std::uint64_t sentinelDropped = 99;
	std::array<std::vector<std::uint8_t>, 9> malformed{
		encoded, encoded, encoded, encoded, encoded,
		encoded, encoded, encoded, encoded};
	malformed[0][OperationOffset] = 0xffu;
	malformed[1][OriginOffset] = 0xffu;
	malformed[2][ContinuationOffset] = 0xffu;
	malformed[3][EventPolicyOffset] = 0xffu;
	malformed[4][UnlockOffset] = 2u;
	malformed[5][SourceOffset] =
		static_cast<std::uint8_t>(SimulationCommandSource::LocalPlayer);
	malformed[6][ExpectedLevelOffset] = 2u;
	malformed[7][PathDirectionOffset] = 7u;
	malformed[8].pop_back();
	for (const auto& wire : malformed)
		Require(DecodeSimulationCommandJournal(
				wire, sentinel, sentinelDropped) ==
					SimulationCommandJournalDecodeResult::Invalid,
			"malformed tag-30 policy bytes fail transactionally");
	Require(sentinel.size() == decoded.size() && sentinelDropped == 99 &&
		sentinel[0].tick == decoded[0].tick &&
		sentinel[0].sequence == decoded[0].sequence &&
		sentinel[0].status == decoded[0].status &&
		std::holds_alternative<SystemWorldObjectInteractionCommand>(
			sentinel[0].command) &&
		SameCommand(
			std::get<SystemWorldObjectInteractionCommand>(
				sentinel[0].command),
			std::get<SystemWorldObjectInteractionCommand>(
				decoded[0].command)),
		"failed decoding preserves caller output");

	const AuthoritativeDoorOpenCloseCommand authoritativeDoor =
		AuthoritativeDoorFixture();
	Require(IsStructurallyValidSimulationCommand(
			SimulationCommand{authoritativeDoor}),
		"authoritative door command requires exact public and private state");
	std::vector<std::uint8_t> authoritativeDoorWire;
	Require(EncodeSimulationCommandJournal(
		{{17, 23, CommandJournalStatus::Applied,
			SimulationCommand{authoritativeDoor}}},
		5, authoritativeDoorWire),
		"authoritative door command journal encoding succeeds");
	const std::vector<std::uint8_t> expectedAuthoritativeDoorWire{
		0x53, 0x4d, 0x43, 0x31, 0x01, 0x00,
		0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x01, 0x00, 0x00, 0x00,
		0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x17, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x01, 0x21,
		0x02, 0x00, 0x11, 0x11, 0x11, 0x11,
		0x7b, 0x00, 0x00, 0x00, 0x34, 0x12,
		0x01, 0x02, 0x01, 0x01,
		0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01,
		0x18, 0x17, 0x16, 0x15, 0x14, 0x13, 0x12, 0x11,
		0x78, 0x00, 0x00, 0x00, 0x00, 0x06, 0x00,
		0x28, 0x27, 0x26, 0x25, 0x24, 0x23, 0x22, 0x21,
		0x38, 0x37, 0x36, 0x35, 0x34, 0x33, 0x32, 0x31,
		0x05, 0x00, 0xfa, 0xff};
	Require(authoritativeDoorWire == expectedAuthoritativeDoorWire &&
		authoritativeDoorWire.size() == 95 &&
		authoritativeDoorWire[35] == 33,
		"tag 33 keeps its literal 60-byte pointer-free layout in the command journal");
	std::vector<RecordedSimulationCommand> decodedAuthoritativeDoor;
	std::uint64_t authoritativeDoorDropped = 0;
	Require(DecodeSimulationCommandJournal(authoritativeDoorWire,
			decodedAuthoritativeDoor, authoritativeDoorDropped) ==
				SimulationCommandJournalDecodeResult::Success &&
		decodedAuthoritativeDoor.size() == 1 &&
		authoritativeDoorDropped == 5 &&
		SameAuthoritativeDoorCommand(
			std::get<AuthoritativeDoorOpenCloseCommand>(
				decodedAuthoritativeDoor[0].command), authoritativeDoor),
		"tag 33 round-trips every optimistic precondition exactly");

	std::array<AuthoritativeDoorOpenCloseCommand, 10> invalidDoors{};
	invalidDoors.fill(authoritativeDoor);
	invalidDoors[0].operation = TacticalWorldObjectOperation::Unlock;
	invalidDoors[1].direction = TacticalDirectionCount;
	invalidDoors[2].source = SimulationCommandSource::System;
	invalidDoors[3].authority = TacticalCommandAuthorityPolicy::Legacy;
	invalidDoors[4].expectedWorldGeneration = 0;
	invalidDoors[5].expectedTurnSerial = 0;
	invalidDoors[6].expectedActorGrid = -1;
	invalidDoors[7].expectedActorLevel = -1;
	invalidDoors[8].expectedActorStateFingerprint =
		TacticalWorldObjectNoExpectedFingerprint;
	invalidDoors[9].expectedActionPointCost =
		TacticalWorldObjectNoExpectedPointCost;
	for (const AuthoritativeDoorOpenCloseCommand& invalidDoor : invalidDoors)
		Require(!IsStructurallyValidSimulationCommand(
				SimulationCommand{invalidDoor}),
			"authoritative door command rejects every missing policy token");

	std::vector<RecordedSimulationCommand> retainedDoor =
		decodedAuthoritativeDoor;
	std::uint64_t retainedDoorDropped = 71;
	std::array<std::vector<std::uint8_t>, 7> malformedDoors{
		authoritativeDoorWire, authoritativeDoorWire,
		authoritativeDoorWire, authoritativeDoorWire,
		authoritativeDoorWire, authoritativeDoorWire,
		authoritativeDoorWire};
	malformedDoors[0][48] = 2;
	malformedDoors[1][49] = TacticalDirectionCount;
	malformedDoors[2][50] =
		static_cast<std::uint8_t>(SimulationCommandSource::System);
	malformedDoors[3][51] =
		static_cast<std::uint8_t>(TacticalCommandAuthorityPolicy::Legacy);
	for (std::size_t offset = 52; offset < 60; ++offset)
		malformedDoors[4][offset] = 0;
	malformedDoors[5][72] = 0xff;
	malformedDoors[6].pop_back();
	for (const auto& wire : malformedDoors)
		Require(DecodeSimulationCommandJournal(wire, retainedDoor,
				retainedDoorDropped) ==
					SimulationCommandJournalDecodeResult::Invalid,
			"malformed tag-33 policy bytes fail transactionally");
	Require(retainedDoorDropped == 71 && retainedDoor.size() == 1 &&
		SameAuthoritativeDoorCommand(
			std::get<AuthoritativeDoorOpenCloseCommand>(
				retainedDoor[0].command), authoritativeDoor),
		"failed tag-33 decoding preserves caller output");

	CommandStream<SimulationCommand, SimulationCommandPlaybackPolicy> playback;
	Require(playback.stageRecordedPlaybackBatch(
			{{17, 23, SimulationCommand{path}}}),
		"automatic path playback stages transactionally");
	const auto staged = playback.queue().drainThrough(17);
	const auto journal = playback.journal().snapshot();
	Require(staged.size() == 1 && journal.size() == 1 &&
		std::get<SystemWorldObjectInteractionCommand>(
			staged[0].command).source == SimulationCommandSource::Replay &&
		std::get<SystemWorldObjectInteractionCommand>(
			journal[0].command).source == SimulationCommandSource::System &&
		ShouldReplicateWorldObjectCompletion(
			SimulationCommandSource::LocalPlayer,
			TacticalEventPolicy::Replicated) &&
		ShouldReplicateWorldObjectCompletion(
			SimulationCommandSource::System,
			TacticalEventPolicy::Replicated) &&
		!ShouldReplicateWorldObjectCompletion(
			SimulationCommandSource::Replay,
			TacticalEventPolicy::Replicated) &&
		!ShouldReplicateWorldObjectCompletion(
			SimulationCommandSource::NetworkPeer,
			TacticalEventPolicy::Replicated),
		"playback preserves the journal and cannot reflect door traffic");

	MemoryTacticalSimulation reference;
	TacticalSimulationSnapshot referenceState;
	referenceState.actors.push_back(TacticalSimulationActorState{
		ai.soldier, 120, 4, 5, 2, 2, true, false});
	Require(reference.reset(referenceState) ==
			TacticalSimulationResetError::None &&
		reference.execute(SimulationCommand{ai}, 1, 1) ==
			CommandDisposition::Discard &&
		reference.snapshot() == referenceState,
		"the portable reference explicitly declines JA2 door policy");
	Require(reference.execute(SimulationCommand{authoritativeDoor}, 2, 2) ==
			CommandDisposition::Discard && reference.snapshot() == referenceState,
		"the portable reference also declines authoritative native door policy");

	AuthoritativeGiveItemCommand give;
	give.soldier = {2, 0x11223344}; give.target = {3, 0x55667788}; give.sourceSlot = 6;
	give.expectedWorldGeneration = 9; give.expectedTurnSerial = 11;
	give.expectedActorGrid = 120; give.expectedTargetGrid = 121; give.expectedActorLevel = 0;
	give.expectedAnimationState = 6; give.expectedDirection = 2;
	give.expectedActorStateFingerprint = 0x0102030405060708ull; give.sourceStateFingerprint = 0x1112131415161718ull;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{give}),
		"a prepared give carries its exact merc, NPC, slot and pose proofs");
	const std::vector<RecordedSimulationCommand> giveRecords{
		{15, 19, CommandJournalStatus::Applied, SimulationCommand{give}}};
	std::vector<std::uint8_t> giveWire, giveReencoded;
	std::vector<RecordedSimulationCommand> decodedGive;
	std::uint64_t giveDropped = 0;
	Require(EncodeSimulationCommandJournal(giveRecords, 0, giveWire) &&
		DecodeSimulationCommandJournal(giveWire, decodedGive, giveDropped) ==
			SimulationCommandJournalDecodeResult::Success && decodedGive.size() == 1 &&
		std::holds_alternative<AuthoritativeGiveItemCommand>(decodedGive[0].command) &&
		EncodeSimulationCommandJournal(decodedGive, giveDropped, giveReencoded) && giveReencoded == giveWire,
		"a give journal round trips every field under its append-only tag");
	std::array<AuthoritativeGiveItemCommand, 7> invalidGives;
	invalidGives.fill(give);
	invalidGives[0].target = give.soldier;
	invalidGives[1].sourceSlot = 7;
	invalidGives[2].expectedTargetGrid = give.expectedActorGrid;
	invalidGives[3].expectedActorLevel = 1;
	invalidGives[4].sourceStateFingerprint = 0;
	invalidGives[5].source = SimulationCommandSource::LocalPlayer;
	invalidGives[6].authority = TacticalCommandAuthorityPolicy::Legacy;
	for (const auto& invalid : invalidGives)
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{invalid}),
			"malformed or locally sourced gives are rejected");

	AuthoritativeDoorActionCommand pick;
	pick.soldier = {2, 0x11223344}; pick.object = {2000, 7}; pick.handleCode = 3; pick.direction = 2;
	pick.expectedWorldGeneration = 9; pick.expectedTurnSerial = 11;
	pick.expectedActorGrid = 2001; pick.expectedActorLevel = 0; pick.expectedAnimationState = 6;
	pick.expectedActorStateFingerprint = 0x0102030405060708ull; pick.expectedObjectFingerprint = 0x1112131415161718ull;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{pick}),
		"a prepared door-menu choice carries its exact merc, door, code and pose proofs");
	const std::vector<RecordedSimulationCommand> pickRecords{
		{16, 20, CommandJournalStatus::Applied, SimulationCommand{pick}}};
	std::vector<std::uint8_t> pickWire, pickReencoded;
	std::vector<RecordedSimulationCommand> decodedPick;
	std::uint64_t pickDropped = 0;
	Require(EncodeSimulationCommandJournal(pickRecords, 0, pickWire) &&
		DecodeSimulationCommandJournal(pickWire, decodedPick, pickDropped) ==
			SimulationCommandJournalDecodeResult::Success && decodedPick.size() == 1 &&
		std::holds_alternative<AuthoritativeDoorActionCommand>(decodedPick[0].command) &&
		EncodeSimulationCommandJournal(decodedPick, pickDropped, pickReencoded) && pickReencoded == pickWire,
		"a door-menu journal round trips every field under its append-only tag");
	std::array<AuthoritativeDoorActionCommand, 6> invalidPicks;
	invalidPicks.fill(pick);
	invalidPicks[0].handleCode = 10; // no such choice
	invalidPicks[1].handleCode = 5;  // locking is not a menu choice
	invalidPicks[2].expectedActorLevel = 1;
	invalidPicks[3].expectedObjectFingerprint = TacticalWorldObjectNoExpectedFingerprint;
	invalidPicks[4].source = SimulationCommandSource::LocalPlayer;
	invalidPicks[5].authority = TacticalCommandAuthorityPolicy::Legacy;
	for (const auto& invalid : invalidPicks)
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{invalid}),
			"only exact stock menu choices from a co-op peer are door actions");

	AuthoritativeWeaponModeCommand mode;
	mode.soldier = {2, 0x11223344}; mode.expectedWorldGeneration = 9; mode.expectedTurnSerial = 11;
	mode.expectedHandItem = 4; mode.expectedWeaponMode = 1;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{mode}),
		"a weapon-mode cycle names its merc, hand item and the mode its owner saw");
	const std::vector<RecordedSimulationCommand> modeRecords{
		{17, 21, CommandJournalStatus::Applied, SimulationCommand{mode}}};
	std::vector<std::uint8_t> modeWire, modeReencoded;
	std::vector<RecordedSimulationCommand> decodedMode;
	std::uint64_t modeDropped = 0;
	Require(EncodeSimulationCommandJournal(modeRecords, 0, modeWire) &&
		DecodeSimulationCommandJournal(modeWire, decodedMode, modeDropped) ==
			SimulationCommandJournalDecodeResult::Success && decodedMode.size() == 1 &&
		std::holds_alternative<AuthoritativeWeaponModeCommand>(decodedMode[0].command) &&
		EncodeSimulationCommandJournal(decodedMode, modeDropped, modeReencoded) && modeReencoded == modeWire,
		"a weapon-mode journal round trips every field under its append-only tag");
	std::array<AuthoritativeWeaponModeCommand, 4> invalidModes;
	invalidModes.fill(mode);
	invalidModes[0].expectedHandItem = 0;
	invalidModes[1].expectedWeaponMode = 10;
	invalidModes[2].source = SimulationCommandSource::LocalPlayer;
	invalidModes[3].authority = TacticalCommandAuthorityPolicy::Legacy;
	for (const auto& invalid : invalidModes)
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{invalid}),
			"a weapon-mode cycle needs a hand item, a stock mode and a co-op peer");

	AuthoritativeScopeModeCommand sight;
	sight.soldier = {2, 0x11223344}; sight.expectedWorldGeneration = 9; sight.expectedTurnSerial = 11;
	sight.expectedHandItem = 4; sight.expectedScopeMode = TacticalMinimumScopeMode;
	const std::vector<RecordedSimulationCommand> sightRecords{
		{17, 21, CommandJournalStatus::Applied, SimulationCommand{sight}}};
	std::vector<std::uint8_t> sightWire, sightReencoded;
	std::vector<RecordedSimulationCommand> decodedSight;
	std::uint64_t sightDropped = 0;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{sight}) &&
		EncodeSimulationCommandJournal(sightRecords, 0, sightWire) &&
		DecodeSimulationCommandJournal(sightWire, decodedSight, sightDropped) ==
			SimulationCommandJournalDecodeResult::Success && decodedSight.size() == 1 &&
		std::holds_alternative<AuthoritativeScopeModeCommand>(decodedSight[0].command) &&
		std::get<AuthoritativeScopeModeCommand>(decodedSight[0].command).expectedScopeMode == TacticalMinimumScopeMode &&
		EncodeSimulationCommandJournal(decodedSight, sightDropped, sightReencoded) && sightReencoded == sightWire,
		"a scope-mode journal round trips the gun and the sight, the one below zero too, under its append-only tag");
	std::array<AuthoritativeScopeModeCommand, 4> invalidSights;
	invalidSights.fill(sight);
	invalidSights[0].expectedHandItem = 0;
	invalidSights[1].expectedScopeMode = TacticalScopeModeCount;
	invalidSights[2].expectedScopeMode = TacticalMinimumScopeMode - 1;
	invalidSights[3].source = SimulationCommandSource::LocalPlayer;
	for (const auto& invalid : invalidSights)
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{invalid}),
			"a scope-mode step needs a gun, a stock scope mode and a co-op peer");

	AuthoritativeThrowCommand toss;
	toss.soldier = {2, 0x11223344}; toss.targetGrid = 5510; toss.targetLevel = 0; toss.expectedHandItem = 39;
	toss.expectedWorldGeneration = 9; toss.expectedTurnSerial = 11;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{toss}),
		"a throw names its merc, hand item and target tile");
	const std::vector<RecordedSimulationCommand> tossRecords{
		{18, 22, CommandJournalStatus::Applied, SimulationCommand{toss}}};
	std::vector<std::uint8_t> tossWire, tossReencoded;
	std::vector<RecordedSimulationCommand> decodedToss;
	std::uint64_t tossDropped = 0;
	Require(EncodeSimulationCommandJournal(tossRecords, 0, tossWire) &&
		DecodeSimulationCommandJournal(tossWire, decodedToss, tossDropped) ==
			SimulationCommandJournalDecodeResult::Success && decodedToss.size() == 1 &&
		std::holds_alternative<AuthoritativeThrowCommand>(decodedToss[0].command) &&
		EncodeSimulationCommandJournal(decodedToss, tossDropped, tossReencoded) && tossReencoded == tossWire,
		"a throw journal round trips every field under its append-only tag");
	AuthoritativeAttachItemCommand fit;
	fit.soldier = {3, 0x55667788}; fit.sourceSlot = 25; fit.targetSlot = 5;
	fit.sourceStateFingerprint = 0x1111; fit.targetStateFingerprint = 0x2222; fit.expectedActionPointCost = 6;
	fit.expectedWorldGeneration = 9; fit.expectedTurnSerial = 11;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{fit}),
		"an attach names its merc, both slots, both object states and the AP");
	const std::vector<RecordedSimulationCommand> fitRecords{
		{19, 23, CommandJournalStatus::Applied, SimulationCommand{fit}}};
	std::vector<std::uint8_t> fitWire, fitReencoded;
	std::vector<RecordedSimulationCommand> decodedFit;
	std::uint64_t fitDropped = 0;
	Require(EncodeSimulationCommandJournal(fitRecords, 0, fitWire) &&
		DecodeSimulationCommandJournal(fitWire, decodedFit, fitDropped) ==
			SimulationCommandJournalDecodeResult::Success && decodedFit.size() == 1 &&
		std::holds_alternative<AuthoritativeAttachItemCommand>(decodedFit[0].command) &&
		EncodeSimulationCommandJournal(decodedFit, fitDropped, fitReencoded) && fitReencoded == fitWire,
		"an attach journal round trips every field under its append-only tag");
	std::array<AuthoritativeAttachItemCommand, 5> invalidFits;
	invalidFits.fill(fit);
	invalidFits[0].targetSlot = invalidFits[0].sourceSlot;
	invalidFits[1].sourceStateFingerprint = 1;
	invalidFits[2].expectedActionPointCost = -1;
	invalidFits[3].targetSlot = UINT8_MAX;
	invalidFits[4].source = SimulationCommandSource::LocalPlayer;
	for (const auto& invalid : invalidFits)
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{invalid}),
			"an attach needs two different native slots, two real object states, an AP cost and a co-op peer");
	AuthoritativeStealthCommand sneak;
	sneak.soldier = {4, 0x01020304}; sneak.expectedStealth = true;
	sneak.expectedWorldGeneration = 9; sneak.expectedTurnSerial = 11;
	const std::vector<RecordedSimulationCommand> sneakRecords{
		{20, 24, CommandJournalStatus::Applied, SimulationCommand{sneak}}};
	std::vector<std::uint8_t> sneakWire, sneakReencoded;
	std::vector<RecordedSimulationCommand> decodedSneak;
	std::uint64_t sneakDropped = 0;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{sneak}) &&
		EncodeSimulationCommandJournal(sneakRecords, 0, sneakWire) &&
		DecodeSimulationCommandJournal(sneakWire, decodedSneak, sneakDropped) ==
			SimulationCommandJournalDecodeResult::Success && decodedSneak.size() == 1 &&
		std::holds_alternative<AuthoritativeStealthCommand>(decodedSneak[0].command) &&
		std::get<AuthoritativeStealthCommand>(decodedSneak[0].command).expectedStealth &&
		EncodeSimulationCommandJournal(decodedSneak, sneakDropped, sneakReencoded) && sneakReencoded == sneakWire,
		"a stealth toggle journal round trips the flag the owner saw under its append-only tag");
	AuthoritativeTraverseCommand climb;
	climb.soldier = {4, 0x01020304}; climb.expectedGrid = 12345; climb.expectedLevel = 1;
	climb.expectedDirection = 6; climb.window = true;
	climb.expectedWorldGeneration = 9; climb.expectedTurnSerial = 11;
	const std::vector<RecordedSimulationCommand> climbRecords{
		{21, 25, CommandJournalStatus::Applied, SimulationCommand{climb}}};
	std::vector<std::uint8_t> climbWire, climbReencoded;
	std::vector<RecordedSimulationCommand> decodedClimb;
	std::uint64_t climbDropped = 0;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{climb}) &&
		EncodeSimulationCommandJournal(climbRecords, 0, climbWire) &&
		DecodeSimulationCommandJournal(climbWire, decodedClimb, climbDropped) ==
			SimulationCommandJournalDecodeResult::Success && decodedClimb.size() == 1 &&
		std::holds_alternative<AuthoritativeTraverseCommand>(decodedClimb[0].command) &&
		std::get<AuthoritativeTraverseCommand>(decodedClimb[0].command).window &&
		std::get<AuthoritativeTraverseCommand>(decodedClimb[0].command).expectedGrid == 12345 &&
		std::get<AuthoritativeTraverseCommand>(decodedClimb[0].command).expectedLevel == 1 &&
		std::get<AuthoritativeTraverseCommand>(decodedClimb[0].command).expectedDirection == 6 &&
		EncodeSimulationCommandJournal(decodedClimb, climbDropped, climbReencoded) && climbReencoded == climbWire,
		"a co-op climb or jump journal round trips its position proofs under its append-only tag");
	std::array<AuthoritativeTraverseCommand, 5> invalidClimbs;
	invalidClimbs.fill(climb);
	invalidClimbs[0].expectedGrid = -1;
	invalidClimbs[1].expectedLevel = 2;
	invalidClimbs[2].expectedDirection = 8;
	invalidClimbs[3].source = SimulationCommandSource::LocalPlayer;
	invalidClimbs[4].expectedTurnSerial = 0;
	for (const auto& invalid : invalidClimbs)
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{invalid}),
			"a climb or jump needs a tile, a level, a facing, a turn and a co-op peer");
	AuthoritativeMeleeAttackCommand stab;
	stab.soldier = {4, 0x01020304}; stab.target = {9, 0x0a0b0c0d};
	stab.expectedActorGrid = 12345; stab.expectedTargetGrid = 12346; stab.expectedTargetLevel = 1;
	stab.expectedHandItem = 0; stab.expectedWorldGeneration = 9; stab.expectedTurnSerial = 11;
	stab.aimed = true; stab.bodyPart = 2;
	const std::vector<RecordedSimulationCommand> stabRecords{
		{22, 26, CommandJournalStatus::Applied, SimulationCommand{stab}}};
	std::vector<std::uint8_t> stabWire, stabReencoded;
	std::vector<RecordedSimulationCommand> decodedStab;
	std::uint64_t stabDropped = 0;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{stab}) &&
		EncodeSimulationCommandJournal(stabRecords, 0, stabWire) &&
		DecodeSimulationCommandJournal(stabWire, decodedStab, stabDropped) ==
			SimulationCommandJournalDecodeResult::Success && decodedStab.size() == 1 &&
		std::holds_alternative<AuthoritativeMeleeAttackCommand>(decodedStab[0].command) &&
		std::get<AuthoritativeMeleeAttackCommand>(decodedStab[0].command).target == stab.target &&
		std::get<AuthoritativeMeleeAttackCommand>(decodedStab[0].command).expectedTargetGrid == 12346 &&
		std::get<AuthoritativeMeleeAttackCommand>(decodedStab[0].command).expectedTargetLevel == 1 &&
		std::get<AuthoritativeMeleeAttackCommand>(decodedStab[0].command).aimed &&
		std::get<AuthoritativeMeleeAttackCommand>(decodedStab[0].command).bodyPart == 2 &&
		EncodeSimulationCommandJournal(decodedStab, stabDropped, stabReencoded) && stabReencoded == stabWire,
		"a co-op stab or punch (an empty hand: item 0) journal round trips its proofs under its append-only tag");
	std::array<AuthoritativeMeleeAttackCommand, 6> invalidStabs;
	invalidStabs.fill(stab);
	invalidStabs[0].target = stab.soldier;
	invalidStabs[1].expectedTargetGrid = stab.expectedActorGrid;
	invalidStabs[2].expectedTargetLevel = 2;
	invalidStabs[3].source = SimulationCommandSource::LocalPlayer;
	invalidStabs[4].expectedWorldGeneration = 0;
	invalidStabs[5].bodyPart = TacticalMaximumAimedBodyPart + 1;
	for (const auto& invalid : invalidStabs)
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{invalid}),
			"a stab or punch needs another actor on another tile, a level, a world and a co-op peer");
	AuthoritativeUseItemCommand drink;
	drink.soldier = {4, 0x01020304}; drink.slot = 5; drink.objectStateFingerprint = 0x1122334455667788ull;
	drink.expectedWorldGeneration = 9; drink.expectedTurnSerial = 11;
	const std::vector<RecordedSimulationCommand> drinkRecords{
		{23, 27, CommandJournalStatus::Applied, SimulationCommand{drink}}};
	std::vector<std::uint8_t> drinkWire, drinkReencoded;
	std::vector<RecordedSimulationCommand> decodedDrink;
	std::uint64_t drinkDropped = 0;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{drink}) &&
		EncodeSimulationCommandJournal(drinkRecords, 0, drinkWire) &&
		DecodeSimulationCommandJournal(drinkWire, decodedDrink, drinkDropped) ==
			SimulationCommandJournalDecodeResult::Success && decodedDrink.size() == 1 &&
		std::holds_alternative<AuthoritativeUseItemCommand>(decodedDrink[0].command) &&
		std::get<AuthoritativeUseItemCommand>(decodedDrink[0].command).slot == 5 &&
		std::get<AuthoritativeUseItemCommand>(decodedDrink[0].command).objectStateFingerprint == drink.objectStateFingerprint &&
		EncodeSimulationCommandJournal(decodedDrink, drinkDropped, drinkReencoded) && drinkReencoded == drinkWire,
		"a co-op use of an item on the merc itself journal round trips its object proof under its append-only tag");
	auto unprovenDrink = drink; unprovenDrink.objectStateFingerprint = 0;
	auto localDrink = drink; localDrink.source = SimulationCommandSource::LocalPlayer;
	Require(!IsStructurallyValidSimulationCommand(SimulationCommand{unprovenDrink}) &&
		!IsStructurallyValidSimulationCommand(SimulationCommand{localDrink}),
		"a use needs an exact object state and a co-op peer");
	AuthoritativeFireAtTileCommand volley;
	volley.soldier = {4, 0x01020304}; volley.targetGrid = 6611; volley.targetLevel = 1; volley.aimTime = 3;
	volley.expectedHandItem = 4; volley.expectedWorldGeneration = 9; volley.expectedTurnSerial = 11;
	volley.rounds = 14; volley.spreadCount = 3; volley.spread = {6600, 6605, 6611};
	const std::vector<RecordedSimulationCommand> volleyRecords{
		{24, 28, CommandJournalStatus::Applied, SimulationCommand{volley}}};
	std::vector<std::uint8_t> volleyWire, volleyReencoded;
	std::vector<RecordedSimulationCommand> decodedVolley;
	std::uint64_t volleyDropped = 0;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{volley}) &&
		EncodeSimulationCommandJournal(volleyRecords, 0, volleyWire) &&
		DecodeSimulationCommandJournal(volleyWire, decodedVolley, volleyDropped) ==
			SimulationCommandJournalDecodeResult::Success && decodedVolley.size() == 1 &&
		std::holds_alternative<AuthoritativeFireAtTileCommand>(decodedVolley[0].command) &&
		std::get<AuthoritativeFireAtTileCommand>(decodedVolley[0].command).targetGrid == 6611 &&
		std::get<AuthoritativeFireAtTileCommand>(decodedVolley[0].command).aimTime == 3 &&
		std::get<AuthoritativeFireAtTileCommand>(decodedVolley[0].command).rounds == 14 &&
		std::get<AuthoritativeFireAtTileCommand>(decodedVolley[0].command).spreadCount == 3 &&
		std::get<AuthoritativeFireAtTileCommand>(decodedVolley[0].command).spread == volley.spread &&
		EncodeSimulationCommandJournal(decodedVolley, volleyDropped, volleyReencoded) && volleyReencoded == volleyWire,
		"a co-op shot at a tile journal round trips its tile, aim and weapon under its append-only tag");
	std::array<AuthoritativeFireAtTileCommand, 8> invalidVolleys;
	invalidVolleys.fill(volley);
	invalidVolleys[0].targetGrid = -1;
	invalidVolleys[1].aimTime = 9;
	invalidVolleys[2].expectedHandItem = 0;
	invalidVolleys[3].source = SimulationCommandSource::LocalPlayer;
	invalidVolleys[4].rounds = TacticalMaximumAutofireRounds + 1;
	invalidVolleys[5].spreadCount = 1;
	invalidVolleys[6].spreadCount = 4;
	invalidVolleys[7].spread[4] = 6612;
	for (const auto& invalid : invalidVolleys)
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{invalid}),
			"a shot at a tile needs a tile, a bounded aim, a hand weapon, a co-op peer and a spread as it counts it");
	AuthoritativeUseHandItemCommand plant;
	plant.soldier = {4, 0x01020304}; plant.expectedWorldGeneration = 9; plant.expectedTurnSerial = 11;
	plant.expectedActorGrid = 6610; plant.targetGrid = 6611; plant.targetLevel = 1; plant.expectedHandItem = 260;
	plant.question = HandItemQuestion::TimerAndDefuse; plant.answer = 16;
	const std::vector<RecordedSimulationCommand> plantRecords{
		{25, 29, CommandJournalStatus::Applied, SimulationCommand{plant}}};
	std::vector<std::uint8_t> plantWire, plantReencoded;
	std::vector<RecordedSimulationCommand> decodedPlant;
	std::uint64_t plantDropped = 0;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{plant}) &&
		EncodeSimulationCommandJournal(plantRecords, 0, plantWire) &&
		DecodeSimulationCommandJournal(plantWire, decodedPlant, plantDropped) ==
			SimulationCommandJournalDecodeResult::Success && decodedPlant.size() == 1 &&
		std::holds_alternative<AuthoritativeUseHandItemCommand>(decodedPlant[0].command) &&
		std::get<AuthoritativeUseHandItemCommand>(decodedPlant[0].command).targetGrid == 6611 &&
		std::get<AuthoritativeUseHandItemCommand>(decodedPlant[0].command).targetLevel == 1 &&
		std::get<AuthoritativeUseHandItemCommand>(decodedPlant[0].command).expectedHandItem == 260 &&
		std::get<AuthoritativeUseHandItemCommand>(decodedPlant[0].command).question == HandItemQuestion::TimerAndDefuse &&
		std::get<AuthoritativeUseHandItemCommand>(decodedPlant[0].command).answer == 16 &&
		EncodeSimulationCommandJournal(decodedPlant, plantDropped, plantReencoded) && plantReencoded == plantWire,
		"a co-op use of the item in hand journal round trips its tile, item and answer under its append-only tag");
	std::array<AuthoritativeUseHandItemCommand, 6> invalidPlants;
	invalidPlants.fill(plant);
	invalidPlants[0].targetGrid = -1;
	invalidPlants[1].targetLevel = 2;
	invalidPlants[2].expectedHandItem = 0;
	invalidPlants[3].answer = 17;
	invalidPlants[4].question = HandItemQuestion::None;
	invalidPlants[5].source = SimulationCommandSource::LocalPlayer;
	for (const auto& invalid : invalidPlants)
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{invalid}),
			"the item in hand needs a tile, a level, an item, a button stock has and a co-op peer");
	AuthoritativeUnloadGunCommand eject;
	eject.soldier = {4, 0x01020304}; eject.slot = 5; eject.objectStateFingerprint = 0x2233445566778899ull;
	eject.expectedWorldGeneration = 9; eject.expectedTurnSerial = 11;
	const std::vector<RecordedSimulationCommand> ejectRecords{
		{25, 29, CommandJournalStatus::Applied, SimulationCommand{eject}}};
	std::vector<std::uint8_t> ejectWire, ejectReencoded;
	std::vector<RecordedSimulationCommand> decodedEject;
	std::uint64_t ejectDropped = 0;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{eject}) &&
		EncodeSimulationCommandJournal(ejectRecords, 0, ejectWire) &&
		DecodeSimulationCommandJournal(ejectWire, decodedEject, ejectDropped) ==
			SimulationCommandJournalDecodeResult::Success && decodedEject.size() == 1 &&
		std::holds_alternative<AuthoritativeUnloadGunCommand>(decodedEject[0].command) &&
		std::get<AuthoritativeUnloadGunCommand>(decodedEject[0].command).objectStateFingerprint == eject.objectStateFingerprint &&
		EncodeSimulationCommandJournal(decodedEject, ejectDropped, ejectReencoded) && ejectReencoded == ejectWire,
		"a co-op unload journal round trips its gun proof under its append-only tag");
	auto unprovenEject = eject; unprovenEject.objectStateFingerprint = 0;
	Require(!IsStructurallyValidSimulationCommand(SimulationCommand{unprovenEject}),
		"an unload needs an exact gun state");
	AuthoritativeDepositMoneyCommand deposit;
	deposit.soldier = {4, 0x01020304}; deposit.slot = 30; deposit.objectStateFingerprint = 0x2233445566778899ull;
	deposit.expectedWorldGeneration = 9; deposit.expectedTurnSerial = 11;
	const std::vector<RecordedSimulationCommand> depositRecords{
		{26, 30, CommandJournalStatus::Applied, SimulationCommand{deposit}}};
	std::vector<std::uint8_t> depositWire, depositReencoded;
	std::vector<RecordedSimulationCommand> decodedDeposit;
	std::uint64_t depositDropped = 0;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{deposit}) &&
		EncodeSimulationCommandJournal(depositRecords, 0, depositWire) &&
		DecodeSimulationCommandJournal(depositWire, decodedDeposit, depositDropped) ==
			SimulationCommandJournalDecodeResult::Success && decodedDeposit.size() == 1 &&
		std::holds_alternative<AuthoritativeDepositMoneyCommand>(decodedDeposit[0].command) &&
		std::get<AuthoritativeDepositMoneyCommand>(decodedDeposit[0].command).slot == 30 &&
		EncodeSimulationCommandJournal(decodedDeposit, depositDropped, depositReencoded) && depositReencoded == depositWire,
		"a co-op deposit journal round trips its money proof under its append-only tag");
	auto unprovenDeposit = deposit; unprovenDeposit.objectStateFingerprint = 0;
	auto localDeposit = deposit; localDeposit.source = SimulationCommandSource::LocalPlayer;
	Require(!IsStructurallyValidSimulationCommand(SimulationCommand{unprovenDeposit}) &&
		!IsStructurallyValidSimulationCommand(SimulationCommand{localDeposit}),
		"a deposit needs exact money and a co-op peer");
	AuthoritativeTakeMoneyCommand taken;
	taken.soldier = {4, 0x01020304}; taken.destinationSlot = 31; taken.amount = 1230;
	taken.expectedWorldGeneration = 9; taken.expectedTurnSerial = 11;
	auto change = taken; change.sourceSlot = 30; change.sourceStateFingerprint = 0x2233445566778899ull;
	const std::vector<RecordedSimulationCommand> takenRecords{
		{26, 30, CommandJournalStatus::Applied, SimulationCommand{taken}},
		{27, 31, CommandJournalStatus::Applied, SimulationCommand{change}}};
	std::vector<std::uint8_t> takenWire, takenReencoded;
	std::vector<RecordedSimulationCommand> decodedTaken;
	std::uint64_t takenDropped = 0;
	Require(EncodeSimulationCommandJournal(takenRecords, 0, takenWire) &&
		DecodeSimulationCommandJournal(takenWire, decodedTaken, takenDropped) ==
			SimulationCommandJournalDecodeResult::Success && decodedTaken.size() == 2 &&
		std::holds_alternative<AuthoritativeTakeMoneyCommand>(decodedTaken[1].command) &&
		std::get<AuthoritativeTakeMoneyCommand>(decodedTaken[0].command).sourceSlot == AuthoritativeMoneyAccount &&
		std::get<AuthoritativeTakeMoneyCommand>(decodedTaken[1].command).sourceStateFingerprint == change.sourceStateFingerprint &&
		std::get<AuthoritativeTakeMoneyCommand>(decodedTaken[1].command).amount == 1230 &&
		EncodeSimulationCommandJournal(decodedTaken, takenDropped, takenReencoded) && takenReencoded == takenWire,
		"money taken from the account or from a slot round trips under its append-only tag");
	AuthoritativeTrapAnswerCommand mine;
	mine.soldier = {4, 0x01020304}; mine.item = {17, 0x02030405}; mine.grid = 6611; mine.mine = true;
	mine.answer = AuthoritativeTrapBlowUp; mine.itemStateFingerprint = 0x2233445566778899ull;
	mine.expectedWorldGeneration = 9; mine.expectedTurnSerial = 11;
	auto trapped = mine; trapped.mine = false; trapped.answer = AuthoritativeTrapTouch;
	const std::vector<RecordedSimulationCommand> trapRecords{
		{26, 30, CommandJournalStatus::Applied, SimulationCommand{mine}},
		{27, 31, CommandJournalStatus::Applied, SimulationCommand{trapped}}};
	std::vector<std::uint8_t> trapWire, trapReencoded;
	std::vector<RecordedSimulationCommand> decodedTrap;
	std::uint64_t trapDropped = 0;
	Require(EncodeSimulationCommandJournal(trapRecords, 0, trapWire) &&
		DecodeSimulationCommandJournal(trapWire, decodedTrap, trapDropped) ==
			SimulationCommandJournalDecodeResult::Success && decodedTrap.size() == 2 &&
		std::holds_alternative<AuthoritativeTrapAnswerCommand>(decodedTrap[0].command) &&
		std::get<AuthoritativeTrapAnswerCommand>(decodedTrap[0].command).mine &&
		std::get<AuthoritativeTrapAnswerCommand>(decodedTrap[0].command).answer == AuthoritativeTrapBlowUp &&
		std::get<AuthoritativeTrapAnswerCommand>(decodedTrap[1].command).item == trapped.item &&
		std::get<AuthoritativeTrapAnswerCommand>(decodedTrap[1].command).itemStateFingerprint == trapped.itemStateFingerprint &&
		EncodeSimulationCommandJournal(decodedTrap, trapDropped, trapReencoded) && trapReencoded == trapWire,
		"an answer to a mine and a reach for a trapped item round trip under their append-only tag");
	auto blownItem = mine; blownItem.mine = false;
	auto touchedMine = trapped; touchedMine.mine = true;
	auto unprovenMine = mine; unprovenMine.itemStateFingerprint = 0;
	auto localMine = mine; localMine.source = SimulationCommandSource::LocalPlayer;
	for (const auto& invalid : {blownItem, touchedMine, unprovenMine, localMine})
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{invalid}),
			"a mine takes stock's four answers, an item a touch or a disarm, both with an exact object and a co-op peer");
	auto unprovenChange = change; unprovenChange.sourceStateFingerprint = 0;
	auto provenAccount = taken; provenAccount.sourceStateFingerprint = 1;
	auto nothingTaken = taken; nothingTaken.amount = 0;
	auto tooMuchTaken = taken; tooMuchTaken.amount = 0x80000000u;
	auto intoItself = change; intoItself.destinationSlot = 30;
	auto intoTheAccount = change; intoTheAccount.destinationSlot = AuthoritativeMoneyAccount;
	auto localTake = taken; localTake.source = SimulationCommandSource::LocalPlayer;
	for (const auto& refused : {unprovenChange, provenAccount, nothingTaken, tooMuchTaken, intoItself, intoTheAccount, localTake})
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{refused}),
			"money moves by an exact amount from an exact place to another, for a co-op peer");
	AuthoritativeVehicleCommand ride;
	ride.soldier = {4, 0x01020304}; ride.vehicle = {18, 0x05060708};
	ride.use = AuthoritativeVehicleUse::Seat; ride.seat = 3;
	ride.expectedWorldGeneration = 9; ride.expectedTurnSerial = 11;
	const std::vector<RecordedSimulationCommand> rideRecords{
		{28, 32, CommandJournalStatus::Applied, SimulationCommand{ride}}};
	std::vector<std::uint8_t> rideWire, rideReencoded;
	std::vector<RecordedSimulationCommand> decodedRide;
	std::uint64_t rideDropped = 0;
	Require(EncodeSimulationCommandJournal(rideRecords, 0, rideWire) &&
		DecodeSimulationCommandJournal(rideWire, decodedRide, rideDropped) ==
			SimulationCommandJournalDecodeResult::Success && decodedRide.size() == 1 &&
		std::holds_alternative<AuthoritativeVehicleCommand>(decodedRide[0].command) &&
		std::get<AuthoritativeVehicleCommand>(decodedRide[0].command).vehicle == ride.vehicle &&
		std::get<AuthoritativeVehicleCommand>(decodedRide[0].command).use == AuthoritativeVehicleUse::Seat &&
		std::get<AuthoritativeVehicleCommand>(decodedRide[0].command).seat == 3 &&
		EncodeSimulationCommandJournal(decodedRide, rideDropped, rideReencoded) && rideReencoded == rideWire,
		"an order about a vehicle round trips under its append-only tag");
	auto rideInItself = ride; rideInItself.vehicle = rideInItself.soldier;
	auto noSuchSeat = ride; noSuchSeat.seat = 10;
	auto leaveForASeat = ride; leaveForASeat.use = AuthoritativeVehicleUse::Leave;
	auto noSuchUse = ride; noSuchUse.use = static_cast<AuthoritativeVehicleUse>(3);
	auto localRide = ride; localRide.source = SimulationCommandSource::LocalPlayer;
	for (const auto& refused : {rideInItself, noSuchSeat, leaveForASeat, noSuchUse, localRide})
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{refused}),
			"somebody else's vehicle, a real seat, and a co-op peer");
	// Stacks, piles, attachments and the robot, under their append-only tags.
	AuthoritativeMoveStackCommand stack;
	stack.soldier = stack.target = {4, 0x01020304}; stack.sourceSlot = 30; stack.destinationSlot = 5; stack.count = 1;
	stack.object = 3; stack.displacedSlot = 31; stack.expectedActionPointCost = 6; stack.sourceStateFingerprint = 77;
	stack.destinationStateFingerprint = 88; stack.expectedWorldGeneration = 9; stack.expectedTurnSerial = 11;
	AuthoritativePickupPileCommand pile;
	pile.soldier = stack.soldier; pile.grid = 1234; pile.level = 1; pile.chosen = 0x8000000000000005ull;
	pile.expectedActionPointCost = 3; pile.pileStateFingerprint = 77; pile.inventoryStateFingerprint = 88;
	pile.expectedWorldGeneration = 9; pile.expectedTurnSerial = 11;
	AuthoritativeDetachItemCommand detach;
	detach.soldier = stack.soldier; detach.slot = 5; detach.object = 1; detach.attachment = 2; detach.destinationSlot = 31;
	detach.item = 207; detach.expectedActionPointCost = 5; detach.objectStateFingerprint = 77;
	detach.expectedWorldGeneration = 9; detach.expectedTurnSerial = 11;
	AuthoritativeReloadRobotCommand robot;
	robot.soldier = stack.soldier; robot.robot = {7, 12}; robot.sourceSlot = 30; robot.object = 1;
	robot.expectedActorGrid = 1234; robot.expectedRobotGrid = 1235; robot.sourceStateFingerprint = 77;
	robot.gunStateFingerprint = 88; robot.expectedWorldGeneration = 9; robot.expectedTurnSerial = 11;
	AuthoritativeItemBoxCommand box;
	box.soldier = stack.soldier; box.order = {ItemBoxAct::Attach, 5, 1, NoItemBoxPlace, 3, 30, 2, 1, 207, 0x0405};
	box.expectedActionPointCost = 5; box.carriedStateFingerprint = 77;
	box.expectedWorldGeneration = 9; box.expectedTurnSerial = 11;
	const std::vector<RecordedSimulationCommand> itemRecords{
		{28, 32, CommandJournalStatus::Applied, SimulationCommand{stack}},
		{29, 33, CommandJournalStatus::Applied, SimulationCommand{pile}},
		{30, 34, CommandJournalStatus::Applied, SimulationCommand{detach}},
		{31, 35, CommandJournalStatus::Applied, SimulationCommand{robot}},
		{32, 36, CommandJournalStatus::Applied, SimulationCommand{box}}};
	std::vector<std::uint8_t> itemWire, itemReencoded;
	std::vector<RecordedSimulationCommand> decodedItems;
	std::uint64_t itemsDropped = 0;
	Require(EncodeSimulationCommandJournal(itemRecords, 0, itemWire) &&
		DecodeSimulationCommandJournal(itemWire, decodedItems, itemsDropped) ==
			SimulationCommandJournalDecodeResult::Success && decodedItems.size() == 5 &&
		std::holds_alternative<AuthoritativeMoveStackCommand>(decodedItems[0].command) &&
		std::holds_alternative<AuthoritativePickupPileCommand>(decodedItems[1].command) &&
		std::holds_alternative<AuthoritativeDetachItemCommand>(decodedItems[2].command) &&
		std::holds_alternative<AuthoritativeReloadRobotCommand>(decodedItems[3].command) &&
		std::holds_alternative<AuthoritativeItemBoxCommand>(decodedItems[4].command),
		"the five item orders decode as themselves");
	const auto& stackBack = std::get<AuthoritativeMoveStackCommand>(decodedItems[0].command);
	const auto& pileBack = std::get<AuthoritativePickupPileCommand>(decodedItems[1].command);
	const auto& detachBack = std::get<AuthoritativeDetachItemCommand>(decodedItems[2].command);
	const auto& robotBack = std::get<AuthoritativeReloadRobotCommand>(decodedItems[3].command);
	Require(stackBack.count == 1 && stackBack.object == 3 && stackBack.displacedSlot == 31 && stackBack.target == stack.target &&
		stackBack.destinationStateFingerprint == 88 && pileBack.chosen == pile.chosen && pileBack.grid == 1234 &&
		pileBack.level == 1 && detachBack.attachment == 2 && detachBack.item == 207 && detachBack.object == 1 &&
		detachBack.destinationSlot == 31 && robotBack.robot == robot.robot && robotBack.expectedRobotGrid == 1235 &&
		robotBack.object == 1 && std::get<AuthoritativeItemBoxCommand>(decodedItems[4].command).order == box.order &&
		EncodeSimulationCommandJournal(decodedItems, itemsDropped, itemReencoded) &&
		itemReencoded == itemWire, "and keep every value");
	{
		auto noAct = box; noAct.order.act = ItemBoxAct::None;
		auto unproven = box; unproven.carriedStateFingerprint = 0;
		auto unpriced = box; unpriced.expectedActionPointCost = -1;
		auto local = box; local.source = SimulationCommandSource::LocalPlayer;
		for (const auto& refused : {noAct, unproven, unpriced, local})
			Require(!IsStructurallyValidSimulationCommand(SimulationCommand{refused}),
				"a click in the item box has an act, a price and a proof, for a co-op peer");
	}
	{
		auto none = stack; none.count = 0;
		auto severalByNumber = stack; severalByNumber.count = 2;
		auto ontoItself = stack; ontoItself.destinationSlot = 30;
		auto freePlaceAtHome = stack; freePlaceAtHome.destinationSlot = AuthoritativeStackFreePlace;
		auto displacedAtATeammate = stack; displacedAtATeammate.target = {5, 2};
		auto unproven = stack; unproven.sourceStateFingerprint = 1;
		auto local = stack; local.source = SimulationCommandSource::LocalPlayer;
		for (const auto& refused : {none, severalByNumber, ontoItself, freePlaceAtHome, displacedAtATeammate, unproven, local})
			Require(!IsStructurallyValidSimulationCommand(SimulationCommand{refused}),
				"part of a stack goes from an exact place to another, for a co-op peer");
		auto ground = stack; ground.displacedSlot = NoDisplacedSlot; ground.destinationSlot = AuthoritativeStackGround;
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{ground}), "the ground has no state of its own");
		ground.destinationStateFingerprint = 0;
		Require(IsStructurallyValidSimulationCommand(SimulationCommand{ground}), "part of a stack goes to the ground");
		auto nothingChosen = pile; nothingChosen.chosen = 0;
		auto unseenPile = pile; unseenPile.pileStateFingerprint = 0;
		auto nameless = detach; nameless.item = 0;
		auto intoItself = detach; intoItself.destinationSlot = 5;
		auto ownRobot = robot; ownRobot.robot = robot.soldier;
		auto emptyGun = robot; emptyGun.gunStateFingerprint = 1;
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{nothingChosen}) &&
			!IsStructurallyValidSimulationCommand(SimulationCommand{unseenPile}) &&
			!IsStructurallyValidSimulationCommand(SimulationCommand{nameless}) &&
			!IsStructurallyValidSimulationCommand(SimulationCommand{intoItself}) &&
			!IsStructurallyValidSimulationCommand(SimulationCommand{ownRobot}) &&
			!IsStructurallyValidSimulationCommand(SimulationCommand{emptyGun}),
			"an empty choice, a nameless attachment and a robot without a gun are no orders");
	}
	auto localSneak = sneak; localSneak.source = SimulationCommandSource::LocalPlayer;
	Require(!IsStructurallyValidSimulationCommand(SimulationCommand{localSneak}),
		"a co-op stealth toggle comes from a co-op peer");
	std::array<AuthoritativeThrowCommand, 4> invalidTosses;
	invalidTosses.fill(toss);
	invalidTosses[0].targetGrid = -1;
	invalidTosses[1].targetLevel = 2;
	invalidTosses[2].expectedHandItem = 0;
	invalidTosses[3].source = SimulationCommandSource::LocalPlayer;
	for (const auto& invalid : invalidTosses)
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{invalid}),
			"a throw needs a real tile, a ground or roof level, a hand item and a co-op peer");

	AuthoritativeConverseCommand answer;
	answer.soldier = {2, 0x11223344};
	answer.expectedWorldGeneration = 9;
	answer.npcProfile = 101;
	answer.sourceProfile = 239;
	answer.approach = 4;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{answer}),
		"a conversation answer requires dedicated authority, a world and an NPC");
	const std::vector<RecordedSimulationCommand> answerRecords{
		{14, 18, CommandJournalStatus::Applied, SimulationCommand{answer}}};
	std::vector<std::uint8_t> answerWire;
	std::vector<RecordedSimulationCommand> decodedAnswer;
	std::uint64_t answerDropped = 0;
	std::vector<std::uint8_t> answerReencoded;
	Require(EncodeSimulationCommandJournal(answerRecords, 0, answerWire) &&
		DecodeSimulationCommandJournal(answerWire, decodedAnswer, answerDropped) ==
			SimulationCommandJournalDecodeResult::Success && decodedAnswer.size() == 1 &&
		std::holds_alternative<AuthoritativeConverseCommand>(decodedAnswer[0].command) &&
		EncodeSimulationCommandJournal(decodedAnswer, answerDropped, answerReencoded) &&
		answerReencoded == answerWire,
		"a conversation answer journal round trips under its append-only tag");
	// Stock's profile 0 is Barry, who talks and leaves like anyone else.
	for (const std::uint8_t approach : {std::uint8_t(0), std::uint8_t(4)})
	{
		AuthoritativeConverseCommand barry = answer;
		barry.sourceProfile = 0;
		barry.approach = approach;
		const std::vector<RecordedSimulationCommand> barryRecords{
			{14, 18, CommandJournalStatus::Applied, SimulationCommand{barry}}};
		Require(IsStructurallyValidSimulationCommand(SimulationCommand{barry}) &&
			EncodeSimulationCommandJournal(barryRecords, 0, answerWire) &&
			DecodeSimulationCommandJournal(answerWire, decodedAnswer, answerDropped) ==
				SimulationCommandJournalDecodeResult::Success && decodedAnswer.size() == 1 &&
			std::get<AuthoritativeConverseCommand>(decodedAnswer[0].command).sourceProfile == 0,
			"the merc with profile 0 may answer and leave a conversation");
	}
	Require(AuthoritativeConverseCommand{}.sourceProfile == TacticalNoProfile,
		"an answer names no party until it is given one");
	std::array<AuthoritativeConverseCommand, 7> invalidAnswers;
	invalidAnswers.fill(answer);
	invalidAnswers[5].sourceProfile = TacticalNoProfile;
	invalidAnswers[6].sourceProfile = answer.npcProfile;
	invalidAnswers[0].expectedWorldGeneration = 0;
	invalidAnswers[1].npcProfile = 0;
	invalidAnswers[2].approach = 6;
	invalidAnswers[3].source = SimulationCommandSource::LocalPlayer;
	invalidAnswers[4].authority = TacticalCommandAuthorityPolicy::Legacy;
	for (const auto& invalid : invalidAnswers)
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{invalid}),
			"malformed or locally sourced conversation answers are rejected");

	BeginFirstAidCommand firstAid;
	firstAid.soldier = {2, 0x11223344};
	firstAid.target = {3, 0x55667788};
	firstAid.expectedWorldGeneration = 9;
	firstAid.expectedTurnSerial = 11;
	firstAid.expectedActorGrid = 120;
	firstAid.expectedTargetGrid = 121;
	firstAid.expectedLevel = 0;
	firstAid.direction = 2;
	firstAid.expectedAnimationState = 6;
	firstAid.expectedTargetAnimationState = 7;
	firstAid.expectedHandItem = 201;
	firstAid.expectedKitStateFingerprint = 0x0102030405060708ull;
	firstAid.expectedActionPointCost = 5;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{firstAid}),
		"first aid requires explicit native authority and exact prepared preconditions");
	const std::vector<RecordedSimulationCommand> firstAidRecords{
		{13, 17, CommandJournalStatus::Applied, SimulationCommand{firstAid}}};
	std::vector<std::uint8_t> firstAidWire;
	Require(EncodeSimulationCommandJournal(firstAidRecords, 0, firstAidWire),
		"prepared first aid journal encodes");
	std::vector<RecordedSimulationCommand> decodedFirstAid;
	std::uint64_t firstAidDropped = 0;
	Require(DecodeSimulationCommandJournal(firstAidWire, decodedFirstAid,
		firstAidDropped) == SimulationCommandJournalDecodeResult::Success &&
		decodedFirstAid.size() == 1 &&
		std::holds_alternative<BeginFirstAidCommand>(decodedFirstAid[0].command),
		"prepared first aid journal decodes its append-only tag");
	std::vector<std::uint8_t> firstAidReencoded;
	Require(EncodeSimulationCommandJournal(decodedFirstAid, firstAidDropped,
		firstAidReencoded) && firstAidReencoded == firstAidWire,
		"prepared first aid round trip retains every identity, kit, pose and budget field");
	std::array<BeginFirstAidCommand, 10> invalidFirstAid;
	invalidFirstAid.fill(firstAid);
	invalidFirstAid[0].target = firstAid.soldier;
	invalidFirstAid[1].expectedWorldGeneration = 0;
	invalidFirstAid[2].expectedTurnSerial = 0;
	invalidFirstAid[3].expectedActorGrid = firstAid.expectedTargetGrid;
	invalidFirstAid[4].expectedLevel = 2;
	invalidFirstAid[5].direction = 8;
	invalidFirstAid[6].expectedKitStateFingerprint = 0;
	invalidFirstAid[7].expectedActionPointCost = -1;
	invalidFirstAid[8].source = SimulationCommandSource::LocalPlayer;
	invalidFirstAid[9].authority = TacticalCommandAuthorityPolicy::Legacy;
	for (const auto& invalid : invalidFirstAid)
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{invalid}),
			"malformed or unprepared medical authority is rejected");
	auto selfAid = firstAid;
	selfAid.target = firstAid.soldier;
	selfAid.expectedTargetGrid = firstAid.expectedActorGrid;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{selfAid}),
		"a medic treating itself on its own tile is a valid first aid");
	for (std::size_t length = 0; length < firstAidWire.size(); ++length)
	{
		const std::vector<std::uint8_t> truncated(firstAidWire.begin(),
			firstAidWire.begin() + length);
		Require(DecodeSimulationCommandJournal(truncated, decodedFirstAid,
			firstAidDropped) != SimulationCommandJournalDecodeResult::Success &&
			decodedFirstAid.size() == 1 && firstAidDropped == 0,
			"truncated medical journal rejects transactionally");
	}
	Require(reference.execute(SimulationCommand{firstAid}, 3, 3) ==
		CommandDisposition::Discard && reference.snapshot() == referenceState,
		"portable simulation does not invent native first-aid effects");

	SwapInventorySlotsCommand swap;
	swap.soldier = {2, 0x11223344};
	swap.sourceSlot = 14;
	swap.destinationSlot = 5;
	swap.expectedWorldGeneration = 0x0102030405060708ull;
	swap.expectedTurnSerial = 0x1112131415161718ull;
	swap.expectedActorGrid = 120;
	swap.expectedActorLevel = 0;
	swap.expectedAnimationState = 6;
	swap.expectedDirection = 2;
	swap.expectedActorStateFingerprint = 0x2122232425262728ull;
	swap.sourceStateFingerprint = 0x3132333435363738ull;
	swap.destinationStateFingerprint = 0x4142434445464748ull;
	swap.handStateFingerprint = 0x5152535455565758ull;
	swap.offhandStateFingerprint = 0x6162636465666768ull;
	swap.expectedActionPointCost = 5;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{swap}),
		"retained inventory swap requires every server-prepared proof");
	std::vector<std::uint8_t> swapWire;
	Require(EncodeSimulationCommandJournal({{13, 17, CommandJournalStatus::Applied,
		SimulationCommand{swap}}}, 5, swapWire), "retained inventory swap encodes");
	const std::vector<std::uint8_t> expectedSwapWire{
		0x53, 0x4d, 0x43, 0x31, 0x01, 0x00,
		0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x01, 0x00, 0x00, 0x00,
		0x0d, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x01, 0x24, 0x02, 0x00, 0x44, 0x33, 0x22, 0x11, 0x0e, 0x05,
		0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01,
		0x18, 0x17, 0x16, 0x15, 0x14, 0x13, 0x12, 0x11,
		0x78, 0x00, 0x00, 0x00, 0x00, 0x06, 0x00, 0x02,
		0x28, 0x27, 0x26, 0x25, 0x24, 0x23, 0x22, 0x21,
		0x38, 0x37, 0x36, 0x35, 0x34, 0x33, 0x32, 0x31,
		0x48, 0x47, 0x46, 0x45, 0x44, 0x43, 0x42, 0x41,
		0x58, 0x57, 0x56, 0x55, 0x54, 0x53, 0x52, 0x51,
		0x68, 0x67, 0x66, 0x65, 0x64, 0x63, 0x62, 0x61,
		0x05, 0x00, 0x01, 0x01};
	Require(swapWire == expectedSwapWire && swapWire.size() == 112 && swapWire[35] == 36,
		"append-only tag 36 has a literal 77-byte pointer-free little-endian layout in the command journal");
	std::vector<RecordedSimulationCommand> decodedSwap;
	std::uint64_t swapDropped = 0;
	Require(DecodeSimulationCommandJournal(swapWire, decodedSwap, swapDropped) ==
		SimulationCommandJournalDecodeResult::Success && decodedSwap.size() == 1 && swapDropped == 5,
		"inventory swap journal decodes its new tag");
	const auto& restoredSwap = std::get<SwapInventorySlotsCommand>(decodedSwap[0].command);
	Require(restoredSwap.soldier == swap.soldier && restoredSwap.sourceSlot == swap.sourceSlot &&
		restoredSwap.destinationSlot == swap.destinationSlot &&
		restoredSwap.expectedWorldGeneration == swap.expectedWorldGeneration &&
		restoredSwap.expectedTurnSerial == swap.expectedTurnSerial &&
		restoredSwap.expectedActorGrid == swap.expectedActorGrid && restoredSwap.expectedActorLevel == swap.expectedActorLevel &&
		restoredSwap.expectedAnimationState == swap.expectedAnimationState && restoredSwap.expectedDirection == swap.expectedDirection &&
		restoredSwap.expectedActorStateFingerprint == swap.expectedActorStateFingerprint &&
		restoredSwap.sourceStateFingerprint == swap.sourceStateFingerprint &&
		restoredSwap.destinationStateFingerprint == swap.destinationStateFingerprint &&
		restoredSwap.handStateFingerprint == swap.handStateFingerprint &&
		restoredSwap.offhandStateFingerprint == swap.offhandStateFingerprint &&
		restoredSwap.expectedActionPointCost == swap.expectedActionPointCost &&
		restoredSwap.source == swap.source && restoredSwap.authority == swap.authority,
		"tag 36 restores every exact actor, turn, pose, object and AP proof");
	std::array<SwapInventorySlotsCommand, 18> invalidSwaps;
	invalidSwaps.fill(swap);
	invalidSwaps[0].soldier = {};
	invalidSwaps[1].sourceSlot = 255;
	invalidSwaps[2].destinationSlot = 55;
	invalidSwaps[3].destinationSlot = swap.sourceSlot;
	invalidSwaps[4].expectedWorldGeneration = 0;
	invalidSwaps[5].expectedTurnSerial = 0;
	invalidSwaps[6].expectedActorGrid = -1;
	invalidSwaps[7].expectedActorLevel = 2;
	invalidSwaps[8].expectedAnimationState = UINT16_MAX;
	invalidSwaps[9].expectedDirection = 8;
	invalidSwaps[10].expectedActorStateFingerprint = 0;
	invalidSwaps[11].sourceStateFingerprint = 0;
	invalidSwaps[12].destinationStateFingerprint = 0;
	invalidSwaps[13].handStateFingerprint = 0;
	invalidSwaps[14].offhandStateFingerprint = 0;
	invalidSwaps[15].expectedActionPointCost = -1;
	invalidSwaps[16].source = SimulationCommandSource::System;
	invalidSwaps[17].authority = TacticalCommandAuthorityPolicy::Legacy;
	for (const auto& invalid : invalidSwaps)
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{invalid}),
			"missing inventory authority or unsupported slot/proof rejects structurally");
	for (std::size_t length = 0; length < swapWire.size(); ++length)
	{
		const std::vector<std::uint8_t> truncated(swapWire.begin(), swapWire.begin() + length);
		Require(DecodeSimulationCommandJournal(truncated, decodedSwap, swapDropped) !=
			SimulationCommandJournalDecodeResult::Success && decodedSwap.size() == 1 && swapDropped == 5,
			"truncated tag 36 preserves the caller's previous decoded journal");
	}
	for (std::size_t offset : {std::size_t(42), std::size_t(64), std::size_t(67), std::size_t(110), std::size_t(111)})
	{
		auto malformed = swapWire;
		malformed[offset] = 255;
		Require(DecodeSimulationCommandJournal(malformed, decodedSwap, swapDropped) ==
			SimulationCommandJournalDecodeResult::Invalid && decodedSwap.size() == 1 && swapDropped == 5,
			"malformed native inventory policy bytes reject transactionally");
	}
	CommandStream<SimulationCommand, SimulationCommandPlaybackPolicy> swapPlayback;
	Require(swapPlayback.stageRecordedPlaybackBatch({{13, 17, SimulationCommand{swap}}}),
		"retained inventory command is journal-playback compatible");
	const auto replayedSwap = swapPlayback.queue().drainThrough(13);
	Require(replayedSwap.size() == 1 && std::get<SwapInventorySlotsCommand>(replayedSwap[0].command).source ==
		SimulationCommandSource::Replay && IsStructurallyValidSimulationCommand(replayedSwap[0].command) &&
		std::get<SwapInventorySlotsCommand>(swapPlayback.journal().snapshot()[0].command).source ==
		SimulationCommandSource::NetworkPeer, "inventory playback changes execution provenance, not captured journal authority");
	Require(reference.execute(SimulationCommand{swap}, 4, 4) == CommandDisposition::Discard &&
		reference.snapshot() == referenceState, "portable simulation declines native inventory/equipment policy");

	TransferInventoryItemCommand transfer;
	transfer.soldier = {2, 0x11223344};
	transfer.target = {3, 0x22334455};
	transfer.sourceSlot = 14;
	transfer.destinationSlot = 15;
	transfer.expectedWorldGeneration = 1;
	transfer.expectedTurnSerial = 2;
	transfer.expectedActorGrid = 120;
	transfer.expectedTargetGrid = 121;
	transfer.expectedLevel = 0;
	transfer.expectedAnimationState = transfer.expectedTargetAnimationState = 6;
	transfer.expectedDirection = 2;
	transfer.expectedTargetDirection = 6;
	transfer.expectedActorStateFingerprint = 5;
	transfer.expectedTargetStateFingerprint = 6;
	transfer.sourceStateFingerprint = 7;
	transfer.destinationStateFingerprint = 1;
	transfer.expectedActionPointCost = 2;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{transfer}),
		"retained pocket transfer carries both actors and canonical empty-destination proof");
	std::vector<std::uint8_t> transferWire;
	Require(EncodeSimulationCommandJournal({{13, 17, CommandJournalStatus::Applied,
		SimulationCommand{transfer}}}, 5, transferWire), "retained transfer encodes");
	const std::vector<std::uint8_t> expectedTransferWire{
		0x53, 0x4d, 0x43, 0x31, 0x01, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x0d, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x25,
		0x02, 0x00, 0x44, 0x33, 0x22, 0x11, 0x03, 0x00, 0x55, 0x44, 0x33, 0x22,
		0x0e, 0x0f, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00,
		0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x78, 0x00, 0x00, 0x00, 0x79, 0x00,
		0x00, 0x00, 0x00, 0x06, 0x00, 0x06, 0x00, 0x02, 0x06, 0x05, 0x00, 0x00,
		0x00, 0x00, 0x00, 0x00, 0x00, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x00, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
		0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x00, 0x02, 0x00, 0x01, 0x01};
	Require(transferWire == expectedTransferWire && transferWire.size() == 149 && transferWire[35] == 37,
		"tag37 has literal 114-byte retained transfer layout without changing journal version");
	std::vector<RecordedSimulationCommand> decodedTransfer;
	std::uint64_t transferDropped = 0;
	Require(DecodeSimulationCommandJournal(transferWire, decodedTransfer, transferDropped) ==
		SimulationCommandJournalDecodeResult::Success && decodedTransfer.size() == 1 && transferDropped == 5,
		"retained transfer decodes");
	std::vector<std::uint8_t> encodedTransferAgain;
	Require(EncodeSimulationCommandJournal(decodedTransfer, transferDropped, encodedTransferAgain) &&
		encodedTransferAgain == expectedTransferWire, "all actor/slot/state proofs roundtrip exactly");
	for (std::size_t length = 0; length < transferWire.size(); ++length)
	{
		const std::vector<std::uint8_t> truncated(transferWire.begin(), transferWire.begin() + length);
		Require(DecodeSimulationCommandJournal(truncated, decodedTransfer, transferDropped) !=
			SimulationCommandJournalDecodeResult::Success && decodedTransfer.size() == 1 && transferDropped == 5,
			"every truncated transfer journal rejects transactionally");
	}
	std::array<TransferInventoryItemCommand, 17> invalidTransfers;
	invalidTransfers.fill(transfer);
	invalidTransfers[0].target = {};
	invalidTransfers[1].target = transfer.soldier;
	invalidTransfers[2].sourceSlot = 7;
	invalidTransfers[3].destinationSlot = 55;
	invalidTransfers[4].expectedWorldGeneration = 0;
	invalidTransfers[5].expectedTurnSerial = 0;
	invalidTransfers[6].expectedTargetGrid = -1;
	invalidTransfers[7].expectedLevel = 2;
	invalidTransfers[8].expectedTargetAnimationState = UINT16_MAX;
	invalidTransfers[9].expectedTargetDirection = 8;
	invalidTransfers[10].expectedTargetStateFingerprint = 0;
	invalidTransfers[11].sourceStateFingerprint = 0;
	invalidTransfers[12].destinationStateFingerprint = 2;
	invalidTransfers[13].handStateFingerprint = 1;
	invalidTransfers[14].expectedActionPointCost = 3;
	invalidTransfers[15].source = SimulationCommandSource::System;
	invalidTransfers[16].authority = TacticalCommandAuthorityPolicy::Legacy;
	for (const auto& invalid : invalidTransfers)
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{invalid}),
			"missing transfer authority/proofs or noncanonical pocket hand proofs reject");
	TransferInventoryItemCommand handTransfer = transfer;
	handTransfer.destinationSlot = 5;
	Require(!IsStructurallyValidSimulationCommand(SimulationCommand{handTransfer}),
		"hand-involved transfer cannot use pocket-only zero hand proofs");
	handTransfer.handStateFingerprint = handTransfer.offhandStateFingerprint =
		handTransfer.targetHandStateFingerprint = handTransfer.targetOffhandStateFingerprint = 1;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{handTransfer}),
		"hand-involved transfer requires all four ordinary hand proofs");
	CommandStream<SimulationCommand, SimulationCommandPlaybackPolicy> transferPlayback;
	Require(transferPlayback.stageRecordedPlaybackBatch({{13, 17, SimulationCommand{transfer}}}),
		"retained transfer stages journal playback");
	const auto replayedTransfer = transferPlayback.queue().drainThrough(13);
	Require(replayedTransfer.size() == 1 &&
		std::get<TransferInventoryItemCommand>(replayedTransfer[0].command).source == SimulationCommandSource::Replay &&
		IsStructurallyValidSimulationCommand(replayedTransfer[0].command),
		"transfer replay retains proofs and substitutes execution provenance");
	Require(reference.execute(SimulationCommand{transfer}, 5, 5) == CommandDisposition::Discard &&
		reference.snapshot() == referenceState, "portable reference does not invent a second inventory transfer model");

	AuthoritativeDropInventoryItemCommand drop;
	drop.soldier = {2, 0x11223344};
	drop.sourceSlot = 14;
	drop.expectedWorldGeneration = 1;
	drop.expectedTurnSerial = 2;
	drop.expectedActorGrid = 120;
	drop.expectedActorLevel = 0;
	drop.expectedAnimationState = 6;
	drop.expectedDirection = 2;
	drop.expectedActorStateFingerprint = 5;
	drop.sourceStateFingerprint = 7;
	drop.expectedActionPointCost = 3;
	Require(IsStructurallyValidSimulationCommand(SimulationCommand{drop}),
		"retained pocket drop carries exact actor pose, source object and native AP proofs");
	std::vector<std::uint8_t> dropWire;
	Require(EncodeSimulationCommandJournal({{13, 17, CommandJournalStatus::Applied,
		SimulationCommand{drop}}}, 5, dropWire), "retained drop encodes");
	const std::vector<std::uint8_t> expectedDropWire{
		0x53, 0x4d, 0x43, 0x31, 0x01, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x0d, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x27,
		0x02, 0x00, 0x44, 0x33, 0x22, 0x11, 0x0e,
		0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x78, 0x00, 0x00, 0x00, 0x00, 0x06, 0x00, 0x02,
		0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x03, 0x00, 0x01, 0x01};
	Require(dropWire == expectedDropWire && dropWire.size() == 87 && dropWire[35] == 39,
		"tag39 has exact52-byte drop layout without changing the journal version");
	std::vector<RecordedSimulationCommand> decodedDrop;
	std::uint64_t dropDropped = 0;
	Require(DecodeSimulationCommandJournal(dropWire, decodedDrop, dropDropped) ==
		SimulationCommandJournalDecodeResult::Success && decodedDrop.size() == 1 && dropDropped == 5,
		"retained drop journal decodes");
	std::vector<std::uint8_t> encodedDropAgain;
	Require(EncodeSimulationCommandJournal(decodedDrop, dropDropped, encodedDropAgain) &&
		encodedDropAgain == expectedDropWire, "drop source/pose/object/AP proofs roundtrip exactly");
	for (std::size_t length = 0; length < dropWire.size(); ++length)
	{
		const std::vector<std::uint8_t> truncated(dropWire.begin(), dropWire.begin() + length);
		Require(DecodeSimulationCommandJournal(truncated, decodedDrop, dropDropped) !=
			SimulationCommandJournalDecodeResult::Success && decodedDrop.size() == 1 && dropDropped == 5,
			"every truncated drop journal rejects transactionally");
	}
	std::array<AuthoritativeDropInventoryItemCommand, 17> invalidDrops;
	invalidDrops.fill(drop);
	invalidDrops[0].soldier = {};
	invalidDrops[1].sourceSlot = 255;
	invalidDrops[2].sourceSlot = 55;
	invalidDrops[3].expectedWorldGeneration = 0;
	invalidDrops[4].expectedTurnSerial = 0;
	invalidDrops[5].expectedActorGrid = -1;
	invalidDrops[6].expectedActorLevel = -1;
	invalidDrops[7].expectedActorLevel = 2;
	invalidDrops[8].expectedAnimationState = UINT16_MAX;
	invalidDrops[9].expectedDirection = 8;
	invalidDrops[10].expectedActorStateFingerprint = 0;
	invalidDrops[11].sourceStateFingerprint = 0;
	invalidDrops[12].expectedActionPointCost = -1;
	invalidDrops[13].expectedActionPointCost = 0;
	invalidDrops[14].source = SimulationCommandSource::LocalPlayer;
	invalidDrops[15].source = SimulationCommandSource::System;
	invalidDrops[16].authority = TacticalCommandAuthorityPolicy::Legacy;
	for (const auto& invalid : invalidDrops)
	{
		std::vector<std::uint8_t> output{0xaa};
		Require(!IsStructurallyValidSimulationCommand(SimulationCommand{invalid}) &&
			!EncodeSimulationCommandJournal({{13, 17, CommandJournalStatus::Applied,
				SimulationCommand{invalid}}}, 5, output) && output == std::vector<std::uint8_t>({0xaa}),
			"invalid drop source/pose/authority/proofs reject encoding transactionally");
	}
	for (unsigned mutation = 0; mutation < 10; ++mutation)
	{
		auto malformed = dropWire;
		if (mutation == 0) malformed[42] = 255;
		else if (mutation == 1) malformed[42] = 55;
		else if (mutation == 2) malformed[43] = 0;
		else if (mutation == 3) malformed[51] = 0;
		else if (mutation == 4) malformed[63] = 2;
		else if (mutation == 5) malformed[66] = 8;
		else if (mutation == 6) malformed[67] = 0;
		else if (mutation == 7) malformed[75] = 0;
		else if (mutation == 8) malformed[83] = 0;
		else malformed[86] = 0;
		Require(DecodeSimulationCommandJournal(malformed, decodedDrop, dropDropped) ==
			SimulationCommandJournalDecodeResult::Invalid && decodedDrop.size() == 1 && dropDropped == 5,
			"malformed drop journal proofs reject without altering prior output");
	}
	CommandStream<SimulationCommand, SimulationCommandPlaybackPolicy> dropPlayback;
	Require(dropPlayback.stageRecordedPlaybackBatch({{13, 17, SimulationCommand{drop}}}),
		"retained drop stages journal playback");
	const auto replayedDrop = dropPlayback.queue().drainThrough(13);
	Require(replayedDrop.size() == 1 &&
		std::get<AuthoritativeDropInventoryItemCommand>(replayedDrop[0].command).source ==
			SimulationCommandSource::Replay && IsStructurallyValidSimulationCommand(replayedDrop[0].command) &&
		std::get<AuthoritativeDropInventoryItemCommand>(dropPlayback.journal().snapshot()[0].command).source ==
			SimulationCommandSource::NetworkPeer,
		"drop replay retains authority proofs and changes execution provenance only");
	Require(reference.execute(SimulationCommand{drop}, 6, 6) == CommandDisposition::Discard &&
		reference.snapshot() == referenceState, "portable simulation fails closed for native ground drop");
	return 0;
}
