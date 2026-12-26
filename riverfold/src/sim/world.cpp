/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file world.cpp Implementation of the world and its commands. */

#include "world.h"

#include <set>

#include <cstring>

namespace rf {

/** Undo steps to remember. */
static constexpr size_t MAX_UNDO = 100;

World::World(uint32_t seed, GameMode mode) : seed(seed), random_state(0x9E3779B97F4A7C15ull ^ seed), mode(mode)
{
	this->companies.push_back({"River Bend Railway", START_MONEY});
	this->Generate();
	this->LockBuildings();
	for (uint32_t i = 0; i < this->buildings.size(); i++) {
		if (this->buildings[i].kind == BuildingKind::Barn) this->industries.push_back({IndustryKind::Farm, i, rules::FARM_START, rules::FARM_START, true});
		if (this->buildings[i].kind == BuildingKind::Mill) this->industries.push_back({IndustryKind::Mill, i});
	}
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
	return 930 + 250 * Sin((x - 420) / 420) + 40 * Sin(x / 150);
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
	auto bank_heading = [](double x) { return Atan2(RiverCentre(x + 1) - RiverCentre(x - 1), 2.0); };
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

std::vector<uint32_t> World::SamplesUnder(const TrackSection &section)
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
	return samples;
}

void World::ChangeLocks(const TrackSection &section, int change)
{
	for (uint32_t index : SamplesUnder(section)) this->locks[index] = static_cast<uint8_t>(this->locks[index] + change);
}

void World::AddSection(SectionID id, const TrackSection &section)
{
	auto connect = [&](NodeID node, Vec2 pos, double height) {
		TrackNode &n = this->nodes[node];
		n.pos = pos;
		n.height = height;
		n.sections.push_back(id);
		std::sort(n.sections.begin(), n.sections.end());
	};
	connect(section.start, section.draft.points.front().pos, section.alignment.AtStation(0).pos.y);
	connect(section.end, section.draft.points.back().pos, section.alignment.AtStation(section.alignment.HorizontalLength()).pos.y);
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
	for (const auto &[id, f] : forward ? edit.removed_facilities : edit.added_facilities) {
		this->wasted += this->facilities.at(id).waiting;
		this->facilities.erase(id);
	}
	for (const auto &[id, f] : forward ? edit.added_facilities : edit.removed_facilities) {
		this->facilities.emplace(id, f);
		this->wasted -= f.waiting;
	}
	for (uint32_t tree : edit.trees) this->trees[tree].standing = !forward;
	this->Book(edit.company, LedgerKind::Construction, forward ? -edit.cost : edit.cost);
	if (!edit.brush) this->revision++;
	this->UpdateRoutes();
}

/** Carry out a new edit and remember it for undo. */
void World::Commit(Edit &&edit)
{
	this->ApplyEdit(edit, true);
	this->undo_stack.push_back(std::move(edit));
	if (this->undo_stack.size() > MAX_UNDO) this->undo_stack.erase(this->undo_stack.begin());
	this->redo_stack.clear();
}

void World::UpdateRoutes()
{
	for (auto &[id, t] : this->trains) {
		/* Hold on to a section under the train, and trace the rest again. */
		const SectionID anchor = OccupiedSections(t).front();
		const RouteLeg old = *std::find_if(t.route.begin(), t.route.end(), [anchor](const RouteLeg &l) { return l.section == anchor; });
		t.route = TraceRoute(*this, anchor, old.reversed);
		const RouteLeg now = *std::find_if(t.route.begin(), t.route.end(), [anchor](const RouteLeg &l) { return l.section == anchor; });
		t.position = std::min(t.position + now.start - old.start, t.RouteLength());
	}
}

/** Is there a train on something that would disappear? */
bool World::Blocked(const Edit &edit, bool forward) const
{
	const auto &gone = forward ? edit.removed : edit.added;
	for (const auto &[id, t] : this->trains) {
		for (SectionID section : OccupiedSections(t)) {
			if (!gone.contains(section)) continue;
			auto level = edit.levelled.find(section);
			if (level == edit.levelled.end()) return true;
			/* This track only changes in one place. */
			const RouteLeg &leg = *std::find_if(t.route.begin(), t.route.end(), [section](const RouteLeg &l) { return l.section == section; });
			double head = t.position - leg.start, tail = head - t.Length();
			if (leg.reversed) {
				std::swap(head, tail);
				head = leg.length - head;
				tail = leg.length - tail;
			}
			if (head > level->second.first - 2 && tail < level->second.second + 2) return true;
		}
	}
	for (const auto &[id, f] : forward ? edit.removed_facilities : edit.added_facilities) {
		if (this->TrainAt(f) != INVALID_ID) return true;
	}
	return false;
}

/** Can two trains meet on the same line? */
bool World::LinesAreShared() const
{
	std::set<SectionID> seen;
	for (const auto &[id, t] : this->trains) {
		for (const RouteLeg &leg : t.route) {
			if (!seen.insert(leg.section).second) return true;
		}
	}
	return false;
}

CommandResult World::Execute(const Command &command, CompanyID company)
{
	if ((company == 0 || company > this->companies.size()) && !std::holds_alternative<FoundCompany>(command)) return {"This company does not exist."};
	return std::visit([this, company](const auto &c) { return this->Run(c, company); }, command);
}

CommandResult World::Run(const BuildTrack &command, CompanyID company)
{
	TrackPlan plan = PlanTrack(*this, command.draft, company);
	if (!plan.CanBuild()) return {plan.issues.empty() ? "This track cannot be built." : plan.issues.front().message};

	const SectionID id = this->next_id++;
	TrackSection section;
	section.owner = company;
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
	edit.company = company;
	edit.cost = this->mode == GameMode::Creative ? 0 : plan.total;
	const Money cost = edit.cost;
	this->Commit(std::move(edit));
	return {{}, cost, id};
}

CommandResult World::Run(const TerrainBrush &command, CompanyID company)
{
	TerrainPlan plan = PlanTerrain(*this, command, company);
	if (!plan.error.empty()) return {plan.error};

	Edit edit;
	edit.brush = true;
	edit.company = company;
	edit.terrain = std::move(plan.changes);
	edit.cost = this->mode == GameMode::Creative ? 0 : plan.total;
	const Money cost = edit.cost;
	this->ApplyEdit(edit, true);
	this->redo_stack.clear();

	if (command.continue_stroke && !this->undo_stack.empty() && this->undo_stack.back().brush && this->undo_stack.back().company == company) {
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
	return {{}, cost};
}

CommandResult World::Run(const DemolishTrack &command, CompanyID company)
{
	const TrackSection *section = this->GetSection(command.section);
	if (section == nullptr) return {"There is no track here."};
	if (section->owner != company) return {"This track belongs to another company."};
	for (const auto &[id, f] : this->facilities) {
		if (f.section == command.section) return {f.name + " stands on this track. Remove it first."};
	}
	Edit edit;
	edit.company = company;
	edit.removed.emplace(command.section, *section);
	if (this->Blocked(edit, true)) return {"A train is on this track. Move or remove it first."};
	const Money cost = this->mode == GameMode::Creative ? 0 : static_cast<Money>(std::llround(section->alignment.Length() * rules::DEMOLITION_PER_METRE));
	if (!this->CanPay(company, cost)) return {"There is not enough money for this."};
	edit.cost = cost;
	this->Commit(std::move(edit));
	return {{}, cost};
}

bool World::Undo(CompanyID company)
{
	if (!this->CanUndo(company) || this->Blocked(this->undo_stack.back(), false)) return false;
	this->ApplyEdit(this->undo_stack.back(), false);
	if (this->LinesAreShared()) {
		this->ApplyEdit(this->undo_stack.back(), true);
		return false;
	}
	this->redo_stack.push_back(std::move(this->undo_stack.back()));
	this->undo_stack.pop_back();
	return true;
}

bool World::Redo(CompanyID company)
{
	if (!this->CanRedo(company) || this->Blocked(this->redo_stack.back(), true)) return false;
	if (!this->CanPay(company, this->redo_stack.back().cost)) return false;
	this->ApplyEdit(this->redo_stack.back(), true);
	if (this->LinesAreShared()) {
		this->ApplyEdit(this->redo_stack.back(), false);
		return false;
	}
	this->undo_stack.push_back(std::move(this->redo_stack.back()));
	this->redo_stack.pop_back();
	return true;
}

CommandResult World::Run(const UndoEdit &, CompanyID company)
{
	if (this->Undo(company)) return {};
	return {this->CanUndo(company) ? "A train is in the way." : "There is nothing to undo."};
}

CommandResult World::Run(const RedoEdit &, CompanyID company)
{
	if (this->Redo(company)) return {};
	return {this->CanRedo(company) ? "This is not possible now." : "There is nothing to redo."};
}

} // namespace rf
