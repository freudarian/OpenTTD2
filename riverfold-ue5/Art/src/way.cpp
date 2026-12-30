// Riverfold: rules for beams and guideways.
#include "rvart/way.h"
#include "rvart/train.h"
#include "rvart/station.h"
#include "rvart/safe.h"
#include "kit.h"
#include <algorithm>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};
void Add(std::vector<Placement> &out, int piece, const Frame &f, V3 tint = PLAIN, V3 stretch = {1, 1, 1}) { out.push_back({piece, f, 1, tint, stretch}); }

Frame Level(const Frame &f) { Frame g; g.o = f.o; g.x = Norm({f.x.x, f.x.y, 0}); g.y = {-g.x.y, g.x.x, 0}; return g; }
double Smooth(double u) { u = std::clamp(u, 0.0, 1.0); return u * u * (3 - 2 * u); }

/** A piece with a length of `unit` along x, from one place to another. */
void Between(std::vector<Placement> &out, int piece, const Frame &a, const Frame &b, double unit, V3 tint = PLAIN)
{
	const double l = Len(b.o - a.o);
	if (l < .01) return;
	Frame f; f.o = (a.o + b.o) * .5; f.x = (b.o - a.o) * (1 / l);
	const V3 up = a.z + b.z;
	f.z = Norm(up - f.x * Dot(up, f.x)); f.y = Cross(f.z, f.x);
	Add(out, piece, f, tint, {l / unit, 1, 1});
}

/** A cut through a track, from its right foot over the top to the left one. `feet`: the first and last place stay upright. */
struct Cut { std::vector<V3> places; std::vector<Paint> paints; };
const Cut &CutOf(Way way)
{
	static const Paint concrete = Made(Surface::Stone, 0xE4DACA, .85), worn = Made(Surface::Stone, 0xC2B7A6, .75), shade = Made(Surface::Stone, 0xCFC3B0, .88), power = Made(Surface::Metal, 0xD8974E, .35), coil = Made(Surface::Metal, 0x3E444C, .5), line = Made(Surface::Lamp, 0x9FE3E6, .35), lip = Made(Surface::Stone, 0xF1EADB, .7);
	auto both = [](std::vector<V3> half, std::vector<Paint> paints, const Paint &middle) {
		/* `half` goes from the foot on the left up to the middle. */
		Cut c;
		for (const V3 &p : half) c.places.push_back({0, -p.y, p.z});
		for (auto i = half.rbegin(); i != half.rend(); ++i) c.places.push_back(*i);
		c.paints = paints;
		c.paints.push_back(middle);
		for (auto i = paints.rbegin(); i != paints.rend(); ++i) c.paints.push_back(*i);
		return c;
	};
	static const Cut beam = both({{0, .28, -.34}, {0, .28, .08}, {0, .36, .15}, {0, .36, .20}, {0, .39, .205}, {0, .39, .245}, {0, .36, .25}, {0, .36, .37}, {0, .33, .40}, {0, .30, .40}, {0, .05, .40}},
		{shade, concrete, concrete, power, power, power, concrete, concrete, concrete, worn}, concrete);
	static const Cut glide = both({{0, .95, -.36}, {0, .80, -.16}, {0, 1.24, -.15}, {0, 1.32, -.10}, {0, 1.32, -.02}, {0, 1.30, 0}, {0, 1.25, 0}, {0, 1.19, 0}, {0, 1.08, 0}, {0, .50, 0}},
		{shade, shade.Times(.8), concrete, concrete, lip, lip, line, lip, coil}, lip);
	return way == Way::Beam ? beam : glide;
}
/** All places of the cut, in the world. */
void Section(const WayArt &a, double s, std::vector<V3> &out)
{
	const Frame line = a.along(s);
	const double lean = a.lean ? a.lean(s) : 0, sink = a.sink ? a.sink(s) : 0;
	const Frame top = OnWay(a.way, line, lean).Moved({0, 0, -sink}), foot = line.Moved({0, 0, RAIL_HIGH - sink});
	const Cut &c = CutOf(a.way);
	out.clear();
	for (size_t i = 0; i < c.places.size(); i++) out.push_back((i == 0 || i + 1 == c.places.size() ? foot : top).At(c.places[i]));
}

