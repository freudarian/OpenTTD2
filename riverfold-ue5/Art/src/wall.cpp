// Riverfold: the stones of walls and steps, and what stands on them. Runs in the game.
#include "rvart/wall.h"
#include "rvart/line.h"
#include <algorithm>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};
constexpr double LIP = .10, COURSE = .42, BLOCK = .98, TREAD = .34, RISE = .17, LIFT = .06;

/** A smooth line through some points of a wall, with all that changes along it. */
struct Strip {
	std::vector<WallPoint> p;
	std::vector<double> at; ///< Metres along the line.
	bool hill = false;      ///< It holds back a hill, and looks to the line.
	double Long() const { return this->at.back(); }
	WallPoint On(double s) const
	{
		s = std::clamp(s, 0.0, this->Long());
		size_t i = std::upper_bound(this->at.begin(), this->at.end(), s) - this->at.begin();
		i = std::clamp<size_t>(i, 1, this->p.size() - 1);
		const WallPoint &a = this->p[i - 1], &b = this->p[i];
		const double t = (s - this->at[i - 1]) / std::max(1e-9, this->at[i] - this->at[i - 1]);
		auto mix = [t](double u, double v) { return u + (v - u) * t; };
		WallPoint q{mix(a.x, b.x), mix(a.y, b.y), mix(a.ox, b.ox), mix(a.oy, b.oy), mix(a.top, b.top), mix(a.foot, b.foot), mix(a.run, b.run), true};
		const double l = std::hypot(q.ox, q.oy);
		if (l > 1e-6) { q.ox /= l; q.oy /= l; }
		return q;
	}
	/** Place at a distance before the front line. For a hill that is to the other side: away from the hill. */
	V3 At(double s, double out, double z) const { const WallPoint q = this->On(s); const double k = this->hill ? -out : out; return {q.x + q.ox * k, q.y + q.oy * k, z}; }
	V3 Out(double s) const { const WallPoint q = this->On(s); const double k = this->hill ? -1 : 1; return {q.ox * k, q.oy * k, 0}; }
	double High(double s) const { const WallPoint q = this->On(s); return this->hill ? q.foot : q.top; }
	double Low(double s) const { const WallPoint q = this->On(s); return this->hill ? q.top : q.foot; }
};

/** Parts where there is something to see, each with a point more at its ends. */
std::vector<Strip> StripsOf(const WallArt &a)
{
	std::vector<Strip> out;
	const size_t n = a.points.size();
	for (size_t i = 0; i < n;) {
		if (!a.points[i].seen) { i++; continue; }
		const bool hill = a.points[i].foot > a.points[i].top;
		size_t j = i;
		while (j + 1 < n && a.points[j + 1].seen && (a.points[j + 1].foot > a.points[j + 1].top) == hill) j++;
		Strip s;
		s.hill = hill;
		for (size_t k = i > 0 ? i - 1 : 0; k <= std::min(n - 1, j + 1); k++) {
			WallPoint q = a.points[k];
			if ((q.foot > q.top) != hill) q.foot = q.top; // Here it turns from water to a hill: down to nothing.
			if (!s.p.empty() && std::hypot(q.x - s.p.back().x, q.y - s.p.back().y) < .05) continue;
			s.at.push_back(s.p.empty() ? 0 : s.at.back() + std::hypot(q.x - s.p.back().x, q.y - s.p.back().y));
			s.p.push_back(q);
		}
		if (s.p.size() > 1) out.push_back(std::move(s));
		i = j + 1;
	}
	return out;
}

/** Repeatable, and the same for a stone wherever the wall begins. */
Random Dice(double x, double y, double z) { auto n = [](double v) { return static_cast<uint64_t>(static_cast<int64_t>(std::llround(v * 4))); }; Random r(n(x) * 0x9E3779B97F4A7C15ull ^ n(y) * 0xC2B2AE3D27D4EB4Full ^ n(z) * 0x165667B19E3779F9ull); r.Bits(); return r; }
Paint Vary(Paint p, Random &r, double size) { const double all = 1 + r.Around(size), warm = r.Around(size * .4); p.rgb = {p.rgb.x * all * (1 + warm), p.rgb.y * all, p.rgb.z * all * (1 - warm)}; return p; }

