#include "CoopLandingShow.h"
#include "CoopScenePlayer.h"
#include "CoopSceneScript.h"

#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <tuple>

using namespace CoopSession;
namespace
{
int failures = 0;
void Check(int line, bool passed, const char* what)
{
	if (passed) return;
	++failures;
	std::printf("FAIL %d: %s\n", line, what);
}
#define CHECK(...) Check(__LINE__, __VA_ARGS__)

constexpr std::uint8_t Queen = 75, Elliot = 135, Joe = 79, Merc = 3;

template <class Value, class Write>
std::vector<std::uint8_t> Bytes(const Value& value, Write write)
{
	CoopBookWriter writer;
	write(writer, value);
	return writer.bytes();
}
bool Reads(const std::vector<std::uint8_t>& bytes, CoopScene& scene)
{
	CoopBookReader reader(bytes);
	return ReadCoopScene(reader, scene);
}

CoopScenePerson Person(std::uint8_t profile, std::int32_t grid)
{
	CoopScenePerson person;
	person.profile = profile;
	person.voice = profile;
	person.grid = grid;
	return person;
}
CoopScene Room()
{
	CoopScene scene;
	scene.number = 0x123456789ABCull;
	scene.kind = CoopSceneKind::Meanwhile;
	scene.stage = CoopSceneStage::Asked;
	scene.scene = 7;
	scene.light = 6;
	scene.camera = 12248;
	scene.map = "p3_m.dat";
	scene.people = {Person(Queen, 12239), Person(Elliot, 12249)};
	scene.people[0].name = L"Deidranna";
	scene.people[1].palettes = {1, 2, 3, 4};
	scene.people[1].face.family = 1;
	scene.people[1].face.index = 135;
	scene.people[1].face.blinkEvery = 3000;
	scene.people[1].face.bigSpots.mouthY = 60;
	scene.people[1].shotVariant = 'e';
	scene.lampShapes = {{'L', '-', 'R', '0', '3', '.', 'L', 'H', 'T'}, {'L', '-', 'R', '0', '5', '.', 'L', 'H', 'T'}};
	scene.lamps = {{80, 76, 0, false}, {159, 0, 1, false}};
	scene.people[1].files = CoopSceneVoice::Merc;
	CoopSceneBeat say;
	say.kind = CoopSceneBeatKind::Say;
	say.quote = 4;
	CoopSceneBeat slap;
	slap.kind = CoopSceneBeatKind::Slap;
	slap.other = 1;
	scene.beats = {say, slap};
	return scene;
}

void Pages()
{
	const CoopScene scene = Room();
	const auto bytes = Bytes(scene, WriteCoopScene);
	CoopScene read;
	CHECK(Reads(bytes, read) && read.number == scene.number && read.people.size() == 2 && read.beats.size() == 2 &&
		read.people[0].name == L"Deidranna" && read.people[1].palettes == scene.people[1].palettes &&
		read.people[1].files == CoopSceneVoice::Merc && read.beats[1].other == 1 && read.beats[0].quote == 4 &&
		read.people[1].face == scene.people[1].face && read.people[1].shotVariant == 'e' && read.film &&
		read.lampShapes == scene.lampShapes && read.lamps == scene.lamps && read.map == scene.map && read.camera == scene.camera && read.complete && !read.othersWatch &&
		Bytes(read, WriteCoopScene) == bytes, "a scene arrives as it was sent");
	bool shorter = false;
	for (std::size_t size = 0; size < bytes.size(); ++size)
		shorter = shorter || Reads(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + size), read);
	CHECK(!shorter, "a cut-off scene is refused");
	auto longer = bytes;
	longer.push_back(0);
	CHECK(!Reads(longer, read), "a scene with something behind it is refused");
	// Whatever a byte becomes, the reader gives back a scene that may be played or none.
	bool safe = true;
	for (std::size_t at = 0; at < bytes.size(); ++at)
		for (const int value : {0, 1, 127, 255})
		{
			auto broken = bytes;
			broken[at] = static_cast<std::uint8_t>(value);
			CoopScene other;
			if (Reads(broken, other) && !ValidCoopScene(other)) safe = false;
		}
	CHECK(safe, "no damaged scene gets through");

