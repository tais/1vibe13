#ifndef MULTIPLAYER_COOP_SCENE_PLAYER_H
#define MULTIPLAYER_COOP_SCENE_PLAYER_H

#include "CoopScenes.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <limits>
#include <queue>
#include <utility>
#include <vector>

// Plays a CoopScene on a client, one beat after the other, by the client's own clock: who
// walks where, who is slapped, when the next line may be said. Knows nothing of pictures,
// voices or the world; its host has those.
namespace CoopSession
{
// The eight directions of the game, north first, clockwise.
inline constexpr std::array<std::int32_t, 8> CoopSceneColumnStep{0, 1, 1, 1, 0, -1, -1, -1};
inline constexpr std::array<std::int32_t, 8> CoopSceneRowStep{-1, -1, 0, 1, 1, 1, 0, -1};

// The shortest way over a square map, without the tile it starts on; empty when there is
// none. `open(from, direction)`: whether somebody can step from this tile that way.
inline std::vector<std::int32_t> CoopSceneRoute(std::int32_t from, std::int32_t to, std::int32_t side,
	const std::function<bool(std::int32_t, std::uint8_t)>& open)
{
	const std::int32_t tiles = side * side;
	if (side <= 0 || from < 0 || to < 0 || from >= tiles || to >= tiles || from == to) return {};
	constexpr std::uint32_t Unknown = (std::numeric_limits<std::uint32_t>::max)();
	std::vector<std::uint32_t> cost(static_cast<std::size_t>(tiles), Unknown);
	std::vector<std::int32_t> before(static_cast<std::size_t>(tiles), -1);
	using Entry = std::pair<std::uint32_t, std::int32_t>;
	std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> next;
	cost[static_cast<std::size_t>(from)] = 0;
	next.push({0, from});
	while (!next.empty())
	{
		const Entry now = next.top();
		next.pop();
		if (now.second == to) break;
		if (now.first != cost[static_cast<std::size_t>(now.second)]) continue;
		for (std::uint8_t direction = 0; direction < 8; ++direction)
		{
			const std::int32_t column = now.second % side + CoopSceneColumnStep[direction];
			const std::int32_t row = now.second / side + CoopSceneRowStep[direction];
			if (column < 0 || row < 0 || column >= side || row >= side || !open(now.second, direction)) continue;
			const std::int32_t tile = row * side + column;
			const std::uint32_t whole = now.first + (direction % 2 ? 14u : 10u);
			if (whole >= cost[static_cast<std::size_t>(tile)]) continue;
			cost[static_cast<std::size_t>(tile)] = whole;
			before[static_cast<std::size_t>(tile)] = now.second;
			next.push({whole, tile});
		}
	}
	std::vector<std::int32_t> route;
	if (cost[static_cast<std::size_t>(to)] == Unknown) return route;
	for (std::int32_t tile = to; tile != from; tile = before[static_cast<std::size_t>(tile)]) route.push_back(tile);
	std::reverse(route.begin(), route.end());
	return route;
}

inline std::uint8_t CoopSceneDirectionTo(std::int32_t from, std::int32_t to, std::int32_t side, std::uint8_t otherwise) noexcept
{
	if (side <= 0 || from < 0 || to < 0 || from == to) return otherwise;
	const std::int32_t columns = to % side - from % side, rows = to / side - from / side;
	const std::int32_t across = columns < 0 ? -columns : columns, down = rows < 0 ? -rows : rows;
	// Closer to a straight line than to a diagonal: straight.
	const std::int32_t column = across * 2 > down ? (columns > 0) - (columns < 0) : 0;
	const std::int32_t row = down * 2 > across ? (rows > 0) - (rows < 0) : 0;
	for (std::uint8_t direction = 0; direction < 8; ++direction)
		if (CoopSceneColumnStep[direction] == column && CoopSceneRowStep[direction] == row) return direction;
	return otherwise;
}

enum class CoopSceneMove : std::uint8_t { Stand = 0, Walk, Run, Slap, Slapped, Shoot, Falls, Punch, Struck };
inline constexpr bool CoopSceneTravels(CoopSceneMove move) noexcept
{
	return move == CoopSceneMove::Walk || move == CoopSceneMove::Run;
}
struct CoopSceneMotion
{
	// The pictures of one direction in their order; none: this body cannot do it.
	std::vector<std::uint16_t> pictures;
	std::uint32_t milliseconds = 100;
	// The picture at which the blow lands or the shot goes off.
	std::size_t lands = 0;
	// Walking and running: how far one picture carries, in tenths of a tile.
	float distance = 1.0f;
};
enum class CoopSceneSound : std::uint8_t { Slap, Shot, Punch };

class CoopSceneStageHost
{
public:
	virtual ~CoopSceneStageHost() = default;
	virtual CoopSceneMotion motion(std::uint8_t person, CoopSceneMove move) = 0;
	// Without the first tile; empty: there is no way. Nobody walks over the `taken` tiles.
	virtual std::vector<std::int32_t> route(std::int32_t from, std::int32_t to, const std::vector<std::int32_t>& taken) = 0;
	// False when there is neither a word nor a voice for it.
	virtual bool say(std::uint8_t person, std::uint16_t quote) = 0;
	// Whether that line still goes on.
	virtual bool talking() = 0;
	virtual void closePanel() = 0;
	virtual void sound(CoopSceneSound sound) = 0;
};

struct CoopScenePose
{
	CoopSceneMove move = CoopSceneMove::Stand;
	std::uint16_t picture = 0;
	std::uint8_t direction = 0;
	std::int32_t grid = -1;
	// In tenths of a tile, as the game counts.
	float x = 0, y = 0;
	bool gone = false, down = false;
	// Somebody shot them: their face shows it.
	bool shot = false;
};

class CoopScenePlayer
{
public:
	CoopScenePlayer(CoopSceneStageHost& host, const CoopScene& scene, std::uint64_t now, std::int32_t side = CoopSceneMapSide)
		: host_(host), side_(side), beats_(scene.beats), complete_(scene.complete)
	{
		for (std::size_t i = 0; i < scene.people.size(); ++i)
		{
			Person person;
			person.pose.direction = scene.people[i].direction;
			person.pose.gone = scene.people[i].grid < 0;
			place(person, scene.people[i].grid);
			people_.push_back(std::move(person));
			start(static_cast<std::uint8_t>(i), CoopSceneMove::Stand, now);
		}
	}

