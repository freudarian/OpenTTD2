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

/* ---- Picture of the ground. ---- */

static int BlockOf(int sample) { return sample >= 0 ? sample / LandBlock::CELLS : -((LandBlock::CELLS - 1 - sample) / LandBlock::CELLS); }

double GroundView::SampleHeight(int x, int z) const
{
	if (!this->changed.empty()) {
		auto block = this->changed.find({BlockOf(x), BlockOf(z)});
		if (block != this->changed.end()) return block->second->heights[Terrain::Within(x, z)] / 1000.0;
	}
	return this->land->At(x, z).height / 1000.0;
}

double GroundView::HeightAt(Vec2 p) const
{
	const double gx = p.x / Land::SPACING, gz = p.z / Land::SPACING;
	const int x = static_cast<int>(std::floor(gx)), z = static_cast<int>(std::floor(gz));
	return InterpolateHeight(this->SampleHeight(x, z), this->SampleHeight(x + 1, z), this->SampleHeight(x, z + 1), this->SampleHeight(x + 1, z + 1), gx - x, gz - z);
}

bool GroundView::IsLocked(int x, int z) const
{
	if (this->locks.empty()) return false;
	auto block = this->locks.find({BlockOf(x), BlockOf(z)});
	return block != this->locks.end() && (*block->second)[Terrain::Within(x, z)] != 0;
}

std::vector<Tree> GroundView::TreesIn(int bx, int bz) const
{
	std::vector<Tree> trees = this->land->TreesIn(bx, bz);
	if (this->felled.empty() || bx < 0 || bz < 0 || bx >= this->land->BlocksX() || bz >= this->land->BlocksZ()) return trees;
	const TreeID first = static_cast<TreeID>(bz * this->land->BlocksX() + bx) * 256;
	size_t kept = 0;
	for (uint32_t i = 0; i < trees.size(); i++) {
		if (!this->felled.contains(first + i)) trees[kept++] = trees[i];
	}
	trees.resize(kept);
	return trees;
}

GroundView World::ViewGround(int bx0, int bz0, int bx1, int bz1) const
{
	GroundView view;
	view.land = this->land;
	for (int bz = std::max(bz0, 0); bz <= std::min(bz1, this->land->BlocksZ() - 1); bz++) {
		const uint32_t row = static_cast<uint32_t>(bz) * static_cast<uint32_t>(this->land->BlocksX());
		for (int bx = std::max(bx0, 0); bx <= std::min(bx1, this->land->BlocksX() - 1); bx++) {
			const uint32_t block = row + static_cast<uint32_t>(bx);
			if (auto changed = this->terrain.GetChangedBlock(block); changed != nullptr) view.changed.emplace(std::pair(bx, bz), std::move(changed));
			if (this->locks[block] != nullptr) view.locks.emplace(std::pair(bx, bz), this->locks[block]);
		}
		if (bx1 < 0 || bx0 >= this->land->BlocksX()) continue;
		auto from = this->felled.lower_bound((row + static_cast<uint32_t>(std::max(bx0, 0))) * 256), to = this->felled.lower_bound((row + static_cast<uint32_t>(std::min(bx1, this->land->BlocksX() - 1)) + 1) * 256);
		view.felled.insert(from, to);
	}
	return view;
}

/* ---- The world. ---- */

World::World(uint32_t seed, GameMode mode, MapSize size) : World(seed, mode, std::make_shared<Land>(seed, size)) {}
World::World(uint32_t seed, GameMode mode, MapSize size, const MapSettings &settings) : World(seed, mode, std::make_shared<Land>(seed, size, settings)) {}

