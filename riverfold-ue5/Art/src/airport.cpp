// Riverfold: rules for airports, and their ground.
#include "rvart/airport.h"
#include "rvart/local.h"
#include "rvart/safe.h"
#include "rvart/harbour.h"
#include "rvart/build.h"
#include "plane_plan.h"
#include "rvart/wait.h"
#include <algorithm>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};
void Add(std::vector<Placement> &out, int piece, const Frame &f, V3 tint = PLAIN, V3 stretch = {1, 1, 1}, double scale = 1) { out.push_back({piece, f, scale, tint, stretch}); }
Frame At(V3 p, double turn) { Frame f; f.o = p; return f.Turned(turn); }

const Paint Tarmac = Made(Surface::Stone, 0x625F63, .92), Taxi = Made(Surface::Stone, 0x7A7674, .92), Verge = Made(Surface::Stone, 0x8D877E, .95), Slab = Made(Surface::Stone, 0xBDB6A8, .9), Joint = Made(Surface::Stone, 0x8F897E, .95), White = Made(Surface::Plain, 0xF6F1E4, .7), Yellow = Made(Surface::Plain, 0xF2B92E, .7), Red = Made(Surface::Plain, 0xD0452F, .7), Mown = Made(Surface::Plain, 0x8CA552, .95), Mown2 = Made(Surface::Plain, 0x819B4B, .95), Green = Made(Surface::Plain, 0x3E7A5C, .85);

/** Distance to a line, seen from above. */
double Away(V3 p, const std::vector<V3> &line)
{
	double best = 1e18;
	for (size_t i = 0; i + 1 < line.size(); i++) { const double dx = line[i + 1].x - line[i].x, dy = line[i + 1].y - line[i].y, l = dx * dx + dy * dy, t = l > 0 ? std::clamp(((p.x - line[i].x) * dx + (p.y - line[i].y) * dy) / l, 0.0, 1.0) : 0; best = std::min(best, std::hypot(p.x - line[i].x - dx * t, p.y - line[i].y - dy * t)); }
	return best;
}

/** Flat things on a strip: u along it from its start, v to the left. */
struct Strip {
	Shape &s;
	Frame f;
	double length;
	Strip(Shape &s, V3 a, V3 b) : s(s), length(Len(b - a)) { this->f.o = a; this->f.x = (b - a) * (1 / this->length); this->f.y = Norm(Cross(V3{0, 0, 1}, this->f.x)); this->f.z = Cross(this->f.x, this->f.y); }
	void Rect(double u0, double u1, double v0, double v1, double z, const Paint &p) const { this->s.Quad(this->f.At({u0, v0, z}), this->f.At({u1, v0, z}), this->f.At({u1, v1, z}), this->f.At({u0, v1, z}), p); }
};

/** A number that a pilot reads who comes along x. `at` is the middle of its lower edge. */
void Digit(Shape &s, const Frame &f, V3 at, int digit, double high, double z, const Paint &p)
{
	/* Bars: top, upper left, upper right, middle, lower left, lower right, bottom. */
	static constexpr uint8_t BARS[] = {0b1110111, 0b0100100, 0b1011101, 0b1101101, 0b0101110, 0b1101011, 0b1111011, 0b0100101, 0b1111111, 0b1101111};
	const double w = high * .5, t = high * .14, m = high / 2;
	auto rect = [&](double u0, double u1, double v0, double v1) { s.Quad(f.At(at + V3{u0, v0, z}), f.At(at + V3{u1, v0, z}), f.At(at + V3{u1, v1, z}), f.At(at + V3{u0, v1, z}), p); };
	const uint8_t b = BARS[digit % 10];
	if (b & 1) rect(high - t, high, -w / 2, w / 2);
	if (b & 2) rect(m + t / 2, high - t, w / 2 - t, w / 2);
	if (b & 4) rect(m + t / 2, high - t, -w / 2, -w / 2 + t);
	if (b & 8) rect(m - t / 2, m + t / 2, -w / 2, w / 2);
	if (b & 16) rect(t, m - t / 2, w / 2 - t, w / 2);
	if (b & 32) rect(t, m - t / 2, -w / 2, -w / 2 + t);
	if (b & 64) rect(0, t, -w / 2, w / 2);
}

/** Paint along a line, only where `free` allows it. */
void Line(Shape &s, const std::vector<V3> &line, double side, double wide, double z, const Paint &p, const SafeFunction<bool(V3)> &free)
{
	for (size_t i = 0; i + 1 < line.size(); i++) {
		auto off = [&](size_t k) { V3 d{}; if (k > 0) d = d + Norm(line[k] - line[k - 1]); if (k + 1 < line.size()) d = d + Norm(line[k + 1] - line[k]); d = Norm(d); const V3 one = Norm(line[i + 1] - line[i]); return Norm(Cross(V3{0, 0, 1}, d)) * (1 / std::max(.5, Dot(d, one))); };
		const V3 na = off(i), nb = off(i + 1);
		const int n = std::max(1, static_cast<int>(std::ceil(Len(line[i + 1] - line[i]) / 2)));
		int from = -1;
		auto at = [&](int k, double v) { const double t = k / double(n); return line[i] + (line[i + 1] - line[i]) * t + (na * (1 - t) + nb * t) * v + V3{0, 0, z}; };
		for (int k = 0; k <= n; k++) {
			const bool on = k < n && (!free || (free(at(k, side)) && free(at(k + 1, side))));
			if (on && from < 0) from = k;
			if (!on && from >= 0) { s.Quad(at(from, side - wide / 2), at(k, side - wide / 2), at(k, side + wide / 2), at(from, side + wide / 2), p); from = -1; }
		}
	}
}

double WallOf(Field field) { return field == Field::Town ? 5 : field == Field::City ? 9 : field == Field::Commuter ? 4 : 14; }
bool Small(Field field) { return field == Field::Town || field == Field::Commuter; }

/** A curve for something that drives: from one place to another, always forward. */
Frame Drive(const Frame &a, const Frame &b, double t)
{
	const double l = Len(b.o - a.o) * 1.1, t2 = t * t, t3 = t2 * t;
	const V3 p = a.o * (2 * t3 - 3 * t2 + 1) + a.x * (l * (t3 - 2 * t2 + t)) + b.o * (3 * t2 - 2 * t3) + b.x * (l * (t3 - t2));
	const V3 d = a.o * (6 * t2 - 6 * t) + a.x * (l * (3 * t2 - 4 * t + 1)) + b.o * (6 * t - 6 * t2) + b.x * (l * (3 * t2 - 2 * t));
	Frame f = a;
	f.o = p;
	if (std::hypot(d.x, d.y) > 1e-6) { f.x = Norm({d.x, d.y, 0}); f.z = {0, 0, 1}; f.y = Cross(f.z, f.x); }
	return f;
}

} // namespace

StandSize SizeOfStand(int size) { return size <= 0 ? StandSize{36, 40, 30} : size == 1 ? StandSize{54, 64, 44} : StandSize{76, 82, 60}; }
HangarSize SizeOfHangar(int size) { return size <= 0 ? HangarSize{36, 30, 13.5, 10} : size == 1 ? HangarSize{50, 50, 19, 14.5} : HangarSize{68, 72, 26, 20}; }

/* ---------------------------------------------------------------- The ground */

static StandSize Stand(const AirportArt &a, int size) { StandSize z = SizeOfStand(size); if (a.deep > 0) z.deep = a.deep; return z; }

