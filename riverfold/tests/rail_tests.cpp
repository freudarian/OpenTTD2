/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file rail_tests.cpp Switches, signals, and several trains on one line. */

#include "test.h"

#include "sim/bridge.h"
#include "sim/save.h"
#include "sim/world.h"

#include <set>

using namespace rf;

static uint32_t Do(World &w, const Command &command)
{
	const CommandResult r = w.Execute(command);
	if (!r.Succeeded()) std::printf("    refused: %s\n", r.error.c_str());
	CHECK(r.Succeeded());
	return r.id;
}

/** Flat fields without prices. */
static World Fields()
{
	static const World world = [] {
		World w(1, GameMode::Creative);
		for (double z : {1600.0, 1700.0, 1800.0}) Do(w, TerrainBrush{BrushMode::Ramp, {250, z}, 100, 1, 0.2, 44.3, {1150, z}, 44.3});
		return w;
	}();
	return world;
}

static SectionID Straight(World &w, double z, double x0 = 300, double x1 = 1100)
{
	return Do(w, BuildTrack{{{{{x0, z}, 45}, {{x1, z}, 45}}}});
}

/** Draw a track, and show why it is refused. */
static SectionID Draw(World &w, const TrackDraft &draft)
{
	const TrackPlan plan = PlanTrack(w, draft);
	for (const Issue &i : plan.issues) std::printf("    issue %.0f-%.0f m: %s %s\n", i.from, i.to, i.message.c_str(), i.fix.c_str());
	return Do(w, BuildTrack{draft});
}

/** A second track beside a straight one, from one distance to another. */
static TrackDraft Loop(SectionID on, double z, double x0, double from, double to, double aside)
{
	TrackDraft d{{{{x0 + from, z}, 45}, {{x0 + from + 40, z}, 45}, {{x0 + from + 100, z + aside}, 45}, {{x0 + to - 100, z + aside}, 45}, {{x0 + to - 40, z}, 45}, {{x0 + to, z}, 45}}};
	d.start_on = {on, from};
	d.end_on = {on, to};
	return d;
}

static SectionID SectionAt(const World &w, Vec2 pos, double *distance = nullptr)
{
	for (const auto &[id, s] : w.Sections()) {
		for (double d = 0; d <= s.alignment.Length(); d += 0.5) {
			if (Distance(s.alignment.AtDistance(d).pos.Flat(), pos) > 0.6) continue;
			if (distance != nullptr) *distance = d;
			return id;
		}
	}
	CHECK(!"there is a track here");
	return INVALID_ID;
}

static uint32_t SignalAt(World &w, Vec2 pos, SignalType type, uint8_t faces)
{
	double at = 0;
	const SectionID section = SectionAt(w, pos, &at);
	return Do(w, BuildSignals{section, at, type, faces});
}

static FacilityID Place(World &w, FacilityKind kind, Vec2 pos, int8_t side = 1)
{
	double at = 0;
	const SectionID section = SectionAt(w, pos, &at);
	return Do(w, BuildFacility{{kind, section, at, side}});
}

/** Smallest space between the bodies of two trains. */
static double Space(const World &w)
{
	struct Body {
		TrainID train;
		Vec3 pos;
	};
	std::vector<Body> bodies;
	for (const auto &[id, t] : w.Trains()) {
		if (t.depot != INVALID_ID) continue;
		for (double d = 0; d <= t.Length(); d += 3) bodies.push_back({id, RoutePose(w, t, t.position - d).pos});
	}
	double space = 1000;
	for (const Body &a : bodies) {
		for (const Body &b : bodies) {
			if (a.train < b.train) space = std::min(space, Distance(a.pos, b.pos));
		}
	}
	return space;
}

