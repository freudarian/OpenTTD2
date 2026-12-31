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
	if (what == "works" || what == "felled") {
		if (w.Money()) for (const auto &[id, i] : w.Money()->industries) if (i.site->Distance(p) <= 0) return what == "works" || i.now.made[0] > 0;
		return false;
	}
	if (what == "water") return w.land.Water(p.x, p.y) != Terrain::NO_WATER;
	if (what == "opens") { const BuildingPtr b = w.Homes() ? w.Homes()->At(p) : nullptr; return b && b->great == GreatStep::Finished; }
	if (what == "wreck") return w.Air() && !w.Air()->wrecks.empty();
	/* Somebody sits in a second vehicle, and the first one has its share. */
	if (what == "change" && w.Roads()) for (const auto &[id, v] : w.Roads()->vehicles) for (const Hold &h : v.holds) for (const Packet &k : h.load.packets) if (!k.credits.empty()) return true;
	return false;
}

} // namespace rv