	const auto refused = [](auto change) {
		CoopScene broken = Room();
		change(broken);
		CoopScene ignored;
		return !ValidCoopScene(broken) && !Reads(Bytes(broken, WriteCoopScene), ignored);
	};
	CHECK(refused([](CoopScene& s) { s.map = "..\\saves\\a.dat"; }), "a map outside its folder is refused");
	CHECK(refused([](CoopScene& s) { s.map = "p3.exe"; }), "only a map is a map");
	CHECK(refused([](CoopScene& s) { s.beats[0].person = 2; }), "nobody speaks who is not there");
	CHECK(refused([](CoopScene& s) { s.beats[1].other = CoopSceneNobody; }), "a slap needs somebody");
	CHECK(refused([](CoopScene& s) { s.beats[1].other = 0; }), "nobody slaps themselves");
	CHECK(refused([](CoopScene& s) { s.people[0].grid = CoopSceneMapSide * CoopSceneMapSide; }), "a place outside the map is refused");
	CHECK(refused([](CoopScene& s) { s.complete = false; }), "only a question waits for more");
	CHECK(refused([](CoopScene& s) { s.light = 0; }), "a light the game does not have is refused");
	CHECK(refused([](CoopScene& s) { s.lamps[1].shape = 2; }), "a lamp without a shape is refused");
	CHECK(refused([](CoopScene& s) { s.lamps[0].row = CoopSceneMapSide; }), "a lamp outside the map is refused");
	CHECK(refused([](CoopScene& s) { s.lampShapes[0][1] = '\\'; }), "a lamp's file outside its folder is refused");
	CHECK(refused([](CoopScene& s) { s.lamps.assign(MaximumCoopSceneLamps + 1, s.lamps[0]); }), "a room has only so many lamps");
	CHECK(refused([](CoopScene& s) { s.people[1].face.family = 3; }), "a face from nowhere is refused");
	CHECK(refused([](CoopScene& s) { s.people[1].shotVariant = '.'; }), "a face has a letter or none");
	{
		// The most the server may ever send fits on one page.
		CoopScene most = Room();
		most.lampShapes.assign(MaximumCoopLampShapes, most.lampShapes[0]);
		most.lamps.assign(MaximumCoopSceneLamps, most.lamps[0]);
		most.beats.assign(MaximumCoopSceneBeats, most.beats[0]);
		most.people.assign(MaximumCoopScenePeople, most.people[1]);
		for (CoopScenePerson& person : most.people) person.name.assign(MaximumCoopSceneName, L'W');
		const auto big = Bytes(most, WriteCoopScene);
		CoopScene again;
		CHECK(ValidCoopScene(most) && big.size() <= MaximumCoopBookPageBytes && Reads(big, again), "the biggest scene fits on a page");
	}
	CHECK(refused([](CoopScene& s) { s.beats.clear(); }), "a scene without a beat is none");
	CHECK(refused([](CoopScene& s) { s.beats.assign(MaximumCoopSceneBeats + 1, s.beats[0]); }), "a scene has an end");