TEST(rail, SwitchKeepsTheShape)
{
	World w(1);
	const TrackDraft main{{{{370, 1440}, 27}, {{640, 1440}, 25, 160}, {{790, 1320}, 20}, {{870, 1010}, 16, 160}, {{1240, 1125}, 15}}};
	const SectionID whole = Do(w, BuildTrack{main});
	const FacilityID farm = Do(w, BuildFacility{{FacilityKind::Station, whole, 130, 1}});
	const FacilityID mill = Do(w, BuildFacility{{FacilityKind::Station, whole, 950, -1}});
	Do(w, BuildFacility{{FacilityKind::Depot, whole, 45, -1}});
	const TrackSection before = *w.GetSection(whole);

	TrackDraft branch{{{{0, 0}, 0}, {{560, 1440}, 0}, {{700, 1500}, 26}}};
	branch.start_on = {whole, 200};
	const TrackPose at = before.alignment.AtDistance(200);
	branch.points[0] = {at.pos.Flat(), at.pos.y};
	branch.points[1].pos = at.pos.Flat() + FromHeading(at.heading) * 60;
	branch.points[2].pos = at.pos.Flat() + FromHeading(at.heading) * 120 + LeftOf(FromHeading(at.heading)) * 40;
	branch.points[2].height = at.pos.y;
	const SectionID added = Draw(w, branch);
	REQUIRE(added != INVALID_ID);
	CHECK(w.Sections().size() == 3);
	CHECK(w.GetSection(whole) == nullptr);
	const NodeID node = w.GetSection(added)->start;
	CHECK(w.GetNetwork().IsSwitch(node));
	const TrackSection &first = *w.GetSection(w.Facilities().at(farm).section), &second = *w.GetSection(w.Facilities().at(mill).section);
	CHECK(first.end == node && second.start == node);
	CHECK_NEAR(first.alignment.Length() + second.alignment.Length(), before.alignment.Length(), 1e-9);
	for (double d = 0; d < before.alignment.Length(); d += 7) {
		const TrackPose now = d < 200 ? first.alignment.AtDistance(d) : second.alignment.AtDistance(d - 200);
		CHECK_NEAR(Distance(now.pos, before.alignment.AtDistance(d).pos), 0, 1e-6);
	}
	CHECK_NEAR(w.Facilities().at(mill).from, 950 - 36 - 200, 0.01);

	std::string error;
	const auto loaded = UnpackWorld(PackWorld(w), error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());
	const uint64_t with = w.Hash();
	REQUIRE(w.Undo());
	CHECK(w.Sections().size() == 1 && w.Sections().begin()->first == whole);
	CHECK(w.Facilities().at(mill).section == whole && w.Facilities().at(farm).section == whole);
	CHECK_NEAR(w.Facilities().at(mill).from, 950 - 36, 0.01);
	REQUIRE(w.Redo());
	CHECK(w.Hash() == with);

	/* The parts can be used and removed like any track. */
	Do(w, DemolishTrack{added});
	CHECK(w.GetNetwork().nodes.at(node).size() == 2);
	CHECK(!w.Execute(BuildTrack{{{{{0, 0}, 0}, {{100, 0}, 0}}, INVALID_ID, INVALID_ID, StructureMode::Auto, {w.Facilities().at(mill).section, 750}}}).Succeeded());
}

/** Two stations with a depot between them, for any number of trains. */
struct Shuttle {
	FacilityID west = 0, east = 0, depot = 0;
	std::vector<TrainID> trains;
};

static Shuttle BuildShuttle(World &w, double z, int trains)
{
	Shuttle s;
	s.west = Place(w, FacilityKind::Station, {345, z});
	s.east = Place(w, FacilityKind::Station, {1055, z});
	s.depot = Place(w, FacilityKind::Depot, {430, z}, -1);
	for (int i = 0; i < trains; i++) {
		s.trains.push_back(Do(w, BuyTrain{s.depot, static_cast<uint32_t>(4 - i % 3)}));
		Do(w, SetOrders{s.trains.back(), {{s.west}, {s.east}}});
		Do(w, SetTrainRunning{s.trains.back(), true});
	}
	return s;
}

/** Let trains run. @return Smallest space that was ever between two of them. */
static double Run(World &w, int ticks)
{
	double space = 1000;
	for (int i = 0; i < ticks; i++) {
		w.Tick();
		if (i % 5 == 0) space = std::min(space, Space(w));
	}
	return space;
}

static void Describe(const World &w)
{
	for (const auto &[id, t] : w.Trains()) std::printf("    %s: %s waited %u, at %.0f to %.0f\n", t.name.c_str(), DescribeTrain(w, t).c_str(), t.waiting, t.Leading(), t.limit);
}

TEST(rail, TrainsTakeTurnsWithoutSignals)
{
	World w = Fields();
	Straight(w, 1700);
	const Shuttle s = BuildShuttle(w, 1700, 2);
	const double space = Run(w, 12000);
	std::printf("    space %.1f m, arrivals %u and %u\n", space, w.Facilities().at(s.west).arrivals, w.Facilities().at(s.east).arrivals);
	CHECK(space > 4);
	Describe(w);
	/* On a single track the second train cannot get past the first, but they never touch. */
	CHECK(w.Facilities().at(s.east).arrivals >= 1);
}