Shape PaveAirport(const AirportArt &a)
{
	Shape s;
	Random r(a.seed * 2 + 501);
	const bool grass = a.field == Field::Grass;
	const std::vector<AirportArt::Way> &ways = a.taxiways;
	auto in_runway = [&](V3 p, double more) { for (const auto &w : a.runways) if (Away(p, w.line) < w.width / 2 + more) return true; return false; };
	auto in_way = [&](V3 p, size_t but, double more) { for (size_t i = 0; i < ways.size(); i++) if (i != but && Away(p, ways[i].line) < ways[i].width / 2 + more) return true; return false; };
	struct Box { Frame f; double x0, x1, half; };
	std::vector<Box> boxes;
	for (const Spot &t : a.stands) { const StandSize z = Stand(a, t.size); boxes.push_back({At(t.at, t.turn), STAND_STOP - z.deep, STAND_STOP, z.wide / 2}); }
	for (const AirportArt::Ramp &q : a.ramps) boxes.push_back({At(q.at, q.turn), -q.deep / 2, q.deep / 2, q.width / 2});
	auto in_box = [&](V3 p, double more) { for (const Box &b : boxes) { const V3 q = p - b.f.o; const double x = Dot(q, b.f.x), y = Dot(q, b.f.y); if (x > b.x0 - more && x < b.x1 + more && std::abs(y) < b.half + more) return true; } return false; };

	/* Taxiways, with a line to follow and two at each side. */
	for (size_t i = 0; i < ways.size(); i++) {
		const std::vector<V3> &l = ways[i].line;
		const double h = ways[i].width / 2, z = .02 + .0015 * i;
		if (l.size() < 2) continue;
		if (grass) { Line(s, l, 0, h * 2, z, Mown2, nullptr); continue; }
		Line(s, l, 0, h * 2, z, Taxi, nullptr);
		for (double k : {1.0, -1.0}) {
			auto out = [&](V3 p) { return !in_way(p, i, 0) && !in_runway(p, 0) && !in_box(p, 0); };
			Line(s, l, k * (h + .9), 1.8, .008 + .0011 * i, Verge, out);
			for (double q : {.55, 1.15}) Line(s, l, k * (h - q), .22, z + .02, Yellow, [&](V3 p) { return !in_way(p, i, -.3) && !in_runway(p, 0) && !in_box(p, -.3); });
		}
	}
	/* Concrete where aircraft stand, in slabs. */
	for (size_t i = 0; i < boxes.size(); i++) {
		const Box &b = boxes[i];
		const Strip p(s, b.f.At({b.x0, 0, 0}), b.f.At({b.x1, 0, 0}));
		const double z = .036 + .0011 * i;
		if (grass) { p.Rect(0, p.length, -b.half, b.half, z, Mown2); continue; }
		p.Rect(0, p.length, -b.half, b.half, z, Joint);
		const int nu = std::max(1, static_cast<int>(std::lround(p.length / 6))), nv = std::max(1, static_cast<int>(std::lround(b.half / 3)));
		for (int u = 0; u < nu; u++) for (int v = 0; v < nv; v++) p.Rect(p.length * u / nu + .03, p.length * (u + 1) / nu - .03, -b.half + 2 * b.half * v / nv + .03, -b.half + 2 * b.half * (v + 1) / nv - .03, z + .012, Slab.Times(r.In(.93, 1.04)));
		if (!a.life) continue;
		/* Wear: slabs that were made again, cracks filled with tar, marks of wheels, and oil below the engines. Each kind lies 2 mm above the one before, below the lines, and things of one kind don't lie over each other. */
		Random old(a.seed * 64 + i);
		const auto level = [&](int kind) { return std::min(z + .014 + .002 * kind, .0735); };
		for (int u = 0; u < nu; u++) for (int v = 0; v < nv; v++) if (old.Chance(.07)) p.Rect(p.length * u / nu + .03, p.length * (u + 1) / nu - .03, -b.half + 2 * b.half * v / nv + .03, -b.half + 2 * b.half * (v + 1) / nv - .03, level(0), Slab.Times(old.Chance(.6) ? old.In(.80, .88) : old.In(1.06, 1.10)));
		for (int k = 0; k < nu * nv / 10; k++) { double u = old.In(2, p.length - 9), v = old.Around(b.half - 3); for (int q = 0; q < 4; q++) { const double nx = u + old.In(.8, 1.8), ny = v + old.Around(.55); s.Quad(p.f.At({u, v - .035, level(1)}), p.f.At({nx, ny - .035, level(1)}), p.f.At({nx, ny + .035, level(1)}), p.f.At({u, v + .035, level(1)}), Joint.Times(.55)); u = nx; v = ny; } }
		if (i >= a.stands.size()) continue; // A ramp has no aircraft that stay.
		const double stop = p.length - STAND_STOP;
		for (double k : {-1.0, 1.0}) for (int q = 0; q < 3; q++) { const double v = k * (1.4 + a.stands[i].size * .8 + q * .45 + old.Around(.06)); p.Rect(old.In(0, stop * .3), stop - old.In(1, 7), v - .14, v + .14, level(2), Slab.Times(old.In(.78, .86))); }
		for (int k = 0; k < 7; k++) {
			const double step = 2.4 + a.stands[i].size * .6, u = stop - 3 - (k + .5) * step, v = old.Around(3 + a.stands[i].size * 3.5), wide = old.In(.25, .72);
			const Paint oil = Slab.Times(old.In(.55, .74));
			for (int q = 0; q < 12; q++) { const double a0 = 2 * Pi * q / 12, a1 = 2 * Pi * (q + 1) / 12; const auto edge = [&](double t) { const double w = wide * (1 + .22 * std::sin(t * 3 + k)); return p.f.At({u + 1.3 * w * std::cos(t), v + w * std::sin(t), level(3)}); }; s.Tri(p.f.At({u, v, level(3)}), edge(a0), edge(a1), oil); }
		}
	}
	/* The line to a stand, where to stop, and a red box around the wings. */
	if (!grass) for (size_t i = 0; i < a.stands.size(); i++) {
		const StandSize z = Stand(a, a.stands[i].size);
		const Frame f = At(a.stands[i].at, a.stands[i].turn);
		const Strip p(s, f.At({STAND_STOP - z.deep, 0, 0}), f.At({STAND_STOP, 0, 0}));
		const double up = .075, stop = z.deep - STAND_STOP, w = z.wide / 2 - 1.2;
		p.Rect(0, stop + 1, -.17, .17, up, Yellow); p.Rect(stop - .25, stop + .25, -2.6, -.25, up, Yellow); p.Rect(stop - .25, stop + .25, .25, 2.6, up, Yellow);
		for (double k : {1.0, -1.0}) { p.Rect(2, z.deep - 4, k * w - .12, k * w + .12, up, Red); for (double u = 4; u < z.deep - 8; u += 6) for (int q = 0; q < 1; q++) p.Rect(u, u + 3, k * (w - .5) - .1, k * (w - .5) + .1, up, White); }
		p.Rect(z.deep - 4.0, z.deep - 3.76, -w, w, up, Red);
		/* Its number, and a box for the vehicles. */
		const int number = static_cast<int>(i) + 1;
		const Frame turned = p.f;
		if (number >= 10) { Digit(s, turned, {stop - 9.5, 2.9, 0}, number / 10, 2.6, up, Yellow); Digit(s, turned, {stop - 9.5, 1.2, 0}, number % 10, 2.6, up, Yellow); } else Digit(s, turned, {stop - 9.5, 2.0, 0}, number, 2.6, up, Yellow);
		for (double k : {1.0, -1.0}) { const double v0 = k > 0 ? w - 9 : -w + 1; for (int q = 0; q < 6; q++) p.Rect(z.deep - 7.6 + q * .6, z.deep - 7.4 + q * .6, v0, v0 + 8, up, White); }
	}
	if (!grass) for (const std::vector<V3> &l : a.guides) if (l.size() > 1) Line(s, l, 0, .32, .12, Yellow, nullptr);
	/* Runways. */
	for (size_t i = 0; i < a.runways.size(); i++) {
		const auto &w = a.runways[i];
		if (w.line.size() < 2) continue;
		const Strip p(s, w.line.front(), w.line.back());
		const double h = w.width / 2, l = p.length, z = .05 + .003 * i, up = .085 + .003 * i;
		if (grass) {
			/* Long lanes as a mower leaves them, each a little different along the way, and worn where wheels touch down. */
			if (a.squares) { const int m = std::max(2, static_cast<int>(std::lround(l / 12))); for (int k = 0; k < m; k++) for (int q = 0; q < 2; q++) p.Rect(l * k / m, l * (k + 1) / m, q ? 0 : -h, q ? h : 0, z, Made(Surface::Plain, (k + q) % 2 ? 0x9DBB5E : 0x8BAC51, .95)); }
			const int n = std::max(2, static_cast<int>(std::lround(l / 24))), lanes = std::max(4, static_cast<int>(std::lround(w.width / 5)));
			if (!a.squares) for (int q = 0; q < lanes; q++) for (int k = 0; k < n; k++) p.Rect(l * k / n, l * (k + 1) / n, -h + w.width * q / lanes, -h + w.width * (q + 1) / lanes, z, (q % 2 ? Mown : Mown2).Times(r.In(.975, 1.025)));
			if (!a.squares) for (double u : {l * .16, l * .84}) for (int k = 0; k < 9; k++) { const double at = u + r.Around(l * .05), v = r.Around(2.2), long_ = r.In(4, 11); p.Rect(at - long_ / 2, at + long_ / 2, v - .28, v + .28, z + .008 + k * .0008, Made(Surface::Plain, 0x9A9058, .95).Times(r.In(.95, 1.05))); }
			for (double u : {3.0, l - 5.4}) for (int k = 0; k < 4; k++) p.Rect(u, u + 2.4, -h + 3 + k * (w.width - 6) / 4 + 1, -h + 3 + (k + 1) * (w.width - 6) / 4 - 1, up, White);
			continue;
		}
		const int n = std::max(1, static_cast<int>(std::lround(l / 30)));
		p.Rect(-6, l + 6, -h - 3, h + 3, z - .012, Verge);
		for (int k = 0; k < n; k++) p.Rect(l * k / n, l * (k + 1) / n, -h, h, z, Tarmac.Times(r.In(.96, 1.04)));
		for (double k : {1.0, -1.0}) p.Rect(0, l, k * (h - 1.5) - .45, k * (h - 1.5) + .45, up, White);
		const double foot = Small(a.field) ? 52 : 60;
		const int dashes = std::max(1, static_cast<int>((l - 2 * foot + 20) / 50));
		for (int k = 0; k < dashes; k++) { const double m = foot + (l - 2 * foot) * (k + .5) / dashes; p.Rect(m - 15, m + 15, -.45, .45, up, White); }
		/* Both ends: bars, a number that tells the direction, and where to touch down. */
		for (int end = 0; end < 2; end++) {
			const Strip e(s, end ? w.line.back() : w.line.front(), end ? w.line.front() : w.line.back());
			const int bars = static_cast<int>((h - 4) / 3.6);
			for (int k = 0; k < bars; k++) for (double q : {1.0, -1.0}) { const double v = q * (2.7 + k * 3.6); e.Rect(6, Small(a.field) ? 26 : 36, v - .9, v + .9, up, White); }
			for (double k : {1.0, -1.0}) if (l > 1000) e.Rect(300, 345, k * 8 - 3, k * 8 + 3, up, White);
			if (l > 1200) for (double k : {1.0, -1.0}) for (int q = 0; q < 3; q++) e.Rect(170, 192, k * (6.2 + q * 2.6) - .8, k * (6.2 + q * 2.6) + .8, up, White);
			double way = 90 - std::atan2(e.f.x.y, e.f.x.x) * 180 / Pi;
			int number = static_cast<int>(std::lround((way < 0 ? way + 360 : way) / 10)) % 36;
			if (number == 0) number = 36;
			const double u = Small(a.field) ? 32 : 43;
			Digit(s, e.f, {u, 3.4, 0}, number / 10, 9, up, White); Digit(s, e.f, {u, -3.4, 0}, number % 10, 9, up, White);
			/* Dark marks of wheels. */
			for (int k = 0; k < 26; k++) { const double from = l * .5 * r.In(.12, .5), v = r.Around(5) + (r.Chance(.5) ? 2 : -2), long_ = r.In(12, 40); e.Rect(from, from + long_, v - .16, v + .16, z + .008 + .0008 * k, Tarmac.Times(r.In(.45, .65))); }
		}
	}
	/* The lines of the taxiways go on to the middle of the runway, and two bars say where to wait. */
	if (!grass) for (size_t i = 0; i < ways.size(); i++) {
		const std::vector<V3> &l = ways[i].line;
		if (l.size() < 2) continue;
		Line(s, l, 0, .32, .11, Yellow, nullptr);
		for (int end = 0; end < 2; end++) {
			std::vector<V3> v = l;
			if (end) std::reverse(v.begin(), v.end());
			if (!in_runway(v[0], 0)) continue;
			double gone = 0;
			for (size_t k = 0; k + 1 < v.size(); k++) { const double part = Len(v[k + 1] - v[k]); bool done = false; for (double u = 0; u < part; u += 1) { const V3 q = v[k] + (v[k + 1] - v[k]) * (u / part); if (in_runway(q, 14) || in_way(q, i, 2)) continue; const Strip e(s, q, v[k + 1]); const double h = ways[i].width / 2 - 1.5; if (e.length < 2) break; for (double x : {0.0, .6}) e.Rect(x, x + .28, -h, h, .10, Yellow); for (double x : {1.2, 1.8}) for (double y = -h; y < h - .5; y += 1.8) e.Rect(x, x + .28, y, y + .9, .10, Yellow); done = true; break; } gone += part; if (done || gone > 300) break; }
		}
	}
	return s;
}