	// More of the same scene, after an answer.
	void follow(const CoopScene& scene)
	{
		if (scene.beats.size() < beats_.size()) return;
		beats_ = scene.beats;
		complete_ = scene.complete;
	}

	void advance(std::uint64_t now)
	{
		for (std::size_t i = 0; i < people_.size(); ++i) step(static_cast<std::uint8_t>(i), now);
		// Several beats may begin in one frame; what takes time stops the loop.
		while (at_ < beats_.size() && perform(beats_[at_], now))
		{
			++at_;
			approached_ = false;
		}
	}

	// The beat that waits for an answer.
	bool asking() const noexcept
	{
		return at_ < beats_.size() && beats_[at_].kind == CoopSceneBeatKind::Ask && at_ + 1 == beats_.size() && !complete_;
	}
	std::uint16_t beat() const noexcept { return static_cast<std::uint16_t>(at_); }
	bool over() const noexcept
	{
		if (at_ < beats_.size() || !complete_) return false;
		for (const Person& person : people_)
			if (busy(person)) return false;
		return true;
	}
	std::size_t size() const noexcept { return people_.size(); }
	const CoopScenePose& pose(std::size_t person) const noexcept { return people_[person].pose; }

private:
	struct Person
	{
		CoopScenePose pose;
		CoopSceneMotion motion;
		std::size_t frame = 0;
		std::uint64_t due = 0;
		std::vector<std::int32_t> way;
		std::size_t next = 0;
		// Whom this blow meets, once it lands.
		std::uint8_t target = CoopSceneNobody;
	};

	static bool busy(const Person& person) noexcept
	{
		return person.pose.move != CoopSceneMove::Stand && !person.pose.down;
	}

	void place(Person& person, std::int32_t grid) const noexcept
	{
		person.pose.grid = grid;
		if (grid < 0) return;
		person.pose.x = static_cast<float>(grid % side_ * 10 + 5);
		person.pose.y = static_cast<float>(grid / side_ * 10 + 5);
	}

	// False when this body has no pictures of it.
	bool start(std::uint8_t index, CoopSceneMove move, std::uint64_t now)
	{
		CoopSceneMotion motion = host_.motion(index, move);
		if (motion.pictures.empty()) return false;
		Person& person = people_[index];
		person.motion = std::move(motion);
		if (!person.motion.milliseconds) person.motion.milliseconds = 1;
		person.pose.move = move;
		person.frame = 0;
		person.pose.picture = person.motion.pictures[0];
		person.due = now + person.motion.milliseconds;
		return true;
	}

