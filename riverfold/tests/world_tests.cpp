/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file world_tests.cpp Tests of construction, undo, trains and saves. */

#include "test.h"

#include "sim/save.h"
#include "sim/world.h"

#include <filesystem>
#include <fstream>

using namespace rf;

/** Making the map takes a moment, so the tests share copies of one. */
static World FreshWorld(GameMode mode = GameMode::Company)
{
	static const World company(1), creative(1, GameMode::Creative);
	return mode == GameMode::Company ? company : creative;
}

/** The only train in these tests. */
static const Train *OnlyTrain(const World &w) { return &w.Trains().begin()->second; }

static double Ground(const World &w, Vec2 p) { return w.Ground().HeightAt(p); }

/** The first route of the plan: along the valley, over the river, and along the other bank. */
static TrackDraft RiverCrossing()
{
	const Vec2 a{560, World::RiverCentre(560) - 150};
	return {{{a, 15}, {{760, World::RiverCentre(760) - 110}, 17}, {{960, World::RiverCentre(960) + 130}, 17}, {{1290, World::RiverCentre(1290) + 200}, 16}}};
}

/** Flat test track on the south side, away from everything. */
static TrackDraft Flat(const World &w, Vec2 from, Vec2 to)
{
	return {{{from, Ground(w, from) + 1}, {to, Ground(w, from) + 1}}, INVALID_ID, INVALID_ID, StructureMode::Viaduct};
}

static void PrintIssues(const TrackPlan &plan)
{
	for (const Issue &i : plan.issues) std::printf("    issue %.0f-%.0f m: %s %s\n", i.from, i.to, i.message.c_str(), i.fix.c_str());
}

static bool HasIssue(const TrackPlan &plan, IssueType type)
{
	return std::any_of(plan.issues.begin(), plan.issues.end(), [type](const Issue &i) { return i.type == type; });
}

TEST(world, MapIsRepeatable)
{
	CHECK(World(7).Hash() == World(7).Hash());
	CHECK(World(7).Hash() != World(8).Hash());
	const World w = FreshWorld();
	CHECK(w.Trees().size() > 1500);
	CHECK(Ground(w, {1000, World::RiverCentre(1000)}) < World::WATER_LEVEL - 2);
}

TEST(world, BuildsTheRiverCrossing)
{
	World w = FreshWorld();
	const TrackPlan plan = PlanTrack(w, RiverCrossing());
	PrintIssues(plan);
	REQUIRE(plan.CanBuild());
	std::printf("    %.0f m, radius %.0f m, grade %.1f%%, %lld pounds, cut %.0f m3, fill %.0f m3\n", plan.alignment.Length(), plan.alignment.TightestRadius(), plan.alignment.SteepestGrade() * 100, static_cast<long long>(plan.total), plan.cut, plan.fill);
	for (const StructureSpan &s : plan.spans) std::printf("    structure %d: %.0f to %.0f m\n", static_cast<int>(s.type), s.from, s.to);
	CHECK(std::any_of(plan.spans.begin(), plan.spans.end(), [](const StructureSpan &s) { return s.type == StructureType::Bridge; }));

	/* The bill of the preview is what gets charged. */
	Money sum = 0;
	for (const CostItem &c : plan.costs) sum += c.cost;
	CHECK(sum == plan.total);
	const CommandResult result = w.Execute(BuildTrack{RiverCrossing()});
	CHECK(result.Succeeded());
	CHECK(result.cost == plan.total);
	CHECK(w.Balance() == World::START_MONEY - plan.total);

	/* The ground meets the track on earthworks and stays clear of it everywhere. */
	const Alignment &a = w.GetSection(result.id)->alignment;
	for (double s = 0; s <= a.HorizontalLength(); s += 1) {
		const TrackPose p = a.AtStation(s);
		const double above = p.pos.y - Ground(w, p.pos.Flat());
		CHECK(above > 0.4);
		if (plan.StructureAt(s) == StructureType::Earth) CHECK(above < 1.0);
		CHECK(!w.IsRiver(p.pos.Flat()) || p.pos.y >= World::WATER_LEVEL + rules::WATER_CLEARANCE);
	}
}