/* ---------------------------------------------------------------- What stands there */

WorksLook BuildAirport(const AirportArt &a)
{
	WorksLook out;
	std::vector<Placement> &s = out.still;
	Random r(a.seed * 2 + 503);
	const bool grass = a.field == Field::Grass, large = a.field == Field::Large || a.field == Field::Hub;
	const int world = PortLook(a.clime, a.dry);
	const bool local = a.local && (a.clime == Clime::Cold || a.clime == Clime::Hot);
	auto mark = [&](const Frame &f, V3 at, double reach, Mark::Kind kind = Mark::Kind::Lamp) { out.marks.push_back({kind, f.At(at), reach}); };
	auto near_way = [&](V3 p, double more) { for (const auto &w : a.taxiways) if (Away(p, w.line) < w.width / 2 + more) return true; return false; };
	auto on_runway = [&](V3 p, double more) { for (const auto &w : a.runways) if (Away(p, w.line) < w.width / 2 + more) return true; return false; };

	for (const auto &w : a.runways) {
		if (w.line.size() < 2) continue;
		const V3 x = Norm(w.line.back() - w.line.front());
		const double l = Len(w.line.back() - w.line.front()), h = w.width / 2, yaw = std::atan2(x.y, x.x);
		const Frame f = At(w.line.front(), yaw);
		const double slope = x.z / std::max(1e-6, std::hypot(x.x, x.y));
		const int n = std::max(2, static_cast<int>(std::lround(l / (grass ? 45 : 60))));
		for (int i = 0; i <= n; i++) for (double k : {1.0, -1.0}) {
			const double u = l * i / n;
			const V3 at{u, k * (h + (grass ? .8 : 1.6)), u * slope};
			if (near_way(f.At(at), -.5)) continue;
			Add(s, grass ? piece::STRIP_BOARD : piece::STRIP_LAMP, f.Moved(at));
			if (!grass) mark(f, at + V3{0, 0, .4}, 3);
		}
		if (grass) continue;
		for (int end = 0; end < 2; end++) {
			const Frame g = end ? f.Moved({l, 0, l * slope}).Turned(Pi) : f;
			for (int i = 0; i < 8; i++) { const double y = -h + 2 + (w.width - 4) * i / 7; Add(s, piece::STRIP_LAMP_END, g.Moved({-1.5, y, 0})); mark(g, {-1.5, y, .4}, 3); }
			/* Lamps in front of the runway show the way at night. */
			if (!Small(a.field)) for (int i = 1; i <= 5; i++) { Add(s, piece::APPROACH_LAMPS, g.Moved({-6 - i * 30.0, 0, 0})); mark(g, {-6 - i * 30.0, 0, 1.2}, 5); }
			/* Four lamps say whether one comes in too high or too low. */
			for (int i = 0; i < 4; i++) { const V3 at{std::min(300.0, l * .3), h + 9 + i * 4.0, 0}; if (!near_way(g.At(at), 1)) { Add(s, piece::GLIDE_LAMP, g.Moved(at)); mark(g, at + V3{-.3, 0, .5}, 4); } }
			if (large || a.field == Field::City) Add(s, piece::GLIDE_AERIAL, g.Moved({-190, 0, 0}));
		}
	}
	/* Blue lamps beside the taxiways, and signs where they meet a runway. */
	for (size_t i = 0; i < a.taxiways.size() && !grass; i++) {
		const std::vector<V3> &l = a.taxiways[i].line;
		double next = 6, gone = 0;
		for (size_t q = 0; q + 1 < l.size(); q++) {
			const double part = Len(l[q + 1] - l[q]);
			const V3 d = Norm(l[q + 1] - l[q]), side = Norm(Cross(V3{0, 0, 1}, d));
			for (; next < gone + part; next += 24) for (double k : {1.0, -1.0}) {
				const V3 p = l[q] + d * (next - gone) + side * (k * (a.taxiways[i].width / 2 + 1.0));
				bool clear = !on_runway(p, 2);
				for (size_t j = 0; j < a.taxiways.size(); j++) if (j != i && Away(p, a.taxiways[j].line) < a.taxiways[j].width / 2 + .6) clear = false;
				for (const Spot &t : a.stands) { const StandSize z = Stand(a, t.size); const Frame f = At(t.at, t.turn); const V3 v = p - f.o; const double x = Dot(v, f.x); if (x > STAND_STOP - z.deep - 1 && x < STAND_STOP + 1 && std::abs(Dot(v, f.y)) < z.wide / 2 + 1) clear = false; }
				for (const AirportArt::Ramp &t : a.ramps) { const Frame f = At(t.at, t.turn); const V3 v = p - f.o; if (std::abs(Dot(v, f.x)) < t.deep / 2 + 1 && std::abs(Dot(v, f.y)) < t.width / 2 + 1) clear = false; }
				if (clear) { Add(s, piece::TAXI_LAMP, At(p, 0)); mark(At(p, 0), {0, 0, .3}, 2); }
			}
			gone += part;
		}
		for (int end = 0; end < 2; end++) { const V3 p = end ? l.back() : l.front(), q = end ? l[l.size() - 2] : l[1]; if (!on_runway(p, 0)) continue; const V3 d = Norm(q - p), side = Norm(Cross(V3{0, 0, 1}, d)); for (double u = 10; u < 80; u += 3) { const V3 v = p + d * u; const V3 b = v + side * (a.taxiways[i].width / 2 + 3.5); if (on_runway(v, 13)) continue; if (!near_way(b, 1)) { Add(s, piece::TAXI_SIGN, At(b, std::atan2(d.y, d.x)), a.company); mark(At(b, 0), {0, 0, .8}, 4); } break; } }
	}

	/* Terminals, in bays of 12 m. */
	for (const AirportArt::Hall &t : a.terminals) {
		const Frame f = At(t.at, t.turn);
		if (grass) { Add(s, world >= 0 ? piece::AIR_LODGE_LOG + world : piece::AIR_HUT, f.Moved({-4, 0, 0}), a.company); mark(f, {.3, 0, 2.4}, 6); mark(f, {-5.5, 3.4, 5.6}, .15, Mark::Kind::Smoke);
			/* A small garden, where people drink coffee and look at the aircraft. */
			for (double k : {1.0, -1.0}) { Add(s, piece::TERMINAL_PARASOL, f.Moved({.6, k * 4.9, 0}).Turned(k), k > 0 ? a.company : Rgb(0xF0B32C)); Add(s, piece::BENCH, f.Moved({-1.0, k * 2.6, 0})); Add(s, piece::TUB, f.Moved({-.9, k * 1.2, 0})); Add(s, piece::FLOWERS, f.Moved({-4.2, k * 4.5, 0}).Turned(k * Pi / 2)); Add(s, piece::PICKETS, f.Moved({1.9, k * 2.4, 0})); Add(s, piece::PICKETS, f.Moved({1.9, k * 4.4, 0})); Add(s, piece::APPLE, f.Moved({-7.4, k * 6.2, 0}).Turned(k * 2), PLAIN, {1, 1, 1}, .62 + .06 * k); }
			for (int i = 0; i < 3; i++) Add(s, piece::BICYCLE, f.Moved({-6.9, -1.4 + i * .7, 0}).Turned(.1), Rgb(i == 0 ? 0xD9483B : i == 1 ? 0x2F6FA8 : 0xE0A030));
			continue; }
		const int look = static_cast<int>(a.field) - 1, n = std::max(1, static_cast<int>(std::lround(t.length / TERMINAL_BAY)));
		const int bay = look == 0 ? (world >= 0 ? piece::FIELD_BAY_LOG + world : piece::TERMINAL_TOWN) : look == 1 ? piece::TERMINAL_CITY : look == 2 ? piece::TERMINAL_LARGE : look == 3 ? piece::TERMINAL_FOLD : piece::TERMINAL_WAVE, end = look == 0 ? (world >= 0 ? piece::FIELD_END_LOG + world : piece::TERMINAL_TOWN_END) : look == 1 ? piece::TERMINAL_CITY_END : look == 2 ? piece::TERMINAL_LARGE_END : look == 3 ? piece::TERMINAL_FOLD_END : piece::TERMINAL_WAVE_END;
		const double wide = t.length / n, half = t.length / 2;
		const bool region = local && (look == 1 || look == 2); // shortcut: the two later halls are the same in all worlds, until Joris has seen others.
		LocalBay part; part.large = look == 2; part.clime = a.clime; part.dry = a.dry;
		for (int i = 0; i < n; i++) {
			const double y = -half + (i + .5) * wide;
			if (region) { part.porch = n < 3 ? i == 0 : i % 3 == 1; part.high = i % 2 != 0; s.push_back(PlaceLocalBay(part, f.Moved({0, y, 0}), a.seed, a.company, wide)); }
			if (!region || look == 1) Add(s, bay, f.Moved({0, y, 0}), a.company, {1, wide / TERMINAL_BAY, 1});
			mark(f, {.8, y, WallOf(a.field) * .5}, 14);
			if (look == 0 && i % 3 == (n < 3 ? 0 : 1)) for (double x : {0.0, -TERMINAL_DEEP}) Add(s, world >= 0 ? piece::FIELD_GABLE_LOG + world : piece::TERMINAL_GABLE, x == 0 ? f.Moved({0, y, 0}) : f.Moved({x, y, 0}).Turned(Pi), a.company);
			/* People on the roof look at the aircraft. */
			if (look == 1 && (!region || world == 2)) { // Not where other roofs stand.
				if (r.Chance(.45)) { const double at = y + r.Around(3.5); Add(s, piece::TERMINAL_FOLK, f.Moved({.30, at, 9.28}).Turned(r.Around(.15))); }
				for (double q : {-3.0, 3.0}) if (r.Chance(.45)) { const double x = r.In(-8, -3.5); Add(s, piece::TERMINAL_PARASOL, f.Moved({x, y + q, 9.22}).Turned(r.Around(3)), r.Chance(.5) ? a.company : Rgb(0xF07A2C)); }
			}
			/* The way in, on the side of the road, with cars and flowers. */
			const Frame back = f.Moved({-TERMINAL_DEEP, y, 0}).Turned(Pi);
			if (n < 3 ? i == 0 : i % 3 == 1) { Add(s, piece::TERMINAL_PORCH, back, a.company, {1, 1, 1}, look == 0 || look == 3 ? .8 : 1); mark(back, {2, 0, 3}, 8); if (r.Chance(.7)) Add(s, piece::LUGGAGE, back.Moved({2.0, 4.6, 0}).Turned(r.Around(1))); }
			else { Add(s, r.Chance(.5) ? piece::PLANTER : piece::BENCH, back.Moved({1.5, r.Around(2.5), 0})); }
		}
		if (a.life) {
			/* At the wall between two bays, on the side of the aircraft. */
			for (int i = 1; i < n; i++) if (i % 2 || r.Chance(.4)) { const double y = -half + i * wide; const int what = r.Below(6); Add(s, what < 3 ? piece::WALL_GEAR : what == 3 ? piece::LUGGAGE : what == 4 ? piece::BENCH : piece::PLANTER, f.Moved({what < 3 ? .16 : .75, y, 0}), what == 4 ? PLAIN : a.company); }
			if (look == 0 && n > 3) Add(s, piece::TERMINAL_CLOCK, f.Moved({-TERMINAL_DEEP / 2, -half + wide * 1.5 + 3 * wide * ((n - 2) / 6), world == 1 ? 6.7 : 8.75}), a.company);
		}
		if (region) { AddLocalEnd(s, part, f.Moved({0, half, 0}), a.seed, a.company); AddLocalEnd(s, part, f.Moved({-TERMINAL_DEEP, -half, 0}).Turned(Pi), a.seed, a.company); }
		if (!region || look == 1) { Add(s, end, f.Moved({0, half, 0}), a.company); Add(s, end, f.Moved({-TERMINAL_DEEP, -half, 0}).Turned(Pi), a.company); }
		Add(s, piece::TERMINAL_SIGN, f.Moved({-TERMINAL_DEEP / 2, look == 0 ? (world == 1 && n % 2 ? wide / 2 : 0) : -half + wide * .5, look == 0 ? (world == 1 ? 5.35 : 8.35) : region ? (part.high = false, LocalBayTop(part)) : look == 1 ? 9.35 : look == 2 ? 17.3 : look == 3 ? 5.6 : 13.6}), a.company, {1, 1, 1}, look == 0 ? .7 : look == 3 ? .8 : look == 1 ? 1 : 1.5);
		mark(f, {-TERMINAL_DEEP / 2, 0, WallOf(a.field) + 5}, 12);
	}
	for (const Spot &t : a.towers) {
		const Frame f = At(t.at, t.turn);
		/* 10, 18, 30, 45 or 60 m high. */
		const int size = t.size > 0 ? t.size : static_cast<int>(a.field);
		if (t.size <= 0 && a.field == Field::Commuter) { Add(s, piece::TOWER_ON_ROOF, f, a.company); mark(f, {0, 0, 9.5}, 10); mark(f, {0, 0, 13.4}, 25); }
		else if (size <= 0) { Add(s, piece::TOWER_SMALL, f, a.company); mark(f, {0, 0, 7}, 10); mark(f, {0, 0, 11}, 25); }
		else if (size == 1) { Add(s, piece::TOWER_MIDDLE, f, a.company); mark(f, {0, 0, 15.5}, 12); mark(f, {0, 0, 20}, 30); }
		else {
			const double high = size == 2 ? 30 : size == 3 ? 45 : 60, shaft = high - 15;
			const int parts = static_cast<int>(std::lround(shaft / 6));
			Add(s, piece::TOWER_FOOT, f, a.company);
			for (int i = 0; i < parts; i++) Add(s, piece::TOWER_SHAFT, f.Moved({0, 0, 5 + i * shaft / parts}), a.company, {1, 1, shaft / parts / 6});
			Add(s, piece::TOWER_CAB, f.Moved({0, 0, high - 10}), a.company); mark(f, {0, 0, high - 4}, 16); mark(f, {0, 0, high + 1.4}, 40);
		}
	}
	for (const Spot &t : a.hangars) {
		const Frame f = At(t.at, t.turn);
		const HangarSize z = SizeOfHangar(t.size);
		if (local) s.push_back(PlaceLocalHangar(t.size, a.clime, a.dry, f, a.seed + 5));
		else Add(s, piece::HANGAR_SMALL + std::clamp(t.size, 0, 2), f, a.company);
		for (double k : {-1.0, 0.0, 1.0}) mark(f, {1.2, k * z.wide * .32, z.door + 1}, 18);
		mark(f, {-z.deep / 2, 0, z.door * .8}, z.wide * .6);
		if (a.life) {
			/* Behind the doors along both walls, before the work bench. */
			for (double k : {1.0, -1.0}) Add(s, piece::HANGAR_WORK, f.Moved({k > 0 ? -9.5 : -z.deep * .7 + 13.5, k * (z.wide / 2 - .5), .11}).Turned(k > 0 ? Pi : 0), a.company);
			out.crew.push_back({f.Moved({-4.7 - .0, z.wide / 2 - 3.2, .11}).Turned(Pi / 2), Doing::Hammer});
			out.crew.push_back({f.Moved({2.2, -z.wide * .30, 0}).Turned(.4), r.Chance(.5) ? Doing::Sweep : Doing::Look});
		}
		Add(s, piece::BARREL, f.Moved({1.2, z.wide / 2 + 1.2, 0})); Add(s, piece::CRATES, f.Moved({-2.4, z.wide / 2 + 1.6, 0}).Turned(r.Around(.4)));
	}
	for (const Spot &t : a.pads) {
		const Frame f = At(t.at, t.turn);
		Add(s, piece::HELIPAD_GROUND, f);
		for (int i = 0; i < 12; i++) { const double q = Pi / 6 * i + Pi / 12; mark(f, {11.8 * std::cos(q), 11.8 * std::sin(q), .15}, 3); }
		Add(s, piece::HELI_HUT, f.Moved({-10.9, 10.9, 0}).Turned(-Pi / 4), a.company); mark(f, {-9.5, 10, 2.6}, 6);
		const Frame pole = f.Moved({13.6, 13.6, 0});
		Add(s, piece::WINDSOCK_POLE, pole); out.moving.push_back({Mover::Way::Swing, {piece::WINDSOCK, pole.Moved({0, 0, 5.7}), 1, PLAIN, {1, 1, 1}}, .11, .35, r.Unit(), 0});
		Add(s, piece::EXTINGUISHER, f.Moved({-13.6, -12.6, 0}).Turned(.8));
		/* Flowers and a bench in the corners, outside the reach of the blades. */
		Add(s, piece::BENCH, f.Moved({12.9, -12.9, 0}).Turned(Pi * .75), a.company);
		for (double k : {0.0, 1.0}) Add(s, piece::TUB, f.Moved({13.9 - k * 3.4, -10.5 - k * 3.4, 0}));
		for (const V3 &v : {V3{-14.0, 5.6, 0}, V3{-5.6, 14.0, 0}, V3{10.2, 14.1, 0}, V3{14.1, 10.2, 0}, V3{-14.1, -9.2, 0}, V3{-9.8, -14.1, 0}}) Add(s, piece::TUB, f.Moved(v));
	}
	for (const Spot &t : a.socks) { const Frame f = At(t.at, t.turn); Add(s, piece::WINDSOCK_POLE, f); out.moving.push_back({Mover::Way::Swing, {piece::WINDSOCK, f.Moved({0, 0, 5.7}), 1, PLAIN, {1, 1, 1}}, .11, .35, r.Unit(), 0}); }
	for (const Spot &t : a.radars) { const Frame f = At(t.at, t.turn); Add(s, piece::RADAR_MAST, f, a.company); out.moving.push_back({Mover::Way::Turn, {piece::RADAR_DISH, f.Moved({0, 0, 10.3}).Tipped(-Pi / 2), 1, a.company, {1, 1, 1}}, 1.0, 0, r.Unit() * 6, 0}); mark(f, {0, 0, 13}, 10); }
	for (const Spot &t : a.fuel) { const Frame f = At(t.at, t.turn); for (double y : {-7.0, 1.6}) Add(s, piece::RIG_TANK, f.Moved({0, y, 0}).Turned(y), a.company, {1, 1, 1}, .85); Add(s, piece::RIG_PIPES, f.Moved({5.2, -2.6, 0}).Turned(Pi / 2)); Add(s, piece::EXTINGUISHER, f.Moved({4.6, 6.4, 0})); }
	if (a.life) for (const Spot &t : a.stands) {
		/* Somebody goes up and down between the vehicles at the wall, and one waits for the aircraft. */
		const StandSize z = SizeOfStand(t.size); const Frame f = At(t.at, t.turn);
		if (grass) { out.crew.push_back({f.Moved({7.5, 4.2, 0}).Turned(Pi), r.Chance(.5) ? Doing::Wave : Doing::Look}); continue; }
		const double side = z.wide / 2, x = STAND_STOP - 2.9;
		out.ways.push_back({{f.At({x, -side + 13, 0}), f.At({x, -side + 13 + (side * 2 - 23) / 2, 0}), f.At({x, side - 10, 0})}, false});
		out.crew.push_back({f.Moved({STAND_STOP - 8.4, -3.4 - r.In(0, 2), 0}).Turned(Pi - .3), r.Chance(.5) ? Doing::Point : Doing::Look});
	}
	/* Lamps on masts along the terminals, between the stands. */
	for (size_t i = 0; i < a.stands.size() && !grass; i++) { const StandSize z = SizeOfStand(a.stands[i].size); const Frame f = At(a.stands[i].at, a.stands[i].turn).Moved({STAND_STOP - 1.2, z.wide / 2, 0}); Add(s, piece::RAMP_MAST, f.Turned(Pi), PLAIN, {1, 1, 1}, a.stands[i].size == 0 ? .7 : 1); mark(f, {-1, 0, 14.0 * (a.stands[i].size == 0 ? .7 : 1)}, 45); }
	if (a.wait) {
		/* Along the wall on the side of the aircraft, at each stand, before the way of who works there. At a field of grass in its garden, and at a pad for helicopters in the corners beyond the blades. */
		std::vector<std::vector<Placement>> all;
		const auto free = [&](V3 p, double q) {
			for (const Placement &t : s) if (const double wide = RoomOf(t.piece); wide > 0) { const V3 v = t.frame.o - p; if (std::hypot(v.x, v.y) < wide + q) return false; }
			return std::ranges::none_of(out.crew, [&](const Crew &c) { const V3 v = c.at.o - p; return std::hypot(v.x, v.y) < .8 + q; });
		};
		for (const AirportArt::Hall &t : a.terminals) {
			const Frame f = At(t.at, t.turn);
			std::vector<V3> middles;
			for (const Spot &p : a.stands) middles.push_back({1.4, Dot(p.at - f.o, f.y), 0});
			if (grass || middles.empty()) middles = {{2.5, 0, 0}};
			/* Columns and doors stand before the larger halls, in the middle of their bays and halfway to their ends. */
			const int look = static_cast<int>(a.field) - 1, n = std::max(1, static_cast<int>(std::lround(t.length / TERMINAL_BAY))); const double wide = t.length / n;
			const auto door = [&, look, n, wide, half = t.length / 2, region = local && (look == 1 || look == 2)](double y, double q) { if (look < 1) return false; const int i = std::clamp(static_cast<int>((y + half) / wide), 0, n - 1); const double off = std::abs(y + half - (i + .5) * wide); return off < (region ? 1.7 : .6) + q || std::abs(off - wide / 4) < .5 + q || (region && off > wide / 2 - .6 - q) || (region && (n < 3 ? i == 0 : i % 3 == 1)); };
			const double half = t.length / 2, out_ = grass ? 6.5 : 2.4;
			all.push_back(CrowdOn(f, middles, grass ? 16 : 60, [&](double x, double y, double q) { return x > .4 + q && x < out_ - q + (q > .3 ? .3 : 0) && std::abs(y) < half - q && !door(y, q) && free(f.At({x, y, 0}), q); }, a.seed * 2 + 511));
			if (look < 1 || all.back().size() == CROWD_MOST) continue;
			/* Who finds no room there waits before the doors on the side of the road. */
			const Frame back = f.Moved({-TERMINAL_DEEP, 0, 0}).Turned(Pi);
			const V3 doors[] = {{5, 0, 0}};
			for (const Placement &p : CrowdOn(back, doors, 60, [&](double x, double y, double q) { const int i = std::clamp(static_cast<int>((half - y) / wide), 0, n - 1); return x > 2.4 + q && x < 7.5 - q && std::abs(y) < half - q && (n < 3 ? i != 0 : i % 3 != 1) && free(back.At({x, y, 0}), q); }, a.seed * 2 + 512)) if (all.back().size() < CROWD_MOST) all.back().push_back(p);
		}
		for (size_t i = 0; i < a.pads.size() && a.terminals.empty(); i++) {
			const Frame f = At(a.pads[i].at, a.pads[i].turn); const V3 middles[] = {{11.5, 11.0, 0}, {12.5, -11.0, 0}, {-12.0, -11.0, 0}};
			all.push_back(CrowdOn(f, middles, 14, [&](double x, double y, double q) { return std::max(std::abs(x), std::abs(y)) < 14.7 - q && std::hypot(x, y) > 12.3 + q && free(f.At({x, y, 0}), q); }, a.seed * 2 + 513 + i));
		}
		out.people = InTurn(all);
	}
	return out;
}

