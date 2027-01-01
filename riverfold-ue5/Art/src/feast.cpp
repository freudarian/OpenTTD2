// Riverfold: rules for the feast of a first arrival, statues and waypoints. See feast.h.
#include "rvart/feast.h"
#include <algorithm>

namespace rv::art {

namespace {
constexpr V3 PLAIN{1, 1, 1};
using List = std::vector<Placement>;
Random Dice(uint64_t a, uint64_t b) { Random r(a * 0x9E3779B97F4A7C15ull ^ (b + 1) * 0xC2B2AE3D27D4EB4Full); r.Bits(); return r; }
}

SiteLook BuildFeast(const FeastArt &a)
{
	SiteLook out;
	const double L = a.to - a.from;
	if (!a.along || L < 4) return out;
	Random r = Dice(a.seed, 81);
	auto at = [&](double s, double x) { return a.along(std::clamp(s, a.from, a.to)).Moved({x, 0, 0}); };
	auto free = [&](double s, double x) { return s >= a.from && s <= a.to && (!a.taken || !a.taken(s, x)); };
	/* Poles at most 5 m apart, at the back, with flags between them. */
	const double back = std::max(1.6, a.depth - .5); const int n = std::clamp(static_cast<int>(std::ceil((L - 1) / 5)), 1, 24); const double step = (L - 1) / n;
	std::vector<double> s(n + 1); std::vector<bool> stands(n + 1);
	for (int i = 0; i <= n; i++) { s[i] = a.from + .5 + i * step; for (double d : {0.0, .6, -.6, 1.1, -1.1}) if (free(s[i] + d, back)) { s[i] += d; stands[i] = true; break; } if (stands[i]) out.still.push_back({piece::FEAST_POLE, at(s[i], back), 1, a.company, PLAIN}); }
	for (int i = 0; i < n; i++) if (stands[i] && stands[i + 1]) {
		const V3 p = at(s[i], back).At({0, 0, 3.4}), q = at(s[i + 1], back).At({0, 0, 3.4}); const double d = Len(q - p); if (d < .5) continue;
		Frame f; f.o = Mix(p, q, .5); f.y = Norm(q - p); f.x = Norm(Cross(f.y, {0, 0, 1})); f.z = Cross(f.x, f.y); out.still.push_back({piece::BUNTING, f, 1, a.company, {1, d / 5, std::min(1.0, d / 5)}});
	}
	/* The arch stands in the middle, across the way of the people. */
	const double mid = (a.from + a.to) / 2; double arch = 1e9;
	if (a.depth >= 2.6) for (double d : {0.0, 2.0, -2.0, 4.0, -4.0, 7.0, -7.0}) { const double x = back - .15; if (!free(mid + d, x) || !free(mid + d + 1.7, x) || !free(mid + d - 1.7, x)) continue; arch = mid + d; out.still.push_back({piece::FLOWER_ARCH, at(arch, back - .35), 1, a.company, PLAIN}); break; }
	/* A band of three or four, and people who cheer. They look at the vehicle. */
	const double band = arch < 1e8 ? arch - 3.6 : mid; int players = 0;
	for (int i = 0; i < 4; i++) { const double p = band - i * 1.15, x = std::min(back - .6, 1.9); if (!free(p, x) || L < 12) continue; out.crew.push_back({at(p, x).Turned(Pi), players++ == 0 ? Doing::Drum : Doing::Blow}); }
	const int people = std::clamp(static_cast<int>(L * .55), 3, 40); std::vector<V3> used;
	for (int i = 0; i < people; i++) for (int tries = 0; tries < 8; tries++) {
		/* More of them near the middle. */
		const double u = (r.Unit() + r.Unit() + r.Unit()) / 3, p = a.from + 1 + (u * 1.6 - .3) * (L - 2), x = r.In(1.1, std::max(1.3, back - .5));
		if (!free(p, x) || (players > 0 && p > band - 4.4 && p < band + .8)) continue;
		if (std::ranges::any_of(used, [&](const V3 &q) { return Len(q - V3{p, x, 0}) < .62; })) continue;
		used.push_back({p, x, 0}); out.crew.push_back({at(p, x).Turned(Pi + r.Around(.35)), r.Chance(.5) ? Doing::Cheer : r.Chance(.6) ? Doing::Wave : Doing::Look}); if (out.crew.back().doing == Doing::Look) out.crew.back().doing = Doing::Cheer; break;
	}
	return out;
}

void PoseConfetti(const FeastArt &a, double t, List &out)
{
	constexpr double LIFE = 9; const double L = a.to - a.from, mid = (a.from + a.to) / 2;
	const V3 colours[] = {a.company, Rgb(0xE9B23C), Rgb(0xE2553F), Rgb(0xF8F2E4), Rgb(0x5BA6C8)};
	for (int i = 0; i < CONFETTI; i++) {
		Random r = Dice(a.seed + 11, i); const double start = r.In(0, 2.5), u = t - start;
		if (!a.along || u < 0 || u > LIFE + 6) { out.push_back({-1, {}, 1, PLAIN, PLAIN}); continue; }
		const double s = mid + r.Around(std::min(8.0, L / 2 - .5)), high = r.In(3.6, 5.2), fall = high / r.In(4.0, 7.0), z = std::max(.02, high + 1.2 * std::sin(std::min(u, 1.0) * Pi / 2) - fall * u); const bool lies = z <= .021;
		const Frame f = a.along(std::clamp(s, a.from, a.to)).Moved({r.In(.8, std::max(1.0, a.depth - .3)) + (lies ? 0 : .25 * std::sin(u * 2 + i)), .25 * std::sin(u * 1.5 + i), z}).Turned(r.In(0, 6));
		out.push_back({piece::CONFETTO, lies ? f : f.Tipped(u * r.In(3, 7)).Rolled(u * r.In(2, 5)), 1.4, colours[i % 5], PLAIN});
	}
}

std::vector<Placement> BuildStatue(const Frame &frame, V3 company, Clime clime, bool dry)
{
	if (const int own = OfWorld(piece::OWNER_STATUE, clime, dry); own != piece::OWNER_STATUE) return {{own, frame, 1, company, PLAIN}};
	return {{piece::STATUE_BED, frame, 1, PLAIN, PLAIN}, {piece::OWNER_STATUE, frame, 1, company, PLAIN}};
}
std::vector<Frame> StatuePlaces(const Frame &middle, double radius, int many)
{
	std::vector<Frame> out;
	if (many == 1 && radius < 2.5) return {middle};
	/* Rings of 4.6 m wide: as many as fit in each. */
	for (double q = std::max(radius, 2.6); static_cast<int>(out.size()) < many; q += 4.8) { const int room = std::max(1, static_cast<int>(2 * Pi * q / 4.8)), here = std::min(room, many - static_cast<int>(out.size())); for (int i = 0; i < here; i++) { const Frame f = middle.Turned(2 * Pi * i / here); out.push_back(f.Moved({q, 0, 0})); } }
	return out;
}

std::vector<Placement> BuildWaypoint(const Frame &edge, bool rails, V3 company)
{
	/* People drive with the board on their right: -y of x that points back is their left, so y. */
	List out;
	if (rails) { const Frame f = edge.Moved({0, 4.3, -.35}); out.push_back({piece::WAY_BOARD, f, 1, company, PLAIN}); out.push_back({piece::WAY_HUT, edge.Moved({-3.4, 4.7, -.35}).Turned(-Pi / 2), 1, company, PLAIN}); }
	else out.push_back({piece::WAY_BOARD, edge.Moved({0, 3.6, 0}), .8, company, PLAIN});
	return out;
}

std::vector<Placement> SampleFeast(int which, double seconds, Shape &body)
{
	List out; LifeView v; v.far = 1e9; v.seconds = seconds; v.year = 1935;
	auto ground = [&](double x0, double x1, double y0, double y1, double z, uint32_t c) { body.Box({x0, y0, z - 1}, {x1, y1, z}, Made(Surface::Plain, c, .95), .02); };
	ground(-40, 40, -60, 60, -.05, 0x9BBE62);
	if (which == 0) {
		ground(0, 4.6, -21, 21, 1.0, 0xCDBfA6);
		FeastArt a; a.along = [](double s) { Frame f; f.o = {0, s, 1.0}; return f; }; a.from = -20; a.to = 20; a.depth = 4.4; a.company = Rgb(0xB8352F); a.seed = 3;
		const SiteLook l = BuildFeast(a); out = l.still; PoseCrew(l.crew, false, 5, v, out); PoseConfetti(a, 4 + seconds * 0, out);
	} else if (which == 1) {
		ground(-9, 9, -9, 9, 0, 0xD8CDB6); constexpr uint32_t C[] = {0xB8352F, 0x2F6B9E, 0xE0A02E}; int i = 0;
		for (const Frame &f : StatuePlaces({}, 3.6, 3)) { const List one = BuildStatue(f, Rgb(C[i])); out.insert(out.end(), one.begin(), one.end()); i++; }
	} else {
		ground(-20, 20, 6, 14, 0, 0x57565C); Frame t; for (const Placement &p : BuildWaypoint(t.Moved({0, -4, .35}), true, Rgb(0xB8352F))) out.push_back(p); for (const Placement &p : BuildWaypoint(t.Moved({3, 14, 0}), false, Rgb(0x2F6B9E))) out.push_back(p);
		for (double k : {-1.0, 1.0}) body.Box({-20, -4 + k * .75 - .04, .15}, {20, -4 + k * .75 + .04, .35}, Made(Surface::Metal, 0x9AA0A4, .4));
		for (int i = 0; i < 60; i++) body.Box({-20 + i * .67, -5.3, -.02}, {-19.72 + i * .67, -2.7, .15}, Made(Surface::Wood, 0x6A4A35, .9));
	}
	std::erase_if(out, [](const Placement &p) { return p.piece < 0; });
	return out;
}

} // namespace rv::art