	CoopLanding landing;
	landing.number = 9;
	landing.worldGeneration = 4;
	landing.grid = 8000;
	landing.direction = 4;
	landing.mercs = {{1, 1}, {2, 7}};
	const auto down = Bytes(landing, WriteCoopLanding);
	CoopLanding arrived;
	{
		CoopBookReader reader(down);
		CHECK(ReadCoopLanding(reader, arrived) && arrived.mercs == landing.mercs && arrived.grid == 8000 && arrived.direction == 4,
			"a landing arrives as it was sent");
	}
	landing.mercs = {{1, 1}, {1, 1}};
	CHECK(!ValidCoopLanding(landing), "nobody comes down twice");
	{
		auto many = down;
		many[21] = 255;
		many[22] = 255;
		CoopBookReader reader(many);
		CHECK(!ReadCoopLanding(reader, arrived), "more mercs than there are bytes");
	}
	CoopPicture picture;
	picture.number = 5;
	picture.kind = CoopPictureKind::Brothel;
	const auto smile = Bytes(picture, WriteCoopPicture);
	{
		CoopBookReader reader(smile);
		CoopPicture seen;
		CHECK(ReadCoopPicture(reader, seen) && seen.number == 5, "a picture arrives");
		auto other = smile;
		other.back() = 2;
		CoopBookReader strange(other);
		CHECK(!ReadCoopPicture(strange, seen), "a picture nobody knows is refused");
	}
	CoopBoxing match{3, 4, 2}, bout;
	const auto ring = Bytes(match, WriteCoopBoxing);
	{
		CoopBookReader reader(ring);
		CHECK(ReadCoopBoxing(reader, bout) && bout.worldGeneration == 3 && bout.state == 4 && bout.bells == 2, "a match arrives");
	}
	CoopSceneAnswer answer{77, 12, CoopSceneChoice::Lie}, heard;
	auto words = Bytes(answer, WriteCoopSceneAnswer);
	{
		CoopBookReader reader(words);
		CHECK(ReadCoopSceneAnswer(reader, heard) && heard.number == 77 && heard.beat == 12 && heard.choice == CoopSceneChoice::Lie,
			"an answer arrives");
		words.back() = 3;
		CoopBookReader strange(words);
		CHECK(!ReadCoopSceneAnswer(strange, heard), "a fourth answer is refused");
	}
}

// Scripts made up here.
struct Host final : CoopSceneHost
{
	std::map<std::pair<int, int>, CoopSceneRecord> lines;
	std::map<std::pair<int, int>, std::uint8_t> approaches;
	std::map<std::pair<int, int>, std::uint16_t> needs;
	std::map<int, CoopSceneDecision> actions;

	const CoopSceneRecord* record(std::uint8_t profile, std::uint8_t index) override
	{
		const auto found = lines.find({profile, index});
		return found == lines.end() ? nullptr : &found->second;
	}
	bool allows(std::uint8_t profile, std::uint8_t index, std::uint8_t approach, const std::set<std::uint16_t>& facts) override
	{
		const auto wanted = approaches.find({profile, index});
		if ((wanted == approaches.end() ? CoopSceneScript::Triggered : wanted->second) != approach) return false;
		const auto need = needs.find({profile, index});
		return need == needs.end() || facts.count(need->second);
	}
	CoopSceneDecision decide(std::uint8_t, std::uint16_t action) override
	{
		const auto found = actions.find(action);
		return found == actions.end() ? CoopSceneDecision{} : found->second;
	}
	CoopSceneRecord& line(int profile, int index, int quote, int quotes = 1)
	{
		CoopSceneRecord& made = lines[{profile, index}];
		made.quote = static_cast<std::uint8_t>(quote);
		made.quotes = static_cast<std::uint8_t>(quotes);
		made.once = true;
		return made;
	}
};
void Then(CoopSceneRecord& line, std::uint8_t who, std::uint8_t record) { line.triggers = who; line.triggerRecord = record; }
CoopSceneDecision Does(CoopSceneAction action, std::uint8_t value = 0)
{
	CoopSceneDecision decision;
	decision.action = action;
	decision.value = value;
	return decision;
}
std::string Told(const CoopSceneScript& script)
{
	std::string told;
	for (const CoopSceneBeat& beat : script.beats())
	{
		static constexpr char Letters[] = "?swtlhpgcar";
		told += Letters[static_cast<std::size_t>(beat.kind)];
		told += std::to_string(beat.person);
		if (beat.kind == CoopSceneBeatKind::Say) told += "." + std::to_string(beat.quote);
		told += ' ';
	}
	return told;
}

