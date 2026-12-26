/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file network.cpp How tracks hang together. Blocks mean the same as in OpenTTD's src/signal.cpp. */

#include "network.h"
#include "world.h"

#include <unordered_map>
#include <set>
#include <utility>

namespace rf {

const char *SignalTypeName(SignalType type)
{
	static const char *const NAMES[] = {"Block signal", "Entry signal", "Exit signal", "Combined signal", "Path signal", "One-way path signal"};
	static_assert(std::size(NAMES) == static_cast<size_t>(SignalType::End));
	return NAMES[static_cast<size_t>(type)];
}

const TrackEnd *Network::EndAt(NodeID node, SectionID section) const
{
	auto it = this->nodes.find(node);
	if (it == this->nodes.end()) return nullptr;
	for (const TrackEnd &e : it->second) {
		if (e.section == section) return &e;
	}
	return nullptr;
}

uint32_t Network::BlockAt(SectionID section, double at) const
{
	const std::vector<TrackPiece> &list = this->pieces.at(section);
	for (const TrackPiece &p : list) {
		if (at < p.to) return p.block;
	}
	return list.back().block;
}

bool Network::IsSwitch(NodeID node) const
{
	auto it = this->nodes.find(node);
	return it != this->nodes.end() && it->second.size() > 2;
}

/** Place on a track, at a distance from one of its ends. */
static Vec2 PlaceFromEnd(const TrackSection &section, bool at_end, double distance)
{
	return section.alignment.AtDistance(at_end ? section.alignment.Length() - distance : distance).pos.Flat();
}

static void FindCrossings(const std::map<SectionID, TrackSection> &sections, Network &net)
{
	/* Short straight pieces of all tracks, sorted into squares. */
	struct Link {
		SectionID section;
		double station;
		Vec3 a, b;
	};
	constexpr double STEP = 4, CELL = 16;
	std::vector<Link> links;
	std::unordered_map<int64_t, std::vector<uint32_t>> grid;
	auto key = [](Vec2 p) { return (static_cast<int64_t>(std::floor(p.x / CELL)) << 32) ^ static_cast<uint32_t>(static_cast<int32_t>(std::floor(p.z / CELL))); };
	for (const auto &[id, s] : sections) {
		const double length = s.alignment.HorizontalLength();
		Vec3 last = s.alignment.AtStation(0).pos;
		for (double at = 0; at < length; at += STEP) {
			const Vec3 next = s.alignment.AtStation(std::min(at + STEP, length)).pos;
			const Link link{id, at, last, next};
			last = next;
			for (int dz = -1; dz <= 1; dz++) {
				for (int dx = -1; dx <= 1; dx++) {
					auto cell = grid.find(key(link.a.Flat() + Vec2{dx * CELL, dz * CELL}));
					if (cell == grid.end()) continue;
					for (uint32_t i : cell->second) {
						const Link &other = links[i];
						if (other.section == id || std::abs(other.a.y - link.a.y) > 1.5) continue;
						const Vec2 d = link.b.Flat() - link.a.Flat(), e = other.b.Flat() - other.a.Flat(), between = other.a.Flat() - link.a.Flat();
						/* Tracks beside a switch can touch for some length, but they do not cross. */
						const double cross = Cross(d, e);
						if (std::abs(cross) < 0.1 * Length(d) * Length(e) || cross == 0) continue;
						const double t = Cross(between, e) / cross, u = Cross(between, d) / cross;
						if (t < 0 || t >= 1 || u < 0 || u >= 1) continue;
						const TrackSection &o = sections.at(other.section);
						const Vec2 pos = link.a.Flat() + d * t;
						/* Tracks that join at a node also meet there, but that is a switch. */
						bool joined = false;
						for (NodeID node : {s.start, s.end}) {
							if (node != o.start && node != o.end) continue;
							const Vec2 at_node = s.alignment.AtStation(node == s.start ? 0 : length).pos.Flat();
							if (Distance(at_node, pos) < 3) joined = true;
						}
						if (joined) continue;
						const double angle = std::abs(cross) / (Length(d) * Length(e));
						const double reach = std::min(80.0, rules::TRACK_SPACING / std::max(angle, 0.05));
						auto leg = [&](const TrackSection &section, SectionID section_id, double station) {
							const double at_distance = section.alignment.DistanceFromStation(station);
							return Crossing::Leg{section_id, at_distance - reach, at_distance + reach};
						};
						net.crossings.push_back({{leg(s, id, link.station + Length(d) * t), leg(o, other.section, other.station + Length(e) * u)}, {pos.x, link.a.y + (link.b.y - link.a.y) * t, pos.z}, angle, Atan2(d.z, d.x)});
					}
				}
			}
			grid[key(link.a.Flat())].push_back(static_cast<uint32_t>(links.size()));
			links.push_back(link);
		}
	}
}

/** A crossing can be so close to a switch that trains on the next tracks are in the way too. */
static void ReachBeyondSwitches(const std::map<SectionID, TrackSection> &sections, const Network &net, Crossing &crossing)
{
	std::set<SectionID> seen = {crossing.legs[0].section, crossing.legs[1].section};
	auto length = [&sections](SectionID id) { return sections.at(id).alignment.Length(); };
	struct Way {
		NodeID node;
		SectionID from;
		double rest;
	};
	std::vector<Way> ways;
	for (const Crossing::Leg &leg : crossing.legs) {
		const TrackSection &s = sections.at(leg.section);
		if (leg.from < 0) ways.push_back({s.start, leg.section, -leg.from});
		if (leg.to > length(leg.section)) ways.push_back({s.end, leg.section, leg.to - length(leg.section)});
	}
	for (size_t i = 0; i < ways.size(); i++) {
		const Way way = ways[i];
		const bool side = net.EndAt(way.node, way.from)->side;
		for (const TrackEnd &e : net.nodes.at(way.node)) {
			if (e.side == side || !seen.insert(e.section).second) continue;
			const double all = length(e.section);
			crossing.more.push_back({e.section, e.at_end ? all - way.rest : 0, e.at_end ? all : way.rest});
			const TrackSection &s = sections.at(e.section);
			if (way.rest > all) ways.push_back({e.at_end ? s.start : s.end, e.section, way.rest - all});
		}
	}

	/* The curves of a slip lead from one track to the other. */
	const TrackSection &a = sections.at(crossing.legs[0].section), &b = sections.at(crossing.legs[1].section);
	for (NodeID node : {a.start, a.end}) {
		for (const TrackEnd &e : net.nodes.at(node)) {
			const TrackSection &s = sections.at(e.section);
			const NodeID other = e.at_end ? s.start : s.end;
			if ((other == b.start || other == b.end) && seen.insert(e.section).second) crossing.more.push_back({e.section, 0, length(e.section)});
		}
	}
}

Network BuildNetwork(const std::map<SectionID, TrackSection> &sections, const std::map<NodeID, TrackNode> &nodes, const std::map<SignalID, Signal> &signals)
{
	Network net;
	for (const auto &[id, node] : nodes) {
		std::vector<TrackEnd> &ends = net.nodes[id];
		for (SectionID section : node.sections) {
			const TrackSection &s = sections.at(section);
			const bool at_end = s.end == id;
			double heading = s.alignment.AtStation(at_end ? s.alignment.HorizontalLength() : 0).heading;
			if (at_end) heading = WrapAngle(heading + PI);
			ends.push_back({section, at_end, false, heading});
			ends.back().side = Dot(FromHeading(heading), FromHeading(ends.front().heading)) < 0;
		}
		for (size_t i = 0; i < ends.size(); i++) {
			for (size_t j = i + 1; j < ends.size(); j++) {
				if (ends[i].side != ends[j].side) continue;
				const TrackSection &a = sections.at(ends[i].section), &b = sections.at(ends[j].section);
				const double longest = std::min({a.alignment.Length(), b.alignment.Length(), 400.0});
				double d = 1;
				while (d < longest && Distance(PlaceFromEnd(a, ends[i].at_end, d), PlaceFromEnd(b, ends[j].at_end, d)) < rules::TRACK_SPACING - 0.3) d += 1;
				ends[i].clear = std::max(ends[i].clear, d);
				ends[j].clear = std::max(ends[j].clear, d);
			}
		}
	}
	FindCrossings(sections, net);
	for (Crossing &c : net.crossings) ReachBeyondSwitches(sections, net, c);

	for (const auto &[id, signal] : signals) net.signals[signal.section].push_back(id);
	for (auto &[section, list] : net.signals) {
		std::sort(list.begin(), list.end(), [&signals](SignalID a, SignalID b) { return std::pair(signals.at(a).at, a) < std::pair(signals.at(b).at, b); });
	}

	/* Pieces that touch without a signal between them are one block. */
	std::vector<uint32_t> parent;
	auto find = [&parent](uint32_t i) {
		while (parent[i] != i) i = parent[i] = parent[parent[i]];
		return i;
	};
	auto join = [&](uint32_t a, uint32_t b) {
		a = find(a);
		b = find(b);
		parent[std::max(a, b)] = std::min(a, b);
	};
	for (const auto &[id, s] : sections) {
		std::vector<TrackPiece> &pieces = net.pieces[id];
		double from = 0;
		auto add = [&](double to) {
			pieces.push_back({from, to, static_cast<uint32_t>(parent.size())});
			parent.push_back(static_cast<uint32_t>(parent.size()));
			from = to;
		};
		if (auto list = net.signals.find(id); list != net.signals.end()) {
			for (SignalID signal : list->second) add(signals.at(signal).at);
		}
		add(s.alignment.Length());
	}
	for (const auto &[id, ends] : net.nodes) {
		auto piece = [&net](const TrackEnd &e) { return e.at_end ? net.pieces.at(e.section).back().block : net.pieces.at(e.section).front().block; };
		for (size_t i = 1; i < ends.size(); i++) join(piece(ends[0]), piece(ends[i]));
	}
	for (const Crossing &c : net.crossings) join(net.BlockAt(c.legs[0].section, (c.legs[0].from + c.legs[0].to) / 2), net.BlockAt(c.legs[1].section, (c.legs[1].from + c.legs[1].to) / 2));
	for (auto &[id, pieces] : net.pieces) {
		for (TrackPiece &p : pieces) p.block = find(p.block);
	}
	net.blocks = static_cast<uint32_t>(parent.size());
	return net;
}

} // namespace rf
