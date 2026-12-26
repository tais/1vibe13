#ifndef MULTIPLAYER_COOP_AUTO_RESOLVE_H
#define MULTIPLAYER_COOP_AUTO_RESOLVE_H

#include "CoopBook.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <tuple>
#include <vector>

// Stock's autoresolve window for every player, over the shared book (CoopBook.h). The
// server fights the battle at stock's pace; a client fills stock's cells from three
// pages and draws them:
//   the fight  who takes part, written once and again when a merc changes hands
//   the state  every cell's life and hits, and the buttons
//   the sounds shots, hits and cries by a rising number, each played once
// The chapter is empty when no battle is resolved this way.
namespace CoopSession
{
inline constexpr std::uint8_t CoopAutoResolveFightPage = 0;
inline constexpr std::uint8_t CoopAutoResolveStatePage = 1;
inline constexpr std::uint8_t CoopAutoResolveSoundPage = 2;

// Stock draws every merc, but only so many militia and enemies (giMaxMilitiaToRender,
// giMaxEnemiesToRender): the others are only counted.
inline constexpr std::size_t MaximumCoopAutoResolveMercs = 128;
inline constexpr std::size_t MaximumCoopAutoResolveMilitia = 50;
inline constexpr std::size_t MaximumCoopAutoResolveEnemies = 40;
inline constexpr std::size_t MaximumCoopAutoResolveSounds = 32;
inline constexpr std::size_t MaximumCoopAutoResolveName = 16;

// How the battle stands, in the order of stock's own list.
enum class CoopAutoResolveStatus : std::uint8_t
{
	Fighting, Victory, Defeat, Retreat, Surrendered, Captured, Last = Captured
};
enum class CoopAutoResolveSpeed : std::uint8_t { Play, Fast, Finish, Last = Finish };
// Stock's medical button after a victory: why it does not work, or that it does.
enum class CoopAutoResolveBandage : std::uint8_t { None, NobodyBleeds, NoDoctor, NoKit, Allowed, Last = Allowed };
// What a cell stands for, one for each of stock's kinds.
enum class CoopAutoResolveKind : std::uint8_t
{
	Merc, Epc, Robot, Militia, Elite, Troop, Administrator, Tank, Jeep, EnemyRobot,
	AdultFemale, AdultMale, YoungFemale, YoungMale, Bloodcat, Zombie, Bandit, Last = Bandit
};
constexpr bool CoopAutoResolveKindIsOurs(CoopAutoResolveKind kind) noexcept
{
	return kind <= CoopAutoResolveKind::Robot;
}

struct CoopAutoResolveMerc
{
	std::uint16_t slot = 0;
	std::uint32_t incarnation = 0;
	CoopAutoResolveKind kind = CoopAutoResolveKind::Merc;
	std::uint8_t profile = 0;
	// Their picture and voice: a client does not know the profiles players make.
	std::uint8_t face = 0;
	bool imp = false;
	std::uint8_t body = 0;
	std::uint16_t voice = 0;
	// The reader's own merc, or one they lead while its player is away.
	bool mine = false;
	std::wstring name;
	bool operator==(const CoopAutoResolveMerc& other) const
	{
		return std::tie(slot, incarnation, kind, profile, face, imp, body, voice, mine, name) ==
			std::tie(other.slot, other.incarnation, other.kind, other.profile, other.face, other.imp, other.body, other.voice, other.mine, other.name);
	}
};
struct CoopAutoResolveOther
{
	// What stock draws and what stands there: stock lists enemy robots first, and
	// gives the cells their kinds in another order.
	CoopAutoResolveKind cell = CoopAutoResolveKind::Troop, soldier = CoopAutoResolveKind::Troop;
	// The picture in stock's file of small faces, the body and the voice.
	std::uint8_t face = 0, body = 0, voice = 0;
	bool operator==(const CoopAutoResolveOther& other) const
	{
		return std::tie(cell, soldier, face, body, voice) ==
			std::tie(other.cell, other.soldier, other.face, other.body, other.voice);
	}
};
struct CoopAutoResolveFight
{
	// Names this battle: every order has to repeat it. Never 0.
	std::uint64_t fight = 0;
	std::uint8_t x = 0, y = 0;
	std::uint8_t encounterCode = 0;
	// Stock's Retreat button works.
	bool retreat = false;
	std::uint16_t militiaCount = 0, enemyCount = 0;
	std::vector<CoopAutoResolveMerc> mercs;
	std::vector<CoopAutoResolveOther> militia, enemies;
	bool operator==(const CoopAutoResolveFight& other) const
	{
		return std::tie(fight, x, y, encounterCode, retreat, militiaCount, enemyCount, mercs, militia, enemies) ==
			std::tie(other.fight, other.x, other.y, other.encounterCode, other.retreat, other.militiaCount, other.enemyCount, other.mercs, other.militia, other.enemies);
	}
};

struct CoopAutoResolveCell
{
	enum : std::uint8_t { Retreating = 1, Retreated = 2, LaidDownArms = 4, Known = 7 };
	std::uint8_t life = 0, lifeMax = 0, flags = 0;
	// Counts the hits: the face flashes when it changes.
	std::uint8_t hits = 0;
	bool operator==(const CoopAutoResolveCell& other) const
	{
		return std::tie(life, lifeMax, flags, hits) ==
			std::tie(other.life, other.lifeMax, other.flags, other.hits);
	}
};
struct CoopAutoResolveMercState
{
	CoopAutoResolveCell cell;
	std::uint8_t bleeding = 0, breathMax = 0, morale = 0;
	bool operator==(const CoopAutoResolveMercState& other) const
	{
		return std::tie(cell, bleeding, breathMax, morale) ==
			std::tie(other.cell, other.bleeding, other.breathMax, other.morale);
	}
};
struct CoopAutoResolveState
{
	std::uint64_t fight = 0;
	CoopAutoResolveStatus status = CoopAutoResolveStatus::Fighting;
	CoopAutoResolveSpeed speed = CoopAutoResolveSpeed::Play;
	bool paused = false;
	// The enemy offers to take prisoners, and whether this player still has to answer.
	bool surrenderOffered = false, surrenderAsked = false;
	CoopAutoResolveBandage bandage = CoopAutoResolveBandage::None;
	std::uint16_t aliveMercs = 0, aliveMilitia = 0, aliveEnemies = 0;
	// Stock's figure under the result; 0 until the battle is over.
	std::uint32_t elapsedMilliseconds = 0;
	std::vector<CoopAutoResolveMercState> mercs;
	std::vector<CoopAutoResolveCell> militia, enemies;
	bool operator==(const CoopAutoResolveState& other) const
	{
		return std::tie(fight, status, speed, paused, surrenderOffered, surrenderAsked, bandage, aliveMercs, aliveMilitia, aliveEnemies, elapsedMilliseconds, mercs, militia, enemies) ==
			std::tie(other.fight, other.status, other.speed, other.paused, other.surrenderOffered, other.surrenderAsked, other.bandage, other.aliveMercs, other.aliveMilitia, other.aliveEnemies, other.elapsedMilliseconds, other.mercs, other.militia, other.enemies);
	}
};

// One sound. A sample is one of the game's effects; a voice is a battle cry of the merc,
// militiaman or enemy in that cell.
enum class CoopAutoResolveSoundKind : std::uint8_t { Sample, Stream, MercVoice, MilitiaVoice, EnemyVoice, Last = EnemyVoice };
struct CoopAutoResolveSound
{
	std::uint32_t number = 0;
	CoopAutoResolveSoundKind kind = CoopAutoResolveSoundKind::Sample;
	std::uint16_t sound = 0;
	std::uint8_t cell = 0, volume = 0;
	bool operator==(const CoopAutoResolveSound& other) const
	{
		return std::tie(number, kind, sound, cell, volume) ==
			std::tie(other.number, other.kind, other.sound, other.cell, other.volume);
	}
};
struct CoopAutoResolveSounds
{
	std::uint64_t fight = 0;
	// The number of the last sound there was; 0 = none yet.
	std::uint32_t newest = 0;
	std::vector<CoopAutoResolveSound> sounds;
	bool operator==(const CoopAutoResolveSounds& other) const
	{
		return std::tie(fight, newest, sounds) ==
			std::tie(other.fight, other.newest, other.sounds);
	}
};

// The orders: the click on each of stock's buttons.
enum class CoopAutoResolveOrder : std::uint8_t
{
	Start = 0, Pause = 1, Play = 2, Fast = 3, Finish = 4, RetreatAll = 5, RetreatMerc = 6, Surrender = 7, Bandage = 8, Done = 9,
	Last = Done
};
constexpr std::uint16_t CoopAutoResolveOrderKind(CoopAutoResolveOrder order) noexcept
{
	return CoopBookOrderKind(CoopBookChapter::AutoResolve, static_cast<unsigned>(order));
}
struct CoopAutoResolveRequest
{
	// The battle; for Start the decision the pre-battle panel shows.
	std::uint64_t fight = 0;
	// RetreatMerc only.
	std::uint16_t slot = 0;
	std::uint32_t incarnation = 0;
	// Surrender only: they lay down their arms.
	bool yes = false;
	bool operator==(const CoopAutoResolveRequest& other) const
	{
		return std::tie(fight, slot, incarnation, yes) ==
			std::tie(other.fight, other.slot, other.incarnation, other.yes);
	}
};

namespace CoopAutoResolveDetail
{
template <class Value>
bool ReadEnum(CoopBookReader& from, Value& value) noexcept
{
	const std::uint8_t raw = from.u8();
	if (raw > static_cast<std::uint8_t>(Value::Last)) return false;
	value = static_cast<Value>(raw);
	return true;
}
inline void WriteCell(CoopBookWriter& to, const CoopAutoResolveCell& cell)
{
	to.u8(cell.life); to.u8(cell.lifeMax); to.u8(cell.flags); to.u8(cell.hits);
}
inline bool ReadCell(CoopBookReader& from, CoopAutoResolveCell& cell) noexcept
{
	cell.life = from.u8(); cell.lifeMax = from.u8(); cell.flags = from.u8(); cell.hits = from.u8();
	return !(cell.flags & ~CoopAutoResolveCell::Known);
}
inline void WriteOthers(CoopBookWriter& to, const std::vector<CoopAutoResolveOther>& others)
{
	to.u16(static_cast<std::uint16_t>(others.size()));
	for (const auto& other : others)
	{
		to.u8(static_cast<std::uint8_t>(other.cell)); to.u8(static_cast<std::uint8_t>(other.soldier));
		to.u8(other.face); to.u8(other.body); to.u8(other.voice);
	}
}
inline bool ReadOthers(CoopBookReader& from, std::vector<CoopAutoResolveOther>& others, std::size_t maximum, bool militia)
{
	const std::size_t count = from.count(5);
	if (count > maximum) return false;
	others.resize(count);
	for (auto& other : others)
	{
		if (!ReadEnum(from, other.cell) || !ReadEnum(from, other.soldier)) return false;
		if (CoopAutoResolveKindIsOurs(other.cell) || CoopAutoResolveKindIsOurs(other.soldier) ||
			(other.cell == CoopAutoResolveKind::Militia) != militia || (other.soldier == CoopAutoResolveKind::Militia) != militia) return false;
		other.face = from.u8(); other.body = from.u8(); other.voice = from.u8();
	}
	return from.ok();
}
inline void WriteCells(CoopBookWriter& to, const std::vector<CoopAutoResolveCell>& cells)
{
	to.u16(static_cast<std::uint16_t>(cells.size()));
	for (const auto& cell : cells) WriteCell(to, cell);
}
inline bool ReadCells(CoopBookReader& from, std::vector<CoopAutoResolveCell>& cells, std::size_t maximum)
{
	const std::size_t count = from.count(4);
	if (count > maximum) return false;
	cells.resize(count);
	for (auto& cell : cells)
		if (!ReadCell(from, cell)) return false;
	return from.ok();
}
}

// Written by the server and read by every client. Reading gives false for anything a
// server of ours would not write, and then the output is only good for throwing away.
inline void WriteCoopAutoResolveFight(CoopBookWriter& to, const CoopAutoResolveFight& fight)
{
	to.u64(fight.fight); to.u8(fight.x); to.u8(fight.y); to.u8(fight.encounterCode); to.flag(fight.retreat);
	to.u16(fight.militiaCount); to.u16(fight.enemyCount);
	to.u16(static_cast<std::uint16_t>(fight.mercs.size()));
	for (const auto& merc : fight.mercs)
	{
		to.u16(merc.slot); to.u32(merc.incarnation); to.u8(static_cast<std::uint8_t>(merc.kind)); to.u8(merc.profile);
		to.u8(merc.face); to.flag(merc.imp); to.u8(merc.body); to.u16(merc.voice); to.flag(merc.mine); to.text(merc.name.c_str(), MaximumCoopAutoResolveName);
	}
	CoopAutoResolveDetail::WriteOthers(to, fight.militia);
	CoopAutoResolveDetail::WriteOthers(to, fight.enemies);
}
inline bool ReadCoopAutoResolveFight(CoopBookReader& from, CoopAutoResolveFight& fight)
{
	fight = {};
	fight.fight = from.u64(); fight.x = from.u8(); fight.y = from.u8(); fight.encounterCode = from.u8(); fight.retreat = from.flag();
	fight.militiaCount = from.u16(); fight.enemyCount = from.u16();
	const std::size_t mercs = from.count(16);
	if (!fight.fight || fight.x < 1 || fight.x > 16 || fight.y < 1 || fight.y > 16 || mercs > MaximumCoopAutoResolveMercs) return false;
	fight.mercs.resize(mercs);
	for (auto& merc : fight.mercs)
	{
		merc.slot = from.u16(); merc.incarnation = from.u32();
		if (!CoopAutoResolveDetail::ReadEnum(from, merc.kind) || !CoopAutoResolveKindIsOurs(merc.kind)) return false;
		merc.profile = from.u8(); merc.face = from.u8(); merc.imp = from.flag(); merc.body = from.u8(); merc.voice = from.u16();
		merc.mine = from.flag(); merc.name = from.text(MaximumCoopAutoResolveName);
	}
	// Whoever is not drawn is still counted, and a window has at least one enemy.
	return CoopAutoResolveDetail::ReadOthers(from, fight.militia, MaximumCoopAutoResolveMilitia, true) &&
		CoopAutoResolveDetail::ReadOthers(from, fight.enemies, MaximumCoopAutoResolveEnemies, false) && from.done() &&
		fight.militia.size() <= fight.militiaCount && fight.enemies.size() <= fight.enemyCount &&
		fight.militiaCount <= 255 && fight.enemyCount && fight.enemyCount <= 255;
}

inline void WriteCoopAutoResolveState(CoopBookWriter& to, const CoopAutoResolveState& state)
{
	to.u64(state.fight); to.u8(static_cast<std::uint8_t>(state.status)); to.u8(static_cast<std::uint8_t>(state.speed));
	to.flag(state.paused); to.flag(state.surrenderOffered); to.flag(state.surrenderAsked);
	to.u8(static_cast<std::uint8_t>(state.bandage));
	to.u16(state.aliveMercs); to.u16(state.aliveMilitia); to.u16(state.aliveEnemies); to.u32(state.elapsedMilliseconds);
	to.u16(static_cast<std::uint16_t>(state.mercs.size()));
	for (const auto& merc : state.mercs)
	{
		CoopAutoResolveDetail::WriteCell(to, merc.cell);
		to.u8(merc.bleeding); to.u8(merc.breathMax); to.u8(merc.morale);
	}
	CoopAutoResolveDetail::WriteCells(to, state.militia);
	CoopAutoResolveDetail::WriteCells(to, state.enemies);
}
inline bool ReadCoopAutoResolveState(CoopBookReader& from, CoopAutoResolveState& state)
{
	state = {};
	state.fight = from.u64();
	if (!state.fight || !CoopAutoResolveDetail::ReadEnum(from, state.status) || !CoopAutoResolveDetail::ReadEnum(from, state.speed)) return false;
	state.paused = from.flag(); state.surrenderOffered = from.flag(); state.surrenderAsked = from.flag();
	if (!CoopAutoResolveDetail::ReadEnum(from, state.bandage) || (state.surrenderAsked && !state.surrenderOffered)) return false;
	state.aliveMercs = from.u16(); state.aliveMilitia = from.u16(); state.aliveEnemies = from.u16(); state.elapsedMilliseconds = from.u32();
	const std::size_t mercs = from.count(7);
	if (mercs > MaximumCoopAutoResolveMercs) return false;
	state.mercs.resize(mercs);
	for (auto& merc : state.mercs)
	{
		if (!CoopAutoResolveDetail::ReadCell(from, merc.cell)) return false;
		merc.bleeding = from.u8(); merc.breathMax = from.u8(); merc.morale = from.u8();
	}
	return CoopAutoResolveDetail::ReadCells(from, state.militia, MaximumCoopAutoResolveMilitia) &&
		CoopAutoResolveDetail::ReadCells(from, state.enemies, MaximumCoopAutoResolveEnemies) && from.done();
}
// The state of this very fight, cell by cell.
inline bool CoopAutoResolveStateFits(const CoopAutoResolveFight& fight, const CoopAutoResolveState& state) noexcept
{
	return fight.fight == state.fight && fight.mercs.size() == state.mercs.size() && fight.militia.size() == state.militia.size() &&
		fight.enemies.size() == state.enemies.size();
}

inline void WriteCoopAutoResolveSounds(CoopBookWriter& to, const CoopAutoResolveSounds& sounds)
{
	to.u64(sounds.fight); to.u32(sounds.newest);
	to.u16(static_cast<std::uint16_t>(sounds.sounds.size()));
	for (const auto& sound : sounds.sounds)
	{
		to.u32(sound.number); to.u8(static_cast<std::uint8_t>(sound.kind)); to.u16(sound.sound); to.u8(sound.cell); to.u8(sound.volume);
	}
}
inline bool ReadCoopAutoResolveSounds(CoopBookReader& from, CoopAutoResolveSounds& sounds)
{
	sounds = {};
	sounds.fight = from.u64(); sounds.newest = from.u32();
	const std::size_t count = from.count(9);
	if (!sounds.fight || count > MaximumCoopAutoResolveSounds) return false;
	sounds.sounds.resize(count);
	std::uint32_t last = 0;
	for (auto& sound : sounds.sounds)
	{
		sound.number = from.u32();
		if (!CoopAutoResolveDetail::ReadEnum(from, sound.kind)) return false;
		sound.sound = from.u16(); sound.cell = from.u8(); sound.volume = from.u8();
		if (sound.number <= last || sound.number > sounds.newest) return false;
		last = sound.number;
	}
	return from.done() && (sounds.sounds.empty() || last == sounds.newest);
}

inline void WriteCoopAutoResolveRequest(CoopBookWriter& to, CoopAutoResolveOrder order, const CoopAutoResolveRequest& request)
{
	to.u64(request.fight);
	if (order == CoopAutoResolveOrder::RetreatMerc) { to.u16(request.slot); to.u32(request.incarnation); }
	if (order == CoopAutoResolveOrder::Surrender) to.flag(request.yes);
}
inline bool ReadCoopAutoResolveRequest(CoopBookReader& from, CoopAutoResolveOrder order, CoopAutoResolveRequest& request) noexcept
{
	request = {};
	request.fight = from.u64();
	if (order == CoopAutoResolveOrder::RetreatMerc) { request.slot = from.u16(); request.incarnation = from.u32(); }
	if (order == CoopAutoResolveOrder::Surrender) request.yes = from.flag();
	return from.done() && request.fight != 0;
}

// Which sounds a client plays: each once, and after a new connection only those from now on.
class CoopAutoResolveSoundReader
{
public:
	// The sounds to play now, oldest first; none for a page that is not there (null).
	std::vector<CoopAutoResolveSound> take(const CoopAutoResolveSounds* page)
	{
		std::vector<CoopAutoResolveSound> now;
		if (!page) { fight_ = 0; heard_ = 0; return now; }
		if (page->fight != fight_)
		{
			fight_ = page->fight;
			heard_ = page->newest;
			return now;
		}
		for (const auto& sound : page->sounds)
			if (sound.number > heard_) now.push_back(sound);
		if (page->newest > heard_) heard_ = page->newest;
		return now;
	}

private:
	std::uint64_t fight_ = 0;
	std::uint32_t heard_ = 0;
};
}

#endif
