#include "Ja2/FullEngineCoopClientPresentationWorldHost.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, m); } } while (0)

TacticalWorldSnapshot Snapshot(std::uint64_t generation,
	std::uint64_t turnSerial, const char* mapKey)
{
	TacticalSectorSnapshot sector{9, 10, 0, true};
	CHECK(AssignTacticalMapAssetKey(sector.mapAssetKey, mapKey,
		std::char_traits<char>::length(mapKey) + 1), "fixture map key is valid");
	TacticalWorldSnapshot snapshot;
	CHECK(TacticalWorldSnapshot::create(generation, {1, 1}, sector,
		TacticalTurnSnapshot{true, true, 0, turnSerial}, {}, snapshot) ==
		TacticalSnapshotCreateError::None, "fixture snapshot is valid");
	return snapshot;
}

template <typename Value>
void Append(std::vector<std::uint8_t>& bytes, const Value& value)
{
	static_assert(std::is_trivially_copyable<Value>::value,
		"map fixture appends POD values only");
	const std::uint8_t* const begin =
		reinterpret_cast<const std::uint8_t*>(&value);
	bytes.insert(bytes.end(), begin, begin + sizeof(value));
}

FullEngineCoopClientPresentationMapPlan MapPlan(
	const TacticalWorldSnapshot& snapshot)
{
	std::vector<std::uint8_t> bytes;
	Append(bytes, 8.0f);
	Append(bytes, std::uint8_t{31});
	Append(bytes, std::int32_t{1});
	Append(bytes, std::int32_t{1});
	Append(bytes, std::uint32_t{0});
	Append(bytes, std::int32_t{0});
	Append(bytes, std::uint32_t{0});
	Append(bytes, std::uint16_t{0});
	bytes.insert(bytes.end(), 4, 0);
	Append(bytes, std::uint16_t{0});
	for (std::size_t index = 0; index < 6; ++index)
		Append(bytes, std::int32_t{-1});
	Append(bytes, std::uint16_t{0});
	Append(bytes, std::uint8_t{31});
	bytes.insert(bytes.end(), 5, 0);

	FullEngineCoopClientPresentationMapPlan plan;
	CHECK(ParseFullEngineCoopClientPresentationMap(snapshot.sector(),
		snapshot.dimensions(), std::move(bytes), {}, plan) ==
		FullEngineCoopClientPresentationMapPlanResult::Success,
		"fixture map plan is valid");
	return plan;
}

FullEngineCoopClientPresentationWorldCommit Commit(
	const TacticalWorldSnapshot& snapshot,
	const FullEngineCoopClientPresentationMapPlan* mapPlan,
	std::uint64_t revision, bool resynchronizing = false)
{
	return {&snapshot, mapPlan, 41, snapshot.epoch(), revision,
		snapshot.turn().serial, resynchronizing};
}

class FakeAdapter final : public FullEngineCoopClientPresentationWorldAdapter
{
public:
	bool loadStaticGeometry(const FullEngineCoopClientPresentationMapPlan&,
		const TacticalWorldSnapshot&) noexcept override
	{
		calls.emplace_back("geometry");
		return geometrySucceeds;
	}
	bool materializeReplica(const TacticalWorldSnapshot&) noexcept override
	{
		calls.emplace_back("replica");
		return replicaSucceeds;
	}
	bool synchronizeInterface(const TacticalWorldSnapshot&) noexcept override
	{
		calls.emplace_back("interface");
		return interfaceSucceeds;
	}
	bool revealRooms(const CoopSession::CoopRevealedRooms& rooms) noexcept override
	{
		calls.emplace_back("rooms " + std::to_string(rooms.count));
		return roomsSucceed;
	}
	bool synchronizeLamps(const CoopSession::CoopLamps& lamps) noexcept override
	{
		calls.emplace_back("lamps " + std::to_string(lamps.count));
		return lampsSucceed;
	}
	bool synchronizeMineFlags(const CoopSession::CoopMineFlags& flags) noexcept override
	{
		calls.emplace_back("flags " + std::to_string(flags.count));
		return flagsSucceed;
	}
	bool synchronizeSectorPicture(const CoopSession::CoopSectorPicture& picture,
		const TacticalWorldSnapshot&) noexcept override
	{
		calls.emplace_back("picture " + std::to_string(picture.pages().size()));
		return pictureSucceeds;
	}
	void teardown() noexcept override { calls.emplace_back("teardown"); }