void PoseHangar(const Spot &t, double open, V3 company, std::vector<Placement> &out)
{
	/* Six leaves that slide behind each other, three to each side. */
	const HangarSize z = SizeOfHangar(t.size);
	const Frame f = At(t.at, t.turn);
	open = std::clamp(open, 0.0, 1.0);
	const double wide = (z.wide - 3) / 6;
	for (int k : {1, -1}) for (int i = 0; i < 3; i++) {
		const double shut = (i + .5) * wide, y = shut + (2.5 * wide - shut) * open;
		Add(out, piece::HANGAR_DOOR, f.Moved({-.35 - i * .32, k * y, 0}), company, {1, wide / 6, z.door / 10});
	}
}

void PosePush(Plane plane, const Frame &f, std::vector<Placement> &out)
{
	const PlanePlan &p = PlanOf(plane);
	const double x = p.legs.empty() ? 0 : p.legs[0].x;
	Add(out, piece::PUSH_TRUCK, f.Moved({x + 4.4, 0, 0}).Turned(Pi), Rgb(0xF0B32C));
}

void PoseStand(const StandArt &a, std::vector<Placement> &out)
{
	const Frame f = At(a.stand.at, a.stand.turn);
	const StandSize z = SizeOfStand(a.stand.size);
	Random r(a.seed * 2 + 509);
	const V3 paint[] = {Rgb(0xF0B32C), Rgb(0xEFE6D2), Rgb(0xD9583A)};
	const bool there = a.plane != nullptr;
	const double k = there ? std::clamp(a.served, 0.0, 1.0) : 0, soft = k * k * (3 - 2 * k);
	const PlanePlan &p = PlanOf(there ? a.plane->plane : Plane::Wren);
	/* The middle of the aircraft is half its length behind the place where its nose stops. */
	const Frame body = there ? Stance(*a.plane, f.Moved({-p.size.length / 2, 0, 0})) : f;
	const V3 door = there ? body.At(p.door) : f.At({-10, 3, 3});
	const V3 local{Dot(door - f.o, f.x), Dot(door - f.o, f.y), door.z - f.o.z};
	/* Vehicles wait in the boxes at the wall. The way to each place is a curve. */
	const double wait = STAND_STOP - 5.6, side = z.wide / 2;
	auto drive = [&](const Frame &from, const Frame &to, double t) { return Drive(from, to, t); };

	if (a.bridge) {
		const double high = 4.7, room_y = std::min(side - 3.5, 15.0);
		const Frame wall = f.Moved({STAND_STOP, room_y, 0}), room = wall.Moved({-4.2, 0, 0});
		const V3 from = room.At({0, 0, high});
		const V3 rest = f.At({STAND_STOP - 14.5, room_y + .5, high - .2}), goal = f.At({local.x, local.y + 1.75, local.z});
		const V3 head = rest * (1 - soft) + goal * soft;
		V3 way = head - from;
		const double l = std::max(4.0, Len(way) - 3.0);
		Frame t; t.o = from; t.x = Norm(way); t.y = Norm(Cross(V3{0, 0, 1}, t.x)); t.z = Cross(t.x, t.y);
		Add(out, piece::BRIDGE_ROOM, room, a.company, {1, 1, 1}); Add(out, piece::BRIDGE_TUNNEL, wall.Moved({-1.35, 0, high}), a.company, {.27, 1, 1});
		Add(out, piece::BRIDGE_TUNNEL, t.Moved({1.6 + l * .28, 0, 0}), a.company, {l * .56 / 10, 1, 1}); Add(out, piece::BRIDGE_TUNNEL_IN, t.Moved({1.6 + l * .74, 0, 0}), a.company, {l * .54 / 10, 1, 1});
		Frame cab = f; cab.o = head; Add(out, piece::BRIDGE_CAB, cab.Turned(-Pi / 2), a.company);
		Frame leg = f; leg.o = t.At({1.6 + l * .86, 0, -.25}); leg.x = Norm(V3{t.x.x, t.x.y, 0}); leg.y = Cross(V3{0, 0, 1}, leg.x); const double drop = leg.o.z - f.o.z; leg.o.z = f.o.z; Add(out, piece::BRIDGE_LEG, leg, a.company, {1, 1, drop / 4});
	} else for (int i = 0; i < 6; i++) out.push_back({-1, f, 1, PLAIN, {1, 1, 1}});
	/* Stairs on a truck: it comes from the side, and its top is at the sill of the door. */
	{
		const double high = std::clamp(local.z, .9, 5.6), run = high * 1.35;
		const bool low = there && local.z < 2.0; // The smallest ones have a step of their own.
		const Frame goal = f.Moved({local.x, local.y + .15, 0}).Turned(-Pi / 2), from = f.Moved({wait, side - 5, 0}).Turned(Pi);
		const bool on = !a.bridge && !low;
		const Frame g = drive(from, goal, soft);
		Add(out, on ? piece::STAIR_TRUCK : -1, g, paint[1]);
		Add(out, on ? piece::STAIR_RISE : -1, g, a.company, {run / 4.05, 1, high / 3});
		Add(out, there && low && k > .5 && p.size.high < 7 ? piece::DOOR_STEP : -1, f.Moved({local.x, local.y + .25, 0}).Turned(Pi / 2), PLAIN, {1, 1, std::max(.4, local.z) / 1.5});
	}
	/* Fuel on the right, and a train of carts with luggage at the back door. */
	{
		const double gone = p.size.length / 2;
		/* Behind the wing where that is too low to stand below it. Small old ones get their fuel from barrels. */
		const bool small = there && p.size.high < 7;
		const Frame from = f.Moved({wait, -side + 5, 0}).Turned(Pi), goal = f.Moved({-gone + (p.tip.z < 6 ? p.tip.x - 5.6 : 1.5), -std::max(4.2, p.size.span * .30), 0}).Turned(Pi);
		Add(out, small ? -1 : piece::FUEL_TRUCK, drive(from, goal, soft), paint[2]);
		for (int i = 0; i < 2; i++) Add(out, small ? piece::BARREL : -1, f.Moved({-gone + 3.2 - i * .8, -2.6 - i * .5, 0}));
		const Frame rest = f.Moved({wait + 2.6, -side + 11, 0}).Turned(-Pi / 2), stop = f.Moved({-gone - p.size.length * .20 - 5, -std::max(2.8, p.door.z + 1.2), 0}).Turned(Pi);
		/* The carts follow on the same curve. */
		const double far = std::max(1.0, Len(stop.o - rest.o));
		for (int i = 0; i < 4; i++) {
			const double back = i == 0 ? 0 : 1.2 + i * 2.75;
			Frame g = drive(rest, stop, std::clamp(soft - back / far * (soft > 0 ? 1 : 0), 0.0, 1.0));
			if (soft - back / far <= 0) g = rest.Moved({-back + std::max(0.0, soft) * far, 0, 0});
			Add(out, i == 0 ? piece::LUGGAGE_TUG : piece::LUGGAGE_CART, g, i == 0 ? paint[0] : a.company);
		}
	}
	/* Cones around the wings, and a man who shows the way. */
	for (int i = 0; i < 4; i++) { const double y = (i < 2 ? 1 : -1) * p.size.span * .5, x = p.tip.x + (i % 2 ? 1.4 : -1.6); const bool on = there && k > .15; Add(out, on ? piece::AIR_CONE : -1, body.Moved({x, y, 0})); if (on) out.back().frame.o.z = f.o.z; }
	Add(out, there && k < .1 ? piece::MARSHAL : -1, f.Moved({7.0, 0, 0}).Turned(Pi));
}