/** Smaller steps where the track bends. */
std::vector<double> Steps(const WayArt &a)
{
	std::vector<double> all{a.from};
	while (all.back() < a.to - 1e-6) {
		const double s = all.back(), l = std::min(6.0, a.to - s);
		const V3 p = a.along(s).x, q = a.along(s + l).x;
		const double turn = Len(q - p), roll = a.lean ? std::abs(a.lean(s + l) - a.lean(s)) : 0;
		double step = l;
		if (turn > .015) step = std::min(step, l * .015 / turn);
		if (roll > .01) step = std::min(step, l * .01 / roll);
		if (a.sink && (a.sink(s) > 0) != (a.sink(s + l) > 0)) step = 1;
		if (a.bed) step = std::min(step, 3.0);
		step = std::max(step, .75);
		all.push_back(s + step > a.to - .3 ? a.to : s + step);
	}
	return all;
}

} // namespace

/* ---- Leaning. ---- */

double LeanOf(Way way, double bend)
{
	if (way == Way::Rails) return 0;
	/* How hard trains are pulled to the side: as fast as they may, up to the speed of the track. */
	const double pull = way == Way::Beam ? 2.6 : 4.2, fast = way == Way::Beam ? 72 : 110, most = (way == Way::Beam ? 8 : 16) * Pi / 180;
	const double part = std::min(1.0, fast * fast * std::abs(bend) / pull);
	return std::copysign(most * part, bend);
}

double LeanAt(Way way, const SafeFunction<double(double)> &bend, const SafeFunction<double(double)> &level, double s)
{
	if (way == Way::Rails || !bend) return 0;
	const double free = level ? Smooth(level(s) / LEAN_ROOM) : 1;
	if (free <= 0) return 0;
	constexpr int N = 35; // Metres to both sides. Bends are arcs, so larger steps would show.
	double sum = 0, weight = 0;
	for (int i = -N; i <= N; i++) { const double w = 1 - std::abs(i) / (N + 1.0); sum += w * LeanOf(way, bend(s + i)); weight += w; }
	return free * sum / weight;
}

Frame OnWay(Way way, const Frame &along, double lean)
{
	/* The guideway rises, so that its lower edge does not go into the ground. */
	const double rise = way == Way::Glide ? GLIDE_HALF * std::sin(std::abs(lean)) : 0;
	return along.Moved({0, 0, RAIL_HIGH + rise}).Rolled(way == Way::Rails ? 0 : -lean);
}

/* ---- Plain track. ---- */

void PaveWay(const WayArt &a, Shape &out)
{
	if (a.way == Way::Rails || a.to - a.from < .02) return;
	const Cut &cut = CutOf(a.way);
	const std::vector<double> at = Steps(a);
	std::vector<V3> before, now;
	Section(a, a.from, before);
	auto cap = [&](const std::vector<V3> &p, V3 way, const Paint &paint) {
		/* Half of the cut mirrors the other, so it is filled from side to side. */
		const size_t n = p.size();
		V3 area; for (size_t i = 1; i + 1 < n; i++) area = area + Cross(p[i] - p[0], p[i + 1] - p[0]);
		const bool on = Dot(area, way) > 0;
		for (size_t i = 0; i + 1 < n / 2; i++) { const V3 a = p[i], b = p[i + 1], c = p[n - 2 - i], d = p[n - 1 - i]; if (on) out.Quad(a, b, c, d, paint); else out.Quad(d, c, b, a, paint); }
	};
	cap(before, -a.along(a.from).x, cut.paints[1]);
	for (size_t i = 1; i < at.size(); i++) {
		Section(a, at[i], now);
		for (size_t j = 0; j + 1 < now.size(); j++) out.Quad(before[j], now[j], now[j + 1], before[j + 1], cut.paints[j]);
		before = now;
	}
	cap(before, a.along(a.to).x, cut.paints[1]);
}