TEST(rail, PassingLoop)
{
	World w = Fields();
	const SectionID line = Straight(w, 1700);
	REQUIRE(Draw(w, Loop(line, 1700, 300, 250, 610, 9)) != INVALID_ID);
	CHECK(w.Sections().size() == 4);
	/* Trains to the east take the straight track, and trains to the west the loop. */
	SignalAt(w, {790, 1700}, SignalType::PathOneWay, FACES_FORWARD);
	SignalAt(w, {670, 1709}, SignalType::PathOneWay, FACES_BACKWARD);
	const Shuttle s = BuildShuttle(w, 1700, 2);
	const double space = Run(w, 24000);
	std::printf("    space %.1f m, arrivals %u and %u\n", space, w.Facilities().at(s.west).arrivals, w.Facilities().at(s.east).arrivals);
	Describe(w);
	CHECK(space > 4);
	CHECK(w.Facilities().at(s.west).arrivals >= 12);
	CHECK(w.Facilities().at(s.east).arrivals >= 12);

	std::string error;
	auto loaded = UnpackWorld(PackWorld(w), error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());
	for (int i = 0; i < 3000; i++) {
		w.Tick();
		loaded->Tick();
	}
	CHECK(loaded->Hash() == w.Hash());
}

TEST(rail, DoubleTrackWithBlocks)
{
	/* Two one-way tracks with a loop at each end, four trains and one signal every 150 m. */
	World w = Fields();
	const SectionID south = Straight(w, 1700);
	REQUIRE(Draw(w, Loop(south, 1700, 300, 180, 620, 9)) != INVALID_ID);
	for (double x : {620.0, 700.0, 780.0}) {
		SignalAt(w, {x, 1700}, SignalType::Block, FACES_FORWARD);
		SignalAt(w, {x, 1709}, SignalType::Block, FACES_BACKWARD);
	}
	const Shuttle s = BuildShuttle(w, 1700, 3);
	const double space = Run(w, 30000);
	std::printf("    space %.1f m, arrivals %u and %u\n", space, w.Facilities().at(s.west).arrivals, w.Facilities().at(s.east).arrivals);
	Describe(w);
	CHECK(space > 4);
	CHECK(w.Facilities().at(s.west).arrivals >= 15);
}

TEST(rail, SignalsShowTheBlock)
{
	World w = Fields();
	const SectionID line = Straight(w, 1700);
	const SignalID entry = Do(w, BuildSignals{line, 200, SignalType::Entry, FACES_FORWARD});
	const SignalID exit = Do(w, BuildSignals{line, 400, SignalType::Exit, FACES_FORWARD});
	const SignalID path = Do(w, BuildSignals{line, 600, SignalType::Path, FACES_BOTH});
	CHECK(w.GetNetwork().pieces.at(line).size() == 4);
	CHECK(w.IsSignalGreen(entry, false) && !w.IsSignalGreen(entry, true) && w.IsSignalGreen(exit, false) && !w.IsSignalGreen(path, false));
	const uint64_t before = w.Hash();
	CHECK(!w.Execute(BuildSignals{line, 2, SignalType::Block, FACES_FORWARD}).Succeeded());
	CHECK(w.Hash() == before);
	/* A click on a signal changes it, and dragging fills the track. */
	CHECK(Do(w, BuildSignals{line, 403, SignalType::Block, FACES_BOTH}) == exit);
	CHECK(w.Signals().size() == 3 && w.Signals().at(exit).type == SignalType::Block);
	Do(w, BuildSignals{line, 100, SignalType::Path, FACES_FORWARD, 100});
	CHECK(w.Signals().size() == 7);
	Do(w, UndoEdit{});
	Do(w, UndoEdit{});
	CHECK(w.Signals().size() == 3 && w.Signals().at(exit).type == SignalType::Exit);

	/* A train beyond the exit signal makes that red, and so also the entry signal. */
	Do(w, PlaceTrain{line});
	for (int i = 0; i < 4000 && w.Trains().begin()->second.Trailing() < 420; i++) w.Tick();
	CHECK(!w.IsSignalGreen(exit, false));
	CHECK(!w.IsSignalGreen(entry, false));
}

