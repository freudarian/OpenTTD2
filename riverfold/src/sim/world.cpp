/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file world.cpp Implementation of the world and its commands. */

#include "world.h"
#include "map_plan.h"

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
	if ((this->felled.empty() && this->planted.empty()) || bx < 0 || bz < 0 || bx >= this->land->BlocksX() || bz >= this->land->BlocksZ()) return trees;
	const TreeID first = static_cast<TreeID>(bz * this->land->BlocksX() + bx) * 256;
	size_t kept = 0;
	for (uint32_t i = 0; i < trees.size(); i++) {
		if (!this->felled.contains(first + i)) trees[kept++] = trees[i];
	}
	trees.resize(kept);
	for (auto it = this->planted.lower_bound(first); it != this->planted.end() && it->first < first + 256; ++it) {
		if (!this->felled.contains(it->first)) trees.push_back(it->second.Now());
	}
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
		view.planted.insert(this->planted.lower_bound((row + static_cast<uint32_t>(std::max(bx0, 0))) * 256), this->planted.lower_bound((row + static_cast<uint32_t>(std::min(bx1, this->land->BlocksX() - 1)) + 1) * 256));
	}
	const double size = Terrain::CHUNK_CELLS * Terrain::SPACING;
	for (uint32_t i : this->field_index.Find({bx0 * size, bz0 * size}, {(bx1 + 1) * size, (bz1 + 1) * size})) view.fields.push_back(this->fields[i]);
	return view;
}

const FarmField *GroundView::FieldAt(Vec2 p) const
{
	auto it = std::find_if(this->fields.begin(), this->fields.end(), [p](const FarmField &f) { return IsIn(f, p); });
	return it == this->fields.end() ? nullptr : &*it;
}

GroundCover GroundView::CoverAt(Vec2 p) const
{
	const GroundCover first = this->land->CoverAt(p);
	if (first == GroundCover::Water || first == GroundCover::Shore) return first;
	if (this->FieldAt(p) != nullptr) return GroundCover::Field;
	return first == GroundCover::Field ? GroundCover::Grass : first;
}

/* ---- The world. ---- */

Vec2 World::PlaceOfTree(TreeID tree) const
{
	auto it = this->planted.find(tree);
	return it != this->planted.end() ? it->second.tree.pos : this->terrain.GetBlock(tree / 256)->trees[tree % 256].pos;
}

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
	this->StartFields();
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
	if ((lock == 0) != (lock + change == 0) && this->terrain.IsRiver(this->terrain.Index(x, z))) this->water.Forget(*this, {x * Terrain::SPACING, z * Terrain::SPACING});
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