/* ---- Samples. ---- */

namespace {

/** Corner of a line, made round. */
std::vector<V3> Round(const std::vector<V3> &v, double radius)
{
	std::vector<V3> out{v.front()};
	for (size_t i = 1; i + 1 < v.size(); i++) { const V3 a = Norm(v[i - 1] - v[i]), b = Norm(v[i + 1] - v[i]); const double q = std::min({radius, Len(v[i - 1] - v[i]) * .49, Len(v[i + 1] - v[i]) * .49}); for (int k = 0; k <= 10; k++) { const double t = k / 10.0; out.push_back(v[i] + a * (q * (1 - t) * (1 - t)) + b * (q * t * t)); } }
	out.push_back(v.back());
	return out;
}

} // namespace

std::vector<Placement> SampleAirport(int look, Shape &body)
{
	std::vector<Placement> out;
	AirportArt a;
	const V3 colors[] = {Rgb(0xC23B2C), Rgb(0x2F6B5E), Rgb(0x2E5E93), Rgb(0xC8662E), Rgb(0x2C8C8C), Rgb(0x2E5E93)};
	a.company = colors[look % 6]; a.seed = look + 3; a.life = true;
	const Plane parked[6][6] = {{Plane::Dandelion, Plane::Dandelion, Plane::Lapwing, Plane::Dandelion, Plane::Dandelion, Plane::Dandelion}, {Plane::Curlew, Plane::Goldfinch, Plane::Lapwing, Plane::Curlew, Plane::Goldfinch, Plane::Curlew}, {Plane::Swan, Plane::Wren, Plane::Stork, Plane::Arrowtail, Plane::Curlew, Plane::Goldfinch}, {Plane::Oriole, Plane::Wren, Plane::Mastodon, Plane::Oriole, Plane::Arrowtail, Plane::Swan},
		{Plane::Plover, Plane::Siskin, Plane::Jackdaw, Plane::Goldcrest, Plane::Dove, Plane::Plover}, {Plane::Condor, Plane::Tern, Plane::SnowyOwl, Plane::Nightingale, Plane::Bustard, Plane::Falcon}};
	std::vector<std::pair<Spot, Plane>> planes;
	auto row = [&](int many, int size, double y0) { const StandSize z = SizeOfStand(size); for (int i = 0; i < many; i++) { a.stands.push_back({{0, y0 + (i + .5) * z.wide, 0}, 0, size}); } return y0 + many * z.wide; };
	/* The terminal is at x = 12 and looks to -x, where the aircraft are. */
	const int kind = look == 6 ? 1 : look == 7 ? 3 : look >= 4 ? (look == 4 ? 1 : 2) : look;
	a.field = look >= 6 ? static_cast<Field>(look - 2) : static_cast<Field>(kind);
	if (look == 4) a.pads = {{{0, 0, 0}, 0, 0}};
	else if (kind == 0) {
		a.stands = {{{0, -20, 0}, 0, 0}, {{0, 20, 0}, 0, 0}};
		a.terminals = {{{12, 0, 0}, Pi, 12}}; a.hangars = {{{8, 66, 0}, Pi, 0}}; a.socks = {{{-2, 44, 0}, 0, 0}};
		a.taxiways = {{Round({{-90, -120, 0}, {-40, -120, 0}, {-40, 66, 0}, {-40, 90, 0}}, 18), 10}, {{{-40, 66, 0}, {4, 66, 0}}, 10}};
		a.runways = {{{{-90, -225, 0}, {-90, 225, 0}}, 30}};
	} else {
		const int size = look == 6 ? 0 : std::min(kind, 2), many = look >= 6 ? 5 : 3;
		const StandSize z = SizeOfStand(size); const HangarSize h = SizeOfHangar(size);
		const double end = row(many, size, -many * z.wide / 2), start = -many * z.wide / 2, taxi = kind == 1 ? 14 : kind == 2 ? 18 : 23, wide = kind == 1 ? 36 : kind == 2 ? 45 : 50, lane = STAND_STOP - z.deep - taxi / 2 - 6, run = lane - (kind == 1 ? 70 : 120), half = kind == 1 ? 260 : 420;
		a.terminals = {{{STAND_STOP, 0, 0}, Pi, end - start}};
		a.towers = {{{STAND_STOP + 10, start - 14, 0}, Pi, 0}};
		if (look == 6) a.towers = {{{STAND_STOP + 10, 0, 0}, Pi, 0}};
		const double hy = end + 16 + h.wide / 2;
		a.hangars = {{{STAND_STOP - 8, hy, 0}, Pi, size}};
		a.ramps = {{{(STAND_STOP - 8 + lane) / 2, hy, 0}, 0, h.wide * .8, STAND_STOP - 8 - lane + taxi * .3}, {{lane + taxi / 2 + 3, (start + end) / 2, 0}, 0, end - start, 6.5}};
		a.taxiways = {{Round({{run, -half + 40, 0}, {lane, -half + 40, 0}, {lane, half - 40, 0}, {run, half - 40, 0}}, 40), taxi}, {Round({{run, 60, 0}, {lane - 30, 0, 0}, {lane, -46, 0}}, 30), taxi}};
		a.runways = {{{{run, -half, 0}, {run, half, 0}}, wide}};
		a.radars = {{{STAND_STOP + 14, start - 40, 0}, 0, 0}}; a.socks = {{{(run + lane) / 2, 20, 0}, 0, 0}}; a.fuel = {{{STAND_STOP + 12, start - 66, 0}, Pi, 0}};
		if (kind >= 2) a.pads = {{{STAND_STOP - 30, start - 40, 0}, 0, 0}};
	}
	{ const Shape ground = PaveAirport(a); body.triangles.insert(body.triangles.end(), ground.triangles.begin(), ground.triangles.end()); }
	const WorksLook built = BuildAirport(a);
	out = built.still;
	{ LifeView v; v.seconds = 40; v.far = 900; PoseCrew(built.crew, true, 5, v, out); int n = 0; for (const WorksWay &w : built.ways) PoseWalkers(WalkOn(w, n++), v, out); }
	for (const Mover &m : built.moving) { Placement p = m.part; p.frame = MovedAt(m, 3); out.push_back(p); }
	for (size_t i = 0; i < a.hangars.size(); i++) PoseHangar(a.hangars[i], .8, a.company, out);
	std::vector<PlaneArt> kept(a.stands.size());
	const V3 livery[] = {Rgb(0xC23B2C), Rgb(0x2E5E93), Rgb(0xE0A02E), Rgb(0x2F6B5E)};
	for (size_t i = 0; i < a.stands.size(); i++) {
		PlaneArt &p = kept[i]; p.plane = parked[look >= 6 ? look - 2 : kind][i % 6]; p.company = livery[(i + look) % 4]; p.turns = i;
		PosePlane(p, At(a.stands[i].at, a.stands[i].turn).Moved({-SizeOf(p.plane).length / 2, 0, 0}), out);
		StandArt t; t.stand = a.stands[i]; t.bridge = kind >= 2; t.company = a.company; t.plane = &p; t.served = i % 3 == 2 && look != 5 ? .45 : 1; t.seed = i;
		PoseStand(t, out);
	}
	if (look == 4) { PlaneArt h; h.plane = Plane::Bumblebee; h.company = Rgb(0xE0A02E); PosePlane(h, At({0, 0, 0}, .5), out); }
	else if (kind == 0) { PlaneArt p; p.plane = Plane::Lapwing; p.company = livery[3]; p.ground = 0; p.turns = .8; PosePlane(p, At({-90, 40, 9}, Pi / 2).Tipped(-.10), out); }
	else { PlaneArt p; p.plane = kind == 1 ? Plane::Goldfinch : kind == 2 ? Plane::Swan : Plane::Wren; p.company = livery[2]; PosePlane(p, At(a.runways[0].line[0] + V3{0, 150, 0}, Pi / 2), out); if (!a.pads.empty()) { PlaneArt h; h.plane = Plane::Hoverfly; h.company = livery[0]; PosePlane(h, At(a.pads[0].at, 1), out); } }
	/* Land, and woods behind it. */
	const Paint land = Made(Surface::Plain, 0x86A552, .95);
	Random r(6);
	body.Quad({-700, -700, 0}, {700, -700, 0}, {700, 700, 0}, {-700, 700, 0}, land);
	constexpr int WHAT[] = {piece::OAK, piece::BIRCH, piece::HAZEL, piece::WILLOW, piece::SPRUCE, piece::OAK};
	for (int i = 0; i < 160; i++) { const double x = look == 4 ? 22 + r.In(0, 70) : 58 + r.In(0, 130), y = r.Around(look == 4 ? 90 : 320), size = r.In(.8, 1.2); const int pick = r.Below(6); Add(out, WHAT[pick], At({x, y, 0}, i), PLAIN, {1, 1, 1}, size); }
	std::erase_if(out, [](const Placement &p) { return p.piece < 0; });
	return out;
}

} // namespace rv::art