/** Four corners in any order around, that must look along `n`. */
void Face(Shape &s, V3 a, V3 b, V3 c, V3 d, V3 n, const Paint &p) { if (Dot(Cross(b - a, c - a) + Cross(c - a, d - a), n) >= 0) s.Quad(a, b, c, d, p); else s.Quad(d, c, b, a, p); }

/** Stone with bevelled edges on a surface: `n` is the way it looks. The corners go around it. */
void Slab(Shape &s, const V3 (&q)[4], V3 n, double out, double edge, const Paint &p)
{
	const V3 m = (q[0] + q[1] + q[2] + q[3]) * .25;
	V3 in[4];
	for (int i = 0; i < 4; i++) { const V3 u = q[(i + 1) % 4] - q[i], v = q[(i + 3) % 4] - q[i]; in[i] = q[i] + Norm(u) * std::min(edge, Len(u) * .3) + Norm(v) * std::min(edge, Len(v) * .3) + n * out; }
	Face(s, in[0], in[1], in[2], in[3], n, p);
	for (int i = 0; i < 4; i++) { const int j = (i + 1) % 4; if (Len(q[j] - q[i]) > .01) Face(s, q[i], q[j], in[j], in[i], Norm((q[i] + q[j]) * .5 - m) + n * .6, p); }
}

double WaterAt(const WallArt &a, V3 p) { const double w = a.water ? a.water(p.x, p.y) : -1e9; return w < -1000 ? -1e9 : w; }

/** Paving on top of a wall: a lip along its front and rows of flat stones behind it. */
void Top(Shape &s, const Strip &w, const Paint &stone, double from, double to, bool lip)
{
	const double lift = LIFT;
	const int n = std::max(1, static_cast<int>(std::lround(w.Long() / 1.1)));
	const double one = w.Long() / n;
	auto z = [&](double at) { return w.High(at) + lift; };
	const double edge = to - (lip ? .50 : 0);
	for (int i = 0; i < n; i++) {
		const double s0 = i * one, s1 = s0 + one, g = .008;
		Face(s, w.At(s0, -from, z(s0) - LIFT + .015), w.At(s1, -from, z(s1) - LIFT + .015), w.At(s1, to, z(s1) - LIFT + .015), w.At(s0, to, z(s0) - LIFT + .015), {0, 0, 1}, stone.Times(.55));
		constexpr int ROWS = 3;
		for (int k = 0; k < ROWS; k++) {
			const double a = -from + (edge + from) * k / ROWS + g, b = -from + (edge + from) * (k + 1) / ROWS - g, shift = k % 2 ? one / 2 : 0;
			const double u = std::max(0.0, s0 - shift) + g, v = std::min(w.Long(), i + 1 == n ? w.Long() : s1 - shift) - g;
			const V3 q[4] = {w.At(u, a, z(u) - .012), w.At(v, a, z(v) - .012), w.At(v, b, z(v) - .012), w.At(u, b, z(u) - .012)};
			Random r = Dice(q[0].x, q[0].y, k);
			Slab(s, q, {0, 0, 1}, .012 + r.Unit() * .006, .012, Vary(stone, r, .07));
		}
		if (!lip) continue;
		/* The lip: thicker stones that come out a bit. */
		const double u = s0 + g, v = s1 - g, over = to + .09, up = LIP - lift;
		const V3 a0 = w.At(u, edge, z(u) - .02), a1 = w.At(v, edge, z(v) - .02), b0 = w.At(u, edge, z(u) + up), b1 = w.At(v, edge, z(v) + up), c0 = w.At(u, over - .03, z(u) + up), c1 = w.At(v, over - .03, z(v) + up), d0 = w.At(u, over, z(u) + up - .03), d1 = w.At(v, over, z(v) + up - .03), e0 = w.At(u, over, z(u) - .17), e1 = w.At(v, over, z(v) - .17), f0 = w.At(u, to - .15, z(u) - .17), f1 = w.At(v, to - .15, z(v) - .17);
		const V3 out = w.Out((u + v) / 2), way = Norm(w.At(v, 0, 0) - w.At(u, 0, 0));
		Random r = Dice(a0.x, a0.y, 9);
		const Paint p = Vary(stone.Times(1.05), r, .05);
		Face(s, a0, a1, b1, b0, -out, p); Face(s, b0, b1, c1, c0, {0, 0, 1}, p); Face(s, c0, c1, d1, d0, out + V3{0, 0, 1}, p); Face(s, d0, d1, e1, e0, out, p); Face(s, e0, e1, f1, f0, {0, 0, -1}, p.Times(.8));
		Face(s, b0, c0, e0, f0, -way, p.Times(.8)); Face(s, b1, c1, e1, f1, way, p.Times(.8));
	}
}