void Scripts()
{
	const std::vector<CoopScenePerson> people{Person(Queen, 100), Person(Elliot, 200), Person(Joe, 300), Person(Merc, 400)};
	CoopSceneRoles roles;
	roles.queen = Queen;
	roles.elliot = Elliot;
	roles.joe = Joe;
	roles.prisoners = {CoopSceneNobody, 3, CoopSceneNobody};
	{
		// He comes in, stops before her, she slaps him, and only then goes on.
		Host host;
		host.actions[30] = Does(CoopSceneAction::Slap);
		host.actions[170] = Does(CoopSceneAction::End);
		CoopSceneRecord& comes = host.line(Elliot, 0, 1);
		comes.walksTo = 150;
		CoopSceneRecord& stands = host.line(Elliot, 1, 2, 2);
		stands.neededGrid = 150;
		Then(stands, Queen, 0);
		host.line(Queen, 0, 7).action = -30;
		CoopSceneRecord& after = host.line(Queen, 1, 8);
		after.action = -170;
		Then(after, Elliot, 2);
		host.approaches[{Queen, 1}] = CoopSceneScript::Slapped;
		host.line(Elliot, 2, 9);
		CoopSceneScript script(host, people, roles);
		CHECK(script.run(Elliot, 0), "a scene runs");
		CHECK(Told(script) == "s1.1 w1 s1.2 s1.3 s0.7 l0 s0.8 ", "in stock's order, and the end is the end");
	}
	{
		// A line is said once; what was said before opens another one.
		Host host;
		CoopSceneRecord& first = host.line(Queen, 0, 1);
		first.setsFact = 55;
		Then(first, 1, 1);
		Then(host.line(Queen, 1, 2), 1, 0);
		host.needs[{Queen, 1}] = 55;
		CoopSceneScript script(host, people, roles);
		CHECK(script.run(Queen, 0) && Told(script) == "s0.1 s0.2 ", "nobody repeats themselves");
		Host closed;
		closed.line(Queen, 1, 2);
		closed.needs[{Queen, 1}] = 55;
		CoopSceneScript silent(closed, people, roles);
		CHECK(!silent.run(Queen, 1), "a scene in which nobody speaks is none");
	}
	{
		// Two who send each other round for ever.
		Host host;
		CoopSceneRecord& ping = host.line(Queen, 0, 1);
		ping.once = false;
		Then(ping, Elliot, 0);
		CoopSceneRecord& pong = host.line(Elliot, 0, 1);
		pong.once = false;
		Then(pong, Queen, 0);
		CoopSceneScript script(host, people, roles);
		CHECK(!script.run(Queen, 0), "a scene without an end is not shown");
	}
	{
		// She asks; the beats stop there until somebody answers.
		Host host;
		host.actions[221] = Does(CoopSceneAction::Ask);
		host.actions[33] = Does(CoopSceneAction::Punch, 1);
		host.line(Queen, 0, 1).action = -221;
		host.line(Queen, 1, 11);
		host.line(Queen, 2, 12);
		host.line(Queen, 3, 13);
		Then(host.line(Queen, 4, 14), Joe, 0);
		host.line(Joe, 0, 20).action = -33;
		host.line(Joe, 1, 21);
		host.approaches[{Joe, 1}] = CoopSceneScript::FirstPunch + 1;
		for (const auto& [choice, believed, told] : {std::tuple(CoopSceneChoice::Yes, false, "s0.1 a0 s0.11 "),
			std::tuple(CoopSceneChoice::No, false, "s0.1 a0 s0.12 "), std::tuple(CoopSceneChoice::Lie, false, "s0.1 a0 s0.13 "),
			std::tuple(CoopSceneChoice::Lie, true, "s0.1 a0 s0.14 s2.20 p2 s2.21 ")})
		{
			CoopSceneScript script(host, people, roles);
			CHECK(script.run(Queen, 0) && script.asking() && Told(script) == "s0.1 a0 ", "she waits for an answer");
			CHECK(script.answer(choice, believed) && !script.asking() && Told(script) == told, "and goes on with it");
			CHECK(!script.answer(choice, believed), "a second answer is none");
		}
	}
	{
		// Elliot hits nobody who is down; Joe does not care.
		Host host;
		host.actions[36] = Does(CoopSceneAction::PunchFirst);
		host.line(Elliot, 0, 1).action = -36;
		host.line(Joe, 0, 2).action = -36;
		CoopSceneRoles down = roles;
		down.prisoners = {3, 3, CoopSceneNobody};
		down.awake = {false, false, false};
		CoopSceneScript elliot(host, people, down), joe(host, people, down);
		CHECK(elliot.run(Elliot, 0) && Told(elliot) == "s1.1 ", "Elliot leaves the unconscious alone");
		CHECK(joe.run(Joe, 0) && Told(joe) == "s2.2 p2 ", "Joe does not");
		down.awake[1] = true;
		CoopSceneScript second(host, people, down);
		CHECK(second.run(Elliot, 0) && Told(second) == "s1.1 p1 ", "Elliot takes the one who stands");
	}
	{
		// Whoever starts to run runs from then on, and walks again once told.
		Host host;
		host.actions[60] = Does(CoopSceneAction::Pace, 1);
		host.actions[61] = Does(CoopSceneAction::Pace, 0);
		CoopSceneRecord& starts = host.line(Joe, 0, 1);
		starts.action = -60;
		starts.walksTo = 310;
		Then(starts, Elliot, 0);
		CoopSceneRecord& walks = host.line(Elliot, 0, 2);
		walks.walksTo = 210;
		Then(walks, Joe, 1);
		CoopSceneRecord& stops = host.line(Joe, 1, 3);
		stops.action = -61;
		stops.walksTo = 320;
		CoopSceneScript script(host, people, roles);
		CHECK(script.run(Joe, 0) && Told(script) == "s2.1 r2 s1.2 w1 s2.3 w2 ", "one runs, the other walks");
	}
	{
		// Stock's late actions come before the words.
		Host host;
		host.actions[501] = Does(CoopSceneAction::Turn, 3);
		host.line(Queen, 0, 1).action = -501;
		CoopSceneScript script(host, people, roles);
		CHECK(script.run(Queen, 0) && Told(script) == "t0 s0.1 " && script.beats()[0].direction == 3, "they turn, then speak");
	}
}

