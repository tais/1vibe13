#include <Engine/Adapters/JA2/TacticalWorldDeltaCodec.h>

#include <algorithm>
#include <limits>
#include <type_traits>
#include <utility>
#include <variant>

#include <Engine/Core/BinaryArchive.h>

namespace
{
constexpr std::uint32_t TacticalWorldDeltaMagic = 0x31445754u; // "TWD1"
constexpr std::size_t MinimumEncodedEventBytes =
	EncodedTacticalLightingChangedEventBytes; // tag + previous/current ambient
constexpr std::uint8_t TacticalHandItemAmmunitionStateFlag = 1u << 0;
constexpr std::uint8_t TacticalHandItemChamberedFlag = 1u << 1;
constexpr std::uint8_t TacticalHandItemKnownFlags =
	TacticalHandItemAmmunitionStateFlag | TacticalHandItemChamberedFlag;
static_assert(MaximumTacticalWorldDeltaEvents <=
	std::numeric_limits<std::uint32_t>::max(),
	"the tactical delta event count must fit its version 1 wire field");

enum class TacticalWorldEventTag : std::uint8_t
{
	WorldReset = 1,
	SectorChanged = 2,
	TurnChanged = 3,
	ActorEntered = 4,
	ActorLeft = 5,
	ActorUpdated = 6,
	DoorEntered = 10,
	DoorLeft = 11,
	DoorChanged = 12,
	LightingChanged = 13
};

std::size_t EffectiveMaximum(std::size_t requested)
{
	return std::min(requested, MaximumTacticalWorldDeltaEvents);
}

bool WriteStance(BinaryWriter& writer, TacticalStance stance)
{
	switch (stance)
	{
		case TacticalStance::Unknown: writer.writeU8(0); return true;
		case TacticalStance::Standing: writer.writeU8(1); return true;
		case TacticalStance::Crouched: writer.writeU8(2); return true;
		case TacticalStance::Prone: writer.writeU8(3); return true;
	}
	return false;
}

void WriteI16(BinaryWriter& writer, std::int16_t value)
{
	writer.writeU16(static_cast<std::uint16_t>(value));
}

bool ReadI16(BinaryReader& reader, std::int16_t& value)
{
	std::uint16_t encoded = 0;
	if (!reader.readU16(encoded)) return false;
	value = encoded <= 0x7fffu
		? static_cast<std::int16_t>(encoded)
		: static_cast<std::int16_t>(-1 -
			static_cast<std::int32_t>(0xffffu - encoded));
	return true;
}

void WriteBool(BinaryWriter& writer, bool value)
{
	writer.writeU8(value ? 1u : 0u);
}

bool ReadBool(BinaryReader& reader, bool& value)
{
	std::uint8_t encoded = 0;
	if (!reader.readU8(encoded) || encoded > 1u) return false;
	value = encoded != 0;
	return true;
}

void WriteHandItem(BinaryWriter& writer,
	const TacticalHandItemSnapshot& hand)
{
	writer.writeU16(hand.item);
	writer.writeU8(hand.quantity);
	WriteI16(writer, hand.condition);
	writer.writeU16(hand.ammunitionItem);
	writer.writeU16(hand.ammunitionCount);
	WriteI16(writer, hand.ammunitionCondition);
	std::uint8_t flags = 0;
	if (hand.ammunitionState)
		flags |= TacticalHandItemAmmunitionStateFlag;
	if (hand.chambered) flags |= TacticalHandItemChamberedFlag;
	writer.writeU8(flags);
}

bool ReadHandItem(BinaryReader& reader, TacticalHandItemSnapshot& hand)
{
	std::uint8_t flags = 0;
	if (!reader.readU16(hand.item) || !reader.readU8(hand.quantity) ||
		!ReadI16(reader, hand.condition) ||
		!reader.readU16(hand.ammunitionItem) ||
		!reader.readU16(hand.ammunitionCount) ||
		!ReadI16(reader, hand.ammunitionCondition) ||
		!reader.readU8(flags) || (flags & ~TacticalHandItemKnownFlags) != 0)
		return false;
	hand.ammunitionState =
		(flags & TacticalHandItemAmmunitionStateFlag) != 0;
	hand.chambered = (flags & TacticalHandItemChamberedFlag) != 0;
	return hand.valid();
}

void WriteLoadout(BinaryWriter& writer,
	const TacticalActorLoadoutSnapshot& loadout)
{
	WriteHandItem(writer, loadout.helmet);
	WriteHandItem(writer, loadout.vest);
	WriteHandItem(writer, loadout.legs);
	WriteHandItem(writer, loadout.primaryHand);
	WriteHandItem(writer, loadout.secondaryHand);
}

bool ReadLoadout(BinaryReader& reader, TacticalActorLoadoutSnapshot& loadout)
{
	return ReadHandItem(reader, loadout.helmet) &&
		ReadHandItem(reader, loadout.vest) &&
		ReadHandItem(reader, loadout.legs) &&
		ReadHandItem(reader, loadout.primaryHand) &&
		ReadHandItem(reader, loadout.secondaryHand);
}

void WriteEntity(BinaryWriter& writer, TacticalEntityId entity)
{
	writer.writeU16(entity.slot);
	writer.writeU32(entity.incarnation);
}

bool ReadEntity(BinaryReader& reader, TacticalEntityId& entity)
{
	return reader.readU16(entity.slot) &&
		reader.readU32(entity.incarnation) && entity.valid();
}

void WriteSector(BinaryWriter& writer, const TacticalSectorSnapshot& sector)
{
	WriteI16(writer, sector.x);
	WriteI16(writer, sector.y);
	writer.writeI8(sector.z);
	WriteBool(writer, sector.loaded);
	writer.writeBytes(
		reinterpret_cast<const std::uint8_t*>(sector.mapAssetKey.bytes.data()),
		sector.mapAssetKey.bytes.size());
}

bool ReadSector(BinaryReader& reader, TacticalSectorSnapshot& sector)
{
	if (!ReadI16(reader, sector.x) || !ReadI16(reader, sector.y) ||
		!reader.readI8(sector.z) || !ReadBool(reader, sector.loaded))
		return false;
	for (char& byte : sector.mapAssetKey.bytes)
	{
		std::uint8_t encoded = 0;
		if (!reader.readU8(encoded)) return false;
		byte = static_cast<char>(encoded);
	}
	return IsValidTacticalSectorSnapshot(sector);
}

void WriteTurn(BinaryWriter& writer, const TacticalTurnSnapshot& turn)
{
	WriteBool(writer, turn.turnBased);
	WriteBool(writer, turn.inCombat);
	writer.writeU8(turn.activeTeam);
	writer.writeU64(turn.serial);
	writer.writeU8(static_cast<std::uint8_t>(turn.interruptPhase));
	writer.writeU64(turn.interruptSerial);
	WriteBool(writer, turn.commandsBlocked);
}

bool ReadTurn(BinaryReader& reader, TacticalTurnSnapshot& turn)
{
	if (!(ReadBool(reader, turn.turnBased) && ReadBool(reader, turn.inCombat) &&
		reader.readU8(turn.activeTeam) && reader.readU64(turn.serial))) return false;
	std::uint8_t phase = 0;
	if (!reader.readU8(phase) ||
		phase > static_cast<std::uint8_t>(TacticalInterruptPhase::Active) ||
		!reader.readU64(turn.interruptSerial)) return false;
	turn.interruptPhase = static_cast<TacticalInterruptPhase>(phase);
	return ReadBool(reader, turn.commandsBlocked);
}

void WriteLighting(BinaryWriter& writer,
	const TacticalWorldLightingSnapshot& lighting)
{
	writer.writeU8(lighting.ambientLightLevel);
}

bool ReadLighting(BinaryReader& reader,
	TacticalWorldLightingSnapshot& lighting)
{
	return reader.readU8(lighting.ambientLightLevel) && lighting.valid();
}

void WritePresentation(BinaryWriter& writer,
	const TacticalActorPresentationSnapshot& presentation)
{
	writer.writeU8(presentation.bodyType);
	writer.writeU8(presentation.flags);
	writer.writeI8(presentation.animationDirection);
	writer.writeI32(presentation.worldXQ8);
	writer.writeI32(presentation.worldYQ8);
	WriteI16(writer, presentation.heightAdjustment);
	writer.writeU16(presentation.animationSurface);
	writer.writeU16(presentation.animationFrame);
	writer.writeU8(presentation.headPaletteIndex);
	writer.writeU8(presentation.pantsPaletteIndex);
	writer.writeU8(presentation.vestPaletteIndex);
	writer.writeU8(presentation.skinPaletteIndex);
	for (const std::uint16_t codeUnit : presentation.displayNameUtf16)
		writer.writeU16(codeUnit);
	writer.writeU8(static_cast<std::uint8_t>(presentation.portrait.family));
	writer.writeU8(presentation.portrait.faceIndex);
	writer.writeU8(static_cast<std::uint8_t>(presentation.portrait.camouflage));
}

bool ReadPresentation(BinaryReader& reader,
	TacticalActorPresentationSnapshot& presentation)
{
	if (!reader.readU8(presentation.bodyType) ||
		!reader.readU8(presentation.flags) ||
		!reader.readI8(presentation.animationDirection) ||
		!reader.readI32(presentation.worldXQ8) ||
		!reader.readI32(presentation.worldYQ8) ||
		!ReadI16(reader, presentation.heightAdjustment) ||
		!reader.readU16(presentation.animationSurface) ||
		!reader.readU16(presentation.animationFrame) ||
		!reader.readU8(presentation.headPaletteIndex) ||
		!reader.readU8(presentation.pantsPaletteIndex) ||
		!reader.readU8(presentation.vestPaletteIndex) ||
		!reader.readU8(presentation.skinPaletteIndex))
		return false;
	for (std::uint16_t& codeUnit : presentation.displayNameUtf16)
		if (!reader.readU16(codeUnit)) return false;
	std::uint8_t family = 0, camouflage = 0;
	if (!reader.readU8(family) || !reader.readU8(presentation.portrait.faceIndex) ||
		!reader.readU8(camouflage)) return false;
	presentation.portrait.family = static_cast<TacticalPortraitFamily>(family);
	presentation.portrait.camouflage = static_cast<TacticalPortraitCamouflage>(camouflage);
	return IsCanonicalTacticalActorPresentation(presentation);
}

bool WriteActor(BinaryWriter& writer, const TacticalActorSnapshot& actor)
{
	if (!actor.id.valid() || !actor.loadout.valid() || !actor.medicalStateValid() ||
		actor.animation >= TacticalAnimationStateCount ||
		!IsCanonicalTacticalActorPresentation(actor.presentation)) return false;
	WriteEntity(writer, actor.id);
	writer.writeU8(actor.team);
	writer.writeU16(actor.profile);
	writer.writeI32(actor.grid);
	writer.writeI8(actor.level);
	writer.writeU8(actor.direction);
	writer.writeU16(actor.animation);
	if (!WriteStance(writer, actor.stance)) return false;
	WriteI16(writer, actor.actionPoints);
	WriteI16(writer, actor.life);
	WriteI16(writer, actor.maximumLife);
	WriteI16(writer, actor.breath);
	WriteI16(writer, actor.maximumBreath);
	WriteBool(writer, actor.active);
	WriteBool(writer, actor.inSector);
	WriteBool(writer, actor.hostileToPlayerTeam);
	WriteBool(writer, actor.interruptActionEligible);
	WriteLoadout(writer, actor.loadout);
	WritePresentation(writer, actor.presentation);
	WriteI16(writer, actor.bleeding);
	writer.writeU16(actor.handMedicalKitPoints);
	WriteBool(writer, actor.medicalService.providing);
	writer.writeU16(actor.medicalService.patient.slot);
	writer.writeU32(actor.medicalService.patient.incarnation);
	writer.writeU8(actor.medicalService.receivingCount);
	// The fire mode (0-9) and, in the top bit, the stealth flag: one byte.
	writer.writeU8(static_cast<std::uint8_t>(actor.weaponMode | (actor.stealth ? 0x80u : 0u)));
	return true;
}

bool ReadStance(BinaryReader& reader, TacticalStance& stance)
{
	std::uint8_t encoded = 0;
	if (!reader.readU8(encoded)) return false;
	switch (encoded)
	{
		case 0: stance = TacticalStance::Unknown; return true;
		case 1: stance = TacticalStance::Standing; return true;
		case 2: stance = TacticalStance::Crouched; return true;
		case 3: stance = TacticalStance::Prone; return true;
	}
	return false;
}

bool ReadActor(BinaryReader& reader, TacticalActorSnapshot& actor)
{
	return ReadEntity(reader, actor.id) && reader.readU8(actor.team) &&
		reader.readU16(actor.profile) && reader.readI32(actor.grid) &&
		reader.readI8(actor.level) && reader.readU8(actor.direction) &&
		reader.readU16(actor.animation) && ReadStance(reader, actor.stance) &&
		ReadI16(reader, actor.actionPoints) && ReadI16(reader, actor.life) &&
		ReadI16(reader, actor.maximumLife) && ReadI16(reader, actor.breath) &&
		ReadI16(reader, actor.maximumBreath) && ReadBool(reader, actor.active) &&
		ReadBool(reader, actor.inSector) &&
		ReadBool(reader, actor.hostileToPlayerTeam) &&
		ReadBool(reader, actor.interruptActionEligible) &&
		ReadLoadout(reader, actor.loadout) &&
		ReadPresentation(reader, actor.presentation) &&
		ReadI16(reader, actor.bleeding) && reader.readU16(actor.handMedicalKitPoints) &&
		ReadBool(reader, actor.medicalService.providing) &&
		reader.readU16(actor.medicalService.patient.slot) &&
		reader.readU32(actor.medicalService.patient.incarnation) &&
		reader.readU8(actor.medicalService.receivingCount) &&
		reader.readU8(actor.weaponMode) && UnpackTacticalActorModeByte(actor) &&
		actor.medicalStateValid() &&
		actor.animation < TacticalAnimationStateCount;
}

void WriteDoor(BinaryWriter& writer, const TacticalDoorSnapshot& door)
{
	writer.writeI32(door.baseGrid);
	writer.writeU16(door.structureId);
	writer.writeU8(PackTacticalDoorState(door));
}

bool ReadDoor(BinaryReader& reader, TacticalDoorSnapshot& door)
{
	std::uint8_t state = 0;
	return reader.readI32(door.baseGrid) && door.baseGrid >= 0 &&
		reader.readU16(door.structureId) && door.structureId != 0 &&
		reader.readU8(state) && UnpackTacticalDoorState(state, door);
}

bool WriteEvent(BinaryWriter& writer, const TacticalWorldEvent& event)
{
	if (event.valueless_by_exception()) return false;
	return std::visit([&writer](const auto& value) {
		using Event = typename std::decay<decltype(value)>::type;
		if constexpr (std::is_same<Event, TacticalWorldResetEvent>::value)
		{
			if (value.previousEpoch == 0 || value.currentEpoch == 0) return false;
			writer.writeU8(static_cast<std::uint8_t>(TacticalWorldEventTag::WorldReset));
			writer.writeU64(value.previousEpoch);
			writer.writeU64(value.currentEpoch);
		}
		else if constexpr (std::is_same<Event, TacticalSectorChangedEvent>::value)
		{
			if (!IsValidTacticalSectorSnapshot(value.previous) ||
				!IsValidTacticalSectorSnapshot(value.current) ||
				(value.previous.x == value.current.x &&
				 value.previous.y == value.current.y &&
				 value.previous.z == value.current.z &&
				 value.previous.loaded == value.current.loaded &&
				 value.previous.mapAssetKey == value.current.mapAssetKey))
				return false;
			writer.writeU8(static_cast<std::uint8_t>(TacticalWorldEventTag::SectorChanged));
			WriteSector(writer, value.previous);
			WriteSector(writer, value.current);
		}
		else if constexpr (std::is_same<Event, TacticalTurnChangedEvent>::value)
		{
			writer.writeU8(static_cast<std::uint8_t>(TacticalWorldEventTag::TurnChanged));
			WriteTurn(writer, value.previous);
			WriteTurn(writer, value.current);
		}
		else if constexpr (std::is_same<Event, TacticalLightingChangedEvent>::value)
		{
			if (!value.previous.valid() || !value.current.valid() ||
				value.previous == value.current)
				return false;
			writer.writeU8(static_cast<std::uint8_t>(
				TacticalWorldEventTag::LightingChanged));
			WriteLighting(writer, value.previous);
			WriteLighting(writer, value.current);
		}
		else if constexpr (std::is_same<Event, TacticalActorEnteredEvent>::value)
		{
			if (!value.actor.id.valid() || !value.actor.loadout.valid())
				return false;
			writer.writeU8(static_cast<std::uint8_t>(TacticalWorldEventTag::ActorEntered));
			if (!WriteActor(writer, value.actor)) return false;
		}
		else if constexpr (std::is_same<Event, TacticalActorLeftEvent>::value)
		{
			if (!value.actor.valid()) return false;
			writer.writeU8(static_cast<std::uint8_t>(TacticalWorldEventTag::ActorLeft));
			WriteEntity(writer, value.actor);
		}
		else if constexpr (std::is_same<Event, TacticalActorUpdatedEvent>::value)
		{
			writer.writeU8(static_cast<std::uint8_t>(
				TacticalWorldEventTag::ActorUpdated));
			if (!WriteActor(writer, value.actor)) return false;
		}
		else if constexpr (std::is_same<Event, TacticalDoorEnteredEvent>::value)
		{
			if (value.door.baseGrid < 0 || value.door.structureId == 0 || !value.door.valid())
				return false;
			writer.writeU8(static_cast<std::uint8_t>(TacticalWorldEventTag::DoorEntered));
			WriteDoor(writer, value.door);
		}
		else if constexpr (std::is_same<Event, TacticalDoorLeftEvent>::value)
		{
			if (value.baseGrid < 0) return false;
			writer.writeU8(static_cast<std::uint8_t>(TacticalWorldEventTag::DoorLeft));
			writer.writeI32(value.baseGrid);
		}
		else if constexpr (std::is_same<Event, TacticalDoorChangedEvent>::value)
		{
			if (value.previous.baseGrid < 0 ||
				value.previous.baseGrid != value.current.baseGrid ||
				value.previous.structureId == 0 ||
				value.current.structureId == 0 ||
				!value.previous.valid() || !value.current.valid() || value.previous == value.current)
				return false;
			writer.writeU8(static_cast<std::uint8_t>(TacticalWorldEventTag::DoorChanged));
			writer.writeI32(value.previous.baseGrid);
			writer.writeU16(value.previous.structureId);
			writer.writeU8(PackTacticalDoorState(value.previous));
			writer.writeU16(value.current.structureId);
			writer.writeU8(PackTacticalDoorState(value.current));
		}
		return true;
	}, event);
}

bool ReadEvent(BinaryReader& reader, TacticalWorldEvent& event)
{
	std::uint8_t encodedTag = 0;
	if (!reader.readU8(encodedTag)) return false;
	switch (static_cast<TacticalWorldEventTag>(encodedTag))
	{
		case TacticalWorldEventTag::WorldReset:
		{
			TacticalWorldResetEvent value{};
			if (!reader.readU64(value.previousEpoch) ||
				!reader.readU64(value.currentEpoch) ||
				value.previousEpoch == 0 || value.currentEpoch == 0) return false;
			event = value;
			return true;
		}
		case TacticalWorldEventTag::SectorChanged:
		{
			TacticalSectorChangedEvent value{};
			if (!ReadSector(reader, value.previous) ||
				!ReadSector(reader, value.current) ||
				(value.previous.x == value.current.x &&
				 value.previous.y == value.current.y &&
				 value.previous.z == value.current.z &&
				 value.previous.loaded == value.current.loaded &&
				 value.previous.mapAssetKey == value.current.mapAssetKey))
				return false;
			event = value;
			return true;
		}
		case TacticalWorldEventTag::TurnChanged:
		{
			TacticalTurnChangedEvent value{};
			if (!ReadTurn(reader, value.previous) || !ReadTurn(reader, value.current))
				return false;
			event = value;
			return true;
		}
		case TacticalWorldEventTag::LightingChanged:
		{
			TacticalLightingChangedEvent value{};
			if (!ReadLighting(reader, value.previous) ||
				!ReadLighting(reader, value.current) ||
				value.previous == value.current)
				return false;
			event = value;
			return true;
		}
		case TacticalWorldEventTag::ActorEntered:
		{
			TacticalActorEnteredEvent value{};
			if (!ReadActor(reader, value.actor)) return false;
			event = value;
			return true;
		}
		case TacticalWorldEventTag::ActorLeft:
		{
			TacticalActorLeftEvent value{};
			if (!ReadEntity(reader, value.actor)) return false;
			event = value;
			return true;
		}
		case TacticalWorldEventTag::ActorUpdated:
		{
			TacticalActorUpdatedEvent value{};
			if (!ReadActor(reader, value.actor)) return false;
			event = value;
			return true;
		}
		case TacticalWorldEventTag::DoorEntered:
		{
			TacticalDoorEnteredEvent value{};
			if (!ReadDoor(reader, value.door)) return false;
			event = value;
			return true;
		}
		case TacticalWorldEventTag::DoorLeft:
		{
			TacticalDoorLeftEvent value{};
			if (!reader.readI32(value.baseGrid) || value.baseGrid < 0)
				return false;
			event = value;
			return true;
		}
		case TacticalWorldEventTag::DoorChanged:
		{
			TacticalDoorChangedEvent value{};
			std::uint8_t previousState = 0;
			std::uint8_t currentState = 0;
			if (!reader.readI32(value.previous.baseGrid) ||
				value.previous.baseGrid < 0 ||
				!reader.readU16(value.previous.structureId) ||
				value.previous.structureId == 0 ||
				!reader.readU8(previousState) ||
				!UnpackTacticalDoorState(previousState, value.previous) ||
				!reader.readU16(value.current.structureId) ||
				value.current.structureId == 0 ||
				!reader.readU8(currentState) ||
				!UnpackTacticalDoorState(currentState, value.current))
				return false;
			value.current.baseGrid = value.previous.baseGrid;
			if (value.previous == value.current) return false;
			event = value;
			return true;
		}
	}
	return false;
}
}