TEST(world, GradeProblemIsFoundAndTheFixWorks)
{
	const World w = FreshWorld();
	/* The middle handle sits in a bend, and the climb into it is too steep. */
	TrackDraft draft{{{{200, 300}, 40}, {{500, 300}, 49.6}, {{700, 480}, 54}}, INVALID_ID, INVALID_ID, StructureMode::Viaduct};
	const TrackPlan plan = PlanTrack(w, draft);
	auto it = std::find_if(plan.issues.begin(), plan.issues.end(), [](const Issue &i) { return i.type == IssueType::Grade; });
	REQUIRE(it != plan.issues.end());
	std::printf("    %s %s\n", it->message.c_str(), it->fix.c_str());
	CHECK(it->value > rules::MAX_GRADE);

	/* The stretch is exact: just inside it is too steep, just outside it is not. */
	const Alignment &a = plan.alignment;
	CHECK(std::abs(a.AtStation(it->to - 0.1).grade) > rules::MAX_GRADE);
	CHECK(std::abs(a.AtStation(it->to + 0.1).grade) < rules::MAX_GRADE);
	/* It ends inside the bend, not at a handle. */
	CHECK(a.AtStation(it->to).curvature != 0);

	/* A rejected build costs nothing and changes nothing. */
	World v = w;
	const uint64_t before = v.Hash();
	CHECK(!v.Execute(BuildTrack{draft}).Succeeded());
	CHECK(v.Hash() == before);
	CHECK(v.Balance() == World::START_MONEY);
	CHECK(!v.CanUndo());

	/* Doing what the message says solves it. */
	TrackDraft longer = draft;
	longer.points[0].pos.x -= it->change;
	CHECK(!HasIssue(PlanTrack(w, longer), IssueType::Grade));
	TrackDraft almost = draft;
	almost.points[0].pos.x -= it->change - 2;
	CHECK(HasIssue(PlanTrack(w, almost), IssueType::Grade));
}

TEST(world, RadiusProblemIsFoundAndTheFixWorks)
{
	const World w = FreshWorld();
	const Vec2 corner{500, 300};
	TrackDraft draft{{{{430, 300}, 45}, {corner, 45}, {corner + FromHeading(1.4) * 90, 45}}, INVALID_ID, INVALID_ID, StructureMode::Viaduct};
	const TrackPlan plan = PlanTrack(w, draft);
	auto it = std::find_if(plan.issues.begin(), plan.issues.end(), [](const Issue &i) { return i.type == IssueType::Radius; });
	REQUIRE(it != plan.issues.end());
	std::printf("    %s %s\n", it->message.c_str(), it->fix.c_str());
	CHECK_NEAR(it->value, plan.alignment.TightestRadius(), 1e-9);
	draft.points[0].pos.x -= it->change;
	draft.points[2].pos = corner + FromHeading(1.4) * (90 + it->change);
	CHECK(!HasIssue(PlanTrack(w, draft), IssueType::Radius));
}