	void stand(std::uint8_t index, std::uint64_t now)
	{
		if (!start(index, CoopSceneMove::Stand, now)) people_[index].pose.move = CoopSceneMove::Stand;
	}

	void step(std::uint8_t index, std::uint64_t now)
	{
		// A machine that stood still for a while does not run through it all at once.
		if (now > people_[index].due + 1000) people_[index].due = now;
		while (now >= people_[index].due)
		{
			Person& person = people_[index];
			if (person.pose.down || person.motion.pictures.empty()) return;
			person.due += person.motion.milliseconds;
			if (CoopSceneTravels(person.pose.move) && !walk(index)) { stand(index, now); return; }
			const bool looped = person.pose.move == CoopSceneMove::Stand || CoopSceneTravels(person.pose.move);
			if (person.frame + 1 < person.motion.pictures.size()) ++person.frame;
			else if (looped) person.frame = 0;
			else if (person.pose.move == CoopSceneMove::Falls) { person.pose.down = true; return; }
			else
			{
				if (person.target != CoopSceneNobody) land(index, now);
				stand(index, now);
				return;
			}
			person.pose.picture = person.motion.pictures[person.frame];
			if (person.target != CoopSceneNobody && person.frame >= person.motion.lands) land(index, now);
		}
	}

	// One picture further along the way; false at its end.
	bool walk(std::uint8_t index)
	{
		Person& person = people_[index];
		float left = person.motion.distance > 0 ? person.motion.distance : 1.0f;
		while (person.next < person.way.size())
		{
			const std::int32_t tile = person.way[person.next];
			const float toX = static_cast<float>(tile % side_ * 10 + 5), toY = static_cast<float>(tile / side_ * 10 + 5);
			const float x = toX - person.pose.x, y = toY - person.pose.y;
			const float across = x < 0 ? -x : x, down = y < 0 ? -y : y;
			const float length = across > down ? across + down * 0.4142f : down + across * 0.4142f;
			if (length <= left)
			{
				place(person, tile);
				left -= length;
				++person.next;
				if (person.next < person.way.size())
					person.pose.direction = CoopSceneDirectionTo(tile, person.way[person.next], side_, person.pose.direction);
				continue;
			}
			person.pose.x += x * left / length;
			person.pose.y += y * left / length;
			// The tile under their feet, which the picture must stand on.
			person.pose.grid = static_cast<std::int32_t>(person.pose.y / 10) * side_ + static_cast<std::int32_t>(person.pose.x / 10);
			return true;
		}
		person.way.clear();
		person.next = 0;
		return false;
	}

	// Round the others where there is room, else straight on.
	std::vector<std::int32_t> route(std::uint8_t index, std::int32_t to)
	{
		std::vector<std::int32_t> taken;
		for (std::size_t i = 0; i < people_.size(); ++i)
			if (const CoopScenePose& pose = people_[i].pose; i != index && !pose.gone && !pose.down && pose.grid != to &&
				!CoopSceneTravels(pose.move)) taken.push_back(pose.grid);
		std::vector<std::int32_t> way = host_.route(people_[index].pose.grid, to, taken);
		if (way.empty() && !taken.empty()) way = host_.route(people_[index].pose.grid, to, {});
		return way;
	}

	// False: they are there at once, because this body cannot walk.
	bool setOff(std::uint8_t index, std::vector<std::int32_t> way, CoopSceneMove move, std::uint64_t now)
	{
		Person& person = people_[index];
		const std::int32_t end = way.back();
		if (!start(index, move, now) && (move != CoopSceneMove::Run || !start(index, CoopSceneMove::Walk, now)))
		{
			place(person, end);
			return false;
		}
		person.pose.direction = CoopSceneDirectionTo(person.pose.grid, way[0], side_, person.pose.direction);
		person.way = std::move(way);
		person.next = 0;
		return true;
	}

	// Stock's people walk up to the one they hit. True while they are on the way.
	bool approach(std::uint8_t index, std::uint8_t target, std::uint64_t now)
	{
		const std::int32_t from = people_[index].pose.grid, to = people_[target].pose.grid;
		if (from < 0 || to < 0) return false;
		const std::int32_t columns = to % side_ - from % side_, rows = to / side_ - from / side_;
		if (columns >= -1 && columns <= 1 && rows >= -1 && rows <= 1) return false;
		std::vector<std::int32_t> way = route(index, to);
		if (way.size() < 2) return false;
		way.pop_back();
		return setOff(index, std::move(way), CoopSceneMove::Walk, now);
	}