	std::vector<std::string> calls;
	bool geometrySucceeds = true;
	bool replicaSucceeds = true;
	bool interfaceSucceeds = true;
	bool roomsSucceed = true;
	bool lampsSucceed = true;
	bool flagsSucceed = true;
	bool pictureSucceeds = true;
};

// The rooms the team has seen come in their own message: the roofs must go
// without waiting for the next snapshot, and only when the list changed.
void TestSeenRoomsLoseTheirRoofs()
{
	const TacticalWorldSnapshot first = Snapshot(7, 11, "A9.dat");
	const TacticalWorldSnapshot next = Snapshot(8, 12, "A9_a.dat");
	const FullEngineCoopClientPresentationMapPlan firstPlan = MapPlan(first);
	const FullEngineCoopClientPresentationMapPlan nextPlan = MapPlan(next);
	CoopSession::CoopRevealedRooms rooms;
	rooms.revision = 2; rooms.count = 1; rooms.rooms[0] = 5;
	FullEngineCoopClientPresentationWorldHost host;
	FakeAdapter adapter;
	auto commit = Commit(first, &firstPlan, 3);
	CHECK(host.synchronize(commit, adapter) == FullEngineCoopClientPresentationWorldResult::Ready &&
		adapter.calls.size() == 3, "a world without the room list is shown with its roofs");
	commit.revealedRooms = &rooms;
	CHECK(host.synchronize(commit, adapter) == FullEngineCoopClientPresentationWorldResult::Ready &&
		adapter.calls.size() == 4 && adapter.calls.back() == "rooms 1" && host.readiness().ready(),
		"the room list applies between two snapshots");
	CHECK(host.synchronize(commit, adapter) == FullEngineCoopClientPresentationWorldResult::Ready &&
		adapter.calls.size() == 4, "the same list is not applied again");
	rooms.revision = 3; rooms.count = 2; rooms.rooms[1] = 9;
	commit.revision = 4;
	CHECK(host.synchronize(commit, adapter) == FullEngineCoopClientPresentationWorldResult::Ready &&
		adapter.calls.back() == "rooms 2" && adapter.calls.size() == 7, "a longer list follows the new snapshot");
	auto replaced = Commit(next, &nextPlan, 1);
	replaced.revealedRooms = &rooms;
	adapter.calls.clear();
	CHECK(host.synchronize(replaced, adapter) == FullEngineCoopClientPresentationWorldResult::Ready &&
		adapter.calls == std::vector<std::string>({"teardown", "geometry", "replica", "interface", "rooms 2"}),
		"a new world gets its rooms again, whatever the last list's number was");
	adapter.roomsSucceed = false;
	rooms.revision = 4;
	CHECK(host.synchronize(replaced, adapter) == FullEngineCoopClientPresentationWorldResult::StaticGeometryFailure &&
		adapter.calls.back() == "teardown" && !host.readiness().ready(), "a failure takes the world down");
}

// So do the lamps that burn: one goes out at seven, whether or not anybody moves.
void TestLampsLightTheWorld()
{
	const TacticalWorldSnapshot first = Snapshot(7, 11, "A9.dat");
	const TacticalWorldSnapshot next = Snapshot(8, 12, "A9_a.dat");
	const FullEngineCoopClientPresentationMapPlan firstPlan = MapPlan(first);
	const FullEngineCoopClientPresentationMapPlan nextPlan = MapPlan(next);
	const auto lamps = std::make_unique<CoopSession::CoopLamps>();
	lamps->revision = 2; lamps->count = 3;
	FullEngineCoopClientPresentationWorldHost host;
	FakeAdapter adapter;
	auto commit = Commit(first, &firstPlan, 3);
	commit.lamps = lamps.get();
	CHECK(host.synchronize(commit, adapter) == FullEngineCoopClientPresentationWorldResult::Ready &&
		adapter.calls == std::vector<std::string>({"geometry", "replica", "interface", "lamps 3"}),
		"a new world gets its light");
	CHECK(host.synchronize(commit, adapter) == FullEngineCoopClientPresentationWorldResult::Ready &&
		adapter.calls.size() == 4, "the same lamps are not drawn again");
	lamps->revision = 3; lamps->count = 2;
	CHECK(host.synchronize(commit, adapter) == FullEngineCoopClientPresentationWorldResult::Ready &&
		adapter.calls.size() == 5 && adapter.calls.back() == "lamps 2" && host.readiness().ready(),
		"a lamp goes out between two snapshots");
	auto replaced = Commit(next, &nextPlan, 1);
	replaced.lamps = lamps.get();
	adapter.calls.clear();
	CHECK(host.synchronize(replaced, adapter) == FullEngineCoopClientPresentationWorldResult::Ready &&
		adapter.calls.back() == "lamps 2", "the next world is lit again, whatever the last list's number was");
	adapter.lampsSucceed = false;
	lamps->revision = 4;
	CHECK(host.synchronize(replaced, adapter) == FullEngineCoopClientPresentationWorldResult::StaticGeometryFailure &&
		adapter.calls.back() == "teardown" && !host.readiness().ready(), "a failure takes the world down");
}