World::World(uint32_t seed, GameMode mode, std::shared_ptr<const Land> new_land) :
	seed(seed), random_state(0x9E3779B97F4A7C15ull ^ seed), mode(mode), land(std::move(new_land)), terrain(land),
	locks(static_cast<size_t>(land->BlocksX()) * land->BlocksZ())
{
	this->companies.push_back({"River Bend Railway", START_MONEY});
	this->companies[0].loan = START_MONEY;
	this->economy.months_to_change += static_cast<int32_t>(seed % 256);
	this->buildings = this->land->Buildings();
	this->LockBuildings();
	for (const IndustrySite &site : this->land->Industries()) {
		Industry industry = MakeIndustry(site.kind, site.first_building);
		industry.pos = site.pos;
		for (uint32_t i = 0; i < site.buildings; i++) industry.buildings.push_back(site.first_building + i);
		this->industries.push_back(std::move(industry));
	}
	std::map<std::string, std::vector<uint32_t>> by_place;
	for (uint32_t i = 0; i < this->buildings.size() && this->land->Plan() == nullptr; i++) by_place[this->buildings[i].place].push_back(i);
	for (uint32_t i = 0; i < this->buildings.size() && this->land->Plan() == nullptr; i++) {
		const Building &b = this->buildings[i];
		if (b.kind != BuildingKind::Barn && b.kind != BuildingKind::Mill) continue;
		Industry industry = MakeIndustry(b.kind == BuildingKind::Barn ? IndustryKind::Farm : IndustryKind::Mill, i);
		industry.pos = b.pos;
		industry.buildings = by_place[b.place];
		this->industries.push_back(std::move(industry));
	}
	this->industry_planner.wanted = static_cast<uint32_t>(this->industries.size()) << 16;
	this->StartModels();
}

void World::ChangeLock(int x, int z, int change)
{
	std::shared_ptr<LockBlock> &block = this->locks[this->terrain.BlockOf(x, z)];
	if (block == nullptr) {
		block = std::make_shared<LockBlock>();
	} else if (block.use_count() > 1) {
		block = std::make_shared<LockBlock>(*block);
	}
	uint8_t &lock = (*block)[Terrain::Within(x, z)];
	lock = static_cast<uint8_t>(lock + change);
}