TEST(world, CrossingNeedsClearance)
{
	World w = FreshWorld();
	const Vec2 a{600, 500}, b{900, 540}, mid = (a + b) * 0.5;
	const CommandResult built = w.Execute(BuildTrack{Flat(w, a, b)});
	REQUIRE(built.Succeeded());
	const TrackSection &lower = *w.GetSection(built.id);
	const double base = lower.draft.points[0].height;
	REQUIRE(StructureAt(lower.spans, Distance(a, mid)) != StructureType::Tunnel);

	TrackDraft over{{{mid + Vec2{20, -180}, base + 5}, {mid + Vec2{-20, 180}, base + 5}}, INVALID_ID, INVALID_ID, StructureMode::Viaduct};
	TrackPlan plan = PlanTrack(w, over);
	auto it = std::find_if(plan.issues.begin(), plan.issues.end(), [](const Issue &i) { return i.type == IssueType::TrackClearance; });
	REQUIRE(it != plan.issues.end());
	std::printf("    %s %s\n", it->message.c_str(), it->fix.c_str());
	CHECK_NEAR(it->value, 5, 0.01);
	CHECK_NEAR(it->change, 2, 0.11);

	for (ControlPoint &p : over.points) p.height += it->change;
	plan = PlanTrack(w, over);
	CHECK(!HasIssue(plan, IssueType::TrackClearance));
	/* The upper track is on a bridge where it crosses. */
	CHECK(plan.StructureAt(Distance(over.points[0].pos, mid)) == StructureType::Bridge);
	/* The same level is not accepted either. */
	for (ControlPoint &p : over.points) p.height = base;
	CHECK(HasIssue(PlanTrack(w, over), IssueType::TrackClearance));
}

TEST(world, BrushAcrossAChunkBorder)
{
	World w = FreshWorld();
	const double border = Terrain::CHUNK_CELLS * Terrain::SPACING * 2;
	const Vec2 p{border, 200};
	const uint32_t left = w.Ground().ChunkRevision(1, 1), right = w.Ground().ChunkRevision(2, 1);
	const uint64_t before = w.Hash();
	const double height = Ground(w, p);

	CHECK(w.Execute(TerrainBrush{BrushMode::Raise, p, 24, 3}).Succeeded());
	CHECK(w.Execute(TerrainBrush{BrushMode::Raise, p + Vec2{6, 0}, 24, 1, 0.6, 0, {}, 0, true}).Succeeded());
	CHECK(Ground(w, p) > height + 3);
	CHECK(w.Ground().ChunkRevision(1, 1) != left);
	CHECK(w.Ground().ChunkRevision(2, 1) != right);
	CHECK(w.Balance() < World::START_MONEY);
	const uint64_t after = w.Hash();

	/* Both touches of the stroke are undone together, with the money. */
	CHECK(w.Undo());
	CHECK(w.Hash() == before);
	CHECK(!w.CanUndo());
	CHECK(w.Redo());
	CHECK(w.Hash() == after);
}

TEST(world, BrushLeavesRiverAndTrackAlone)
{
	World w = FreshWorld();
	REQUIRE(w.Execute(BuildTrack{RiverCrossing()}).Succeeded());
	const TrackSection &s = w.Sections().begin()->second;
	REQUIRE(StructureAt(s.spans, 60) == StructureType::Earth);
	const TrackPose p = s.alignment.AtStation(60);
	const double before = Ground(w, p.pos.Flat());
	const TerrainBrush brush{BrushMode::Raise, p.pos.Flat(), 30, 4};
	CHECK(PlanTerrain(w, brush).locked > 0);
	CHECK(w.Execute(brush).Succeeded());
	CHECK_NEAR(Ground(w, p.pos.Flat()), before, 1e-9);
	CHECK(!w.Execute(TerrainBrush{BrushMode::Raise, {1000, World::RiverCentre(1000)}, 10, 4}).Succeeded());

	/* Under a bridge the ground may rise, but never into the deck. */
	for (const StructureSpan &span : s.spans) {
		if (span.type != StructureType::Bridge) continue;
		const TrackPose b = s.alignment.AtStation(span.to - 3);
		for (int i = 0; i < 10; i++) (void)w.Execute(TerrainBrush{BrushMode::Raise, b.pos.Flat(), 12, 5});
		CHECK(Ground(w, b.pos.Flat()) < b.pos.y - 0.5);
	}
}

