#ifndef MULTIPLAYER_COOP_SCENES_H
#define MULTIPLAYER_COOP_SCENES_H

#include "CoopBook.h"
#include "CoopLamps.h"
#include "CoopSpeech.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// The chapter Scenes of the shared book: what stock stops the game for and shows. The
// server never waits for a screen: it says who stands where and what happens, and every
// client plays that by itself, with the pictures, words and voices of its own files.
//
// Page 0: the scene that stands, a Meanwhile or the ending. Page 1: the last landing by
// air. Page 2: the last picture (the brothel's smile). Page 3: the boxing match.
namespace CoopSession
{
inline constexpr std::uint8_t CoopScenePage = 0;
inline constexpr std::uint8_t CoopLandingPage = 1;
inline constexpr std::uint8_t CoopPicturePage = 2;
inline constexpr std::uint8_t CoopBoxingPage = 3;

// OK on stock's "Meanwhile" box: the scene plays, for both players.
inline constexpr std::uint16_t CoopScenePlayOrder = CoopBookOrderKind(CoopBookChapter::Scenes, 0);
// This player saw it to the end, or left it with Esc.
inline constexpr std::uint16_t CoopSceneSeenOrder = CoopBookOrderKind(CoopBookChapter::Scenes, 1);
// What the prisoners say to the queen.
inline constexpr std::uint16_t CoopSceneAnswerOrder = CoopBookOrderKind(CoopBookChapter::Scenes, 2);

inline constexpr std::size_t MaximumCoopScenePeople = 48;
inline constexpr std::size_t MaximumCoopSceneBeats = 400;
inline constexpr std::size_t MaximumCoopSceneName = 16;
inline constexpr std::size_t MaximumCoopSceneMap = 40;
inline constexpr std::size_t MaximumCoopLandingMercs = 32;
// The palace has 82, more than any other room of a scene.
inline constexpr std::size_t MaximumCoopSceneLamps = 256;
inline constexpr std::uint8_t CoopSceneNobody = 0xFF;
inline constexpr std::uint8_t CoopSceneDirections = 8;
// Stock's own maps; a scene never plays on a larger one.
inline constexpr std::int32_t CoopSceneMapSide = 160;
static_assert(CoopSceneMapSide <= 256, "a lamp's column and row are a byte each");

enum class CoopSceneKind : std::uint8_t { None = 0, Meanwhile = 1, Ending = 2 };
enum class CoopSceneStage : std::uint8_t
{
	None = 0,
	// Stock's box asks whether to look.
	Asked = 1,
	Playing = 2
};
// Whose files hold somebody's words and voice.
enum class CoopSceneVoice : std::uint8_t { Npc = 0, Merc = 1 };

struct CoopScenePerson
{
	std::uint8_t profile = 0;
	std::uint8_t body = 0;
	std::uint8_t direction = 0;
	CoopSceneVoice files = CoopSceneVoice::Npc;
	std::uint16_t voice = 0;
	CoopSpokenFace face;
	// The letter of their big picture once somebody shot them; 0 = the same.
	std::uint8_t shotVariant = 0;
	// Head, skin, vest, pants: numbers in stock's palette table; 255 = as drawn.
	std::array<std::uint8_t, 4> palettes{255, 255, 255, 255};
	// Minus one: heard, not seen.
	std::int32_t grid = -1;
	std::wstring name;
};

enum class CoopSceneBeatKind : std::uint8_t
{
	None = 0,
	Say = 1,        // quote
	Walk = 2,       // grid
	Turn = 3,       // direction
	Slap = 4,       // other
	Shoot = 5,      // other
	Punch = 6,      // other
	Leave = 7,
	ClosePanel = 8,
	Ask = 9,        // yes, no or a lie
	Run = 10,       // grid
	Last = Run
};

// One thing that happens, after the one before it; walking does not hold up a line.
struct CoopSceneBeat
{
	CoopSceneBeatKind kind = CoopSceneBeatKind::None;
	std::uint8_t person = 0;
	std::uint8_t other = CoopSceneNobody;
	std::uint8_t direction = 0;
	std::uint16_t quote = 0;
	std::int32_t grid = -1;
};

struct CoopScene
{
	std::uint64_t number = 0;
	CoopSceneKind kind = CoopSceneKind::None;
	CoopSceneStage stage = CoopSceneStage::None;
	// Stock's Meanwhile number.
	std::uint8_t scene = 0;
	std::uint8_t light = 12;
	// False: more follows once somebody answered.
	bool complete = true;
	// Another player still looks at it.
	bool othersWatch = false;
	// Stock lets nobody walk out of the interrogation once they look at it.
	bool mayLeave = true;
	// The ending: false while the creatures still have their queen, and the campaign goes
	// on without a film.
	bool film = true;
	// Who is in the film.
	bool miguelDead = false, skyriderDead = false;
	std::int32_t camera = -1;
	std::string map;
	// The map's lamps that burn at this hour, with the names of stock's light files.
	std::vector<CoopLampShapeName> lampShapes;
	std::vector<CoopLamp> lamps;
	std::vector<CoopScenePerson> people;
	std::vector<CoopSceneBeat> beats;
};

struct CoopLanding
{
	std::uint64_t number = 0;
	std::uint64_t worldGeneration = 0;
	std::int32_t grid = -1;
	// The side it comes from, as stock's helicopter knows it.
	std::uint8_t direction = 0;
	std::vector<TacticalEntityId> mercs;
};

enum class CoopPictureKind : std::uint8_t { None = 0, Brothel = 1 };
struct CoopPicture
{
	std::uint64_t number = 0;
	CoopPictureKind kind = CoopPictureKind::None;
};

// The match in the ring, for its bell and the crowd.
struct CoopBoxing
{
	std::uint64_t worldGeneration = 0;
	// Stock's BoxingStates.
	std::uint8_t state = 0;
	std::uint32_t bells = 0;
};

namespace CoopScenesDetail
{
inline bool ValidMap(const std::string& map) noexcept
{
	if (map.size() < 5 || map.size() > MaximumCoopSceneMap || map.compare(map.size() - 4, 4, ".dat")) return false;
	for (const char c : map)
		if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.')) return false;
	return true;
}
inline void Put(CoopBookWriter& writer, const TacticalEntityId& id) { writer.u16(id.slot); writer.u32(id.incarnation); }
}

inline bool ValidCoopSceneBeat(const CoopSceneBeat& beat, std::size_t people) noexcept
{
	if (beat.kind == CoopSceneBeatKind::None || beat.kind > CoopSceneBeatKind::Last || beat.person >= people ||
		(beat.other != CoopSceneNobody && beat.other >= people) || beat.direction >= CoopSceneDirections ||
		beat.grid < -1 || beat.grid >= CoopSceneMapSide * CoopSceneMapSide) return false;
	switch (beat.kind)
	{
		case CoopSceneBeatKind::Walk:
		case CoopSceneBeatKind::Run: return beat.grid >= 0;
		case CoopSceneBeatKind::Slap:
		case CoopSceneBeatKind::Shoot:
		case CoopSceneBeatKind::Punch: return beat.other != CoopSceneNobody && beat.other != beat.person;
		default: return true;
	}
}

inline bool ValidCoopScene(const CoopScene& scene) noexcept
{
	constexpr std::int32_t grids = CoopSceneMapSide * CoopSceneMapSide;
	if (!scene.number || (scene.kind != CoopSceneKind::Meanwhile && scene.kind != CoopSceneKind::Ending) ||
		(scene.stage != CoopSceneStage::Asked && scene.stage != CoopSceneStage::Playing) ||
		scene.people.empty() || scene.people.size() > MaximumCoopScenePeople || scene.beats.empty() ||
		scene.beats.size() > MaximumCoopSceneBeats || scene.camera < 0 || scene.camera >= grids || !scene.light || scene.light > 15 ||
		!CoopScenesDetail::ValidMap(scene.map) || scene.lampShapes.size() > MaximumCoopLampShapes ||
		scene.lamps.size() > MaximumCoopSceneLamps) return false;
	for (const CoopScenePerson& person : scene.people)
		if (person.direction >= CoopSceneDirections || person.files > CoopSceneVoice::Merc || person.grid < -1 || person.grid >= grids ||
			person.name.size() > MaximumCoopSceneName || !ValidCoopSpokenFace(person.face) ||
			(person.shotVariant && (person.shotVariant < 'a' || person.shotVariant > 'z'))) return false;
	for (const CoopLampShapeName& shape : scene.lampShapes)
		if (!ValidCoopLampShapeName(shape)) return false;
	for (const CoopLamp& lamp : scene.lamps)
		if (lamp.column >= CoopSceneMapSide || lamp.row >= CoopSceneMapSide || lamp.shape >= scene.lampShapes.size()) return false;
	for (const CoopSceneBeat& beat : scene.beats)
		if (!ValidCoopSceneBeat(beat, scene.people.size())) return false;
	// Only the last beat may still wait for an answer.
	return scene.complete || scene.beats.back().kind == CoopSceneBeatKind::Ask;
}

inline void WriteCoopScene(CoopBookWriter& writer, const CoopScene& scene)
{
	writer.u64(scene.number);
	writer.u8(static_cast<std::uint8_t>(scene.kind));
	writer.u8(static_cast<std::uint8_t>(scene.stage));
	writer.u8(scene.scene);
	writer.u8(scene.light);
	writer.flag(scene.complete);
	writer.flag(scene.othersWatch);
	writer.flag(scene.mayLeave);
	writer.flag(scene.film);
	writer.flag(scene.miguelDead);
	writer.flag(scene.skyriderDead);
	writer.i32(scene.camera);
	writer.u8(static_cast<std::uint8_t>(scene.map.size()));
	for (const char c : scene.map) writer.u8(static_cast<std::uint8_t>(c));
	writer.u16(static_cast<std::uint16_t>(scene.lampShapes.size()));
	for (const CoopLampShapeName& shape : scene.lampShapes)
		for (const char c : shape) writer.u8(static_cast<std::uint8_t>(c));
	writer.u16(static_cast<std::uint16_t>(scene.lamps.size()));
	for (const CoopLamp& lamp : scene.lamps)
	{
		writer.u8(static_cast<std::uint8_t>(lamp.column));
		writer.u8(static_cast<std::uint8_t>(lamp.row));
		writer.u8(lamp.shape);
	}
	writer.u16(static_cast<std::uint16_t>(scene.people.size()));
	for (const CoopScenePerson& person : scene.people)
	{
		writer.u8(person.profile);
		writer.u8(person.body);
		writer.u8(person.direction);
		writer.u8(static_cast<std::uint8_t>(person.files));
		writer.u16(person.voice);
		WriteCoopSpokenFace(person.face, writer);
		writer.u8(person.shotVariant);
		for (const std::uint8_t palette : person.palettes) writer.u8(palette);
		writer.i32(person.grid);
		writer.text(person.name.c_str(), MaximumCoopSceneName);
	}
	writer.u16(static_cast<std::uint16_t>(scene.beats.size()));
	for (const CoopSceneBeat& beat : scene.beats)
	{
		writer.u8(static_cast<std::uint8_t>(beat.kind));
		writer.u8(beat.person);
		writer.u8(beat.other);
		writer.u8(beat.direction);
		writer.u16(beat.quote);
		writer.i32(beat.grid);
	}
}

inline bool ReadCoopScene(CoopBookReader& reader, CoopScene& output)
{
	CoopScene scene;
	scene.number = reader.u64();
	scene.kind = static_cast<CoopSceneKind>(reader.u8());
	scene.stage = static_cast<CoopSceneStage>(reader.u8());
	scene.scene = reader.u8();
	scene.light = reader.u8();
	scene.complete = reader.flag();
	scene.othersWatch = reader.flag();
	scene.mayLeave = reader.flag();
	scene.film = reader.flag();
	scene.miguelDead = reader.flag();
	scene.skyriderDead = reader.flag();
	scene.camera = reader.i32();
	const std::size_t letters = reader.u8();
	if (letters > MaximumCoopSceneMap) return false;
	for (std::size_t i = 0; i < letters; ++i) scene.map.push_back(static_cast<char>(reader.u8()));
	const std::size_t shapes = reader.count(CoopLampShapeNameSize);
	if (shapes > MaximumCoopLampShapes) return false;
	scene.lampShapes.resize(shapes);
	for (CoopLampShapeName& shape : scene.lampShapes)
		for (char& c : shape) c = static_cast<char>(reader.u8());
	const std::size_t lamps = reader.count(3);
	if (lamps > MaximumCoopSceneLamps) return false;
	scene.lamps.resize(lamps);
	for (CoopLamp& lamp : scene.lamps)
	{
		lamp.column = reader.u8();
		lamp.row = reader.u8();
		lamp.shape = reader.u8();
	}
	const std::size_t people = reader.count(41);
	if (people > MaximumCoopScenePeople) return false;
	scene.people.resize(people);
	for (CoopScenePerson& person : scene.people)
	{
		person.profile = reader.u8();
		person.body = reader.u8();
		person.direction = reader.u8();
		person.files = static_cast<CoopSceneVoice>(reader.u8());
		person.voice = reader.u16();
		person.face = ReadCoopSpokenFace(reader);
		person.shotVariant = reader.u8();
		for (std::uint8_t& palette : person.palettes) palette = reader.u8();
		person.grid = reader.i32();
		person.name = reader.text(MaximumCoopSceneName);
	}
	const std::size_t beats = reader.count(10);
	if (beats > MaximumCoopSceneBeats) return false;
	scene.beats.resize(beats);
	for (CoopSceneBeat& beat : scene.beats)
	{
		beat.kind = static_cast<CoopSceneBeatKind>(reader.u8());
		beat.person = reader.u8();
		beat.other = reader.u8();
		beat.direction = reader.u8();
		beat.quote = reader.u16();
		beat.grid = reader.i32();
	}
	if (!reader.done() || !ValidCoopScene(scene)) return false;
	output = std::move(scene);
	return true;
}

inline bool ValidCoopLanding(const CoopLanding& landing) noexcept
{
	if (!landing.number || !landing.worldGeneration || landing.grid < 0 || landing.direction >= CoopSceneDirections ||
		landing.mercs.empty() || landing.mercs.size() > MaximumCoopLandingMercs) return false;
	for (std::size_t i = 0; i < landing.mercs.size(); ++i)
	{
		if (!landing.mercs[i].valid()) return false;
		for (std::size_t j = 0; j < i; ++j)
			if (landing.mercs[i] == landing.mercs[j]) return false;
	}
	return true;
}

inline void WriteCoopLanding(CoopBookWriter& writer, const CoopLanding& landing)
{
	writer.u64(landing.number);
	writer.u64(landing.worldGeneration);
	writer.i32(landing.grid);
	writer.u8(landing.direction);
	writer.u16(static_cast<std::uint16_t>(landing.mercs.size()));
	for (const TacticalEntityId& merc : landing.mercs) CoopScenesDetail::Put(writer, merc);
}

inline bool ReadCoopLanding(CoopBookReader& reader, CoopLanding& output)
{
	CoopLanding landing;
	landing.number = reader.u64();
	landing.worldGeneration = reader.u64();
	landing.grid = reader.i32();
	landing.direction = reader.u8();
	landing.mercs.resize((std::min)(reader.count(6), MaximumCoopLandingMercs + 1));
	for (TacticalEntityId& merc : landing.mercs)
	{
		merc.slot = reader.u16();
		merc.incarnation = reader.u32();
	}
	if (!reader.done() || !ValidCoopLanding(landing)) return false;
	output = std::move(landing);
	return true;
}

inline void WriteCoopPicture(CoopBookWriter& writer, const CoopPicture& picture)
{
	writer.u64(picture.number);
	writer.u8(static_cast<std::uint8_t>(picture.kind));
}

inline bool ReadCoopPicture(CoopBookReader& reader, CoopPicture& output) noexcept
{
	CoopPicture picture;
	picture.number = reader.u64();
	picture.kind = static_cast<CoopPictureKind>(reader.u8());
	if (!reader.done() || !picture.number || picture.kind != CoopPictureKind::Brothel) return false;
	output = picture;
	return true;
}

inline void WriteCoopBoxing(CoopBookWriter& writer, const CoopBoxing& boxing)
{
	writer.u64(boxing.worldGeneration);
	writer.u8(boxing.state);
	writer.u32(boxing.bells);
}

inline bool ReadCoopBoxing(CoopBookReader& reader, CoopBoxing& output) noexcept
{
	CoopBoxing boxing;
	boxing.worldGeneration = reader.u64();
	boxing.state = reader.u8();
	boxing.bells = reader.u32();
	if (!reader.done() || !boxing.worldGeneration) return false;
	output = boxing;
	return true;
}

// The orders. All name the scene, so a late click means nothing for the next one.
inline void WriteCoopSceneNumber(CoopBookWriter& writer, std::uint64_t number) { writer.u64(number); }
inline bool ReadCoopSceneNumber(CoopBookReader& reader, std::uint64_t& number) noexcept
{
	number = reader.u64();
	return reader.done() && number;
}
enum class CoopSceneChoice : std::uint8_t { Yes = 0, No = 1, Lie = 2 };
struct CoopSceneAnswer
{
	std::uint64_t number = 0;
	// Which beat asks.
	std::uint16_t beat = 0;
	CoopSceneChoice choice = CoopSceneChoice::No;
};
inline void WriteCoopSceneAnswer(CoopBookWriter& writer, const CoopSceneAnswer& answer)
{
	writer.u64(answer.number);
	writer.u16(answer.beat);
	writer.u8(static_cast<std::uint8_t>(answer.choice));
}
inline bool ReadCoopSceneAnswer(CoopBookReader& reader, CoopSceneAnswer& output) noexcept
{
	CoopSceneAnswer answer;
	answer.number = reader.u64();
	answer.beat = reader.u16();
	answer.choice = static_cast<CoopSceneChoice>(reader.u8());
	if (!reader.done() || !answer.number || answer.choice > CoopSceneChoice::Lie) return false;
	output = answer;
	return true;
}
}

#endif