void World::LockBuildings()
{
	for (const Building &b : this->buildings) {
		const Vec2 along = FromHeading(b.heading);
		const double reach = Length(b.half_size) + 3;
		for (int z = static_cast<int>((b.pos.z - reach) / Terrain::SPACING); z <= (b.pos.z + reach) / Terrain::SPACING; z++) {
			for (int x = static_cast<int>((b.pos.x - reach) / Terrain::SPACING); x <= (b.pos.x + reach) / Terrain::SPACING; x++) {
				const Vec2 rel = Vec2{x * Terrain::SPACING, z * Terrain::SPACING} - b.pos;
				if (std::abs(Dot(rel, along)) <= b.half_size.x + 3 && std::abs(Dot(rel, LeftOf(along))) <= b.half_size.z + 3) this->ChangeLock(x, z, 1);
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
	const int x = std::clamp(static_cast<int>(std::lround(pos.x / Terrain::SPACING)), 0, this->terrain.SamplesX() - 1);
	const int z = std::clamp(static_cast<int>(std::lround(pos.z / Terrain::SPACING)), 0, this->terrain.SamplesZ() - 1);
	return this->IsRiver(this->terrain.Index(x, z));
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

std::vector<uint32_t> World::SamplesUnder(const TrackSection &section) const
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
					const uint32_t index = this->terrain.Index(x, z);
					if (Distance(this->terrain.SamplePos(index), p) <= REACH) samples.push_back(index);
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
	for (uint32_t index : SamplesUnder(section)) this->ChangeLock(this->terrain.ColumnOf(index), this->terrain.RowOf(index), change);
}

/** Box around a track, with a little space. */
static std::pair<Vec2, Vec2> BoxAround(const Alignment &alignment)
{
	Vec2 low = alignment.AtStation(0).pos.Flat(), high = low;
	for (double s = 0;; s += 8) {
		const Vec2 p = alignment.AtStation(s).pos.Flat();
		low = {std::min(low.x, p.x), std::min(low.z, p.z)};
		high = {std::max(high.x, p.x), std::max(high.z, p.z)};
		if (s >= alignment.HorizontalLength()) break;
	}
	return {low - Vec2{8, 8}, high + Vec2{8, 8}};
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
	const auto [low, high] = BoxAround(section.alignment);
	this->section_index.Add(id, low, high);
	if (!this->roads.Roads().empty()) this->roads.FindCrossings(*this, this->roads.Near(low, high));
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
	const auto [low, high] = BoxAround(it->second.alignment);
	this->section_index.Remove(id, low, high);
	this->roads.DropCrossings(id);
	this->sections.erase(it);
}

void World::ApplyEdit(const Edit &edit, bool forward)
{
	for (const auto &[id, section] : forward ? edit.removed : edit.added) this->RemoveSection(id);
	for (const auto &[id, road] : forward ? edit.removed_roads : edit.added_roads) this->RemoveRoad(id);
	if (forward) {
		for (const auto &[id, house] : edit.removed_houses) this->RemoveHouse(id);
	}
	if (forward) {
		this->terrain.Apply(edit.terrain);
	} else {
		this->terrain.Revert(edit.terrain);
	}
	for (const auto &[id, section] : forward ? edit.added : edit.removed) this->AddSection(id, section);
	for (const auto &[id, road] : forward ? edit.added_roads : edit.removed_roads) this->AddRoad(id, road);
	this->FollowRoads(forward ? edit.removed_roads : edit.added_roads, forward ? edit.added_roads : edit.removed_roads);
	if (!forward) {
		for (const auto &[id, house] : edit.removed_houses) this->AddHouse(id, house);
	}
	if (edit.town != INVALID_ID) this->towns.at(edit.town).ratings[edit.company - 1u] += static_cast<int16_t>(forward ? edit.rating_change : -edit.rating_change);
	for (const auto &[id, f] : forward ? edit.removed_facilities : edit.added_facilities) {
		for (const StationCargo &c : this->facilities.at(id).cargo) {
			for (const CargoPacket &p : c.packets) this->wasted[p.cargo] += p.amount;
		}
		this->RemoveFacility(id);
	}
	for (const auto &[id, f] : forward ? edit.added_facilities : edit.removed_facilities) {
		this->AddFacility(id, f);
		for (const StationCargo &c : f.cargo) {
			for (const CargoPacket &p : c.packets) this->wasted[p.cargo] -= p.amount;
		}
	}
	for (TreeID tree : edit.trees) {
		if (forward) {
			this->felled.insert(tree);
		} else {
			this->felled.erase(tree);
		}
		const int block = static_cast<int>(tree / 256);
		this->terrain.Touch(block % this->terrain.BlocksX() * Terrain::CHUNK_CELLS + 32, block / this->terrain.BlocksX() * Terrain::CHUNK_CELLS + 32);
	}
	this->Book(edit.company, LedgerKind::Construction, forward ? -edit.cost : edit.cost);
	if (!edit.brush) this->revision++;
	this->UpdateRoutes();
}

/** Carry out a new edit and remember it for undo. */
void World::Commit(Edit &&edit)
{
	/* A town does not like it when trees disappear: this much for each square of 16 m with trees, as for a tile in OpenTTD. */
	if (edit.town == INVALID_ID && !edit.trees.empty() && !this->towns.empty()) {
		std::map<TownID, std::set<std::pair<int, int>>> squares;
		for (TreeID tree : edit.trees) {
			const Vec2 pos = this->terrain.GetBlock(tree / 256)->trees[tree % 256].pos;
			const TownID town = TownNear(*this, pos);
			if (town != INVALID_ID) squares[town].emplace(static_cast<int>(pos.x / scale::METRES_PER_TILE), static_cast<int>(pos.z / scale::METRES_PER_TILE));
		}
		const auto most = std::max_element(squares.begin(), squares.end(), [](const auto &a, const auto &b) { return a.second.size() < b.second.size(); });
		if (most != squares.end()) {
			const int now = this->towns.at(most->first).Rating(edit.company);
			edit.town = most->first;
			edit.rating_change = std::max(now + rating::TREE_DOWN * static_cast<int>(most->second.size()), rating::MINIMUM) - now;
		}
	}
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
		if (f.IsOnRoad() ? std::any_of(this->road_vehicles.begin(), this->road_vehicles.end(), [facility = id](const auto &v) { return v.second.depot == facility || v.second.at_station == facility; }) : this->TrainAt(f) != INVALID_ID) return true;
	}
	return !this->RoadInUse(forward ? edit.removed_roads : edit.added_roads, forward ? edit.added_roads : edit.removed_roads).empty();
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
	if (!this->HasCompany(company) && !std::holds_alternative<FoundCompany>(command)) return {"This company does not exist."};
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
	const Money cost = this->mode == GameMode::Creative ? 0 : this->Inflated(static_cast<Money>(std::llround(section->alignment.Length() * rules::DEMOLITION_PER_METRE)));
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
	return {this->CanUndo(company) ? "A vehicle is in the way." : "There is nothing to undo."};
}

CommandResult World::Run(const RedoEdit &, CompanyID company)
{
	if (this->Redo(company)) return {};
	return {this->CanRedo(company) ? "This is not possible now." : "There is nothing to redo."};
}

} // namespace rf
