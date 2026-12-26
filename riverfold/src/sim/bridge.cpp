/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file bridge.cpp Kinds of bridges. */

#include "bridge.h"
#include "world.h"

#include <algorithm>
#include <cmath>

namespace rf {

const BridgeSpec &GetBridgeSpec(BridgeKind kind)
{
	constexpr int ANY = 1000000;
	static constexpr BridgeSpec specs[] = {
		{"Old bridge", 0, 0, -1, 192, 0},
		{"Timber trestle", 0, 0, ANY, 80, 32},
		{"Concrete slab bridge", 0, 0, 2, 112, 48},
		{"Steel beam bridge", 1930, 0, 5, 144, 64},
		{"Concrete arch bridge", 0, 2, 10, 168, 80},
		{"Steel cable bridge", 1930, 3, ANY, 185, 96},
		{"Heavy steel cable bridge", 1930, 3, ANY, 192, 112},
		{"Light truss bridge", 1930, 3, 7, 224, 160},
		{"Truss bridge", 1930, 3, 8, 232, 208},
		{"Heavy truss bridge", 1930, 3, 9, 248, 240},
		{"Plate girder bridge", 1930, 0, 2, 240, 256},
		{"Steel tube bridge", 1995, 2, ANY, 255, 320},
		{"Fast steel tube bridge", 2005, 2, ANY, 380, 512},
		{"Composite tube bridge", 2010, 2, ANY, 510, 608},
	};
	static_assert(std::size(specs) == static_cast<size_t>(BridgeKind::End));
	return specs[static_cast<size_t>(kind)];
}

bool SuitsBridge(BridgeKind kind, double length, int year)
{
	if (kind == BridgeKind::Any || kind >= BridgeKind::End) return false;
	const BridgeSpec &spec = GetBridgeSpec(kind);
	/* The two ends of a bridge in OpenTTD take a tile each. */
	const int tiles = std::max(0, static_cast<int>(std::lround(length / scale::METRES_PER_TILE)) - 2);
	return year >= spec.year && tiles >= spec.shortest && tiles <= spec.longest;
}

std::vector<BridgeKind> BridgesFor(double length, int year)
{
	std::vector<BridgeKind> kinds;
	for (size_t i = 1; i < static_cast<size_t>(BridgeKind::End); i++) {
		if (SuitsBridge(static_cast<BridgeKind>(i), length, year)) kinds.push_back(static_cast<BridgeKind>(i));
	}
	return kinds;
}

BridgeKind ChooseBridge(BridgeKind wish, double length, int year, int fast_enough)
{
	if (SuitsBridge(wish, length, year)) return wish;
	BridgeKind best = BridgeKind::Any;
	/* The timber one always fits. */
	for (BridgeKind kind : BridgesFor(length, year)) {
		const BridgeSpec &spec = GetBridgeSpec(kind), &old = GetBridgeSpec(best);
		const bool fast = spec.speed >= fast_enough, old_fast = old.speed >= fast_enough;
		if (best == BridgeKind::Any || (fast && !old_fast) || (fast && spec.price < old.price) || (!fast && !old_fast && spec.speed > old.speed)) best = kind;
	}
	return best;
}

void ChooseBridges(const World &world, const Alignment &alignment, std::vector<StructureSpan> &spans, BridgeKind wish, int fast_enough, std::vector<Issue> &issues)
{
	auto fail = [&](const StructureSpan &span, std::string message, std::string fix) {
		Issue issue{IssueType::Structure, span.from, span.to, alignment.AtStation((span.from + span.to) / 2).pos};
		issue.message = std::move(message);
		issue.fix = std::move(fix);
		issues.push_back(std::move(issue));
	};
	for (StructureSpan &span : spans) {
		if (span.type == StructureType::Earth) continue;
		const double length = span.to - span.from;
		const bool bridge = span.type == StructureType::Bridge;
		const double most = (bridge ? world.Settings().longest_bridge : world.Settings().longest_tunnel) * scale::METRES_PER_TILE;
		if (length > most) fail(span, std::string(bridge ? "This bridge" : "This tunnel") + " is longer than " + std::to_string(static_cast<int>(most)) + " m.", bridge ? "Follow the ground more closely, so that the bridge touches land on the way." : "Let the way come out of the hill on the way.");
		if (!bridge) continue;
		span.bridge = ChooseBridge(wish, length, world.Today().year, fast_enough);
		const double highest = world.Settings().highest_bridge * rules::METRES_PER_LEVEL;
		for (double s = span.from; s < span.to; s += 8) {
			const Vec3 p = alignment.AtStation(s).pos;
			if (p.y - world.Ground().HeightAt(p.Flat()) <= highest) continue;
			fail(span, "This bridge is higher than " + std::to_string(static_cast<int>(highest)) + " m above the ground.", "Lead the way lower.");
			break;
		}
	}
}

double BridgePriceAt(const std::vector<StructureSpan> &spans, double station)
{
	for (const StructureSpan &s : spans) {
		if (s.type == StructureType::Bridge && station >= s.from && station <= s.to) return GetBridgeSpec(s.bridge).price / 192.0;
	}
	return 1;
}

int BridgeSpeedAt(const std::vector<StructureSpan> &spans, double station)
{
	for (const StructureSpan &s : spans) {
		if (s.bridge != BridgeKind::Any && station >= s.from && station <= s.to) return GetBridgeSpec(s.bridge).speed;
	}
	return 0;
}

/**
 * Build another kind of bridge in the place of one. Adapted from CmdBuildBridge(), which does the same when there is a bridge already.
 * Vehicles can stay on it.
 */
CommandResult World::Run(const ReplaceBridge &command, CompanyID company)
{
	if (command.kind == BridgeKind::Any || command.kind >= BridgeKind::End) return {"Choose a kind of bridge."};
	if (!(command.at >= 0 && command.at < 1e6)) return {"There is no bridge here."};
	const Road *road = command.road ? this->roads.Get(command.way) : nullptr;
	const TrackSection *section = command.road ? nullptr : this->GetSection(command.way);
	if (road == nullptr && section == nullptr) return {"There is no bridge here."};
	const CompanyID owner = road != nullptr ? road->owner : section->owner;
	if (owner != 0 && owner != company) return {"This bridge belongs to another company."};
	std::vector<StructureSpan> spans = road != nullptr ? road->shape->spans : section->spans;
	const double station = command.at + (road != nullptr ? road->from : 0);
	auto span = std::find_if(spans.begin(), spans.end(), [station](const StructureSpan &s) { return s.type == StructureType::Bridge && station >= s.from && station <= s.to; });
	if (span == spans.end()) return {"There is no bridge here."};
	if (span->bridge == command.kind) return {"This bridge is of that kind already."};
	const double length = span->to - span->from;
	const BridgeSpec &spec = GetBridgeSpec(command.kind);
	if (this->Today().year < spec.year) return {"Nobody can build this kind of bridge yet."};
	if (!SuitsBridge(command.kind, length, this->Today().year)) return {"This kind of bridge cannot have this length."};
	if (owner == 0 && spec.speed < GetBridgeSpec(span->bridge).speed) return {"The town does not want a slower bridge."};
	const double price = length * ((road != nullptr ? rules::ROAD_BRIDGE_PER_METRE : rules::BRIDGE_PER_METRE) * spec.price / 192.0 + (road != nullptr ? rules::ROAD_DEMOLITION_PER_METRE : rules::DEMOLITION_PER_METRE));
	const Money cost = this->mode == GameMode::Creative ? 0 : this->ConstructionPrice(static_cast<Money>(std::llround(price)));
	if (!this->CanPay(company, cost)) return {"There is not enough money for this."};
	this->Book(company, LedgerKind::Construction, -cost);
	span->bridge = command.kind;
	/* Undoing older work would bring the old bridge back for free. */
	this->undo_stack.clear();
	this->redo_stack.clear();
	if (section != nullptr) {
		this->sections.at(command.way).spans = std::move(spans);
	} else {
		/* All pieces of one road share their curve. */
		const std::shared_ptr<const RoadShape> old = road->shape;
		auto shape = std::make_shared<RoadShape>(*old);
		shape->spans = std::move(spans);
		this->roads.ReplaceShape(old, shape);
		this->traffic.ForgetLimits();
	}
	this->revision++;
	return {{}, cost, command.way};
}

} // namespace rf