TEST(rail, CrossingOnTheLevel)
{
	World w = Fields();
	Straight(w, 1700);
	REQUIRE(Draw(w, {{{{400, 1600}, 45}, {{1000, 1800}, 45}}}) != INVALID_ID);
	CHECK(w.GetNetwork().crossings.size() == 1);
	const FacilityID a = Place(w, FacilityKind::Station, {345, 1700}), b = Place(w, FacilityKind::Station, {1055, 1700}), depot_a = Place(w, FacilityKind::Depot, {450, 1700});
	const Vec2 along = FromHeading(Atan2(200, 600));
	const Vec2 from = Vec2{400, 1600} + along * 45, to = Vec2{1000, 1800} - along * 45;
	const FacilityID c = Place(w, FacilityKind::Station, from), d = Place(w, FacilityKind::Station, to), depot_b = Place(w, FacilityKind::Depot, from + along * 90);
	for (const auto &[depot, x, y] : {std::tuple(depot_a, a, b), std::tuple(depot_b, c, d)}) {
		const TrainID t = Do(w, BuyTrain{depot, 2});
		Do(w, SetOrders{t, {{y}, {x}}});
		Do(w, SetTrainRunning{t, true});
	}
	const double space = Run(w, 15000);
	std::printf("    space %.1f m, arrivals %u and %u\n", space, w.Facilities().at(b).arrivals, w.Facilities().at(d).arrivals);
	Describe(w);
	CHECK(space > 4);
	CHECK(w.Facilities().at(b).arrivals >= 4);
	CHECK(w.Facilities().at(d).arrivals >= 4);
}

static void CheckSave(const World &w)
{
	std::string error;
	const auto loaded = UnpackWorld(PackWorld(w), error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());
}

TEST(rail, StationWithTwoPlatforms)
{
	World w = Fields();
	const SectionID line = Straight(w, 1700);
	REQUIRE(Draw(w, Loop(line, 1700, 300, 250, 610, 9)) != INVALID_ID);
	const FacilityID west = Place(w, FacilityKind::Station, {345, 1700}), east = Place(w, FacilityKind::Station, {1055, 1700});
	const FacilityID depot = Place(w, FacilityKind::Depot, {450, 1700});
	const FacilityID middle = Place(w, FacilityKind::Station, {740, 1700}, 1);
	const FacilityID second = Place(w, FacilityKind::Station, {740, 1709}, -1);
	CHECK(w.Facilities().at(second).main == middle && w.Facilities().at(second).name == w.Facilities().at(middle).name);
	CHECK(w.PlatformsOf(middle).size() == 2 && w.PlatformsOf(west).size() == 1);
	/* A station can only get so large. */
	CHECK(!w.Execute(BuildFacility{{FacilityKind::Station, SectionAt(w, {500, 1700}), 200, 1, west}}).Succeeded());

	/* Two trains that wait for cargo do not get in the way of each other, because each has a platform. */
	TrainID trains[2];
	for (TrainID &t : trains) {
		t = Do(w, BuyTrain{depot, 1});
		CHECK(!w.Execute(SetOrders{t, {{second}, {west}}}).Succeeded());
		Do(w, SetOrders{t, {{middle, OrderLoad::Full}, {west}}});
		Do(w, SetTrainRunning{t, true});
	}
	Run(w, 6000);
	Describe(w);
	for (TrainID t : trains) CHECK(w.GetTrain(t)->at_station == middle);
	CHECK(w.TrainAt(middle) != INVALID_ID && w.TrainAt(second) != INVALID_ID);
	CheckSave(w);

	/* The station keeps its number and its orders when the first platform goes. */
	for (TrainID t : trains) Do(w, SetOrders{t, {{west}, {east}}});
	Do(w, SetTrainRunning{trains[1], true});
	for (int i = 0; i < 20000 && (w.TrainAt(middle) != INVALID_ID || w.TrainAt(second) != INVALID_ID); i++) w.Tick();
	Do(w, RenameFacility{second, "Midway"});
	const Vec2 other = w.Facilities().at(second).pos;
	Do(w, DemolishFacility{middle});
	CHECK(!w.Facilities().contains(second) && w.Facilities().at(middle).pos == other && w.Facilities().at(middle).name == "Midway");
	CHECK(w.PlatformsOf(middle).size() == 1);
	CHECK(w.Undo() && w.PlatformsOf(middle).size() == 2);
	CheckSave(w);
}