// What the player's host was asked for, in its order.
struct Watching final : CoopSceneStageHost
{
	std::string told;
	bool speaks = false, silent = false, still = false, blocked = false, narrow = false;
	CoopSceneMotion motion(std::uint8_t, CoopSceneMove move) override
	{
		CoopSceneMotion motion;
		motion.milliseconds = 100;
		if (still && move != CoopSceneMove::Stand) return motion;
		motion.pictures = {0, 1, 2, 3};
		if (move == CoopSceneMove::Slap) { motion.pictures = {10, 11, 12, 13}; motion.lands = 2; }
		if (move == CoopSceneMove::Slapped) motion.pictures = {20, 21, 22, 23, 24, 25};
		motion.distance = 5.0f;
		return motion;
	}
	std::vector<std::int32_t> route(std::int32_t from, std::int32_t to, const std::vector<std::int32_t>& taken) override
	{
		if (blocked || (narrow && !taken.empty())) return {};
		return CoopSceneRoute(from, to, CoopSceneMapSide, [&taken](std::int32_t tile, std::uint8_t direction) {
			const std::int32_t next = tile + CoopSceneColumnStep[direction] + CoopSceneRowStep[direction] * CoopSceneMapSide;
			return std::find(taken.begin(), taken.end(), next) == taken.end();
		});
	}
	bool say(std::uint8_t person, std::uint16_t quote) override
	{
		told += "s" + std::to_string(person) + "." + std::to_string(quote) + " ";
		speaks = !silent;
		return speaks;
	}
	bool talking() override { return speaks; }
	void closePanel() override { told += "c "; }
	void sound(CoopSceneSound sound) override { told += sound == CoopSceneSound::Slap ? "slap " : sound == CoopSceneSound::Shot ? "shot " : "punch "; }
};
CoopSceneBeat Beat(CoopSceneBeatKind kind, std::uint8_t person, std::int32_t value = 0, std::uint8_t other = CoopSceneNobody)
{
	CoopSceneBeat beat;
	beat.kind = kind;
	beat.person = person;
	beat.other = other;
	if (kind == CoopSceneBeatKind::Walk || kind == CoopSceneBeatKind::Run) beat.grid = value;
	else if (kind == CoopSceneBeatKind::Turn) beat.direction = static_cast<std::uint8_t>(value);
	else beat.quote = static_cast<std::uint16_t>(value);
	return beat;
}