// And the flags beside the mines the team found: one appears the moment a merc
// sees it, and goes with its mine.
void TestFoundMinesCarryTheirFlags()
{
	const TacticalWorldSnapshot first = Snapshot(7, 11, "A9.dat");
	const TacticalWorldSnapshot next = Snapshot(8, 12, "A9_a.dat");
	const FullEngineCoopClientPresentationMapPlan firstPlan = MapPlan(first);
	const FullEngineCoopClientPresentationMapPlan nextPlan = MapPlan(next);
	const auto flags = std::make_unique<CoopSession::CoopMineFlags>();
	flags->revision = 2; flags->count = 1;
	FullEngineCoopClientPresentationWorldHost host;
	FakeAdapter adapter;
	auto commit = Commit(first, &firstPlan, 3);
	CHECK(host.synchronize(commit, adapter) == FullEngineCoopClientPresentationWorldResult::Ready &&
		adapter.calls.size() == 3, "a world is shown before anybody knows of a mine");
	commit.mineFlags = flags.get();
	CHECK(host.synchronize(commit, adapter) == FullEngineCoopClientPresentationWorldResult::Ready &&
		adapter.calls.size() == 4 && adapter.calls.back() == "flags 1", "a flag goes up between two snapshots");
	CHECK(host.synchronize(commit, adapter) == FullEngineCoopClientPresentationWorldResult::Ready &&
		adapter.calls.size() == 4, "the same flags are not put up again");
	flags->revision = 3; flags->count = 0;
	CHECK(host.synchronize(commit, adapter) == FullEngineCoopClientPresentationWorldResult::Ready &&
		adapter.calls.back() == "flags 0" && host.readiness().ready(), "the flag goes with its mine");
	auto replaced = Commit(next, &nextPlan, 1);
	replaced.mineFlags = flags.get();
	adapter.calls.clear();
	CHECK(host.synchronize(replaced, adapter) == FullEngineCoopClientPresentationWorldResult::Ready &&
		adapter.calls.back() == "flags 0", "the next world gets its flags again");
	adapter.flagsSucceed = false;
	flags->revision = 4;
	CHECK(host.synchronize(replaced, adapter) == FullEngineCoopClientPresentationWorldResult::StaticGeometryFailure &&
		adapter.calls.back() == "teardown" && !host.readiness().ready(), "a failure takes the world down");
}