	void land(std::uint8_t index, std::uint64_t now)
	{
		Person& person = people_[index];
		const std::uint8_t target = person.target;
		person.target = CoopSceneNobody;
		const CoopSceneMove move = person.pose.move;
		host_.sound(move == CoopSceneMove::Slap ? CoopSceneSound::Slap : move == CoopSceneMove::Shoot ? CoopSceneSound::Shot :
			CoopSceneSound::Punch);
		if (people_[target].pose.gone || people_[target].pose.down) return;
		if (move == CoopSceneMove::Shoot) people_[target].pose.shot = true;
		(void)start(target, move == CoopSceneMove::Slap ? CoopSceneMove::Slapped : move == CoopSceneMove::Shoot ?
			CoopSceneMove::Falls : CoopSceneMove::Struck, now);
	}

	// True once the beat is through and the next one may begin.
	bool perform(const CoopSceneBeat& beat, std::uint64_t now)
	{
		Person& person = people_[beat.person];
		if (began_)
		{
			// A line or a blow under way.
			if (beat.kind == CoopSceneBeatKind::Say ? host_.talking() :
				busy(person) || (beat.other != CoopSceneNobody && busy(people_[beat.other]))) return false;
			began_ = false;
			return true;
		}
		if (beat.kind == CoopSceneBeatKind::ClosePanel) { host_.closePanel(); return true; }
		// More beats come only with the answer.
		if (beat.kind == CoopSceneBeatKind::Ask) return at_ + 1 < beats_.size() || complete_;
		// Nobody speaks, turns or strikes on the way.
		if (busy(person)) return false;
		switch (beat.kind)
		{
			case CoopSceneBeatKind::Say:
				began_ = host_.say(beat.person, beat.quote);
				return !began_;
			case CoopSceneBeatKind::Walk:
			case CoopSceneBeatKind::Run:
			{
				if (person.pose.gone || person.pose.down || person.pose.grid == beat.grid) return true;
				std::vector<std::int32_t> way = route(beat.person, beat.grid);
				if (way.empty()) place(person, beat.grid);
				else (void)setOff(beat.person, std::move(way), beat.kind == CoopSceneBeatKind::Run ? CoopSceneMove::Run :
					CoopSceneMove::Walk, now);
				return true;
			}
			case CoopSceneBeatKind::Turn:
				person.pose.direction = beat.direction;
				return true;
			case CoopSceneBeatKind::Leave:
				person.pose.gone = true;
				return true;
			case CoopSceneBeatKind::Slap:
			case CoopSceneBeatKind::Shoot:
			case CoopSceneBeatKind::Punch:
			{
				if (beat.other == CoopSceneNobody || people_[beat.other].pose.gone || person.pose.gone) return true;
				if (busy(people_[beat.other])) return false;
				if (!approached_)
				{
					approached_ = true;
					host_.closePanel();
					if (beat.kind == CoopSceneBeatKind::Punch && approach(beat.person, beat.other, now)) return false;
				}
				person.pose.direction = CoopSceneDirectionTo(person.pose.grid, people_[beat.other].pose.grid, side_, person.pose.direction);
				person.target = beat.other;
				if (!start(beat.person, beat.kind == CoopSceneBeatKind::Slap ? CoopSceneMove::Slap :
					beat.kind == CoopSceneBeatKind::Shoot ? CoopSceneMove::Shoot : CoopSceneMove::Punch, now))
				{
					// The blow is heard, at least.
					person.target = CoopSceneNobody;
					if (beat.kind == CoopSceneBeatKind::Shoot) people_[beat.other].pose.shot = true;
					host_.sound(beat.kind == CoopSceneBeatKind::Slap ? CoopSceneSound::Slap :
						beat.kind == CoopSceneBeatKind::Shoot ? CoopSceneSound::Shot : CoopSceneSound::Punch);
					return true;
				}
				began_ = true;
				return false;
			}
			default: return true;
		}
	}

	CoopSceneStageHost& host_;
	std::int32_t side_;
	std::vector<CoopSceneBeat> beats_;
	bool complete_ = true, began_ = false;
	// Whoever strikes now has come up to the other one.
	bool approached_ = false;
	std::size_t at_ = 0;
	std::vector<Person> people_;
};
}

#endif