/** A wall of blocks in level courses. */
void Blocks(Shape &s, const WallArt &a, const Strip &w)
{
	const Paint stone = Made(Surface::Stone, 0xCFC0A4, .92), mortar = Made(Surface::Stone, 0x8B7F6C, .95), wet = Made(Surface::Stone, 0x6E7A5C, .75);
	const double whole = w.Long(), front = WALL_FRONT - .06;
	auto top = [&](double at) { return w.High(at) - .10; };
	auto low = [&](double at) { return std::min(w.Low(at), w.High(at)) - .45; };
	/* It leans back a little from its foot. */
	auto on = [&](double at, double z, double out) { return w.At(at, front + out + .05 * std::clamp(top(at) - z, 0.0, 8.0) * .8, z); };
	const int parts = std::max(1, static_cast<int>(std::ceil(whole / 1.5)));
	for (int i = 0; i < parts; i++) {
		const double u = whole * i / parts, v = whole * (i + 1) / parts;
		const int tall = std::max(1, static_cast<int>(std::ceil((std::max(top(u) - low(u), top(v) - low(v))) / 3)));
		for (int k = 0; k < tall; k++) { auto z = [&](double at, int j) { return low(at) + (top(at) - low(at)) * j / tall; }; Face(s, on(u, z(u, k), 0), on(v, z(v, k), 0), on(v, z(v, k + 1), 0), on(u, z(u, k + 1), 0), w.Out((u + v) / 2), mortar); }
	}
	double lowest = 1e9, highest = -1e9;
	for (double at = 0; at <= whole + .5; at += .5) { lowest = std::min(lowest, low(at)); highest = std::max(highest, top(at)); }
	const int count = std::max(1, static_cast<int>(std::lround(whole / BLOCK)));
	const double one = whole / count;
	for (int row = static_cast<int>(std::floor(lowest / COURSE)); row * COURSE < highest; row++) for (int i = 0; i <= count; i++) {
		const double shift = row % 2 != 0 ? one / 2 : 0, g = .011, u = std::max(0.0, i * one - shift) + g, v = std::min(whole, (i + 1) * one - shift) - g;
		if (v - u < .12) continue;
		const double z0 = row * COURSE + g, z1 = z0 + COURSE - 2 * g, tu = std::min(z1, top(u) - g), tv = std::min(z1, top(v) - g);
		if (std::max(tu, tv) - z0 < .06 || z1 < std::min(low(u), low(v))) continue;
		const double bu = std::max(z0, low(u)), bv = std::max(z0, low(v));
		const V3 q[4] = {on(u, std::min(bu, std::max(tu, z0)), 0), on(v, std::min(bv, std::max(tv, z0)), 0), on(v, std::max(tv, z0), 0), on(u, std::max(tu, z0), 0)};
		Random r = Dice(q[0].x, q[0].y, z0);
		/* Darker near the ground, and green near the water. */
		const double level = WaterAt(a, w.At((u + v) / 2, WALL_FRONT + 1.2, 0)), above = z0 - std::max(level, w.Low((u + v) / 2));
		Paint p = Vary(stone.Times(.80 + .20 * std::clamp(above / 1.6, 0.0, 1.0)), r, .13);
		if (r.Chance(.10)) p = Vary(Made(Surface::Stone, 0xB98F6E, .92), r, .10);
		if (level > -1e8) p.rgb = Mix(wet.rgb, p.rgb, std::clamp((z0 - level + .1) / .9 + r.Around(.2), 0.0, 1.0));
		else if (above < .9 && r.Chance(.35)) p.rgb = Mix(Rgb(0x7E8B5E), p.rgb, .5);
		Slab(s, q, w.Out((u + v) / 2), .035 + r.Unit() * .03, .028, p);
	}
	/* The two ends, also where the land beside them is low. */
	for (double e : {0.0, whole}) {
		const V3 way = Norm(w.At(e > 0 ? e : .5, 0, 0) - w.At(e > 0 ? e - .5 : 0, 0, 0)) * (e > 0 ? 1 : -1);
		if (top(e) - low(e) > .5) Face(s, on(e, low(e), .03), w.At(e, -WALL_BACK, low(e)), w.At(e, -WALL_BACK, w.High(e)), on(e, w.High(e), .03), way, stone.Times(.9));
	}
	/* Flat pillars, and small holes for the water of the hill between them. */
	for (double at = 6; at < whole - 3; at += 12) {
		const double h = top(at) - w.Low(at);
		if (h < 1.6) continue;
		const V3 out = w.Out(at), way = Norm(w.At(at + .5, 0, 0) - w.At(at - .5, 0, 0));
		const int n = std::max(1, static_cast<int>(std::lround((h + .4) / .55)));
		for (int k = 0; k < n; k++) {
			const double z0 = low(at) + (top(at) - low(at)) * k / n + .008, z1 = low(at) + (top(at) - low(at)) * (k + 1) / n - .008, half = k % 2 ? .42 : .50;
			const V3 b = on(at, z0, .16), t = on(at, z1, .16);
			Random r = Dice(b.x, b.y, z0);
			const Paint p = Vary(stone.Times(1.04), r, .06);
			const V3 q[4] = {b - way * half, b + way * half, t + way * half, t - way * half};
			Slab(s, q, out, .02, .03, p);
			for (double e : {-1.0, 1.0}) Face(s, q[e < 0 ? 0 : 1], q[e < 0 ? 0 : 1] - out * .3, q[e < 0 ? 3 : 2] - out * .3, q[e < 0 ? 3 : 2], way * e, p.Times(.9));
			Face(s, q[3], q[2], q[2] - out * .3, q[3] - out * .3, {0, 0, 1}, p); 
		}
	}
	for (double at = 3; at < whole - 1; at += 4) {
		const double z = w.Low(at) + .75;
		if (top(at) - z < .8) continue;
		const V3 c = on(at, z, .075), out = w.Out(at);
		s.Bar(c - out * .06, c + out * .05, .085, .085, 10, stone.Times(.85)); s.Bar(c + out * .04, c + out * .056, .055, .055, 10, Made(Surface::Plain, 0x2C2620, .95));
	}
}