void Playing()
{
	constexpr std::int32_t Side = CoopSceneMapSide, Corner = 100 * Side + 50;
	// Round a wall: from the left of column 52 to its right, over the row where it ends.
	const auto wall = [](std::int32_t from, std::uint8_t direction) {
		const std::int32_t column = from % Side + CoopSceneColumnStep[direction], row = from / Side + CoopSceneRowStep[direction];
		return column != 52 || row >= 104;
	};
	const auto way = CoopSceneRoute(Corner, Corner + 4, Side, wall);
	bool crossed = false, through = false;
	std::int32_t last = Corner;
	bool joined = true;
	for (const std::int32_t tile : way)
	{
		const std::int32_t columns = tile % Side - last % Side, rows = tile / Side - last / Side;
		joined = joined && columns >= -1 && columns <= 1 && rows >= -1 && rows <= 1 && tile != last;
		if (tile % Side == 52) (tile / Side >= 104 ? crossed : through) = true;
		last = tile;
	}
	CHECK(joined && crossed && !through && last == Corner + 4, "they walk round a wall");
	CHECK(CoopSceneRoute(Corner, Corner + 4, Side, [](std::int32_t, std::uint8_t) { return false; }).empty() &&
		CoopSceneRoute(Corner, Side * Side, Side, wall).empty(), "no way is no way");
	CHECK(CoopSceneDirectionTo(Corner, Corner - Side, Side, 9) == 0 && CoopSceneDirectionTo(Corner, Corner + 1, Side, 9) == 2 &&
		CoopSceneDirectionTo(Corner, Corner + Side + 1, Side, 9) == 3 && CoopSceneDirectionTo(Corner, Corner - 7, Side, 9) == 6 &&
		CoopSceneDirectionTo(Corner, Corner, Side, 5) == 5, "they look where they should");

	CoopScene scene = Room();
	scene.people[0].grid = Corner;
	scene.people[1].grid = Corner + 6;
	scene.people[0].direction = 1;
	const std::int32_t before = Corner + 1;
	{
		// He walks while she speaks, stops beside her, and is slapped.
		scene.beats = {Beat(CoopSceneBeatKind::Walk, 1, before), Beat(CoopSceneBeatKind::Say, 0, 3), Beat(CoopSceneBeatKind::Say, 1, 4),
			Beat(CoopSceneBeatKind::Slap, 0, 0, 1), Beat(CoopSceneBeatKind::Say, 0, 5)};
		Watching host;
		CoopScenePlayer player(host, scene, 1000);
		std::uint64_t now = 1000;
		player.advance(now);
		CHECK(host.told == "s0.3 " && player.pose(1).move == CoopSceneMove::Walk && player.pose(1).direction == 6, "she speaks while he walks");
		host.speaks = false;
		now += 100;
		player.advance(now);
		CHECK(host.told == "s0.3 " && player.pose(1).x < (Corner + 6) % Side * 10 + 5 && player.pose(1).grid >= before,
			"he does not speak on the way");
		for (int i = 0; i < 20; ++i) player.advance(now += 100);
		CHECK(host.told == "s0.3 s1.4 " && player.pose(1).grid == before && player.pose(1).move == CoopSceneMove::Stand,
			"he speaks once he stands");
		host.speaks = false;
		player.advance(now += 10);
		CHECK(player.pose(0).move == CoopSceneMove::Slap && player.pose(0).direction == 2 && player.pose(1).move == CoopSceneMove::Stand &&
			host.told == "s0.3 s1.4 c ", "she turns to him and lifts her hand");
		player.advance(now += 100);
		CHECK(player.pose(0).picture == 11 && player.pose(1).move == CoopSceneMove::Stand, "not yet");
		player.advance(now += 100);
		CHECK(player.pose(1).move == CoopSceneMove::Slapped && host.told == "s0.3 s1.4 c slap ", "it lands when it lands");
		player.advance(now += 250);
		CHECK(player.pose(0).move == CoopSceneMove::Stand && host.told == "s0.3 s1.4 c slap " && !player.over(), "she waits until he is over it");
		for (int i = 0; i < 6; ++i) player.advance(now += 100);
		CHECK(host.told == "s0.3 s1.4 c slap s0.5 " && !player.over(), "and goes on");
		host.speaks = false;
		player.advance(now += 100);
		CHECK(player.over(), "the scene has an end");
	}
	{
		// Neither words nor pictures: the scene does not stand still for it.
		scene.beats = {Beat(CoopSceneBeatKind::Walk, 1, before), Beat(CoopSceneBeatKind::Say, 0, 3), Beat(CoopSceneBeatKind::Slap, 0, 0, 1),
			Beat(CoopSceneBeatKind::Turn, 0, 6), Beat(CoopSceneBeatKind::Leave, 1)};
		Watching host;
		host.silent = host.still = true;
		CoopScenePlayer player(host, scene, 1);
		player.advance(2);
		CHECK(player.over() && host.told == "s0.3 c slap " && player.pose(1).gone && player.pose(1).grid == before &&
			player.pose(0).direction == 6, "what cannot be shown is passed over");
		Watching walled;
		walled.blocked = walled.silent = true;
		scene.beats.resize(1);
		CoopScenePlayer jump(walled, scene, 1);
		jump.advance(2);
		CHECK(jump.over() && jump.pose(1).grid == before, "without a way they are simply there");
	}
	{
		// Shot: they stay down.
		scene.beats = {Beat(CoopSceneBeatKind::Shoot, 0, 0, 1)};
		Watching host;
		CoopScenePlayer player(host, scene, 1);
		for (std::uint64_t now = 1; now < 2000; now += 50) player.advance(now);
		CHECK(player.over() && player.pose(1).down && player.pose(1).shot && !player.pose(0).shot && host.told == "c shot ",
			"who is shot stays down, and it shows");
	}
	{
		// A fist reaches no further than the next tile: they walk up, once, and hit.
		scene.beats = {Beat(CoopSceneBeatKind::Punch, 0, 0, 1), Beat(CoopSceneBeatKind::Say, 0, 9)};
		Watching host;
		CoopScenePlayer player(host, scene, 1);
		player.advance(1);
		CHECK(player.pose(0).move == CoopSceneMove::Walk && host.told == "c ", "too far away for a punch");
		std::uint64_t now = 1;
		for (; now < 20000 && player.pose(0).move != CoopSceneMove::Punch; now += 50) player.advance(now);
		CHECK(player.pose(0).move == CoopSceneMove::Punch && player.pose(0).grid == Corner + 5 && player.pose(0).direction == 2 &&
			player.pose(1).grid == Corner + 6, "they stand beside them now");
		for (const std::uint64_t end = now + 2000; now < end; now += 50) player.advance(now);
		CHECK(host.told == "c punch s0.9 ", "one blow, and on it goes");
		Watching walled;
		walled.blocked = walled.silent = true;
		CoopScenePlayer reach(walled, scene, 1);
		for (now = 1; now < 3000; now += 50) reach.advance(now);
		CHECK(reach.over() && walled.told == "c punch s0.9 " && reach.pose(0).grid == Corner, "without a way they hit from where they are");
	}
	{
		// Somebody stands in the way: round them, or straight on where there is no room.
		CoopScene crowd = scene;
		crowd.people.push_back(Person(Joe, Corner + 3));
		crowd.beats = {Beat(CoopSceneBeatKind::Run, 0, Corner + 5)};
		for (const bool narrow : {false, true})
		{
			Watching host;
			host.narrow = narrow;
			CoopScenePlayer player(host, crowd, 1);
			player.advance(1);
			CHECK(player.pose(0).move == CoopSceneMove::Run, "they run");
			bool over = false;
			for (std::uint64_t now = 1; now < 20000; now += 50)
			{
				player.advance(now);
				over = over || player.pose(0).grid == Corner + 3;
			}
			CHECK(player.over() && player.pose(0).grid == Corner + 5 && over == narrow, "nobody walks through anybody who can be passed");
		}
	}
	{
		// A question holds the scene until the server has the answer.
		scene.beats = {Beat(CoopSceneBeatKind::Say, 0, 1), Beat(CoopSceneBeatKind::Ask, 0)};
		scene.complete = false;
		Watching host;
		host.silent = true;
		CoopScenePlayer player(host, scene, 1);
		player.advance(2);
		CHECK(player.asking() && player.beat() == 1 && !player.over(), "she waits");
		scene.beats.push_back(Beat(CoopSceneBeatKind::Say, 0, 2));
		scene.complete = true;
		player.follow(scene);
		player.advance(3);
		CHECK(!player.asking() && player.over() && host.told == "s0.1 s0.2 ", "and hears the answer");
	}
}

