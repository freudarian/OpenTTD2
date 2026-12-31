// Riverfold: what travellers see, and what they pay for it. See Docs/economy.md, "Scenic rides".
#include "rv/scenic.h"
#include "rv/dispatch.h"
#include "rv/woods.h"
#include <algorithm>
#include <cmath>

namespace rv {

constexpr int AROUND = 16;                 ///< Directions.
constexpr double RINGS[] = {60, 150, 300}; ///< Metres.
constexpr int32_t WET[] = {200, 120, 60};  ///< For each place with water: near water counts most.
constexpr int32_t WOOD = 600, HILLS = 600; ///< At most.
constexpr int FULL_WOOD = 60;              ///< Trees within 100 m.
constexpr double FLAT = 15, STEEP = 75;    ///< Metres between the lowest and the highest place.
constexpr int32_t PLAIN = 500, FINE = 850; ///< Below this view nothing extra, and from this one on everything.
constexpr double INSIDE = 3;               ///< Metres below the land: a tunnel.

int32_t ViewAt(const Terrain &land, const Woods *woods, Vec2 p)
{
	int32_t water = 0;
	double low = 1e9, high = -1e9;
	for (int k = 0; k < AROUND; k++) for (int r = 0; r < 3; r++) {
		const Vec2 q = p + Vec2{Cos(k * 2 * PI / AROUND), Sin(k * 2 * PI / AROUND)} * RINGS[r];
		const double h = land.Height(q.x, q.y);
		low = std::min(low, h); high = std::max(high, h);
		if (water < 1000 && land.Water(q.x, q.y, h) != Terrain::NO_WATER) water += WET[r];
	}
	const int32_t wood = woods ? std::min(woods->About(p, 100), FULL_WOOD) * WOOD / FULL_WOOD : 0;
	const int32_t hills = int32_t(std::clamp((high - low - FLAT) / (STEEP - FLAT), 0.0, 1.0) * HILLS);
	return std::min(1000, water + wood + hills);
}

int32_t ScenicPay(int32_t view) { return std::clamp((view - PLAIN) * SCENIC_MOST / (FINE - PLAIN), 0, SCENIC_MOST); }

int32_t ScenicPay(const Packet &p, int32_t x, int32_t y)
{
	if (p.kind != Cargo::People || p.looks < 10) return 0;
	/* On a ship or in an aircraft nobody looks, but that part of the way counts too. */
	const int32_t far = int32_t((Vec2{p.x / 1000.0, p.y / 1000.0} - Vec2{x / 1000.0, y / 1000.0}).Length() * 0.9 / SCENIC_STEP);
	return ScenicPay(p.seen / std::max(p.looks, far));
}

void Dispatch::LookOut(Unit &u, double from, double to, const Scene &scene) const
{
	if (!scene.woods || !scene.place.land || std::floor(from / SCENIC_STEP) == std::floor(to / SCENIC_STEP)) return;
	if (std::none_of(u.holds.begin(), u.holds.end(), [](const Hold &h) { return h.kind == Cargo::People && !h.load.packets.empty(); })) return;
	const Vec3 p = this->PlaceOf(u);
	u.caller.looks++;
	if (p.z > scene.place.Height(p.XY()) - INSIDE) u.caller.seen += ViewAt(*scene.place.land, scene.woods, p.XY());
}

} // namespace rv
