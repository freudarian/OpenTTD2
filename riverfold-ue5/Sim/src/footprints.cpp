// Riverfold: what stands on the map, in squares.
#include "rv/footprints.h"
#include "rv/airfield.h"
#include "rv/tuning.h"

namespace rv {

Footprints::Footprints(SitesPtr all_sites, RailsPtr rails, StreetsPtr streets, LayoutPtr layout) : of_sites(std::move(all_sites)), of_rails(std::move(rails)), of_streets(std::move(streets)), of_layout(std::move(layout))
{
	auto round = [](auto &squares, const auto &thing, Vec2 p, double far) { squares.Add(thing, p - Vec2{far, far}, p + Vec2{far, far}); };
	if (this->of_sites) for (const SitePtr &s : *this->of_sites) round(this->sites, *s, s->Middle(), 160);
	/* A corner of a square room is 1.42 times as far away. */
	if (this->of_rails) for (auto &[id, d] : this->of_rails->depots) round(this->depots, d, d.p.XY(), tune::SHED + tune::SHED_HALF + ROOM * 1.5);
	if (this->of_streets) for (auto &[id, y] : this->of_streets->yards) round(this->yards, y, y.p.XY(), tune::YARD_DEEP + tune::YARD_WIDE + ROOM * 1.5);
	auto fields = std::make_shared<Layout>();
	if (this->of_layout) for (auto &[id, s] : this->of_layout->slabs) {
		if (s.line.empty()) continue;
		Vec2 low = s.line.front(), high = low;
		auto with = [&](Vec2 p, double far) { low = {std::min(low.x, p.x - far), std::min(low.y, p.y - far)}; high = {std::max(high.x, p.x + far), std::max(high.y, p.y + far)}; };
		for (Vec2 p : s.line) with(p, s.width + ROOM * 1.5);
		if (s.door >= 0) with(s.DoorAt().XY(), 3 + ROOM);
		if (s.hall >= 0) with(s.HallAt().XY(), HALL_WIDTH + ROOM * 1.5);
		this->slabs.Add(s, low, high);
		if (s.field.size && s.field.runways) fields->slabs.emplace_hint(fields->slabs.end(), id, s);
	}
	this->air = std::move(fields);
	this->sites.Close(); this->depots.Close(); this->yards.Close(); this->slabs.Close();
}

} // namespace rv