std::optional<TrackPose> World::JoinPose(NodeID node, const TrackJoin &on, Vec2 towards) const
{
	auto turn = [](TrackPose pose) {
		pose.heading = WrapAngle(pose.heading + PI);
		pose.grade = -pose.grade;
		pose.curvature = -pose.curvature;
		return pose;
	};
	TrackPose pose;
	if (node == INVALID_ID) {
		const TrackSection *s = this->GetSection(on.section);
		if (s == nullptr) return {};
		pose = s->alignment.AtDistance(on.distance);
	} else {
		auto it = this->nodes.find(node);
		if (it == this->nodes.end()) return {};
		if (it->second.sections.size() == 1) return this->OpenEnd(node);
		const TrackSection &s = this->sections.at(it->second.sections[0]);
		pose = s.alignment.AtStation(s.end == node ? s.alignment.HorizontalLength() : 0);
	}
	if (Dot(FromHeading(pose.heading), towards - pose.pos.Flat()) < 0) pose = turn(pose);
	if (node != INVALID_ID) {
		/* There is room for a few tracks at each side. */
		const auto &ends = this->network.nodes.at(node);
		const auto beside = std::count_if(ends.begin(), ends.end(), [&pose](const TrackEnd &e) { return Dot(FromHeading(e.heading), FromHeading(pose.heading)) > 0; });
		if (static_cast<size_t>(beside) >= rules::MAX_BRANCHES) return {};
	}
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
	const Vec3 from = section.alignment.AtStation(0).pos, to = section.alignment.AtStation(section.alignment.HorizontalLength()).pos;
	connect(section.start, from.Flat(), from.y);
	connect(section.end, to.Flat(), to.y);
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

/** Trains, stations and signals on a track that was cut in two now belong to one of the parts. */
void World::MoveToParts(const Split &split)
{
	for (auto &[id, f] : this->facilities) {
		if (f.section != split.whole) continue;
		const bool second = f.from >= split.at;
		f.section = second ? split.second : split.first;
		if (!second) continue;
		f.from -= split.at;
		f.to -= split.at;
	}
	for (auto &[id, s] : this->signals) {
		if (s.section != split.whole) continue;
		const bool second = s.at >= split.at;
		s.section = second ? split.second : split.first;
		if (second) s.at -= split.at;
	}
	for (auto &[id, t] : this->trains) {
		for (size_t i = 0; i < t.route.size(); i++) {
			const RouteLeg leg = t.route[i];
			if (leg.section != split.whole) continue;
			const double rest = split.length - split.at;
			t.route[i] = leg.reversed ? RouteLeg{split.second, true, leg.start, rest} : RouteLeg{split.first, false, leg.start, split.at};
			t.route.insert(t.route.begin() + static_cast<ptrdiff_t>(i) + 1, leg.reversed ? RouteLeg{split.first, true, leg.start + rest, split.at} : RouteLeg{split.second, false, leg.start + split.at, rest});
			i++;
		}
		TrimRoute(t, 0);
	}
}

/** Prepare to cut a track in two at the place of a switch. */
void World::SplitSection(Edit &edit, TrackJoin &on, TrackJoin *other, NodeID node)
{
	/* The same track can be cut a second time in one edit, for a passing loop. */
	auto part = edit.added.find(on.section);
	const TrackSection whole = part != edit.added.end() ? part->second : this->sections.at(on.section);
	const Split split{on.section, this->next_id, this->next_id + 1, on.distance, whole.alignment.Length()};
	this->next_id += 2;
	if (part != edit.added.end()) {
		edit.added.erase(part);
	} else {
		edit.removed.emplace(on.section, whole);
	}
	const double station = whole.alignment.StationFromDistance(on.distance), length = whole.alignment.HorizontalLength();
	TrackSection first = whole, second = whole;
	first.end = second.start = node;
	first.alignment = whole.alignment.Part(0, station);
	second.alignment = whole.alignment.Part(station, length);
	first.spans.clear();
	second.spans.clear();
	for (const StructureSpan &span : whole.spans) {
		if (span.from < station) first.spans.push_back({span.type, span.from, std::min(span.to, station)});
		if (span.to > station) second.spans.push_back({span.type, std::max(0.0, span.from - station), span.to - station});
	}
	edit.added.emplace(split.first, std::move(first));
	edit.added.emplace(split.second, std::move(second));
	edit.splits.push_back(split);
	if (other == nullptr || other->section != on.section) return;
	const bool after = other->distance >= on.distance;
	other->section = after ? split.second : split.first;
	if (after) other->distance -= on.distance;
}

void World::ApplyEdit(Edit &edit, bool forward)
{
	if (!edit.splits.empty() || !edit.levelled.empty()) {
		if (forward) {
			edit.old_trains = this->trains;
			edit.old_facilities = this->facilities;
			edit.old_signals = this->signals;
			this->ShiftRoutes(edit, true);
			for (const Split &split : edit.splits) this->MoveToParts(split);
		} else {
			/* Nothing moves between an edit and its undo. */
			for (auto &[id, t] : this->trains) {
				auto it = edit.old_trains.find(id);
				if (it == edit.old_trains.end()) continue; // Bought since then, and still in its depot.
				const Train &old = it->second;
				t.route = old.route;
				t.position = old.position;
				t.limit = t.direction == old.direction ? old.limit : t.Leading();
			}
			for (auto &[id, f] : this->facilities) {
				if (auto old = edit.old_facilities.find(id); old != edit.old_facilities.end()) f = old->second;
			}
			for (auto &[id, s] : this->signals) {
				if (auto old = edit.old_signals.find(id); old != edit.old_signals.end()) s = old->second;
			}
		}
	}
	for (const auto &[id, section] : forward ? edit.removed : edit.added) this->RemoveSection(id);
	for (const auto &[id, road] : forward ? edit.removed_roads : edit.added_roads) this->RemoveRoad(id);
	for (const auto &[id, canal] : forward ? edit.removed_canals : edit.added_canals) this->RemoveCanal(id);
	if (forward) {
		for (const auto &[id, house] : edit.removed_houses) this->RemoveHouse(id);
	}
	if (forward) {
		this->terrain.Apply(edit.terrain);
	} else {
		this->terrain.Revert(edit.terrain);
	}
	for (const auto &[id, section] : forward ? edit.added : edit.removed) this->AddSection(id, section);
	for (SectionID id : edit.rewired) this->sections.at(id).draft.wires = forward == edit.wires;
	for (const auto &[id, road] : forward ? edit.added_roads : edit.removed_roads) this->AddRoad(id, road);
	for (const auto &[id, canal] : forward ? edit.added_canals : edit.removed_canals) this->AddCanal(id, canal);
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
	if (!edit.removed_facilities.empty() || !edit.added_facilities.empty()) this->UpdatePlaces();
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
	for (const auto &[id, s] : forward ? edit.removed_signals : edit.added_signals) this->signals.erase(id);
	for (const auto &[id, s] : forward ? edit.added_signals : edit.removed_signals) this->signals.emplace(id, s);
	if (edit.brush) return;
	this->revision++;
	if (edit.added.empty() && edit.removed.empty() && edit.added_signals.empty() && edit.removed_signals.empty()) return; // Towns build all the time.
	this->UpdateNetwork();
	for (auto &[id, t] : this->trains) {
		if (t.depot != INVALID_ID && this->facilities.contains(t.depot) && !this->sections.contains(t.route.front().section)) this->PutInDepot(t, t.depot);
	}
}

/** Carry out a new edit and remember it for undo. */
void World::Commit(Edit &&edit)
{
	/* A town does not like it when trees disappear: this much for each square of 16 m with trees, as for a tile in OpenTTD. */
	if (edit.town == INVALID_ID && !edit.trees.empty() && !this->towns.empty()) {
		std::map<TownID, std::set<std::pair<int, int>>> squares;
		for (TreeID tree : edit.trees) {
			const Vec2 pos = this->PlaceOfTree(tree);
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

/** Distances beyond a stretch that was levelled change a little. */
void World::ShiftRoutes(const Edit &edit, bool forward)
{
	for (const auto &[id, range] : edit.levelled) {
		const double change = (edit.added.at(id).alignment.Length() - edit.removed.at(id).alignment.Length()) * (forward ? 1 : -1);
		for (auto &[train_id, t] : this->trains) {
			TrimRoute(t, 0);
			const std::vector<TrackHold> under = HoldsBetween(t, t.Trailing(), t.limit);
			for (RouteLeg &leg : t.route) {
				if (leg.section != id) continue;
				const bool after = std::any_of(under.begin(), under.end(), [&, section = id](const TrackHold &h) { return h.section == section && h.from >= range.second; });
				if (after != leg.reversed) leg.start -= change;
				leg.length += change;
			}
		}
	}
}

/** Is there a train on something that would disappear? */
bool World::Blocked(const Edit &edit, bool forward) const
{
	const auto &gone = forward ? edit.removed : edit.added;
	for (const auto &[id, t] : this->trains) {
		for (const TrackHold &h : HeldTrack(t)) {
			if (!gone.contains(h.section)) continue;
			if (auto level = edit.levelled.find(h.section); level != edit.levelled.end()) {
				/* This track only changes in one place. */
				if (h.to > level->second.first - 2 && h.from < level->second.second + 2) return true;
				continue;
			}
			bool part = false;
			for (const Split &split : edit.splits) {
				if (h.section == split.whole && h.from < split.at + 5 && h.to > split.at - 5) return true;
				part |= h.section == split.whole || h.section == split.first || h.section == split.second;
			}
			if (!part || (!forward && !edit.old_trains.contains(id))) return true;
		}
	}
	for (const auto &[id, canal] : forward ? edit.removed_canals : edit.added_canals) {
		if (std::any_of(this->ships.begin(), this->ships.end(), [canal = id](const auto &s) { return s.second.place.canal == canal; })) return true;
	}
	for (const auto &[id, f] : forward ? edit.removed_facilities : edit.added_facilities) {
		if (f.IsOnWater()) {
			if (std::any_of(this->ships.begin(), this->ships.end(), [&facility = f, id = id](const auto &s) { return s.second.depot == id || (facility.TakesCargo() && s.second.at_station == (facility.main == INVALID_ID ? id : facility.main) && Distance(s.second.place.pos, facility.berth.pos) < 1); })) return true;
			continue;
		}
		if (f.IsOnRoad() ? std::any_of(this->road_vehicles.begin(), this->road_vehicles.end(), [&facility = f, id = id](const auto &v) { return v.second.depot == id || (facility.TakesCargo() && v.second.at_station == (facility.main == INVALID_ID ? id : facility.main) && v.second.lane.road == facility.road); }) : this->TrainAt(id) != INVALID_ID) return true;
	}
	return !this->RoadInUse(forward ? edit.removed_roads : edit.added_roads, forward ? edit.added_roads : edit.removed_roads).empty();
}

CommandResult World::Execute(const Command &command, CompanyID company)
{
	if (!this->HasCompany(company) && !std::holds_alternative<FoundCompany>(command) && !std::holds_alternative<CloseCompany>(command)) return {"This company does not exist."};
	return std::visit([this, company](const auto &c) -> CommandResult {
		if constexpr (requires { TrainID{c.train}; }) {
			const Train *train = this->GetTrain(c.train);
			if (train != nullptr && train->wreck_ticks > 0) return {"This train has crashed."};
		}
		return this->Run(c, company);
	}, command);
}

CommandResult World::Run(const BuildTrack &command, CompanyID company)
{
	TrackPlan plan = PlanTrack(*this, command.draft, company);
	if (!plan.CanBuild()) return {plan.issues.empty() ? "This track cannot be built." : plan.issues.front().message};

	const SectionID id = this->next_id++;
	Edit edit;
	TrackSection section;
	section.owner = company;
	section.start = plan.draft.start_node != INVALID_ID ? plan.draft.start_node : this->next_id++;
	section.end = plan.draft.end_node != INVALID_ID ? plan.draft.end_node : this->next_id++;
	const std::vector<ControlPoint> &points = plan.alignment.Points();
	if (const auto pose = this->JoinPose(plan.draft.start_node, plan.draft.start_on, points[1].pos); pose.has_value()) section.start_grade = pose->grade;
	if (const auto pose = this->JoinPose(plan.draft.end_node, plan.draft.end_on, points[points.size() - 2].pos); pose.has_value()) section.end_grade = -pose->grade;
	if (plan.draft.start_on.section != INVALID_ID) this->SplitSection(edit, plan.draft.start_on, &plan.draft.end_on, section.start);
	if (plan.draft.end_on.section != INVALID_ID) this->SplitSection(edit, plan.draft.end_on, nullptr, section.end);
	plan.draft.start_on = plan.draft.end_on = {};
	section.draft = std::move(plan.draft);
	section.spans = std::move(plan.spans);
	section.alignment = std::move(plan.alignment);

	edit.terrain = std::move(plan.terrain);
	edit.trees = std::move(plan.trees);
	edit.added.emplace(id, std::move(section));
	edit.company = company;
	edit.cost = this->mode == GameMode::Creative ? 0 : plan.total;
	const Money cost = edit.cost;
	if (this->Blocked(edit, true)) return {"A train is in the way of the switch. Try again when it has passed."};
	this->Commit(std::move(edit));
	return {{}, cost, id};
}

CommandResult World::Run(const BuildSlip &command, CompanyID company)
{
	SlipPlan plan = PlanSlip(*this, command.pos, command.first, command.second, company);
	if (!plan.error.empty()) return {plan.error};

	Edit edit;
	edit.company = company;
	edit.cost = this->mode == GameMode::Creative ? 0 : plan.total;
	std::vector<std::pair<SectionID, TrackSection>> tracks;
	std::vector<std::pair<TrackJoin, NodeID>> joins;
	for (TrackPlan &p : plan.tracks) {
		const SectionID id = this->next_id++;
		TrackSection s;
		s.owner = company;
		s.start = this->next_id++;
		s.end = this->next_id++;
		joins.push_back({p.draft.start_on, s.start});
		joins.push_back({p.draft.end_on, s.end});
		const std::vector<ControlPoint> &points = p.alignment.Points();
		s.start_grade = this->JoinPose(INVALID_ID, p.draft.start_on, points[1].pos)->grade;
		s.end_grade = -this->JoinPose(INVALID_ID, p.draft.end_on, points[points.size() - 2].pos)->grade;
		p.draft.start_on = p.draft.end_on = {};
		s.draft = std::move(p.draft);
		s.spans = std::move(p.spans);
		s.alignment = std::move(p.alignment);
		tracks.push_back({id, std::move(s)});
		edit.terrain.insert(edit.terrain.end(), p.terrain.begin(), p.terrain.end());
		edit.trees.insert(edit.trees.end(), p.trees.begin(), p.trees.end());
	}
	/* Each cut changes the numbers and distances for the next ones on the same track. */
	for (size_t i = 0; i < joins.size(); i++) {
		this->SplitSection(edit, joins[i].first, nullptr, joins[i].second);
		const Split split = edit.splits.back();
		for (size_t j = i + 1; j < joins.size(); j++) {
			TrackJoin &on = joins[j].first;
			if (on.section != split.whole) continue;
			const bool after = on.distance >= split.at;
			on.section = after ? split.second : split.first;
			if (after) on.distance -= split.at;
		}
	}
	for (auto &[id, s] : tracks) edit.added.emplace(id, std::move(s));
	/* Both curves can change the same ground. */
	std::stable_sort(edit.terrain.begin(), edit.terrain.end(), [](const TerrainChange &a, const TerrainChange &b) { return a.index < b.index; });
	edit.terrain.erase(std::unique(edit.terrain.begin(), edit.terrain.end(), [](const TerrainChange &a, const TerrainChange &b) { return a.index == b.index; }), edit.terrain.end());
	std::sort(edit.trees.begin(), edit.trees.end());
	edit.trees.erase(std::unique(edit.trees.begin(), edit.trees.end()), edit.trees.end());
	if (this->Blocked(edit, true)) return {"A train is in the way of the switches. Try again when it has passed."};
	const Money cost = edit.cost;
	this->Commit(std::move(edit));
	return {{}, cost, tracks.front().first};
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
	for (const auto &[id, s] : this->signals) {
		if (s.section == command.section) edit.removed_signals.emplace(id, s);
	}
	if (this->Blocked(edit, true)) return {"A train is on this track. Move or remove it first."};
	const Money cost = this->mode == GameMode::Creative ? 0 : this->ConstructionPrice(static_cast<Money>(std::llround(section->alignment.Length() * rules::DEMOLITION_PER_METRE)));
	if (!this->CanPay(company, cost)) return {"There is not enough money for this."};
	edit.cost = cost;
	this->Commit(std::move(edit));
	return {{}, cost};
}

/** Adapted from CmdConvertRail() in OpenTTD's src/rail_cmd.cpp. Trains can stay on the track. */
CommandResult World::Run(const SetWires &command, CompanyID company)
{
	const TrackSection *section = this->GetSection(command.section);
	if (section == nullptr) return {"There is no track here."};
	if (section->owner != company) return {"This track belongs to another company."};
	std::vector<SectionID> tracks = {command.section};
	if (command.connected) {
		std::set<SectionID> seen = {command.section};
		for (size_t i = 0; i < tracks.size(); i++) {
			const TrackSection &s = this->sections.at(tracks[i]);
			for (NodeID node : {s.start, s.end}) {
				for (SectionID next : this->nodes.at(node).sections) {
					if (this->sections.at(next).owner == company && seen.insert(next).second) tracks.push_back(next);
				}
			}
		}
	}
	std::erase_if(tracks, [&](SectionID id) { return this->sections.at(id).HasWires() == command.wires; });
	if (tracks.empty()) return {command.wires ? "This track has overhead wires already." : "This track has no overhead wires."};

	/* As RailConvertCost(): an eighth of the price of the new track for the work, and what the new track costs more. */
	double length = 0;
	for (SectionID id : tracks) length += this->sections.at(id).alignment.Length();
	const Money metre = command.wires ? (rules::RAIL_PER_METRE + rules::WIRES_PER_METRE) / 8 + rules::WIRES_PER_METRE : rules::RAIL_PER_METRE / 8;
	const Money cost = this->mode == GameMode::Creative ? 0 : this->ConstructionPrice(static_cast<Money>(std::llround(length * static_cast<double>(metre))));
	if (!this->CanPay(company, cost)) return {"There is not enough money for this."};

	Edit edit;
	edit.company = company;
	edit.cost = cost;
	edit.wires = command.wires;
	edit.rewired = std::move(tracks);
	this->Commit(std::move(edit));
	/* Electric trains look for another way. */
	for (auto &[id, t] : this->trains) {
		if (!command.wires && t.depot == INVALID_ID && this->NeedsWires(t)) StopAhead(t);
	}
	return {{}, cost};
}

bool World::Undo(CompanyID company)
{
	if (!this->CanUndo(company) || this->Blocked(this->undo_stack.back(), false)) return false;
	this->ApplyEdit(this->undo_stack.back(), false);
	this->redo_stack.push_back(std::move(this->undo_stack.back()));
	this->undo_stack.pop_back();
	return true;
}

bool World::Redo(CompanyID company)
{
	if (!this->CanRedo(company) || this->Blocked(this->redo_stack.back(), true)) return false;
	if (!this->CanPay(company, this->redo_stack.back().cost)) return false;
	this->ApplyEdit(this->redo_stack.back(), true);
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

/* ---- Signals. ---- */

SignalID World::SignalNear(SectionID section, double distance, double reach) const
{
	SignalID best = INVALID_ID;
	for (const auto &[id, s] : this->signals) {
		if (s.section != section || std::abs(s.at - distance) >= reach) continue;
		reach = std::abs(s.at - distance);
		best = id;
	}
	return best;
}

std::string World::CheckSignal(SectionID id, double distance, CompanyID company, SignalID replaced) const
{
	const TrackSection *s = this->GetSection(id);
	if (s == nullptr) return "Signals stand along a track.";
	if (s->owner != company) return "This track belongs to another company.";
	const double length = s->alignment.Length();
	if (!(distance >= 0 && distance <= length)) return "Signals stand along a track.";
	if (StructureAt(s->spans, s->alignment.StationFromDistance(distance)) == StructureType::Tunnel) return "Signals cannot stand in a tunnel.";
	const TrackEnd &start = *this->network.EndAt(s->start, id), &end = *this->network.EndAt(s->end, id);
	if (distance < start.clear + 5 || distance > length - end.clear - 5) return "This is too close to the end of the track or to a switch. Trains that wait here must leave room for others.";
	for (const Crossing &c : this->network.crossings) {
		auto is_close = [&](const Crossing::Leg &leg) { return leg.section == id && distance > leg.from - 5 && distance < leg.to + 5; };
		if (is_close(c.legs[0]) || is_close(c.legs[1]) || std::any_of(c.more.begin(), c.more.end(), is_close)) return "This is too close to a crossing.";
	}
	for (const auto &[f_id, f] : this->facilities) {
		if (f.section == id && distance > f.from && distance < f.to) return f.name + " is here. Place the signal before or after it.";
	}
	for (const auto &[other_id, other] : this->signals) {
		if (other_id != replaced && other.section == id && std::abs(other.at - distance) < rules::SIGNAL_SPACING) return "There is already a signal here.";
	}
	return {};
}

CommandResult World::Run(const BuildSignals &command, CompanyID company)
{
	if (command.type >= SignalType::End || command.faces < 1 || command.faces > 3 || !(command.spacing == 0 || (command.spacing >= rules::SIGNAL_SPACING && command.spacing <= 2000))) return {"This signal is not possible."};
	const TrackSection *section = this->GetSection(command.section);
	if (section == nullptr) return {"Signals stand along a track."};
	Edit edit;
	edit.company = company;
	uint32_t id = INVALID_ID;
	int count = 0;
	auto place = [&](SectionID on, double at, uint8_t faces) -> std::string {
		const SignalID old = this->SignalNear(on, at, rules::SIGNAL_SPACING);
		if (old != INVALID_ID) at = this->signals.at(old).at;
		std::string error = this->CheckSignal(on, at, company, old);
		if (!error.empty()) return error;
		id = old != INVALID_ID ? old : this->next_id++;
		if (edit.added_signals.contains(id)) return {};
		if (old != INVALID_ID) edit.removed_signals.emplace(old, this->signals.at(old));
		edit.added_signals.emplace(id, Signal{company, on, at, command.type, command.semaphore, faces});
		count++;
		return {};
	};
	if (command.spacing == 0) {
		if (const std::string error = place(command.section, command.distance, command.faces); !error.empty()) return {error};
	} else {
		/* As when signals are dragged in OpenTTD, up to the next switches at both sides. */
		std::string error = place(command.section, command.distance, command.faces);
		for (bool back : {false, true}) {
			SectionID on = command.section;
			bool reversed = back;
			double at = back ? section->alignment.Length() - command.distance : command.distance;
			std::set<SectionID> seen;
			while (seen.insert(on).second) {
				const TrackSection &s = this->sections.at(on);
				const double length = s.alignment.Length();
				for (at += command.spacing; at < length; at += command.spacing) {
					const bool turned = reversed != back;
					const uint8_t faces = turned && command.faces != FACES_BOTH ? static_cast<uint8_t>(FACES_BOTH - command.faces) : command.faces;
					(void)place(on, reversed ? length - at : at, faces);
				}
				at -= command.spacing + length;
				const NodeID node = reversed ? s.start : s.end;
				const auto &ends = this->network.nodes.at(node);
				if (ends.size() != 2) break;
				const TrackEnd &next = ends[0].section == on ? ends[1] : ends[0];
				on = next.section;
				reversed = next.at_end;
			}
		}
		if (count == 0) return {error};
	}
	const Money cost = this->mode == GameMode::Creative ? 0 : count * rules::SIGNAL_PRICE;
	if (!this->CanPay(company, cost)) return {"There is not enough money for this."};
	edit.cost = cost;
	this->Commit(std::move(edit));
	return {{}, cost, id};
}

CommandResult World::Run(const RemoveSignal &command, CompanyID company)
{
	auto it = this->signals.find(command.signal);
	if (it == this->signals.end()) return {"There is no signal here."};
	if (it->second.owner != company) return {"This signal belongs to another company."};
	Edit edit;
	edit.company = company;
	edit.removed_signals.emplace(*it);
	this->Commit(std::move(edit));
	return {};
}

} // namespace rf