/** Broad steps that follow the line. */
void Flight(Shape &s, const WallArt &a, const Strip &w)
{
	const Paint stone = Made(Surface::Stone, 0xDCCDB0, .9), wet = Made(Surface::Stone, 0x7E8967, .75);
	const int count = std::max(1, static_cast<int>(std::lround(w.Long() / 1.3)));
	const double one = w.Long() / count, k = w.hill ? 1 : -1;
	/* Here z counts from the line, also for a hill, where the steps go up. */
	auto at = [&](double u, double out, double z) { const WallPoint q = w.On(u); return V3{q.x + q.ox * out, q.y + q.oy * out, q.top + LIFT + z}; };
	for (int i = 0; i < count; i++) {
		const double u = i * one, v = u + one, m = (u + v) / 2;
		const WallPoint q = w.On(m);
		const V3 out{q.ox, q.oy, 0}, way = Norm(at(v, 0, 0) - at(u, 0, 0));
		const double level = WaterAt(a, at(m, q.run + 1, 0));
		const int n = std::clamp(static_cast<int>(std::ceil(std::max(std::abs(q.foot - q.top) - .1, 0.0) / RISE)) + (w.hill ? 0 : 1), 1, 90);
		for (int j = 0; j < n; j++) {
			const double g = .006, x0 = j * TREAD, x1 = x0 + TREAD, z = w.hill ? RISE * (j + 1) : -RISE * j, low = z - RISE;
			const double shift = j % 2 ? one * .5 : 0, c = std::max(0.0, u - shift) + g, d = (i + 1 == count ? w.Long() : v - shift) - g;
			Random r = Dice(at(c, x0, 0).x, at(c, x0, 0).y, j);
			Paint p = Vary(stone, r, .06);
			if (level > -1e8) p.rgb = Mix(wet.rgb, p.rgb, std::clamp((at(m, 0, z).z - level) / .5 + r.Around(.2), 0.0, 1.0));
			const double nose = w.hill ? -.03 : .03;
			/* The flat part, with a round nose, and the upright part below it. */
			const double in = w.hill ? x1 : x0, far = w.hill ? x0 + nose : x1 + nose;
			Face(s, at(c, in, z), at(d, in, z), at(d, far, z), at(c, far, z), {0, 0, 1}, p);
			const V3 ahead = out * (w.hill ? -1 : 1);
			Face(s, at(c, far, z), at(d, far, z), at(d, far, z - .05), at(c, far, z - .05), ahead, p.Times(1.05));
			Face(s, at(c, far, z - .05), at(d, far, z - .05), at(d, far - nose, z - .05), at(c, far - nose, z - .05), {0, 0, -1}, p.Times(.6));
			const double deep = !w.hill && j + 1 == n ? low - .7 : w.hill && j == 0 ? low - .4 : low - .02;
			Face(s, at(c, far - nose, z - .05), at(d, far - nose, z - .05), at(d, far - nose, deep), at(c, far - nose, deep), ahead, p.Times(.80));
			/* Joints. */
			Face(s, at(u, in, z - .012), at(v, in, z - .012), at(v, far - nose, z - .012), at(u, far - nose, z - .012), {0, 0, 1}, stone.Times(.45));
		}
		/* The sides, at the two ends. */
		for (double e : {-1.0, 1.0}) {
			if (e < 0 ? i > 0 : i + 1 < count) continue;
			const double t = e < 0 ? 0.0 : w.Long();
			for (int j = 0; j < n; j++) { const double z = w.hill ? RISE * (j + 1) : -RISE * j; Face(s, at(t, j * TREAD, z), at(t, (j + 1) * TREAD, z), at(t, (j + 1) * TREAD, z - .9), at(t, j * TREAD, z - .9), way * e, stone.Times(.9)); }
		}
	}
	/* Handrails that go down. */
	const Paint iron = Made(Surface::Metal, 0x39443F, .45), brass = Made(Surface::Metal, 0xC99A45, .35);
	for (double t = std::min(5.0, w.Long() / 2); t < w.Long() - 1; t += 11) {
		const WallPoint q = w.On(t);
		const double run = std::max(0.0, std::abs(q.foot - q.top) / RISE * TREAD - .3);
		if (run < 1.0) continue;
		auto rail = [&](double x, double up) { return at(t, x, k * (std::max(0.0, x) / TREAD * RISE) + up); };
		const V3 line[] = {rail(-.45, .70), rail(-.40, .92), rail(-.1, .95), rail(run, .92), rail(run + .28, .86), rail(run + .30, .66)};
		s.Tube(line, .028, .028, 8, brass);
		const int posts = std::max(2, static_cast<int>(std::ceil(run / 1.6)) + 1);
		for (int i = 0; i < posts; i++) { const double x = run * i / (posts - 1); s.Bar(rail(x, -.25), rail(x, .93), .022, .022, 8, iron); }
	}
}