TEST(rail, PassesAndCallsAtStations)
{
	World w = Fields();
	Do(w, ChangeSetting{SettingID::Breakdowns, 0});
	Straight(w, 1700);
	const FacilityID west = Place(w, FacilityKind::Station, {345, 1700}), depot = Place(w, FacilityKind::Depot, {450, 1700});
	const FacilityID middle = Place(w, FacilityKind::Station, {700, 1700}), east = Place(w, FacilityKind::Station, {1055, 1700});
	const TrainID t = Do(w, BuyTrain{depot, 1});
	Order via{middle};
	via.via = true;
	Do(w, SetOrders{t, {{west}, via, {east}, via}});
	Do(w, SetTrainRunning{t, true});
	double slowest = 100;
	for (int i = 0; i < 12000; i++) {
		w.Tick();
		const Train &train = *w.GetTrain(t);
		if (w.Facilities().at(west).arrivals > 0 && w.TrainAt(middle) == t) slowest = std::min(slowest, train.speed);
	}
	std::printf("    arrivals %u, %u, %u, at least %.0f m/s in the middle\n", w.Facilities().at(west).arrivals, w.Facilities().at(middle).arrivals, w.Facilities().at(east).arrivals, slowest);
	CHECK(w.Facilities().at(west).arrivals >= 3 && w.Facilities().at(east).arrivals >= 3);
	CHECK(w.Facilities().at(middle).arrivals == 0);
	CHECK(slowest > 5);
	CheckSave(w);

	Order to_east{east}, to_west{west};
	to_east.calls = to_west.calls = true;
	Do(w, SetOrders{t, {to_west, to_east}});
	const uint32_t before = w.Facilities().at(east).arrivals + w.Facilities().at(west).arrivals;
	for (int i = 0; i < 12000; i++) w.Tick();
	const uint32_t ends = w.Facilities().at(east).arrivals + w.Facilities().at(west).arrivals - before, stops = w.Facilities().at(middle).arrivals;
	std::printf("    %u arrivals at the ends, %u stops on the way\n", ends, stops);
	CHECK(ends >= 4 && stops + 2 >= ends && stops <= ends + 2);
	/* Turning around at a station that a train only passes takes a stop. */
	Do(w, SetOrders{t, {{west}, {middle, OrderLoad::IfPossible, OrderUnload::IfPossible}, via}});
	for (int i = 0; i < 8000; i++) w.Tick();
	CHECK(w.GetTrain(t)->status != TrainStatus::NoRoute);
	CheckSave(w);
}

TEST(rail, WaypointsAndPlacesToStop)
{
	/* Two ways from west to east, with a waypoint on the longer one. */
	World w = Fields();
	Do(w, ChangeSetting{SettingID::Breakdowns, 0});
	const SectionID line = Straight(w, 1700);
	Draw(w, Loop(line, 1700, 300, 260, 560, 12));
	const FacilityID west = Place(w, FacilityKind::Station, {345, 1700}), depot = Place(w, FacilityKind::Depot, {450, 1700}), east = Place(w, FacilityKind::Station, {1055, 1700});
	const FacilityID away = Place(w, FacilityKind::Waypoint, {710, 1712}), straight = Place(w, FacilityKind::Waypoint, {640, 1700});
	CHECK(w.Facilities().at(straight).main == INVALID_ID || w.Facilities().at(straight).main == away);
	if (w.Facilities().at(straight).main == away) Do(w, DemolishFacility{straight});
	const TrainID t = Do(w, BuyTrain{depot, 1});
	Order past{away}, to_east{east}, to_west{west};
	CHECK(!w.Execute(SetOrders{t, {{west}, past, {east}}}).Succeeded());
	past.via = true;
	to_east.stop = StopPlace::Far;
	to_west.stop = StopPlace::Near;
	Do(w, SetOrders{t, {to_west, past, to_east}});
	Do(w, SetTrainRunning{t, true});
	uint32_t passed = 0, stood = 0;
	double nose_east = 0, nose_west = 0;
	bool was = false;
	for (int i = 0; i < 12000; i++) {
		w.Tick();
		const Train &train = *w.GetTrain(t);
		const bool here = w.TrainAt(away) == t;
		passed += here && !was;
		stood += here && train.speed == 0;
		was = here;
		if (train.at_station == east) nose_east = RoutePose(w, train, train.Leading()).pos.x;
		if (train.at_station == west) nose_west = RoutePose(w, train, train.Leading()).pos.x;
	}
	const Facility &e = w.Facilities().at(east), &a = w.Facilities().at(west);
	std::printf("    %u times past the waypoint, arrivals %u and %u, stops at %.1f and %.1f\n", passed, a.arrivals, e.arrivals, nose_east, nose_west);
	CHECK(e.arrivals >= 3 && passed + 1 >= e.arrivals && stood == 0);
	/* The far end of the platform in the east. In the west it comes from the east, and stops when its end is at the platform. */
	CHECK(std::abs(nose_east - (e.pos.x + rules::FACILITY_LENGTH / 2)) < 0.5);
	CHECK(std::abs(nose_west - (a.pos.x + rules::FACILITY_LENGTH / 2 - w.GetTrain(t)->Length())) < 0.5);
	double at = 0;
	const SectionID section = SectionAt(w, {520, 1700}, &at);
	Do(w, BuildSignals{section, at, SignalType::PathOneWay, FACES_FORWARD, 0, true});
	CHECK(w.Signals().begin()->second.semaphore);
	/* The same signal with lights. */
	const Signal old = w.Signals().begin()->second;
	Do(w, BuildSignals{old.section, old.at, SignalType::Block, FACES_BOTH});
	CHECK(w.Signals().size() == 1 && !w.Signals().begin()->second.semaphore && w.Signals().begin()->second.type == SignalType::Block);
	CheckSave(w);
}

