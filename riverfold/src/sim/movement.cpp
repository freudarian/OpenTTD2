/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/**
 * @file movement.cpp How trains find their way and keep apart.
 * Each train holds the track from its tail to the place where it must stop. It may only go on when the next stretch is free.
 * The rules follow OpenTTD: ChooseTrainTrack(), TryPathReserve() and ReverseTrainDirection() in src/train_cmd.cpp, src/pbs.cpp,
 * the block states of src/signal.cpp, and the costs of src/pathfinder/yapf/yapf_costrail.hpp.
 */

#include "world.h"

#include <queue>

namespace rf {

static constexpr double BRAKING = 0.5;           ///< m/s2 that trains use to stop at a place.
static constexpr double END_MARGIN = 5;          ///< Metres of track left free at the end of the line.
static constexpr uint32_t RETRY = 20;            ///< Steps between two attempts, as path_backoff_interval.
static constexpr uint32_t TURN_AFTER = 1200;     ///< Steps before a waiting train looks for a way back, as wait_for_pbs_path. One month.

/* Costs in metres, from the settings of the pathfinder. A tile is 16 m. */
static constexpr double COST_STATION = 10 * 16;  ///< Passing through a station.
static constexpr double COST_BUSY = 10 * 16;     ///< Track that another train holds.
static constexpr double COST_BEHIND = 15 * 16;   ///< Passing a path signal from behind.
static constexpr double COST_CLIMB = 32;         ///< For each 8 m of height, which is one slope there.

double Train::Leading() const { return this->direction > 0 ? this->position : this->position - this->Length(); }
double Train::Trailing() const { return this->direction > 0 ? this->position - this->Length() : this->position; }

std::vector<TrackHold> HoldsBetween(const Train &train, double a, double b)
{
	const double low = std::min(a, b), high = std::max(a, b);
	std::vector<TrackHold> holds;
	for (const RouteLeg &leg : train.route) {
		const double from = std::max(low, leg.start) - leg.start, to = std::min(high, leg.start + leg.length) - leg.start;
		if (from > to || (from == to && high > low)) continue;
		holds.push_back({leg.section, leg.reversed ? leg.length - to : from, leg.reversed ? leg.length - from : to});
	}
	return holds;
}

std::vector<TrackHold> HeldTrack(const Train &train)
{
	if (train.depot != INVALID_ID) return {};
	const double tail = train.Trailing(), nose = train.Leading();
	return HoldsBetween(train, tail, train.direction > 0 ? std::max(train.limit, nose) : std::min(train.limit, nose));
}

/** Holds, with the switches and crossings that they block. */
struct Claim {
	std::vector<TrackHold> holds;
	std::vector<NodeID> nodes;
	std::vector<uint32_t> crossings;
};

static Claim MakeClaim(const World &world, std::vector<TrackHold> holds)
{
	Claim claim;
	const Network &net = world.GetNetwork();
	for (const TrackHold &h : holds) {
		const TrackSection &s = *world.GetSection(h.section);
		if (h.from < net.EndAt(s.start, h.section)->clear) claim.nodes.push_back(s.start);
		if (h.to > s.alignment.Length() - net.EndAt(s.end, h.section)->clear) claim.nodes.push_back(s.end);
		for (uint32_t i = 0; i < net.crossings.size(); i++) {
			const Crossing &c = net.crossings[i];
			auto blocks = [&h](const Crossing::Leg &leg) { return leg.section == h.section && h.to > leg.from && h.from < leg.to; };
			if (blocks(c.legs[0]) || blocks(c.legs[1]) || std::any_of(c.more.begin(), c.more.end(), blocks)) claim.crossings.push_back(i);
		}
	}
	claim.holds = std::move(holds);
	return claim;
}

static bool Collide(const Claim &a, const Claim &b)
{
	for (const TrackHold &x : a.holds) {
		for (const TrackHold &y : b.holds) {
			if (x.section == y.section && x.from < y.to + 1 && y.from < x.to + 1) return true;
		}
	}
	auto share = [](const auto &x, const auto &y) { return std::any_of(x.begin(), x.end(), [&y](auto i) { return std::find(y.begin(), y.end(), i) != y.end(); }); };
	return share(a.nodes, b.nodes) || share(a.crossings, b.crossings);
}

TrainID World::TrainHolding(const std::vector<TrackHold> &track, TrainID except) const
{
	const Claim claim = MakeClaim(*this, track);
	for (const auto &[id, t] : this->trains) {
		if (id != except && t.depot == INVALID_ID && Collide(claim, MakeClaim(*this, HeldTrack(t)))) return id;
	}
	return INVALID_ID;
}

/** Is any other train in a block? */
static bool IsBlockFree(const World &world, uint32_t block, TrainID except)
{
	const Network &net = world.GetNetwork();
	for (const auto &[id, t] : world.Trains()) {
		if (id == except) continue;
		for (const TrackHold &h : HeldTrack(t)) {
			for (const TrackPiece &p : net.pieces.at(h.section)) {
				if (p.block == block && h.to > p.from && h.from < p.to) return false;
			}
		}
	}
	return true;
}

/** Block after a signal, for trains that obey it. */
static uint32_t BlockBehind(const World &world, const Signal &signal, bool reversed)
{
	return world.GetNetwork().BlockAt(signal.section, reversed ? signal.at - 0.01 : signal.at + 0.01);
}

/** Would a block signal let a train pass? */
static bool IsBlockSignalGreen(const World &world, SignalID id, bool reversed, TrainID except, int depth = 0)
{
	const Signal &signal = world.Signals().at(id);
	const uint32_t block = BlockBehind(world, signal, reversed);
	if (!IsBlockFree(world, block, except)) return false;
	if (!signal.IsEntry() || depth > 8) return true;

	/* Entry signals need a way out: at least one green exit signal at the other side of the block, if there are any. */
	bool found = false;
	for (const auto &[other_id, other] : world.Signals()) {
		if (other_id == id || !other.IsExit()) continue;
		for (bool other_reversed : {false, true}) {
			if (!other.Faces(other_reversed) || BlockBehind(world, other, !other_reversed) != block) continue;
			found = true;
			if (IsBlockSignalGreen(world, other_id, other_reversed, except, depth + 1)) return true;
		}
	}
	return !found;
}

bool World::IsSignalGreen(SignalID id, bool reversed) const
{
	const Signal &signal = this->signals.at(id);
	if (!signal.Faces(reversed)) return false;
	/* A train that holds the track at both sides of the signal, in its direction, may pass. */
	for (const auto &[train, t] : this->trains) {
		if (t.depot != INVALID_ID) continue;
		const double nose = t.Leading();
		for (const RouteLeg &leg : t.route) {
			if (leg.section != signal.section || (leg.reversed != (t.direction < 0)) != reversed) continue;
			const double at = leg.start + (leg.reversed ? leg.length - signal.at : signal.at);
			if ((at - nose) * t.direction > 0 && (t.limit - at) * t.direction > 0) return true;
		}
	}
	return !signal.IsPath() && IsBlockSignalGreen(*this, id, reversed, INVALID_ID);
}

/** Where the leading end of a train comes to a stop at a facility, in the direction of travel along the section. */
static double StopAt(const Facility &f, bool reversed, double section, double train, StopPlace place)
{
	const double from = reversed ? section - f.to : f.from, to = reversed ? section - f.from : f.to;
	/* What does not fit stands in the middle, so that most of it is at the platform. */
	if (f.kind != FacilityKind::Station || place == StopPlace::Middle || train >= to - from) return (from + to + train) / 2;
	return place == StopPlace::Near ? from + train : to;
}

/** Way to a goal, starting with the section where the train is. */
struct Way {
	std::vector<RouteLeg> legs; ///< In the direction of travel. Only the section and the direction are filled in.
	double stop = 0;            ///< Where to stop in the last leg, in the direction of travel.
	double cost = 0;
	FacilityID goal = INVALID_ID;
};

/** Where trains can go. */
struct Goal {
	std::vector<FacilityID> facilities; ///< Any of these.
	bool line_end = false;              ///< Or the end of the line, for the test train.
	bool calls = false;                 ///< Stop at every station of the company on the way.
	StopPlace place = StopPlace::Middle;
};

/**
 * Find the cheapest way to a goal.
 * @param section Track to start from.
 * @param reversed Does the train run from the end to the start of it?
 * @param at Place where the leading end is, in the direction of travel.
 */
static std::optional<Way> FindWay(const World &world, TrainID train_id, const Train &train, SectionID section, bool reversed, double at, const Goal &goal)
{
	const Network &net = world.GetNetwork();
	const bool needs_wires = world.NeedsWires(train);
	if (needs_wires && !world.GetSection(section)->HasWires()) return {};
	std::set<SectionID> busy;
	for (const auto &[id, t] : world.Trains()) {
		if (id == train_id) continue;
		for (const TrackHold &h : HeldTrack(t)) busy.insert(h.section);
	}
	std::map<SectionID, std::vector<const Facility *>> platforms;
	for (const auto &[id, f] : world.Facilities()) platforms[f.section].push_back(&f);
	std::map<SectionID, std::vector<std::pair<FacilityID, const Facility *>>> goals;
	for (FacilityID id : goal.facilities) {
		const Facility &f = world.Facilities().at(id);
		goals[f.section].push_back({id, &f});
	}

	struct State {
		double cost = 0;
		SectionID section = INVALID_ID;
		bool reversed = false;
		int32_t previous = -1;
		double from = 0;       ///< Where the train enters, in the direction of travel.
		double stop = -1;      ///< Set when this is a goal.
		FacilityID goal = INVALID_ID;
	};
	std::vector<State> states;
	auto later = [&states](uint32_t a, uint32_t b) { return states[a].cost != states[b].cost ? states[a].cost > states[b].cost : a > b; };
	std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(later)> queue(later);
	std::set<std::pair<SectionID, bool>> seen;
	auto push = [&](const State &s) {
		states.push_back(s);
		queue.push(static_cast<uint32_t>(states.size() - 1));
	};
	push({0, section, reversed, -1, at});

	while (!queue.empty()) {
		const uint32_t index = queue.top();
		queue.pop();
		const State now = states[index];
		if (now.stop >= 0) {
			Way way;
			way.stop = now.stop;
			way.cost = now.cost;
			way.goal = now.goal;
			for (int32_t i = now.previous; i >= 0; i = states[static_cast<size_t>(i)].previous) way.legs.insert(way.legs.begin(), RouteLeg{states[static_cast<size_t>(i)].section, states[static_cast<size_t>(i)].reversed});
			return way;
		}
		if (index != 0 && !seen.insert({now.section, now.reversed}).second) continue;
		const TrackSection &s = *world.GetSection(now.section);
		const double length = s.alignment.Length();

		/* The first signal that no train may pass in this direction. */
		double until = length, extra = 0;
		if (auto list = net.signals.find(now.section); list != net.signals.end()) {
			for (SignalID id : list->second) {
				const Signal &signal = world.Signals().at(id);
				const double place = now.reversed ? length - signal.at : signal.at;
				if (place < now.from) continue;
				if (signal.Stops(now.reversed)) until = std::min(until, place);
				if (!signal.Faces(now.reversed)) extra += COST_BEHIND;
			}
		}
		if (auto here = goals.find(now.section); here != goals.end()) {
			for (const auto &[id, f] : here->second) {
				const double stop = StopAt(*f, now.reversed, length, train.Length(), goal.place);
				if (stop < now.from - 0.02 || stop > until) continue;
				/* A free platform is better. */
				push({now.cost + std::max(0.0, stop - now.from) + (busy.contains(now.section) ? COST_BUSY : 0), INVALID_ID, false, static_cast<int32_t>(index), 0, stop, id});
			}
		}
		if (until < length) continue;

		double cost = now.cost + length - now.from + extra;
		if (busy.contains(now.section)) cost += COST_BUSY;
		if (auto here = platforms.find(now.section); here != platforms.end()) {
			for (const Facility *f : here->second) {
				if (f->kind == FacilityKind::Station && (now.reversed ? length - f->to : f->from) >= now.from) cost += COST_STATION;
			}
		}
		const double climb = (s.alignment.AtStation(s.alignment.HorizontalLength()).pos.y - s.alignment.AtStation(0).pos.y) * (now.reversed ? -1 : 1);
		cost += std::max(0.0, climb) / 8 * COST_CLIMB;

		const NodeID node = now.reversed ? s.start : s.end;
		const std::vector<TrackEnd> &ends = net.nodes.at(node);
		const TrackEnd &mine = *net.EndAt(node, now.section);
		bool goes_on = false;
		for (const TrackEnd &e : ends) {
			if (e.side == mine.side || world.GetSection(e.section)->owner != train.owner) continue;
			if (needs_wires && !world.GetSection(e.section)->HasWires()) continue;
			goes_on = true;
			push({cost, e.section, e.at_end, static_cast<int32_t>(index)});
		}
		if (!goes_on && goal.line_end && length - END_MARGIN >= now.from - 0.02) push({cost, INVALID_ID, false, static_cast<int32_t>(index), 0, length - END_MARGIN, INVALID_ID});
	}
	return {};
}

/** Leg under a place of the route, seen in a direction of travel. */
static const RouteLeg &LegAt(const Train &train, double at, int direction)
{
	if (direction > 0) {
		for (const RouteLeg &leg : train.route) {
			if (at < leg.start + leg.length) return leg;
		}
		return train.route.back();
	}
	for (auto leg = train.route.rbegin(); leg != train.route.rend(); ++leg) {
		if (at > leg->start) return *leg;
	}
	return train.route.front();
}

/** Way from the place up to where a train may go, or from its other end. */
static std::optional<Way> WayFrom(const World &world, TrainID id, const Train &train, double at, int direction, const Goal &goal)
{
	const RouteLeg &leg = LegAt(train, at, direction);
	const double into = direction > 0 ? at - leg.start : leg.start + leg.length - at;
	return FindWay(world, id, train, leg.section, leg.reversed != (direction < 0), into, goal);
}

void TrimRoute(Train &train, double margin)
{
	const double tail = train.Trailing(), low = std::min({tail, train.Leading(), train.limit}) - margin, high = std::max({tail, train.Leading(), train.limit}) + margin;
	while (train.route.size() > 1 && train.route.front().start + train.route.front().length <= low) train.route.erase(train.route.begin());
	while (train.route.size() > 1 && train.route.back().start >= high) train.route.pop_back();
}

void StopAhead(Train &train)
{
	const double stop = train.Leading() + train.direction * train.speed * train.speed / (2 * BRAKING);
	if ((train.limit - stop) * train.direction <= 0) return;
	train.limit = stop;
	train.arriving = INVALID_ID;
}

/** Turn a standing train around. The other end leads from now on. */
static void Turn(Train &train)
{
	train.direction = -train.direction;
	train.limit = train.Leading();
	train.arriving = INVALID_ID;
}

/** End the way at the first station of the company, if there is one before the goal. */
static void StopOnTheWay(const World &world, const Train &train, Way &way)
{
	const RouteLeg &here = LegAt(train, train.limit, train.direction);
	double from = train.direction > 0 ? train.limit - here.start : here.start + here.length - train.limit;
	for (size_t i = 0; i < way.legs.size(); i++, from = 0) {
		const double length = world.GetSection(way.legs[i].section)->alignment.Length();
		const bool last = i + 1 == way.legs.size();
		double nearest = last ? way.stop - 1 : length;
		FacilityID found = INVALID_ID;
		for (const auto &[id, f] : world.Facilities()) {
			if (f.section != way.legs[i].section || f.kind != FacilityKind::Station || f.owner != train.owner) continue;
			const double stop = StopAt(f, way.legs[i].reversed, length, train.Length(), StopPlace::Middle);
			if (stop <= from + 1 || stop >= nearest) continue;
			nearest = stop;
			found = id;
		}
		if (found == INVALID_ID) continue;
		way.legs.resize(i + 1);
		way.stop = nearest;
		way.goal = found;
		return;
	}
}

enum class Extension : uint8_t { Done, Blocked, NoWay };

/**
 * Try to get the next stretch of track, up to a signal or the goal.
 * @param[in,out] train Changed when it succeeds.
 */
static Extension Extend(const World &world, TrainID id, Train &train, const Goal &goal)
{
	const int dir = train.direction;
	std::optional<Way> way = WayFrom(world, id, train, train.limit, dir, goal);
	if (!way.has_value()) return Extension::NoWay;
	if (goal.calls) StopOnTheWay(world, train, *way);

	/* Walk along the way. Coordinates grow in the direction of travel from the limit. */
	Train next = train;
	const Network &net = world.GetNetwork();
	bool at_gate = false;
	double limit = 0;
	bool found = false;
	FacilityID arriving = INVALID_ID;
	double walked = 0; // From the limit to the start of the leg. Negative for the first leg.
	SignalID gate = INVALID_ID;
	bool gate_reversed = false;
	for (size_t i = 0; i < way->legs.size() && !found; i++) {
		const SectionID section = way->legs[i].section;
		const bool reversed = way->legs[i].reversed;
		const double length = world.GetSection(section)->alignment.Length();
		if (i == 0) {
			const RouteLeg &leg = LegAt(next, train.limit, dir);
			walked = -(dir > 0 ? train.limit - leg.start : leg.start + leg.length - train.limit);
			/* Forget what was beyond this leg, because the new way may be another one. */
			if (dir > 0) {
				while (next.route.back().start > leg.start) next.route.pop_back();
			} else {
				const double start = leg.start;
				while (next.route.front().start < start) next.route.erase(next.route.begin());
			}
		} else if (dir > 0) {
			const RouteLeg &last = next.route.back();
			next.route.push_back({section, reversed, last.start + last.length, length});
		} else {
			next.route.insert(next.route.begin(), RouteLeg{section, !reversed, next.route.front().start - length, length});
		}

		if (auto list = net.signals.find(section); list != net.signals.end()) {
			std::vector<std::pair<double, SignalID>> ahead;
			for (SignalID s : list->second) {
				const Signal &signal = world.Signals().at(s);
				const double place = walked + (reversed ? length - signal.at : signal.at);
				if (signal.Faces(reversed) && place > 0) ahead.push_back({place, s});
			}
			std::sort(ahead.begin(), ahead.end());
			for (const auto &[place, s] : ahead) {
				if (i + 1 == way->legs.size() && place > walked + way->stop) break;
				if (place <= rules::SIGNAL_STOP + 0.5 && !at_gate) {
					at_gate = true;
					gate = s;
					gate_reversed = reversed;
					continue;
				}
				limit = place - rules::SIGNAL_STOP;
				found = true;
				break;
			}
		}
		if (!found && i + 1 == way->legs.size()) {
			limit = walked + way->stop;
			arriving = way->goal;
			found = true;
		}
		walked += length;
	}
	if (goal.line_end && arriving == INVALID_ID && limit < 0.1) return Extension::NoWay; // It is there.
	next.limit = train.limit + dir * limit;
	next.arriving = arriving;

	/* A player can let a train pass one red signal. */
	const bool forced = train.pass_red && gate != INVALID_ID;
	if (gate != INVALID_ID && !world.Signals().at(gate).IsPath() && !IsBlockSignalGreen(world, gate, gate_reversed, id)) {
		if (!forced) return Extension::Blocked;
		next.pass_red = false;
	}
	std::vector<TrackHold> track = HoldsBetween(next, train.limit, next.limit);
	if (train.depot != INVALID_ID) track = HoldsBetween(next, next.Trailing(), next.limit);
	if (!track.empty() && world.TrainHolding(track, id) != INVALID_ID) {
		if (!forced) return Extension::Blocked;
		/* It drives on sight, as far as the track is free. */
		constexpr double STEP = 10;
		next.pass_red = false;
		next.arriving = INVALID_ID;
		do {
			limit -= STEP;
			if (limit < STEP) return Extension::Blocked;
			next.limit = train.limit + dir * limit;
		} while (world.TrainHolding(HoldsBetween(next, train.limit, next.limit), id) != INVALID_ID);
	}
	next.depot = INVALID_ID;
	train = std::move(next);
	return Extension::Done;
}

std::optional<double> World::WayTo(TrainID id, FacilityID facility) const
{
	const Train &t = this->trains.at(id);
	const Goal goal{{facility}};
	const auto ahead = WayFrom(*this, id, t, t.Leading(), t.direction, goal), back = WayFrom(*this, id, t, t.Trailing(), -t.direction, goal);
	if (!ahead.has_value() && !back.has_value()) return {};
	return std::min(ahead.has_value() ? ahead->cost : back->cost, back.has_value() ? back->cost : ahead->cost);
}

bool World::CanGoOn(TrainID id, const Train &train, const std::vector<FacilityID> &places) const
{
	return WayFrom(*this, id, train, train.limit, train.direction, Goal{places}).has_value();
}

/** Can the train come to a stop before a place that is closer than its limit? */
static void StopEarlier(const World &world, Train &train, const Goal &goal)
{
	const double brake = train.speed * train.speed / (2 * 0.9);
	for (FacilityID id : goal.facilities) {
		const Facility &f = world.Facilities().at(id);
		for (const RouteLeg &leg : train.route) {
			if (leg.section != f.section) continue;
			const double into = StopAt(f, leg.reversed != (train.direction < 0), leg.length, train.Length(), goal.place);
			const double stop = train.direction > 0 ? leg.start + into : leg.start + leg.length - into;
			if ((stop - train.Leading()) * train.direction < brake - 0.02 || (train.limit - stop) * train.direction < -0.02) continue;
			train.limit = stop;
			train.arriving = id;
			return;
		}
	}
}

World::Movement World::MoveTrain(TrainID id, Train &train, const std::vector<FacilityID> &targets, bool line_end)
{
	const bool calls = !line_end && !train.to_depot && !train.orders.empty() && train.orders[train.current_order].calls;
	const StopPlace place = train.to_depot || train.current_order >= train.orders.size() ? StopPlace::Middle : train.orders[train.current_order].stop;
	const Goal goal{targets, line_end, calls, place};
	const bool wants = train.running && (line_end || !targets.empty());
	if (train.arriving != INVALID_ID && std::find(targets.begin(), targets.end(), train.arriving) == targets.end() && !(calls && this->facilities.contains(train.arriving) && this->facilities.at(train.arriving).kind == FacilityKind::Station)) train.arriving = INVALID_ID;
	Movement result = Movement::Going;

	if (wants && train.arriving == INVALID_ID && train.depot == INVALID_ID) StopEarlier(*this, train, goal);
	const double braking = train.speed * train.speed / (2 * BRAKING) + train.speed + 5;
	if (wants && train.arriving == INVALID_ID && std::abs(train.limit - train.Leading()) < braking) {
		if (train.retry > 0) {
			train.retry--;
			result = train.lost ? Movement::NoWay : Movement::Waiting;
		} else {
			Extension got = Extension::NoWay;
			const bool standing = train.speed == 0;
			std::optional<Way> back;
			double ahead_cost = std::numeric_limits<double>::infinity();
			if (const auto ahead = WayFrom(*this, id, train, train.limit, train.direction, goal); ahead.has_value()) ahead_cost = ahead->cost + std::abs(train.limit - train.Leading());
			/* Trains turn at stations, in depots and at the end of the line, and when they have waited for long. */
			const bool may_turn = train.may_turn || train.waiting >= TURN_AFTER || ahead_cost == std::numeric_limits<double>::infinity();
			if (may_turn) back = WayFrom(*this, id, train, train.Trailing(), -train.direction, goal);
			const bool prefer_back = back.has_value() && back->cost + 1 < ahead_cost;

			if (back.has_value() && ahead_cost == std::numeric_limits<double>::infinity() && !standing) {
				/* The goal lies behind. Brake first. */
				StopAhead(train);
				got = Extension::Blocked;
			} else {
				for (bool turn : {prefer_back, !prefer_back}) {
					if (turn && (!standing || !back.has_value())) continue;
					/* The second choice is only for trains that have waited. */
					if (turn != prefer_back && got == Extension::Blocked && train.waiting < TURN_AFTER) continue;
					Train trial = train;
					if (turn) Turn(trial);
					const Extension e = Extend(*this, id, trial, goal);
					if (e == Extension::Done) {
						train = std::move(trial);
						got = e;
						break;
					}
					if (e == Extension::Blocked) got = e;
				}
			}
			train.lost = got == Extension::NoWay;
			train.retry = got == Extension::Done || !standing ? 0 : RETRY;
			if (got == Extension::Done) {
				train.may_turn = false;
				train.waiting = 0;
			} else {
				if (!standing) train.retry = 5;
				result = got == Extension::NoWay ? Movement::NoWay : Movement::Waiting;
			}
		}
	}
	if (train.depot != INVALID_ID) return result == Movement::Going ? Movement::Waiting : result;

	const double remaining = (train.limit - train.Leading()) * train.direction;
	if (remaining < 0.02 && train.speed == 0) {
		if (train.arriving != INVALID_ID) return Movement::Arrived;
		if (result == Movement::Waiting) {
			train.waiting++;
			train.status = TrainStatus::WaitingForTrack;
		}
		return result;
	}
	const bool stopped = DriveTrain(*this, train, std::max(0.0, remaining), wants);
	TrimRoute(train, 5);
	if (stopped && train.arriving != INVALID_ID) return Movement::Arrived;
	if (result == Movement::NoWay && train.speed > 0) return Movement::Going;
	return result;
}

} // namespace rf