TacticalWorldDeltaEncodeResult EncodeTacticalWorldDelta(
	const TacticalWorldDelta& delta,
	std::vector<std::uint8_t>& bytes,
	std::size_t maximumEvents) noexcept
{
	if (delta.previousEpoch == 0 || delta.currentEpoch == 0)
		return TacticalWorldDeltaEncodeResult::Invalid;
	if (delta.events.size() > EffectiveMaximum(maximumEvents))
		return TacticalWorldDeltaEncodeResult::TooManyEvents;

	try
	{
		BinaryWriter writer;
		WritePersistenceHeader(writer,
			PersistenceHeader{TacticalWorldDeltaMagic, TacticalWorldDeltaWireVersion});
		writer.writeU64(delta.previousEpoch);
		writer.writeU64(delta.currentEpoch);
		writer.writeU32(static_cast<std::uint32_t>(delta.events.size()));
		for (const TacticalWorldEvent& event : delta.events)
			if (!WriteEvent(writer, event))
				return TacticalWorldDeltaEncodeResult::Invalid;
		std::vector<std::uint8_t> encoded = writer.take();
		bytes = std::move(encoded);
		return TacticalWorldDeltaEncodeResult::Success;
	}
	catch (...)
	{
		return TacticalWorldDeltaEncodeResult::AllocationFailure;
	}
}

