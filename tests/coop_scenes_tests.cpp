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
		read.map == scene.map && read.camera == scene.camera && read.complete && !read.othersWatch &&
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
		static constexpr char Letters[] = "?swtlhpgca";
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
		// Stock's late actions come before the words.
		Host host;
		host.actions[501] = Does(CoopSceneAction::Turn, 3);
		host.line(Queen, 0, 1).action = -501;
		CoopSceneScript script(host, people, roles);
		CHECK(script.run(Queen, 0) && Told(script) == "t0 s0.1 " && script.beats()[0].direction == 3, "they turn, then speak");
	}
}
}

int main()
{
	Pages();
	Scripts();
	if (!failures) std::puts("scenes: all checks passed");
	return failures ? 1 : 0;
}