std::vector<Placement> DressWay(const WayArt &a)
{
	std::vector<Placement> out;
	const double length = a.to - a.from;
	if (a.way == Way::Rails || length < .5) return out;
	auto on = [&](double s) { return OnWay(a.way, a.along(s), a.lean ? a.lean(s) : 0).Moved({0, 0, -(a.sink ? a.sink(s) : 0)}); };
	auto bed = [&](double s) { return a.bed ? a.bed(s) : WayBed::Ground; };
	if (a.way == Way::Beam) {
		const int feet = std::max(1, static_cast<int>(std::lround(length / 3)));
		for (int i = 0; i < feet; i++) { const double s = a.from + (i + .5) * length / feet; Add(out, bed(s) == WayBed::Ground ? piece::BEAM_FOOT : piece::BEAM_SADDLE, a.along(s).Moved({0, 0, RAIL_HIGH})); }
		const int joints = std::max(1, static_cast<int>(std::lround(length / 18)));
		for (int i = 0; i < joints; i++) Add(out, piece::BEAM_JOINT, on(a.from + (i + .5) * length / joints));
		return out;
	}
	const int coils = std::max(1, static_cast<int>(std::lround(length / 3)));
	for (int i = 0; i < coils; i++) {
		const double s0 = a.from + i * length / coils, s1 = s0 + length / coils;
		Between(out, piece::GLIDE_COILS, on(s0), on(s1), 3);
		const double s = (s0 + s1) / 2;
		if (i % 2 == 0 && bed(s) != WayBed::Ground) Add(out, piece::GLIDE_SADDLE, a.along(s).Moved({0, 0, RAIL_HIGH}));
	}
	return out;
}

void AddWayEnd(Way way, const Frame &end, std::vector<Placement> &out)
{
	if (way != Way::Rails) Add(out, way == Way::Beam ? piece::BEAM_END : piece::GLIDE_END, end.Moved({0, 0, RAIL_HIGH}));
}

/* ---- Switches. ---- */

double SwitchReach(const SwitchArt &a)
{
	const double need = a.way == Way::Beam ? 2.05 : 2 * GLIDE_HALF + .02;
	for (double s = 6; s < 95; s += 1) {
		double near = 1e9;
		for (size_t i = 0; i < a.legs.size(); i++) for (size_t j = i + 1; j < a.legs.size(); j++) { const V3 d = a.legs[i](s).o - a.legs[j](s).o; near = std::min(near, std::hypot(d.x, d.y)); }
		if (near >= need) return s;
	}
	return 95;
}

void PaveSwitch(const SwitchArt &a, double reach, Shape &out)
{
	if (a.way == Way::Rails || a.legs.empty()) return;
	if (a.way == Way::Glide) {
		for (size_t i = 0; i < a.legs.size(); i++) { WayArt w; w.way = a.way; w.along = a.legs[i]; w.from = 0; w.to = reach; w.sink = [=](double s) { return s < reach - 1.5 ? .012 * i : 0; }; PaveWay(w, out); }
		return;
	}
	/* A plate below all legs, on which the beam slides from side to side over steel rails. */
	static const Paint plate = Made(Surface::Stone, 0xB9AE9E, .9), steel = Made(Surface::Metal, 0x9A9590, .35), edge = Made(Surface::Plain, 0xE9B53A, .6);
	auto cut = [&](double s, V3 *p) {
		const Frame f = Level(a.legs[0](s));
		double low = 0, high = 0;
		for (const auto &leg : a.legs) { const double y = Dot(leg(s).o - f.o, f.y); low = std::min(low, y); high = std::max(high, y); }
		low -= .98; high += .98;
		const double y[] = {low - .05, low, low + .10, high - .10, high, high + .05}, z[] = {-.62, -.21, -.21, -.21, -.21, -.62};
		for (int i = 0; i < 6; i++) p[i] = f.At({0, y[i], RAIL_HIGH + z[i]});
	};
	const int n = std::max(2, static_cast<int>(std::lround(reach / 2)));
	V3 p[6], q[6];
	const Paint paints[] = {plate, edge, plate, edge, plate};
	cut(0, p);
	auto cap = [&](const V3 *c, bool back) { if (back) out.Quad(c[5], c[4], c[1], c[0], plate); else out.Quad(c[0], c[1], c[4], c[5], plate); };
	cap(p, true);
	for (int i = 1; i <= n; i++) {
		cut(reach * i / n, q);
		for (int j = 0; j < 5; j++) out.Quad(p[j], q[j], q[j + 1], p[j + 1], paints[j]);
		if (i % 2 == 1) { const V3 a0 = (p[2] + q[2]) * .5, b0 = (p[3] + q[3]) * .5; for (double e : {-.16, .16}) { const V3 x = Norm(q[2] - p[2]) * e; out.Beam(a0 + x + V3{0, 0, .012}, b0 + x + V3{0, 0, .012}, x, .06, .05, steel, .008); } }
		std::copy(q, q + 6, p);
	}
	cap(p, false);
}