TEST(rail, PassesARedSignalByHand)
{
	World w = Fields();
	Do(w, ChangeSetting{SettingID::Breakdowns, 0});
	Straight(w, 1700);
	SignalAt(w, {700, 1700}, SignalType::Block, FACES_BOTH);
	const Shuttle s = BuildShuttle(w, 1700, 2);
	/* The first train stands behind the signal, and the second waits in front of it. */
	auto place = [&](size_t i) { return RoutePose(w, *w.GetTrain(s.trains[i]), w.GetTrain(s.trains[i])->Leading()).pos.x; };
	for (int i = 0; i < 6000 && place(0) < 960; i++) w.Tick();
	Do(w, SetTrainRunning{s.trains[0], false});
	double space = Run(w, 3000);
	const double before = place(1);
	CHECK(before < 700 && w.GetTrain(s.trains[1])->speed == 0);
	Do(w, PassRedSignal{s.trains[1]});
	CHECK(w.GetTrain(s.trains[1])->pass_red);
	std::string error;
	auto loaded = UnpackWorld(PackWorld(w), error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());
	space = std::min(space, Run(w, 3000));
	std::printf("    from %.0f to %.0f m, space %.1f m\n", before, place(1), space);
	CHECK(place(1) > 710 && space > 4 && !w.GetTrain(s.trains[1])->pass_red);
}

TEST(rail, BridgesSlowTrainsDown)
{
	World w(1, GameMode::Creative);
	w.Execute(ChangeSetting{SettingID::Breakdowns, 0});
	TrackDraft draft{{{{370, 1440}, 27}, {{640, 1440}, 25, 160}, {{790, 1320}, 20}}};
	draft.mode = StructureMode::Viaduct;
	draft.bridge = BridgeKind::Timber;
	const CommandResult built = w.Execute(BuildTrack{draft});
	std::printf("    %s\n", built.error.c_str());
	const TrackSection *s = w.GetSection(built.id);
	REQUIRE(s != nullptr);
	for (const StructureSpan &span : s->spans) std::printf("    %d from %.0f to %.0f: %s\n", static_cast<int>(span.type), span.from, span.to, GetBridgeSpec(span.bridge).name);
	REQUIRE(w.Execute(PlaceTrain{built.id}).Succeeded());
	auto fastest = [&w] {
		double speed = 0;
		for (int i = 0; i < 2500; i++) {
			w.Tick();
			speed = std::max(speed, w.Trains().begin()->second.speed * 3.6);
		}
		return speed;
	};
	const double slow = fastest();
	CHECK(slow > 25 && slow < 32.01);
	CHECK(w.Execute(ReplaceBridge{false, built.id, 200, BridgeKind::HeavyCable}).Succeeded());
	const double fast = fastest();
	std::printf("    %.0f and %.0f km/h\n", slow, fast);
	CHECK(fast > slow + 15);
}