int PlantOf(Random &r) { constexpr int ALL[] = {piece::FERN, piece::FLOWERS, piece::BUSH, piece::FERN, piece::FLOWERS}; return ALL[r.Below(5)]; }

} // namespace

Shape WallBody(const WallArt &a)
{
	Shape s;
	const Paint flags = Made(Surface::Stone, 0xD9CAAC, .92);
	for (const Strip &w : StripsOf(a)) {
		if (a.steps) { Flight(s, a, w); if (!w.hill) Top(s, w, flags, WALL_BACK, .0, false); }
		else { Blocks(s, a, w); Top(s, w, flags, WALL_BACK, WALL_FRONT, true); }
	}
	return s;
}

WorksLook BuildWall(const WallArt &a)
{
	WorksLook out;
	auto add = [&](int piece, const Frame &f, V3 tint = PLAIN, V3 stretch = {1, 1, 1}, double scale = 1) { out.still.push_back({piece, f, scale, tint, stretch}); };
	int strip = 0;
	for (const Strip &w : StripsOf(a)) {
		Random r(a.seed * 64 + strip++);
		const double whole = w.Long();
		/* Looks along the front, x outwards. */
		auto frame = [&](double at, double out_, double z) { Frame f; f.o = w.At(at, out_, z); f.x = w.Out(at); f.y = Cross({0, 0, 1}, f.x); return f; };
		auto lamp = [&](const Frame &f, double z) { add(piece::PARAPET_LAMP, f, PLAIN); out.marks.push_back({Mark::Kind::Lamp, f.At({0, 0, z}), 11}); };
		if (a.steps) {
			/* Lamps, tubs and benches along the top. */
			if (!w.hill) for (double at = 2.5; at < whole - 2; at += 5.5) {
				const double u = r.Unit(), z = w.High(at) + LIFT;
				const int slot = static_cast<int>(at / 5.5);
				if (slot % 4 == 0 && a.busy > .3) { add(piece::STREET_LAMP, frame(at, -.62, z)); out.marks.push_back({Mark::Kind::Lamp, w.At(at, -.62, z + 3.4), 12}); }
				else if (u < a.busy * .55) add(piece::BENCH, frame(at, -.62, z), a.accent);
				else if (u < a.busy) add(piece::TUB, frame(at, -.60, z));
			}
			continue;
		}
		const bool rail = a.rail && !w.hill;
		if (rail) {
			const int n = std::max(1, static_cast<int>(std::lround(whole / RAIL_LONG)));
			const double one = whole / n;
			bool before = false;
			double ladder = r.In(9, 22);
			for (int i = 0; i <= n; i++) {
				const double s0 = i * one, s1 = s0 + one, m = (s0 + s1) / 2;
				bool here = i < n && w.High(m) - w.Low(m) > .9;
				const V3 foot = w.At(m, WALL_FRONT + 1, 0);
				const double level = WaterAt(a, foot);
				if (here && level > w.Low(m) + .8 && m > ladder && m < whole - 6 && w.High(m) - level < 6) {
					/* A gap with a ladder into the water, and a ring for who falls in. */
					ladder = m + r.In(32, 48);
					here = false;
					const double top = w.High(m) - .02, down = level - .9;
					const int parts = std::max(1, static_cast<int>(std::ceil(top - down)));
					for (int k = 0; k < parts; k++) add(piece::LOCK_LADDER, Frame{frame(m, WALL_FRONT + .15 + .04 * std::min(8.0, parts - k * 1.0), down + (top - down) * k / parts)}, PLAIN, {1, 1, (top - down) / parts});
					Frame ring = frame(s1 + .5, .1, w.High(s1 + .5) + LIFT); add(piece::RING_POST, ring.Turned(Pi));
				}
				if (here) {
					const V3 p = w.At(s0, WALL_FRONT, w.High(s0) + LIP), q = w.At(s1, WALL_FRONT, w.High(s1) + LIP);
					Frame f = frame(m, WALL_FRONT, 0);
					f.o = (p + q) * .5; f.y = Norm(q - p); if (Dot(f.y, Cross({0, 0, 1}, f.x)) < 0) f.y = -f.y;
					f.x = Norm(Cross(f.y, {0, 0, 1})); f.z = Cross(f.x, f.y);
					add(piece::RAILING, f, a.accent, {1, Len(q - p) / RAIL_LONG, 1});
				}
				if (here || before) {
					const Frame f = frame(s0, WALL_FRONT, w.High(s0) + LIP);
					add(piece::RAILING_POST, f, a.accent);
					if (i % 11 == 3 && a.busy > .25) lamp(f.Moved({-.17, 0, 1.15}), 1.8);
				}
				before = here;
			}
			/* Benches that look out. */
			if (a.busy > .4) for (double at = 8; at < whole - 4; at += r.In(12, 22)) if (w.High(at) - w.Low(at) > .9) add(r.Chance(.7) ? piece::BENCH : piece::TUB, frame(at, -.55, w.High(at) + LIFT), a.accent);
		}
		/* What grows at its foot, and hangs down from a hill. */
		for (double at = r.In(1, 4); at < whole - 1; at += r.In(2.2, 6) * (1 + a.busy)) {
			const double low = w.Low(at), h = w.High(at) - low, size = r.In(.7, 1.1), turn = r.In(0, 6);
			const int plant = PlantOf(r);
			const V3 p = w.At(at, WALL_FRONT + .55 + .04 * std::min(h, 8.0), low);
			if (h < .5 || WaterAt(a, p) > low - .1) continue;
			Frame f; f.o = p;
			add(plant, f.Turned(turn), PLAIN, {1, 1, 1}, size);
			if (h > 2.4 && a.busy < .8 && r.Chance(.25)) add(piece::IVY, frame(at, WALL_FRONT + .02 + .04 * std::min(h, 8.0), low), PLAIN, {1, 1, std::min(1.3, h / 4)});
		}
	}
	return out;
}