TEST(world, UndoAndRedoRestoreEverything)
{
	World w = FreshWorld();
	std::vector<uint64_t> hashes{0};
	std::vector<Money> money{w.Balance()};
	const uint32_t trees = static_cast<uint32_t>(std::count_if(w.Trees().begin(), w.Trees().end(), [](const Tree &t) { return t.standing; }));
	auto heights = w.Ground().Raw();
	REQUIRE(w.Execute(TerrainBrush{BrushMode::Raise, {600, 700}, 40, 2}).Succeeded());
	const CommandResult built = w.Execute(BuildTrack{RiverCrossing()});
	REQUIRE(built.Succeeded());
	REQUIRE(w.Execute(DemolishTrack{built.id}).Succeeded());
	const uint64_t last = w.Hash();
	CHECK(w.Undo() && w.Undo() && w.Undo() && !w.Undo());
	CHECK(w.Balance() == World::START_MONEY);
	CHECK(w.Ground().Raw() == heights);
	CHECK(w.Sections().empty() && w.Nodes().empty());
	CHECK(trees == static_cast<uint32_t>(std::count_if(w.Trees().begin(), w.Trees().end(), [](const Tree &t) { return t.standing; })));
	CHECK(w.Redo() && w.Redo() && w.Redo() && !w.Redo());
	CHECK(w.Hash() == last);
	/* Once time passes, edits are final. */
	w.Tick();
	CHECK(!w.CanUndo() && !w.CanRedo());
}

TEST(world, ContinuesAnExistingTrackSmoothly)
{
	World w = FreshWorld();
	const CommandResult first = w.Execute(BuildTrack{Flat(w, {300, 250}, {600, 300})});
	REQUIRE(first.Succeeded());
	const NodeID end = w.GetSection(first.id)->end;
	const TrackPose open = *w.OpenEnd(end);

	TrackDraft bad{{{open.pos.Flat(), open.pos.y}, {open.pos.Flat() + FromHeading(open.heading + 0.3) * 200, open.pos.y}}, end, INVALID_ID, StructureMode::Viaduct};
	CHECK(HasIssue(PlanTrack(w, bad), IssueType::Join));

	const Vec2 ahead = open.pos.Flat() + FromHeading(open.heading) * 150;
	TrackDraft good{{{open.pos.Flat(), open.pos.y}, {ahead, open.pos.y + 2}, {ahead + FromHeading(open.heading + 0.5) * 180, open.pos.y + 3}}, end, INVALID_ID, StructureMode::Viaduct};
	PrintIssues(PlanTrack(w, good));
	const CommandResult second = w.Execute(BuildTrack{good});
	REQUIRE(second.Succeeded());
	const TrackPose joined = w.GetSection(second.id)->alignment.AtStation(0);
	CHECK_NEAR(Distance(joined.pos, open.pos), 0, 1e-9);
	CHECK_NEAR(WrapAngle(joined.heading - open.heading), 0, 1e-9);
	CHECK_NEAR(joined.grade, open.grade, 1e-9);
	CHECK(!w.OpenEnd(end).has_value());
	CHECK(TraceRoute(w, first.id, false).size() == 2);
}