// And what became of the sector: a wall is blown up while nobody walks. The
// light falls through the hole, so the lamps come after the picture.
void TestSectorPictureFollowsTheServer()
{
	const TacticalWorldSnapshot first = Snapshot(7, 11, "A9.dat");
	const TacticalWorldSnapshot next = Snapshot(8, 12, "A9_a.dat");
	const FullEngineCoopClientPresentationMapPlan firstPlan = MapPlan(first);
	const FullEngineCoopClientPresentationMapPlan nextPlan = MapPlan(next);
	const auto lamps = std::make_unique<CoopSession::CoopLamps>();
	lamps->revision = 2; lamps->count = 3;
	CoopSession::CoopRevealedRooms rooms;
	rooms.revision = 2; rooms.count = 1; rooms.rooms[0] = 5;
	CoopSession::CoopSectorWorld world;
	world.generation = 4; world.x = 9; world.y = 1; world.columns = world.rows = 160;
	CoopSession::CoopSectorPictureBytes server;
	CoopSession::CoopBookPublisher book;
	CoopSession::CoopBookStore copy;
	CoopSession::CoopSectorPicture picture;
	CoopSession::TransportPeer line;
	line.value = 3;
	// Two clouds in two blocks, the first of this kind, as the book brings them.
	const auto clouds = [&](std::uint8_t first) {
		CoopSession::CoopSectorPageBuilder pages(world);
		pages.add(CoopSession::CoopSectorCloud{0, 0, first, false, false});
		pages.add(CoopSession::CoopSectorCloud{40, 0, 1, false, false});
		if (!server.set(world, pages.finish())) return false;
		server.write(book);
		book.flush(line, 1, [&](const std::uint8_t* bytes, std::size_t size) { return copy.receive(bytes, size, 1); });
		return picture.read(copy, world);
	};
	CHECK(clouds(1) && picture.pages().size() == 2, "two pages of clouds");
	FullEngineCoopClientPresentationWorldHost host;
	FakeAdapter adapter;
	auto commit = Commit(first, &firstPlan, 3);
	commit.lamps = lamps.get(); commit.revealedRooms = &rooms; commit.sectorPicture = &picture;
	CHECK(host.synchronize(commit, adapter) == FullEngineCoopClientPresentationWorldResult::Ready &&
		adapter.calls == std::vector<std::string>({"geometry", "replica", "interface", "rooms 1", "picture 2", "lamps 3"}),
		"a new world gets its picture between its rooms and its light");
	CHECK(host.synchronize(commit, adapter) == FullEngineCoopClientPresentationWorldResult::Ready &&
		adapter.calls.size() == 6, "the same pages are not drawn again");
	CHECK(clouds(2) && host.synchronize(commit, adapter) == FullEngineCoopClientPresentationWorldResult::Ready &&
		adapter.calls.size() == 7 && adapter.calls.back() == "picture 2" && host.readiness().ready(),
		"a changed page is drawn between two snapshots");
	auto replaced = Commit(next, &nextPlan, 1);
	replaced.sectorPicture = &picture;
	adapter.calls.clear();
	CHECK(host.synchronize(replaced, adapter) == FullEngineCoopClientPresentationWorldResult::Ready &&
		adapter.calls.back() == "picture 2", "a world that is loaded again gets the whole picture again");
	adapter.pictureSucceeds = false;
	CHECK(clouds(3) &&
		host.synchronize(replaced, adapter) == FullEngineCoopClientPresentationWorldResult::StaticGeometryFailure &&
		adapter.calls.back() == "teardown" && !host.readiness().ready(), "a failure takes the world down");
}

void TestOrderedReadinessAndRevisionRefresh()
{
	const TacticalWorldSnapshot first = Snapshot(7, 11, "A9.dat");
	const FullEngineCoopClientPresentationMapPlan firstPlan = MapPlan(first);
	FullEngineCoopClientPresentationWorldHost host;
	FakeAdapter adapter;
	CHECK(host.synchronize(Commit(first, &firstPlan, 3), adapter) ==
		FullEngineCoopClientPresentationWorldResult::Ready,
		"complete committed revision becomes presentation-ready");
	CHECK(adapter.calls ==
		std::vector<std::string>({"geometry", "replica", "interface"}),
		"geometry, replica, and interface publish in strict order");
	CHECK(host.readiness().ready() && host.materializedRevision() == 3,
		"ready host names its exact materialized revision");

	CHECK(host.synchronize(Commit(first, &firstPlan, 3), adapter) ==
		FullEngineCoopClientPresentationWorldResult::Ready &&
		adapter.calls.size() == 3,
		"duplicate committed revision performs no presentation mutations");
	CHECK(host.synchronize(Commit(first, &firstPlan, 4), adapter) ==
		FullEngineCoopClientPresentationWorldResult::Ready,
		"new revision refreshes the presentation");
	CHECK(adapter.calls == std::vector<std::string>({
		"geometry", "replica", "interface", "replica", "interface"}),
		"same-world revision retains geometry and refreshes proxies before UI");
}

void TestIdentityChangeAndResyncTearDown()
{
	const TacticalWorldSnapshot first = Snapshot(7, 11, "A9.dat");
	const TacticalWorldSnapshot next = Snapshot(8, 12, "A9_a.dat");
	const FullEngineCoopClientPresentationMapPlan firstPlan = MapPlan(first);
	const FullEngineCoopClientPresentationMapPlan nextPlan = MapPlan(next);
	FullEngineCoopClientPresentationWorldHost host;
	FakeAdapter adapter;
	CHECK(host.synchronize(Commit(first, &firstPlan, 3), adapter) ==
		FullEngineCoopClientPresentationWorldResult::Ready,
		"first world is ready");
	CHECK(host.synchronize(Commit(next, &nextPlan, 1), adapter) ==
		FullEngineCoopClientPresentationWorldResult::Ready,
		"new exact world identity replaces the old presentation");
	CHECK(adapter.calls == std::vector<std::string>({
		"geometry", "replica", "interface", "teardown",
		"geometry", "replica", "interface"}),
		"world replacement tears down before loading new geometry");
	CHECK(host.synchronize(Commit(next, &nextPlan, 1, true), adapter) ==
		FullEngineCoopClientPresentationWorldResult::Waiting,
		"resync revokes presentation readiness");
	CHECK(!host.readiness().ready() && adapter.calls.back() == "teardown",
		"resync tears down all renderer-facing replica state");
}