void PoseSwitch(const SwitchArt &a, double reach, int from, int to, double t, std::vector<Placement> &out)
{
	if (a.way == Way::Rails || a.legs.empty()) return;
	const int last = static_cast<int>(a.legs.size()) - 1;
	from = std::clamp(from, 0, last); to = std::clamp(to, 0, last);
	const double u = Smooth(t);
	if (a.way == Way::Glide) {
		const int n = std::max(2, static_cast<int>(reach / 1.5));
		for (int leg = 0; leg <= last; leg++) for (int i = 1; i <= n; i++) {
			/* Lamps in the middle of the way that is free. Those of both legs lie in each other near the node, so they only begin where they are apart. */
			const double s = i * reach / n - .4;
			const Frame f = a.legs[leg](s);
			bool apart = true;
			for (int j = 0; j <= last; j++) if (j != leg) { const V3 d = a.legs[j](s).o - f.o; apart = apart && std::hypot(d.x, d.y) > .25; }
			const double on = leg == to ? u : leg == from ? 1 - u : 0;
			Add(out, apart || leg == 0 ? piece::GLIDE_STUD : -1, f.Moved({0, 0, RAIL_HIGH}), apart ? Mix(Rgb(0x5A5F66), Rgb(0x8CF5E4), on) : Rgb(0x8CF5E4));
		}
		return;
	}
	const int n = std::max(3, static_cast<int>(std::lround(reach / 2)));
	auto at = [&](double s) { Frame f = a.legs[from](s); const Frame g = a.legs[to](s); f.o = Mix(f.o, g.o, u) + V3{0, 0, RAIL_HIGH}; f.x = Norm(Mix(f.x, g.x, u)); f.z = Norm(Mix(f.z, g.z, u)); return f; };
	Frame p = at(0);
	for (int i = 1; i <= n; i++) { const Frame q = at(reach * i / n); Between(out, piece::SWITCH_BEAM, p, q, 2); p = q; }
}

/* ---- Two tracks that cross. ---- */

double CrossReach(const CrossArt &a)
{
	const V3 x = Level(a.first(0)).x, y = Level(a.second(0)).x;
	const double s = std::max(.2, Len(Cross(x, y))), c = std::abs(Dot(x, y));
	return a.way == Way::Beam ? (1.52 + BEAM_HALF * c) / s : (GLIDE_HALF * (1 + c)) / s + 1.2;
}

void PaveCross(const CrossArt &a, Shape &out)
{
	const double reach = CrossReach(a);
	if (a.way == Way::Glide) {
		for (int i = 0; i < 2; i++) { WayArt w; w.way = a.way; w.along = i == 0 ? a.first : a.second; w.from = -reach; w.to = reach; w.sink = [=](double s) { return i == 1 && std::abs(s) < reach - .8 ? .012 : 0; }; PaveWay(w, out); }
		return;
	}
	if (a.way != Way::Beam) return;
	static const Paint plate = Made(Surface::Stone, 0xB9AE9E, .9);
	const Placed placed(out, Level(a.first(0)).Moved({0, 0, RAIL_HIGH}));
	out.Lathe({0, 0, 0}, {{reach + .55, -.62}, {reach + .50, -.24}, {reach + .46, -.21}, {0, -.21}}, 48, plate);
}

void PoseCross(const CrossArt &a, double turn, std::vector<Placement> &out)
{
	if (a.way != Way::Beam) return;
	const double reach = CrossReach(a);
	for (int i = 0; i < 2; i++) {
		/* First one goes down, and then the other comes up. */
		const double u = i == 0 ? 1 - Smooth(turn * 2) : Smooth(turn * 2 - 1);
		const auto &line = i == 0 ? a.first : a.second;
		Frame p = line(-reach), q = line(reach);
		p.o.z += RAIL_HIGH; q.o.z += RAIL_HIGH;
		Between(out, piece::BEAM_SLOT, p.Moved({0, 0, -.20}), q.Moved({0, 0, -.20}), 1);
		Between(out, piece::LIFT_BEAM, p.Moved({0, 0, (u - 1) * .604}), q.Moved({0, 0, (u - 1) * .604}), 1);
	}
}

double RoadReach(const CrossingArt &c)
{
	if (c.way != Way::Beam) return 0;
	return (6.5 + BEAM_HALF * std::abs(std::cos(c.angle))) / std::sin(c.angle);
}

} // namespace rv::art