/** Run a train over a track and check that it stays exactly on it. */
static void CheckRide(World &w, int ticks)
{
	std::vector<VehiclePose> last = TrainPoses(w, *OnlyTrain(w));
	double worst_offset = 0, worst_body = 0, worst_jump = 0, worst_gap = 0;
	int reversals = 0;
	double top_speed = 0;
	for (int t = 0; t < ticks; t++) {
		const int8_t direction = OnlyTrain(w)->direction;
		const double position = OnlyTrain(w)->position;
		w.Tick();
		const Train &train = *OnlyTrain(w);
		reversals += train.direction != direction;
		top_speed = std::max(top_speed, train.speed);
		const std::vector<VehiclePose> poses = TrainPoses(w, train);
		for (size_t i = 0; i < poses.size(); i++) {
			const VehicleSpec &spec = GetVehicleSpec(poses[i].kind);
			for (const auto &[pose, distance] : {std::pair(poses[i].front, poses[i].front_distance), std::pair(poses[i].rear, poses[i].rear_distance)}) {
				worst_offset = std::max(worst_offset, Distance(pose.pos, RoutePose(w, train, distance).pos));
			}
			/* A rigid body: the bogies never move towards or away from each other. */
			worst_body = std::max(worst_body, std::abs(Distance(poses[i].front.pos, poses[i].rear.pos) - spec.bogie_spacing));
			/* No teleporting: a wheel moves as far as the speed allows. */
			worst_jump = std::max(worst_jump, std::abs(Distance(poses[i].front.pos, last[i].front.pos) - std::abs(train.position - position)));
			if (i > 0) {
				const double gap = poses[i - 1].rear_distance - poses[i].front_distance;
				const double wanted = (GetVehicleSpec(poses[i - 1].kind).length - GetVehicleSpec(poses[i - 1].kind).bogie_spacing + spec.length - spec.bogie_spacing) / 2;
				worst_gap = std::max(worst_gap, std::abs(gap - wanted));
			}
		}
		worst_jump = std::max(worst_jump, std::abs(train.position - position) - std::max(train.speed, 0.3) / TICKS_PER_SECOND);
		last = poses;
	}
	std::printf("    top speed %.0f km/h, %d reversals, body error %.2g m, step error %.2g m\n", top_speed * 3.6, reversals, worst_body, worst_jump);
	CHECK(worst_offset < 1e-9);
	CHECK(worst_body < 1e-6);
	CHECK(worst_jump < 0.005);
	CHECK(worst_gap < 1e-9);
	CHECK(top_speed > 3);
}

TEST(world, SlowTrainInTheTightestBend)
{
	World w = FreshWorld(GameMode::Creative);
	const Vec2 corner{520, 300};
	TrackDraft draft{{{{300, 300}, 40}, {corner, 40, rules::MIN_RADIUS}, {corner + FromHeading(1.5) * 220, 42}}, INVALID_ID, INVALID_ID, StructureMode::Viaduct};
	const TrackPlan plan = PlanTrack(w, draft);
	PrintIssues(plan);
	REQUIRE(plan.CanBuild());
	CHECK_NEAR(plan.alignment.TightestRadius(), rules::MIN_RADIUS, 1e-9);
	const CommandResult built = w.Execute(BuildTrack{draft});
	REQUIRE(built.Succeeded());
	REQUIRE(w.Execute(PlaceTrain{built.id}).Succeeded());
	double in_bend = 0;
	for (int i = 0; i < 1600; i++) {
		w.Tick();
		const Train &t = *OnlyTrain(w);
		for (double d = 0; d < t.Length(); d += 5) {
			if (std::abs(RoutePose(w, t, t.position - d).curvature) > 0.999 / rules::MIN_RADIUS) in_bend = std::max(in_bend, t.speed);
		}
	}
	CHECK(in_bend > 0);
	CHECK(in_bend <= CurveSpeed(1 / rules::MIN_RADIUS) + 0.3);
	CheckRide(w, 3000);
}

TEST(world, RidesTheRiverCrossing)
{
	World w = FreshWorld(GameMode::Creative);
	const CommandResult built = w.Execute(BuildTrack{RiverCrossing()});
	REQUIRE(built.Succeeded());
	REQUIRE(w.Execute(PlaceTrain{built.id}).Succeeded());
	CheckRide(w, 6000);
	CHECK(!w.Execute(DemolishTrack{built.id}).Succeeded());
	CHECK(w.Sections().size() == 1);
}