void TestInvalidAndPartialStatesFailClosed()
{
	const TacticalWorldSnapshot snapshot = Snapshot(7, 11, "A9.dat");
	const TacticalWorldSnapshot other = Snapshot(7, 11, "A10.dat");
	const FullEngineCoopClientPresentationMapPlan plan = MapPlan(snapshot);
	const FullEngineCoopClientPresentationMapPlan otherPlan = MapPlan(other);
	FullEngineCoopClientPresentationWorldHost host;
	FakeAdapter adapter;
	CHECK(host.synchronize(Commit(snapshot, nullptr, 3), adapter) ==
		FullEngineCoopClientPresentationWorldResult::Waiting &&
		adapter.calls.empty(),
		"missing exact map plan never reaches the adapter");
	CHECK(host.synchronize(Commit(snapshot, &otherPlan, 3), adapter) ==
		FullEngineCoopClientPresentationWorldResult::InvalidCommit &&
		adapter.calls.empty(),
		"mismatched exact map plan never reaches the adapter");

	adapter.geometrySucceeds = false;
	CHECK(host.synchronize(Commit(snapshot, &plan, 3), adapter) ==
		FullEngineCoopClientPresentationWorldResult::StaticGeometryFailure,
		"geometry failure is reported");
	CHECK(adapter.calls ==
		std::vector<std::string>({"geometry", "teardown"}) &&
		!host.readiness().ready(),
		"partial geometry mutation is rolled back and readiness revoked");

	adapter.calls.clear();
	adapter.geometrySucceeds = true;
	adapter.replicaSucceeds = false;
	CHECK(host.synchronize(Commit(snapshot, &plan, 4), adapter) ==
		FullEngineCoopClientPresentationWorldResult::
			ReplicaMaterializationFailure,
		"replica materialization failure is reported");
	CHECK(adapter.calls ==
		std::vector<std::string>({"geometry", "replica", "teardown"}),
		"failed replica transaction tears down its newly loaded geometry");
}

void TestStaleRevisionRevokesReadyState()
{
	const TacticalWorldSnapshot snapshot = Snapshot(7, 11, "A9.dat");
	const FullEngineCoopClientPresentationMapPlan plan = MapPlan(snapshot);
	FullEngineCoopClientPresentationWorldHost host;
	FakeAdapter adapter;
	CHECK(host.synchronize(Commit(snapshot, &plan, 5), adapter) ==
		FullEngineCoopClientPresentationWorldResult::Ready,
		"newer revision is initially ready");
	CHECK(host.synchronize(Commit(snapshot, &plan, 4), adapter) ==
		FullEngineCoopClientPresentationWorldResult::StaleRevision,
		"revision rollback is rejected");
	CHECK(!host.readiness().ready() && adapter.calls.back() == "teardown",
		"stale revision tears down previously visible state");

	const TacticalWorldSnapshot firstTurn = Snapshot(8, 20, "A10.dat");
	const TacticalWorldSnapshot changedTurn = Snapshot(8, 21, "A10.dat");
	const FullEngineCoopClientPresentationMapPlan firstTurnPlan =
		MapPlan(firstTurn);
	FakeAdapter secondAdapter;
	CHECK(host.synchronize(Commit(firstTurn, &firstTurnPlan, 7), secondAdapter) ==
		FullEngineCoopClientPresentationWorldResult::Ready,
		"replacement world is ready after stale-state teardown");
	CHECK(host.synchronize(
		Commit(changedTurn, &firstTurnPlan, 7), secondAdapter) ==
		FullEngineCoopClientPresentationWorldResult::InvalidCommit,
		"same revision cannot name changed turn state");
	CHECK(!host.readiness().ready() && secondAdapter.calls.back() == "teardown",
		"inconsistent same-revision state is never left visible");
}
}

int main()
{
	TestOrderedReadinessAndRevisionRefresh();
	TestIdentityChangeAndResyncTearDown();
	TestInvalidAndPartialStatesFailClosed();
	TestStaleRevisionRevokesReadyState();
	TestSeenRoomsLoseTheirRoofs();
	TestLampsLightTheWorld();
	TestFoundMinesCarryTheirFlags();
	TestSectorPictureFollowsTheServer();
	if (failures != 0)
	{
		std::printf("%d co-op presentation-world host test(s) failed\n",
			failures);
		return 1;
	}
	std::printf("co-op presentation-world host tests passed\n");
	return 0;
}