// Stock's helicopter script, as a function of time.
void Landings()
{
	CHECK(CoopLandingShow().at(0).over, "nobody aboard, no helicopter");
	const CoopLandingShow two(2, 0, 1000);
	CoopLandingMoment moment = two.at(0);
	CHECK(!moment.over && !moment.helicopter && moment.volume == 0, "first it is only heard");
	moment = two.at(2900);
	CHECK(!moment.helicopter && moment.volume == 127, "louder and louder");
	moment = two.at(3000);
	CHECK(moment.helicopter && moment.x == -20 && moment.y == -100 && moment.height == 0, "it comes from the north");
	moment = two.at(5999);
	CHECK(moment.x == -20 && moment.y == 12 && moment.height == 0, "over the place");
	moment = two.at(8900);
	CHECK(moment.y == 12 && moment.height == -29, "and down");
	CHECK(two.drops(0) == 9000 && two.drops(1) == 9000, "both take a rope at once");
	moment = two.at(9500);
	CHECK(moment.helicopter && moment.height == -28.75, "it does not hang still");
	moment = two.at(10300);
	CHECK(moment.y == 12 && moment.height == -30, "the last one is down, up it goes");
	moment = two.at(14300);
	CHECK(moment.y == 72 && moment.height == 0, "and away, faster than it came");
	moment = two.at(16300);
	CHECK(!moment.helicopter && moment.volume == 127 && !moment.over, "out of sight");
	moment = two.at(19400);
	CHECK(moment.volume == 122, "then out of hearing");
	CHECK(two.length() == 21900 && two.at(21900).over && !two.at(21899).over, "then it is over");
	const CoopLandingShow seven(7, 6, 1000);
	CHECK(seven.drops(2) == 9000 && seven.drops(3) == 10100 && seven.drops(6) == 26400, "three ropes, six seats, then once more");
	moment = seven.at(18000);
	CHECK(!moment.helicopter && !moment.over && moment.volume == 127, "it comes back for the seventh");
	CHECK(seven.at(20400).x == -100 && seven.at(20400).y == -20, "from the west");
	const CoopLandingShow south(1, 4, 1000), east(1, 2, 1000);
	CHECK(south.at(3100).y == 96 && east.at(3100).x == 96 && east.at(3100).y == 19, "from every side");
}
}

int main()
{
	Pages();
	Scripts();
	Playing();
	Landings();
	if (!failures) std::puts("scenes: all checks passed");
	return failures ? 1 : 0;
}