TEST(world, TrainCrossesAJoint)
{
	World w = FreshWorld(GameMode::Creative);
	const CommandResult first = w.Execute(BuildTrack{Flat(w, {300, 250}, {600, 300})});
	const NodeID start = w.GetSection(first.id)->start;
	REQUIRE(w.Execute(PlaceTrain{first.id}).Succeeded());
	const Vec3 front = TrainPoses(w, *OnlyTrain(w))[0].front.pos;
	/* Extend the start of the line, which moves the origin of the route. The train must not move. */
	const TrackPose open = *w.OpenEnd(start);
	const Vec2 ahead = open.pos.Flat() + FromHeading(open.heading) * 180;
	const TrackPlan plan = PlanTrack(w, {{{open.pos.Flat(), open.pos.y}, {ahead, open.pos.y}}, start, INVALID_ID, StructureMode::Viaduct});
	PrintIssues(plan);
	const CommandResult second = w.Execute(BuildTrack{plan.draft});
	REQUIRE(second.Succeeded());
	CHECK_NEAR(Distance(TrainPoses(w, *OnlyTrain(w))[0].front.pos, front), 0, 1e-6);
	CHECK(OnlyTrain(w)->route.size() == 2);
	CheckRide(w, 5000);
	/* While on both sections, neither can go. */
	bool both = false;
	for (int i = 0; i < 6000 && !both; i++) {
		w.Tick();
		both = OccupiedSections(*OnlyTrain(w)).size() == 2;
	}
	CHECK(both);
	CHECK(!w.Execute(DemolishTrack{first.id}).Succeeded());
	CHECK(!w.Execute(DemolishTrack{second.id}).Succeeded());
}

TEST(world, ReloadMidTripContinuesTheSame)
{
	World w = FreshWorld(GameMode::Creative);
	const CommandResult built = w.Execute(BuildTrack{RiverCrossing()});
	REQUIRE(built.Succeeded());
	REQUIRE(w.Execute(TerrainBrush{BrushMode::Smooth, {600, 500}, 30, 1}).Succeeded());
	REQUIRE(w.Execute(PlaceTrain{built.id}).Succeeded());

	/* Stop the clock halfway across the bridge. */
	const TrackSection &s = *w.GetSection(built.id);
	auto on_bridge = [&] {
		const Train &t = *OnlyTrain(w);
		return StructureAt(s.spans, s.alignment.StationFromDistance(t.position - t.Length() / 2)) == StructureType::Bridge;
	};
	for (int i = 0; i < 6000 && !on_bridge(); i++) w.Tick();
	REQUIRE(on_bridge());

	const auto folder = std::filesystem::temp_directory_path() / "riverfold_test";
	std::filesystem::remove_all(folder);
	const auto path = folder / "bridge.rvf";
	CHECK(SaveWorld(w, path).empty());
	std::string error;
	std::unique_ptr<World> loaded = LoadWorld(path, error);
	REQUIRE(loaded != nullptr);
	CHECK(error.empty());
	CHECK(loaded->Hash() == w.Hash());
	for (int i = 0; i < 4000; i++) {
		w.Tick();
		loaded->Tick();
	}
	CHECK(loaded->Hash() == w.Hash());

	/* A second save keeps the first as backup, and a damaged save falls back to it. */
	CHECK(SaveWorld(w, path).empty());
	CHECK(std::filesystem::exists(folder / "bridge.rvf.bak"));
	{
		std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
		file.seekp(5000);
		file.put('x');
		file.put('y');
	}
	loaded = LoadWorld(path, error);
	REQUIRE(loaded != nullptr);
	CHECK(!error.empty());
	std::filesystem::remove_all(folder);
}

TEST(world, RejectsDamagedSaves)
{
	const World w = FreshWorld(GameMode::Creative);
	std::vector<uint8_t> data = PackWorld(w);
	std::string error;
	CHECK(UnpackWorld(data, error) != nullptr);
	std::vector<uint8_t> shorter(data.begin(), data.end() - 10);
	CHECK(UnpackWorld(shorter, error) == nullptr);
	CHECK(UnpackWorld({}, error) == nullptr);
	CHECK(UnpackWorld(std::vector<uint8_t>(100, 'O'), error) == nullptr);
	data[8] = 99;
	CHECK(UnpackWorld(data, error) == nullptr);
	CHECK(error.find("newer") != std::string::npos);
}
