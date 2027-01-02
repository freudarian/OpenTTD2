// Riverfold: whether what a test waits for has happened. tools/scenes.cpp makes the saved games, and the game asks the same (RvChecks.cpp).
#pragma once
#include "rv/world.h"
#include <string_view>

namespace rv {

/** @param p Where it should happen. */
inline bool Happened(const World &w, std::string_view what, Vec2 p)
{
	if (what == "here") return true; // Only a place to look at.
	if (what == "homes") return w.Cities() && !w.Cities()->list.empty() && !w.Homes()->Near(p - Vec2{200, 200}, p + Vec2{200, 200}).empty();
	if (what == "works" || what == "felled" || what == "brought") {
		if (w.Money()) for (const auto &[id, i] : w.Money()->industries) if (i.site->Distance(p) <= 0) return what == "works" || (what == "felled" ? i.now.made[0] > 0 : i.last_got >= 0);
		return false;
	}
	if (what == "water") return w.land.Water(p.x, p.y) != Terrain::NO_WATER;
	if (what == "opens") { const BuildingPtr b = w.Homes() ? w.Homes()->At(p) : nullptr; return b && b->great == GreatStep::Finished; }
	if (what == "wreck") return w.Air() && !w.Air()->wrecks.empty();
	/* Somebody sits in a second vehicle, or cargo lies in one, and the first one has its share. */
	const auto shared = [](const auto &all) { for (const auto &[id, v] : all) for (const Hold &h : v.holds) for (const Packet &k : h.load.packets) if (!k.credits.empty()) return true; return false; };
	/* A bus, truck or tram stands at the stop here. */
	if (what == "stands" && w.Roads()) for (const auto &[id, v] : w.Roads()->vehicles) if (v.state == TrainState::AtStation && (w.Roads()->HeadOf(v).XY() - p).Length() < 25) return true;
	/* A van has letters from a stop of the buses. */
	if (what == "mail" && w.Roads()) for (const auto &[id, v] : w.Roads()->vehicles) if (v.state == TrainState::AtStation && (w.Roads()->HeadOf(v).XY() - p).Length() < 25) for (const Hold &h : v.holds) if (h.kind == Cargo::Mail && h.load.Amount()) return true;
	/* The front of a train, bus or truck is here on its way, or one stands in the depot with its door here. */
	if (what == "passes" || what == "inside") {
		const auto any = [&](const auto *all, const auto &list, double near) { for (const auto &[id, v] : list) if ((v.state == TrainState::InDepot) == (what == "inside") && (all->HeadOf(v).XY() - p).Length() < near) return true; return false; };
		return (w.Rail() && any(w.Rail(), w.Rail()->trains, 12)) || (w.Roads() && any(w.Roads(), w.Roads()->vehicles, 5));
	}
	/* What a tool built. */
	if (what == "dock" || what == "airport") { for (const auto &[id, s] : w.Stops()->Plan()->slabs) if ((what == "dock" ? s.dock : s.field.size > 0) && (s.At(s.Length() / 2).XY() - p).Length() < 150) return true; return false; }
	if (what == "road" || what == "lane" || what == "over") { const Hit h = w.Net()->Nearest(p, 5, Kind::Road); if (!h.edge) return false; const Edge &e = *w.Net()->GetEdge(h.edge); return what == "road" || (what == "lane" ? e.road == RoadKind::Lane : e.OnBridge(h.s)); }
	/* A crossing with so many arms, and lights at each of them. */
	if ((what == "lamps3" || what == "lamps4") && w.Roads()) {
		const int arms = what.back() - '0';
		const Hit h = w.Net()->Nearest(p, 15, Kind::Road);
		if (!h.edge) return false;
		const Edge &e = *w.Net()->GetEdge(h.edge);
		const uint32_t node = h.s < e.Length() / 2 ? e.a : e.b;
		const Crossing *c = w.Roads()->Map()->At(node);
		if (!c || c->arms != arms) return false;
		int lit = 0;
		for (const uint32_t id : w.Net()->GetNode(node)->edges) lit += w.Roads()->LampOf(node, {id, w.Net()->GetEdge(id)->b == node}) != Traffic::Lamp::None;
		return lit == arms;
	}
	if (what == "change") return w.Roads() && shared(w.Roads()->vehicles);
	if (what == "handed") return w.Rail() && shared(w.Rail()->trains);
	/* A town in the snow or the desert got all that it needs. */
	if (what == "fed" && w.Cities()) for (const auto &[id, t] : w.Cities()->list) if ((t.Centre() - p).Length() < 1) return !t.got.empty() && w.Cities()->Lacks(t, *w.Map(), w.Money()->clock.day).empty();
	if (what == "builds") { const BuildingPtr b = w.Homes() ? w.Homes()->At(p) : nullptr; return b && StepOf(*b, w.Money()->clock.day) != BuildStep::Finished; }
	return false;
}

} // namespace rv