std::vector<Placement> SampleWall(int which, Shape &body)
{
	/* A promenade that rises, with water at its beginning, and a hill beside its end. */
	WallArt a;
	a.steps = which == 1;
	a.seed = 7; a.busy = which == 2 ? .1 : .8;
	auto level = [](double s) { return 3.2 + .8 * std::sin(s * .03); };
	auto ground = [=](double s) { return which == 1 ? (s < 45 ? -1.2 : level(s) + 3.4 * std::clamp((s - 55) / 10, 0.0, 1.0)) : s < 40 ? -2.5 : s < 62 ? -2.5 + (s - 40) * .5 : s < 74 ? level(s) : level(s) + std::min(4.5, (s - 74) * .45); };
	auto centre = [](double s) { const double t = (s - 50) / 90; return V3{90 * std::cos(t) - 90, 90 * std::sin(t), 0}; };
	auto out = [](double s) { const double t = (s - 50) / 90; return V3{std::cos(t), std::sin(t), 0}; };
	const double water = 1.2;
	for (double s = 0; s <= 110; s += 2.5) {
		const V3 p = centre(s), o = out(s);
		WallPoint q{p.x, p.y, o.x, o.y, level(s), ground(s), 0, false};
		if (a.steps) { q.foot = q.foot < q.top ? std::max(q.foot, water - .1) : q.foot; q.run = 2 * std::abs(q.foot - q.top); }
		q.seen = std::abs(q.top - q.foot) > .4;
		a.points.push_back(q);
	}
	a.water = [=](double x, double y) { return std::hypot(x + 90, y) > 90.5 && y < 5 ? water : -1e9; };
	body = WallBody(a);
	const Paint grass = Made(Surface::Plain, 0x8DB457, .95), path = Made(Surface::Stone, 0xBFAE8E, .95), sea = Made(Surface::Glass, 0x3E7F92, .1);
	auto at = [&](double s, double d, double z) { const V3 p = centre(s), o = out(s); return V3{p.x + o.x * d, p.y + o.y * d, z}; };
	for (double s = 0; s < 110; s += 2.5) {
		const double u = s + 2.5;
		auto strip = [&](double a0, double a1, auto z0, auto z1, const Paint &p) { Face(body, at(s, a0, z0(s)), at(s, a1, z1(s)), at(u, a1, z1(u)), at(u, a0, z0(u)), {0, 0, 1}, p); };
		auto foot = [&](double q) { return ground(q); };
		auto run = [&](double q) { return a.steps ? std::min(12.0, 2 * std::abs(std::max(ground(q), level(q) > ground(q) ? water - .1 : -99.0) - level(q))) : .8; };
		const double brink = a.steps ? 0 : -1;
		strip(-9, brink, level, level, path); strip(-30, -9, level, level, grass);
		Face(body, at(s, brink, level(s)), at(s, run(s), a.steps && ground(s) < level(s) ? level(s) - run(s) / 2 : ground(s)), at(u, run(u), a.steps && ground(u) < level(u) ? level(u) - run(u) / 2 : ground(u)), at(u, brink, level(u)), {0, 0, 1}, grass);
		Face(body, at(s, run(s), a.steps && ground(s) < level(s) ? level(s) - run(s) / 2 : ground(s)), at(s, 14, foot(s)), at(u, 14, foot(u)), at(u, run(u), a.steps && ground(u) < level(u) ? level(u) - run(u) / 2 : ground(u)), {0, 0, 1}, grass);
		strip(14, 45, foot, foot, grass);
	}
	Face(body, {-60, -90, water}, {60, -90, water}, {60, 60, water}, {0, 60, water}, {0, 0, 1}, sea);
	const WorksLook look = BuildWall(a);
	return look.still;
}

} // namespace rv::art