TacticalWorldDeltaDecodeResult DecodeTacticalWorldDelta(
	const std::vector<std::uint8_t>& bytes,
	TacticalWorldDelta& delta,
	std::size_t maximumEvents) noexcept
{
	try
	{
		BinaryReader reader(bytes);
		std::uint32_t magic = 0;
		std::uint16_t version = 0;
		if (!reader.readU32(magic) || !reader.readU16(version) ||
			magic != TacticalWorldDeltaMagic)
			return TacticalWorldDeltaDecodeResult::Invalid;
		if (version != TacticalWorldDeltaWireVersion)
			return TacticalWorldDeltaDecodeResult::UnsupportedVersion;

		TacticalWorldDelta decoded;
		std::uint32_t eventCount = 0;
		if (!reader.readU64(decoded.previousEpoch) ||
			!reader.readU64(decoded.currentEpoch) ||
			!reader.readU32(eventCount) || decoded.previousEpoch == 0 ||
			decoded.currentEpoch == 0)
			return TacticalWorldDeltaDecodeResult::Invalid;
		if (eventCount > EffectiveMaximum(maximumEvents))
			return TacticalWorldDeltaDecodeResult::TooManyEvents;
		if (eventCount > reader.remaining() / MinimumEncodedEventBytes)
			return TacticalWorldDeltaDecodeResult::Invalid;

		decoded.events.reserve(eventCount);
		for (std::uint32_t index = 0; index < eventCount; ++index)
		{
			TacticalWorldEvent event{TacticalWorldResetEvent{}};
			if (!ReadEvent(reader, event))
				return TacticalWorldDeltaDecodeResult::Invalid;
			decoded.events.push_back(std::move(event));
		}
		if (reader.remaining() != 0)
			return TacticalWorldDeltaDecodeResult::Invalid;

		delta = std::move(decoded);
		return TacticalWorldDeltaDecodeResult::Success;
	}
	catch (...)
	{
		return TacticalWorldDeltaDecodeResult::AllocationFailure;
	}
}
