/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file world.cpp Implementation of the world and its commands. */

#include "world.h"

#include <cstring>

namespace rf {

/** Undo steps to remember. */
static constexpr size_t MAX_UNDO = 100;

World::World(uint32_t seed) : seed(seed), random_state(0x9E3779B97F4A7C15ull ^ seed)
{
	this->Generate();
	this->LockBuildings();
}

double World::Random()
{
	this->random_state ^= this->random_state << 13;
	this->random_state ^= this->random_state >> 7;
	this->random_state ^= this->random_state << 17;
	return static_cast<double>(this->random_state >> 11) / 9007199254740992.0;
}

double World::RiverCentre(double x)
{
	return 930 + 250 * std::sin((x - 420) / 420) + 40 * std::sin(x / 150);
}

/** Even step from 0 to 1. */
static double Smooth(double from, double to, double value)
{
	const double t = std::clamp((value - from) / (to - from), 0.0, 1.0);
	return t * t * (3 - 2 * t);
}

void World::Generate()
{
	std::vector<Vec2> centre;
	for (double x = -200; x <= Terrain::SIZE + 200; x += 8) centre.push_back({x, RiverCentre(x)});

	/* Buildings stand on the inside of the big bend, close to the river. */
	auto on_bank = [](double x, double away) { return Vec2{x, RiverCentre(x) + away}; };
	const double mill_x = 1070;
	auto bank_heading = [](double x) { return std::atan2(RiverCentre(x + 1) - RiverCentre(x - 1), 2.0); };
	this->buildings = {
		{BuildingKind::Mill, "The old mill", on_bank(mill_x, 58), bank_heading(mill_x), {17, 9}, 17},
		{BuildingKind::Warehouse, "The brick warehouse", on_bank(mill_x + 62, 62), bank_heading(mill_x + 62), {14, 8}, 8},
		{BuildingKind::Barn, "Hill Farm barn", {520, 1560}, 0.35, {14, 7}, 6},
		{BuildingKind::House, "Hill Farm house", {556, 1590}, 0.35, {6, 4.5}, 5.5},
		{BuildingKind::Silo, "Hill Farm silo", {496, 1540}, 0, {3.5, 3.5}, 13},
	};
	static const char *const HOUSES[] = {"Mill Lane 1", "Mill Lane 2", "Mill Lane 3", "Mill Lane 4", "Mill Lane 5", "Mill Lane 6", "Mill Lane 7"};
	for (int i = 0; i < 7; i++) {
		const double x = 1190 + i * 27;
		this->buildings.push_back({BuildingKind::House, HOUSES[i], on_bank(x, 120 + (i % 3) * 5), bank_heading(x) + (i % 2 == 0 ? 0.05 : -0.08), {5.5, 4.5}, 5.5});
	}

	this->river.assign(static_cast<size_t>(Terrain::SAMPLES) * Terrain::SAMPLES, 0);
	this->locks.assign(this->river.size(), 0);
	std::vector<double> river_distance(this->river.size());

	for (int z = 0; z < Terrain::SAMPLES; z++) {
		for (int x = 0; x < Terrain::SAMPLES; x++) {
			const uint32_t index = Terrain::Index(x, z);
			const Vec2 p = Terrain::SamplePos(index);

			/* The closest point of the river is never much further than straight north or south. */
			const double direct = std::abs(p.z - RiverCentre(p.x));
			double nearest = direct;
			const int middle = static_cast<int>((p.x + 200) / 8);
			const int range = std::min(static_cast<int>(direct / 8) + 1, 45);
			for (int i = std::max(0, middle - range); i + 1 < static_cast<int>(centre.size()) && i <= middle + range; i++) {
				const Vec2 a = centre[i], d = centre[i + 1] - a;
				const double t = std::clamp(Dot(p - a, d) / Dot(d, d), 0.0, 1.0);
				nearest = std::min(nearest, Distance(p, a + d * t));
			}
			river_distance[index] = nearest;

			const bool north = p.z > RiverCentre(p.x);
			const double noise = ValueNoise(p * (1 / 310.0), this->seed) + 0.45 * ValueNoise(p * (1 / 120.0), this->seed + 1) + 0.12 * ValueNoise(p * (1 / 37.0), this->seed + 2);
			double height;
			if (nearest < RIVER_HALF_WIDTH) {
				const double t = nearest / RIVER_HALF_WIDTH;
				height = WATER_LEVEL - 3.2 * (1 - t * t * t) - 0.2;
			} else {
				const double away = nearest - RIVER_HALF_WIDTH;
				height = WATER_LEVEL - 0.2 + 3.4 * Smooth(0, 16, away);
				height += Smooth(30, 220, away) * (1.5 + noise * 1.6);
				height += Smooth(north ? 230 : 300, north ? 900 : 1000, away) * ((north ? 62 : 40) + noise * 22);
				height += Smooth(60, 500, away) * noise * 2;
				height = std::max(height, WATER_LEVEL + 0.4 * std::min(1.0, away / 4));
			}
			this->terrain.SetRaw(index, static_cast<int32_t>(std::lround(height * 1000)));
			this->river[index] = nearest < RIVER_HALF_WIDTH + 1;
		}
	}

	/* Level the ground under each building. */
	for (const Building &b : this->buildings) {
		const double ground = this->terrain.HeightAt(b.pos);
		const double inner = Length(b.half_size) + 3;
		const double outer = inner + 14;
		for (int z = static_cast<int>((b.pos.z - outer) / Terrain::SPACING); z <= (b.pos.z + outer) / Terrain::SPACING; z++) {
			for (int x = static_cast<int>((b.pos.x - outer) / Terrain::SPACING); x <= (b.pos.x + outer) / Terrain::SPACING; x++) {
				const uint32_t index = Terrain::Index(x, z);
				if (this->river[index]) continue;
				const double t = 1 - Smooth(inner, outer, Distance(Terrain::SamplePos(index), b.pos));
				const double now = this->terrain.SampleHeight(x, z);
				this->terrain.SetRaw(index, static_cast<int32_t>(std::lround((now + (ground - now) * t) * 1000)));
			}
		}
	}

	/* Willows on the banks, woods on the hills, and a few trees between the fields. */
	for (int attempt = 0; attempt < 60000 && this->trees.size() < 4200; attempt++) {
		const Vec2 p{8 + this->Random() * (Terrain::SIZE - 16), 8 + this->Random() * (Terrain::SIZE - 16)};
		const double chance = this->Random();
		const double size = 0.75 + this->Random() * 0.55;
		const double pick = this->Random();
		const uint32_t index = Terrain::Index(static_cast<int>(p.x / Terrain::SPACING), static_cast<int>(p.z / Terrain::SPACING));
		const double away = river_distance[index] - RIVER_HALF_WIDTH;
		if (away < 3) continue;

		const double wood = ValueNoise(p * (1 / 170.0), this->seed + 7) + 0.4 * ValueNoise(p * (1 / 60.0), this->seed + 8);
		double density = 0.004;
		if (away < 14) density = 0.10;
		if (away > 220 && wood > 0.25) density = 0.75;
		if (chance > density) continue;
		if (std::any_of(this->buildings.begin(), this->buildings.end(), [p](const Building &b) { return Distance(b.pos, p) < Length(b.half_size) + 7; })) continue;

		const uint8_t kind = away < 14 ? 0 : (pick < 0.86 ? 1 : 2);
		this->trees.push_back({p, static_cast<float>(size), kind, true});
	}
}

void World::LockBuildings()
{
	for (const Building &b : this->buildings) {
		const Vec2 along = FromHeading(b.heading);
		const double reach = Length(b.half_size) + 3;
		for (int z = static_cast<int>((b.pos.z - reach) / Terrain::SPACING); z <= (b.pos.z + reach) / Terrain::SPACING; z++) {
			for (int x = static_cast<int>((b.pos.x - reach) / Terrain::SPACING); x <= (b.pos.x + reach) / Terrain::SPACING; x++) {
				const Vec2 rel = Terrain::SamplePos(Terrain::Index(x, z)) - b.pos;
				if (std::abs(Dot(rel, along)) <= b.half_size.x + 3 && std::abs(Dot(rel, LeftOf(along))) <= b.half_size.z + 3) this->locks[Terrain::Index(x, z)]++;
			}
		}
	}
}

const TrackSection *World::GetSection(SectionID id) const
{
	auto it = this->sections.find(id);
	return it == this->sections.end() ? nullptr : &it->second;
}

bool World::IsRiver(Vec2 pos) const
{
	const int x = std::clamp(static_cast<int>(std::lround(pos.x / Terrain::SPACING)), 0, Terrain::SAMPLES - 1);
	const int z = std::clamp(static_cast<int>(std::lround(pos.z / Terrain::SPACING)), 0, Terrain::SAMPLES - 1);
	return this->IsRiver(Terrain::Index(x, z));
}

std::optional<TrackPose> World::OpenEnd(NodeID id) const
{
	auto it = this->nodes.find(id);
	if (it == this->nodes.end() || it->second.sections.size() != 1) return {};
	const TrackSection &s = this->sections.at(it->second.sections[0]);
	if (s.end == id) return s.alignment.AtStation(s.alignment.HorizontalLength());
	TrackPose pose = s.alignment.AtStation(0);
	pose.heading = WrapAngle(pose.heading + PI);
	pose.grade = -pose.grade;
	pose.curvature = -pose.curvature;
	return pose;
}

void World::ChangeLocks(const TrackSection &section, int change)
{
	/* Mark each sample once, however many points of the track are close to it. */
	std::vector<uint32_t> samples;
	constexpr double REACH = 7;
	for (const StructureSpan &span : section.spans) {
		if (span.type != StructureType::Earth) continue;
		for (double s = span.from;; s += 2) {
			const Vec2 p = section.alignment.AtStation(std::min(s, span.to)).pos.Flat();
			for (int z = static_cast<int>(std::ceil((p.z - REACH) / Terrain::SPACING)); z <= (p.z + REACH) / Terrain::SPACING; z++) {
				for (int x = static_cast<int>(std::ceil((p.x - REACH) / Terrain::SPACING)); x <= (p.x + REACH) / Terrain::SPACING; x++) {
					const uint32_t index = Terrain::Index(x, z);
					if (Distance(Terrain::SamplePos(index), p) <= REACH) samples.push_back(index);
				}
			}
			if (s >= span.to) break;
		}
	}
	std::sort(samples.begin(), samples.end());
	samples.erase(std::unique(samples.begin(), samples.end()), samples.end());
	for (uint32_t index : samples) this->locks[index] = static_cast<uint8_t>(this->locks[index] + change);
}

void World::AddSection(SectionID id, const TrackSection &section)
{
	auto connect = [&](NodeID node, const ControlPoint &point) {
		TrackNode &n = this->nodes[node];
		n.pos = point.pos;
		n.height = point.height;
		n.sections.push_back(id);
		std::sort(n.sections.begin(), n.sections.end());
	};
	connect(section.start, section.draft.points.front());
	connect(section.end, section.draft.points.back());
	this->sections.emplace(id, section);
	this->ChangeLocks(section, 1);
}

void World::RemoveSection(SectionID id)
{
	const auto it = this->sections.find(id);
	for (NodeID node : {it->second.start, it->second.end}) {
		auto n = this->nodes.find(node);
		std::erase(n->second.sections, id);
		if (n->second.sections.empty()) this->nodes.erase(n);
	}
	this->ChangeLocks(it->second, -1);
	this->sections.erase(it);
}

void World::ApplyEdit(const Edit &edit, bool forward)
{
	for (const auto &[id, section] : forward ? edit.removed : edit.added) this->RemoveSection(id);
	if (forward) {
		this->terrain.Apply(edit.terrain);
	} else {
		this->terrain.Revert(edit.terrain);
	}
	for (const auto &[id, section] : forward ? edit.added : edit.removed) this->AddSection(id, section);
	for (uint32_t tree : edit.trees) this->trees[tree].standing = !forward;
	this->money -= forward ? edit.cost : -edit.cost;
	if (!edit.brush) this->revision++;
	this->UpdateRoute();
}

void World::UpdateRoute()
{
	if (!this->train.has_value()) return;
	Train &t = *this->train;
	/* Hold on to a section under the train, and trace the rest again. */
	const SectionID anchor = OccupiedSections(t).front();
	const RouteLeg old = *std::find_if(t.route.begin(), t.route.end(), [anchor](const RouteLeg &l) { return l.section == anchor; });
	t.route = TraceRoute(*this, anchor, old.reversed);
	const RouteLeg now = *std::find_if(t.route.begin(), t.route.end(), [anchor](const RouteLeg &l) { return l.section == anchor; });
	t.position += now.start - old.start;
}

CommandResult World::Execute(const Command &command)
{
	return std::visit([this](const auto &c) { return this->Run(c); }, command);
}

CommandResult World::Run(const BuildTrack &command)
{
	TrackPlan plan = PlanTrack(*this, command.draft);
	if (!plan.CanBuild()) return {plan.issues.empty() ? "This track cannot be built." : plan.issues.front().message};

	const SectionID id = this->next_id++;
	TrackSection section;
	section.start = plan.draft.start_node != INVALID_ID ? plan.draft.start_node : this->next_id++;
	section.end = plan.draft.end_node != INVALID_ID ? plan.draft.end_node : this->next_id++;
	if (plan.draft.start_node != INVALID_ID) section.start_grade = this->OpenEnd(plan.draft.start_node)->grade;
	if (plan.draft.end_node != INVALID_ID) section.end_grade = -this->OpenEnd(plan.draft.end_node)->grade;
	section.draft = std::move(plan.draft);
	section.spans = std::move(plan.spans);
	section.alignment = std::move(plan.alignment);

	Edit edit;
	edit.terrain = std::move(plan.terrain);
	edit.trees = std::move(plan.trees);
	edit.added.emplace(id, std::move(section));
	edit.cost = plan.total;
	this->ApplyEdit(edit, true);
	this->undo_stack.push_back(std::move(edit));
	if (this->undo_stack.size() > MAX_UNDO) this->undo_stack.erase(this->undo_stack.begin());
	this->redo_stack.clear();
	return {{}, plan.total, id};
}

CommandResult World::Run(const TerrainBrush &command)
{
	TerrainPlan plan = PlanTerrain(*this, command);
	if (!plan.error.empty()) return {plan.error};

	Edit edit;
	edit.brush = true;
	edit.terrain = std::move(plan.changes);
	edit.cost = plan.total;
	this->ApplyEdit(edit, true);
	this->redo_stack.clear();

	if (command.continue_stroke && !this->undo_stack.empty() && this->undo_stack.back().brush) {
		/* Merge, and keep the oldest height of each sample. Both lists are sorted by index. */
		Edit &last = this->undo_stack.back();
		std::vector<TerrainChange> merged;
		merged.reserve(last.terrain.size() + edit.terrain.size());
		auto a = last.terrain.begin();
		auto b = edit.terrain.begin();
		while (a != last.terrain.end() || b != edit.terrain.end()) {
			if (b == edit.terrain.end() || (a != last.terrain.end() && a->index < b->index)) {
				merged.push_back(*a++);
			} else if (a == last.terrain.end() || b->index < a->index) {
				merged.push_back(*b++);
			} else {
				merged.push_back({a->index, a->before, b->after});
				++a;
				++b;
			}
		}
		last.terrain = std::move(merged);
		last.cost += edit.cost;
	} else {
		this->undo_stack.push_back(std::move(edit));
		if (this->undo_stack.size() > MAX_UNDO) this->undo_stack.erase(this->undo_stack.begin());
	}
	return {{}, plan.total};
}

CommandResult World::Run(const DemolishTrack &command)
{
	const TrackSection *section = this->GetSection(command.section);
	if (section == nullptr) return {"There is no track here."};
	if (this->train.has_value()) {
		const std::vector<SectionID> occupied = OccupiedSections(*this->train);
		if (std::find(occupied.begin(), occupied.end(), command.section) != occupied.end()) return {"A train is on this track. Move or remove it first."};
	}
	const Money cost = static_cast<Money>(std::llround(section->alignment.Length() * rules::DEMOLITION_PER_METRE));
	if (cost > this->money) return {"There is not enough money for this."};

	Edit edit;
	edit.removed.emplace(command.section, *section);
	edit.cost = cost;
	this->ApplyEdit(edit, true);
	this->undo_stack.push_back(std::move(edit));
	this->redo_stack.clear();
	return {{}, cost};
}

CommandResult World::Run(const PlaceTrain &command)
{
	if (this->GetSection(command.section) == nullptr) return {"Choose a track first."};
	Train t;
	t.vehicles = {VehicleKind::Locomotive, VehicleKind::GrainWagon, VehicleKind::GrainWagon, VehicleKind::GrainWagon};
	t.route = TraceRoute(*this, command.section, false);
	const double length = t.Length();
	if (t.RouteLength() < length + 20) return {"The track is too short for the test train. It needs at least 75 m."};
	t.position = length + 5;
	this->train = std::move(t);
	return {};
}

CommandResult World::Run(const RemoveTrain &)
{
	if (!this->train.has_value()) return {"There is no train."};
	this->train.reset();
	return {};
}

CommandResult World::Run(const SetTrainRunning &command)
{
	if (!this->train.has_value()) return {"There is no train."};
	this->train->running = command.running;
	return {};
}

bool World::Undo()
{
	if (this->undo_stack.empty()) return false;
	if (this->train.has_value()) {
		for (SectionID id : OccupiedSections(*this->train)) {
			if (this->undo_stack.back().added.contains(id)) return false;
		}
	}
	this->ApplyEdit(this->undo_stack.back(), false);
	this->redo_stack.push_back(std::move(this->undo_stack.back()));
	this->undo_stack.pop_back();
	return true;
}

bool World::Redo()
{
	if (this->redo_stack.empty()) return false;
	if (this->train.has_value()) {
		for (SectionID id : OccupiedSections(*this->train)) {
			if (this->redo_stack.back().removed.contains(id)) return false;
		}
	}
	this->ApplyEdit(this->redo_stack.back(), true);
	this->undo_stack.push_back(std::move(this->redo_stack.back()));
	this->redo_stack.pop_back();
	return true;
}

void World::Tick()
{
	this->undo_stack.clear();
	this->redo_stack.clear();
	this->tick++;
	if (this->train.has_value()) TickTrain(*this, *this->train);
}

uint64_t World::Hash() const
{
	uint64_t hash = 0xCBF29CE484222325ull;
	auto add = [&hash](const auto &value) {
		unsigned char bytes[sizeof(value)];
		std::memcpy(bytes, &value, sizeof(value));
		for (unsigned char b : bytes) hash = (hash ^ b) * 0x100000001B3ull;
	};
	add(this->seed);
	add(this->random_state);
	add(this->tick);
	add(this->money);
	add(this->next_id);
	for (int32_t h : this->terrain.Raw()) add(h);
	for (uint8_t l : this->locks) add(l);
	for (const Tree &t : this->trees) add(t.standing);
	for (const auto &[id, s] : this->sections) {
		add(id);
		add(s.start);
		add(s.end);
		add(s.alignment.Length());
		for (const ControlPoint &p : s.draft.points) {
			add(p.pos.x);
			add(p.pos.z);
			add(p.height);
			add(p.radius);
		}
		for (const StructureSpan &span : s.spans) {
			add(span.type);
			add(span.from);
			add(span.to);
		}
	}
	if (this->train.has_value()) {
		add(this->train->position);
		add(this->train->speed);
		add(this->train->direction);
		add(this->train->wait_ticks);
		add(this->train->running);
		add(this->train->status);
		for (const RouteLeg &leg : this->train->route) {
			add(leg.section);
			add(leg.reversed);
			add(leg.start);
		}
	}
	return hash;
}

} // namespace rf
