// Riverfold: what comes by itself around something that was built: worn paths, railings with steps, and corners.
#include "rvart/nook.h"
#include "rvart/fence.h"
#include "rvart/street.h"
#include <algorithm>
#include <array>
#include <queue>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};
constexpr uint32_t SWEETS[] = {0xF28FB0, 0x7FCBE0, 0xF6D35A, 0x9ADB8C, 0xF5A562, 0xB79BE0};

void Put(std::vector<Placement> &out, int piece, const Frame &f, double scale = 1, V3 tint = PLAIN, V3 stretch = PLAIN)
{
	Placement p; p.piece = piece; p.frame = f; p.scale = scale; p.tint = tint; p.stretch = stretch;
	out.push_back(p);
}

} // namespace

std::vector<std::vector<V3>> FindTrails(const TrailAsk &ask)
{
	constexpr double CELL = 3, WALK = 140; ///< Farther than WALK nobody goes on foot to this stop.
	constexpr int N = static_cast<int>(2 * TrailAsk::REACH / CELL);
	enum : uint8_t { Shut, Street, Open };
	std::vector<std::vector<V3>> out;
	if (!ask.ground || ask.goals.empty()) return out;
	const V3 low{ask.from.x - TrailAsk::REACH, ask.from.y - TrailAsk::REACH, 0};
	std::vector<uint8_t> is(N * N, Open);
	std::vector<float> high(N * N);
	const auto spot = [&](int i) { return V3{low.x + (i % N + .5) * CELL, low.y + (i / N + .5) * CELL, 0}; };
	const auto cell = [&](const V3 &q) { return std::clamp(static_cast<int>((q.y - low.y) / CELL), 0, N - 1) * N + std::clamp(static_cast<int>((q.x - low.x) / CELL), 0, N - 1); };
	const auto around = [&](const V3 &q, double r, auto what) {
		const int x0 = std::max(0, static_cast<int>((q.x - r - low.x) / CELL)), x1 = std::min(N - 1, static_cast<int>((q.x + r - low.x) / CELL)), y0 = std::max(0, static_cast<int>((q.y - r - low.y) / CELL)), y1 = std::min(N - 1, static_cast<int>((q.y + r - low.y) / CELL));
		for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) what(y * N + x, spot(y * N + x) - V3{q.x, q.y, 0});
	};
	for (const TrailAsk::Plot &p : ask.plots) around(p.at, std::hypot(p.half, std::max(p.back, p.front)), [&](int i, const V3 &d) {
		const double x = d.x * p.ahead.x + d.y * p.ahead.y, y = d.y * p.ahead.x - d.x * p.ahead.y;
		if (x > -p.back && x < p.front && std::abs(y) < p.half) is[i] = Shut;
	});
	for (const TrailAsk::Spot &p : ask.spots) around(p.at, p.radius + CELL / 2, [&](int i, const V3 &d) { if (Len(d) < p.radius + CELL / 2) is[i] = Shut; });
	for (const bool walk : {true, false}) for (const TrailAsk::Street &s : ask.streets) if (s.walk == walk) for (const V3 &q : s.line) around(q, s.half, [&](int i, const V3 &d) { if (Len(d) < s.half) is[i] = walk ? Street : Shut; });
	for (int i = 0; i < N * N; i++) { const V3 q = spot(i); high[i] = static_cast<float>(ask.ground(q.x, q.y)); if (is[i] == Open && ask.wet && ask.wet(q.x, q.y)) is[i] = Shut; }

	const int start = cell(ask.from);
	if (is[start] != Street) return out;
	std::vector<int> before(N * N, -1);
	const auto walk = [&](bool land) {
		std::vector<double> cost(N * N, 1e9);
		using Step = std::pair<double, int>;
		std::priority_queue<Step, std::vector<Step>, std::greater<Step>> next;
		next.push({0, start}); cost[start] = 0;
		while (!next.empty()) {
			const auto [c, i] = next.top(); next.pop();
			if (c > cost[i]) continue;
			for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
				const int x = i % N + dx, y = i / N + dy, k = y * N + x;
				if ((!dx && !dy) || x < 0 || y < 0 || x >= N || y >= N || is[k] == Shut || (!land && is[k] != Street) || (dx && dy && (is[i / N * N + x] == Shut || is[y * N + i % N] == Shut))) continue;
				const double length = CELL * std::hypot(dx, dy), steep = std::abs(high[k] - high[i]) / length;
				if (is[k] == Open && steep > .6) continue;
				if (const double now = c + length * (is[k] == Street ? 1 : 1.2 + 2 * steep); now < cost[k]) { cost[k] = now; if (land) before[k] = i; next.push({now, k}); }
			}
		}
		return cost;
	};
	const std::vector<double> cut = walk(true), street = walk(false);
	std::vector<uint8_t> used(N * N);
	for (const V3 &g : ask.goals) {
		int at = -1;
		double least = 9;
		around(g, least, [&](int i, const V3 &d) { if (is[i] == Street && Len(d) < least) { least = Len(d); at = i; } });
		if (at < 0 || cut[at] > WALK || street[at] < cut[at] * 1.35 + 8) continue;
		std::vector<V3> line;
		int open = 0;
		const auto end = [&] {
			if (open >= 4) {
				/* Round corners, and only what lies beyond the pavements. */
				for (int n = 0; n < 3; n++) { const std::vector<V3> old = line; for (size_t i = 1; i + 1 < line.size(); i++) if (const V3 q = old[i - 1] * .25 + old[i] * .5 + old[i + 1] * .25; is[cell(q)] != Shut) line[i] = q; }
				std::vector<V3> fine;
				for (size_t i = 0; i + 1 < line.size(); i++) for (int k = 0; k < 5; k++) {
					V3 q = Mix(line[i], line[i + 1], k / 5.0);
					const bool on = std::any_of(ask.streets.begin(), ask.streets.end(), [&](const TrailAsk::Street &s) { return s.walk && std::any_of(s.line.begin(), s.line.end(), [&](const V3 &p) { return std::hypot(p.x - q.x, p.y - q.y) < s.half - .15; }); });
					if (on) continue;
					q.z = ask.ground(q.x, q.y);
					fine.push_back(q);
				}
				if (fine.size() > 8) out.push_back(std::move(fine));
			}
			line.clear(); open = 0;
		};
		for (int i = at; i >= 0; i = before[i]) {
			const bool land = is[i] == Open;
			if (!land && open == 0) line.clear(); // The last place on the pavement belongs to it.
			line.push_back(spot(i));
			if (!land || used[i]) { if (open) end(); if (land) break; continue; } // From here it is there already.
			open++;
			used[i] = 1;
		}
		end();
	}
	return out;
}

std::vector<Placement> BuildTrail(const TrailArt &art, Shape &body)
{
	std::vector<Placement> out;
	const int n = static_cast<int>(art.line.size());
	if (n < 4 || !art.ground) return out;
	const bool toy = art.clime == Clime::Toy, cold = art.clime == Clime::Cold, sand = art.clime == Clime::Hot && art.dry;
	const V3 earth = toy ? Rgb(0xD9A27E) : sand ? Rgb(0xD9C79C) : cold ? Rgb(0x94836C) : art.clime == Clime::Hot ? Rgb(0xA8704C) : Rgb(0xA98A62), lawn = sand ? Rgb(0xC9B27E) : Rgb(0x7E8A4C);
	Random r(art.seed * 53 + 17);
	const auto on = [&](V3 q, double up) { q.z = art.ground(q.x, q.y) + up; return q; };
	/* Its edges go into the ground, so that no line of light shows under it. */
	constexpr int ACROSS = 4;
	const double phase = r.In(0, 6), lift = r.In(.05, .07);
	std::vector<std::array<V3, ACROSS + 1>> rows(n);
	std::vector<V3> sides(n);
	for (int i = 0; i < n; i++) {
		V3 run = art.line[std::min(i + 1, n - 1)] - art.line[std::max(i - 1, 0)]; run.z = 0;
		sides[i] = Cross({0, 0, 1}, Len(run) > .001 ? Norm(run) : V3{1, 0, 0});
		for (int k = 0; k <= ACROSS; k++) {
			const double t = k * 2.0 / ACROSS - 1, half = .72 + .13 * std::sin(i * .7 + phase + (t > 0 ? 2 : 0)) + .08 * std::sin(i * 1.7 + phase * 2 + (t > 0 ? 1 : 0));
			rows[i][k] = on(art.line[i] + sides[i] * (t * half), k == 0 || k == ACROSS ? -.05 : lift);
		}
	}
	for (int i = 0; i + 1 < n; i++) for (int k = 0; k < ACROSS; k++) {
		Paint paint = Made(Surface::Plain, 0xFFFFFF, .95);
		paint.rgb = (k == 0 || k == ACROSS - 1 ? Mix(earth, lawn, .4) : earth) * r.In(.94, 1.05);
		const V3 a = rows[i][k], b = rows[i + 1][k], c = rows[i + 1][k + 1], d = rows[i][k + 1], up = Norm(Cross(b - a, d - a)) * (Cross(b - a, d - a).z < 0 ? -1 : 1);
		if (Cross(b - a, d - a).z < 0) { body.Tri(a, c, b, up, up, up, paint); body.Tri(a, d, c, up, up, up, paint); }
		else { body.Tri(a, b, c, up, up, up, paint); body.Tri(a, c, d, up, up, up, paint); }
	}
	/* A step for each 17 cm where it is steep. */
	double stood = art.line[0].z;
	for (int i = 1; i + 1 < n; i++) {
		const V3 a = art.line[i - 1], b = art.line[i + 1];
		const double long_ = std::hypot(b.x - a.x, b.y - a.y), z = art.line[i].z;
		if (long_ < .01 || std::abs(b.z - a.z) / long_ < .2) { stood = z; continue; }
		if (std::abs(z - stood) < .17) continue;
		stood = z;
		const bool up = b.z > a.z;
		Frame f; f.o = on(art.line[i], .03); f.x = Norm(V3{b.x - a.x, b.y - a.y, 0}) * (up ? 1 : -1); f.y = Cross(f.z, f.x);
		Put(out, piece::BANK_STEP, f, 1, toy ? Rgb(SWEETS[i % 6]) * 1.5 : PLAIN, {1, 1.3, 1});
	}
	/* Nobody walks along its sides. */
	for (int i = 2; i + 2 < n; i += 2 + r.Below(3)) {
		const double side = r.Chance(.5) ? 1 : -1, pick = r.Unit();
		const int what = pick < .12 ? piece::PEBBLES : sand ? (pick < .7 ? piece::DUNE_GRASS : piece::GORSE) : toy ? (pick < .6 ? piece::FLOWERS : piece::MEADOW) : cold ? (pick < .7 ? piece::GRASS : piece::FERN) : pick < .5 ? piece::GRASS : pick < .85 ? piece::MEADOW : piece::FERN;
		Frame f; f.o = on(art.line[i] + sides[i] * (side * r.In(.95, 1.3)), -.03);
		Put(out, what, f.Turned(r.In(0, 2 * Pi)), what == piece::GORSE ? r.In(.4, .6) : r.In(.6, 1.05));
	}
	return out;
}

std::vector<Placement> BuildLedge(const LedgeArt &art)
{
	std::vector<Placement> out;
	constexpr double STEP = 2, REACH = 13, DROP = .9, RISE = .17; ///< STEP: length of a railing as a piece.
	const int n = static_cast<int>(art.length / STEP);
	if (!art.along || !art.ground || n < 4) return out;
	Random r(art.seed * 61 + 23);
	const bool toy = art.clime == Clime::Toy;
	const auto high = [&](const Frame &f, double x) { const V3 q = f.At({x, 0, 0}); return art.ground(q.x, q.y); };
	std::vector<uint8_t> falls(n);
	for (int i = 0; i < n; i++) {
		const Frame f = art.along((i + .5) * STEP);
		falls[i] = f.o.z - high(f, 4) > DROP && (!art.taken || (!art.taken(f.At({1.2, 0, 0}).x, f.At({1.2, 0, 0}).y, .6) && !art.taken(f.At({4, 0, 0}).x, f.At({4, 0, 0}).y, 1)));
	}
	const bool iron = art.city || toy;
	const uint32_t irons[] = {0x4F7D70, 0x3F5A73, 0x5B4A6B, 0x4A5A48};
	const V3 paint = toy ? Rgb(SWEETS[r.Below(6)]) : iron ? Rgb(irons[r.Below(4)]) : PLAIN;
	for (int a = 0; a < n; a++) {
		if (!falls[a]) continue;
		int b = a;
		while (b < n && falls[b]) b++;
		if (b - a < 4) { a = b; continue; }
		/* One flight of steps in a long row, where the bank ends within reach and nothing stands below. */
		int gap = -1;
		if (b - a >= 7) for (int k = 0; k < 6 && gap < 0; k++) {
			const int i = a + 2 + r.Below(b - a - 4);
			const Frame f = art.along((i + .5) * STEP);
			double foot = 0;
			for (double x = 3; x < REACH && foot == 0; x += .5) if (std::abs(high(f, x + 1.5) - high(f, x)) < .25 && f.o.z - high(f, x) > DROP) foot = x + .3;
			bool free = foot > 0;
			for (double x = 1; free && x < foot + 1; x += 1.2) free = !art.taken || !art.taken(f.At({x, 0, 0}).x, f.At({x, 0, 0}).y, .9);
			for (double x = .5; free && x < foot; x += .5) free = std::abs(high(f, x) - high(f, x - .5)) < .55;
			if (!free) continue;
			gap = i;
			/* From the pavement to the land beside it, and then down the bank. */
			double level = f.o.z;
			for (double x = .12; x < foot; x += .04) {
				const double z = high(f, x);
				if (level - z < RISE) continue;
				level = std::max(z, level - RISE);
				Frame g = f.Moved({x, 0, 0});
				g.o.z = level; g.z = {0, 0, 1}; g.x = Norm(V3{-f.x.x, -f.x.y, 0}); g.y = Cross(g.z, g.x);
				Put(out, piece::BANK_STEP, g, 1, toy ? Rgb(SWEETS[out.size() % 6]) * 1.5 : PLAIN, {1, 1.5, 1});
				x += .24;
			}
			std::vector<V3> rail;
			const int posts = std::max(1, static_cast<int>(std::lround((foot - 1) / 2.2)));
			for (int k2 = 0; k2 <= posts; k2++) { V3 q = f.At({.6 + (foot - .6) * k2 / posts, .95, 0}); q.z = art.ground(q.x, q.y); rail.push_back(q); }
			for (const Placement &p : BuildTrackFence(rail, art.seed * 5 + i, toy ? Clime::Toy : Clime::Cold)) out.push_back(p);
			/* Somebody keeps the foot of the steps. */
			const bool sand = art.clime == Clime::Hot && art.dry;
			for (double y : {-1.5, 1.6}) { Frame g = f.Moved({foot + .2, y, 0}); g.o.z = art.ground(g.o.x, g.o.y) - .03; g.x = Norm(V3{f.x.x, f.x.y, 0}); g.z = {0, 0, 1}; g.y = Cross(g.z, g.x); Put(out, sand ? piece::CLAY_JARS : y < 0 ? piece::FLOWERS : piece::BUSH, g.Turned(r.In(0, 6)), r.In(.7, 1)); }
		}
		for (int i = a; i <= b; i++) {
			const Frame f = art.along(i * STEP), g = art.along((i + 1) * STEP);
			Frame post = f; post.x = Norm(V3{f.x.x, f.x.y, 0}); post.z = {0, 0, 1}; post.y = Cross(post.z, post.x);
			if (iron) Put(out, piece::RAILING_POST, post, 1, paint);
			if (i == b || i == gap) continue;
			const V3 way = g.o - f.o;
			Frame h; h.o = (f.o + g.o) * .5; h.y = Norm(way); h.x = Norm(V3{h.y.y, -h.y.x, 0}); h.z = Cross(h.x, h.y);
			if (Dot(h.x, f.x) < 0) { h.x = h.x * -1.0; h.y = h.y * -1.0; }
			Put(out, iron ? piece::RAILING : piece::RAIL_TIMBER, h, 1, paint, {1, Len(way) / STEP, 1});
		}
		a = b;
	}
	return out;
}

std::vector<Placement> BuildNook(const NookArt &art)
{
	std::vector<Placement> out;
	if (!art.ground) return out;
	Random r(art.seed * 67 + 29);
	const bool toy = art.clime == Clime::Toy, cold = art.clime == Clime::Cold, hot = art.clime == Clime::Hot, sand = hot && art.dry;
	const auto put = [&](int what, double x, double y, double turn, double scale = 1, V3 tint = PLAIN) { Frame f = art.frame.Moved({x, y, 0}); f.o.z = art.ground(f.o.x, f.o.y) - .02; Put(out, what, f.Turned(turn), scale, tint); };
	const auto low = [&](double x, double y) { /* Plants that fit the place. */
		const double pick = r.Unit();
		const int what = sand ? (pick < .4 ? piece::CLAY_JARS : pick < .7 ? piece::GORSE : piece::DUNE_GRASS) : toy ? (pick < .7 ? piece::FLOWERS : piece::BUSH) : cold ? (pick < .4 ? piece::ROCKS : pick < .7 ? piece::FERN : piece::BUSH) : hot ? (pick < .6 ? piece::FERN : piece::FLOWERS) : pick < .55 ? piece::FLOWERS : piece::BUSH;
		put(what, x, y, r.In(0, 6), what == piece::ROCKS ? .35 : what == piece::GORSE ? .6 : r.In(.7, 1));
	};
	const int tree = sand ? (r.Chance(.5) ? piece::PALM : piece::CITRUS) : hot ? piece::PALM : toy ? piece::LOLLY : cold ? (r.Chance(.5) ? piece::BIRCH : piece::SPRUCE) : r.Chance(.5) ? piece::BIRCH : piece::APPLE;
	const double grown = tree == piece::PALM ? .7 : tree == piece::SPRUCE ? .4 : tree == piece::LOLLY ? .55 : tree == piece::CITRUS || tree == piece::APPLE ? .9 : .6;
	const uint32_t cycles[] = {0xB23A34, 0x2E5C8A, 0x3E7A3B, 0xD98A2B};
	switch (r.Below(3)) {
		case 0: /* A bench below a tree. */
			put(tree, -1.1, .2, r.In(0, 6), grown * r.In(.9, 1.1));
			put(piece::BENCH, .5, 0, 0);
			low(-.2, 1.7); low(-.4, -1.7);
			break;
		case 1: /* Bicycles of those who went on by bus, before some plants. */
			if (art.year >= 1890) for (int i = 0, many = 2 + r.Below(3); i < many; i++) put(piece::BICYCLE, .5, -1.1 + i * .75, Pi / 2 + r.Around(.12), 1, Rgb(cycles[r.Below(4)]));
			else put(piece::BENCH, .5, 0, 0);
			for (double y : {-1.6, 0.0, 1.6}) low(-1.2 + r.Around(.2), y);
			break;
		default: /* A bench between two planters. */
			put(piece::BENCH, .2, 0, 0);
			for (double y : {-1.55, 1.55}) if (sand) put(piece::CLAY_JARS, .3, y, r.In(0, 6)); else put(piece::PLANTER, .3, y, 0, .8);
			for (double y : {-1.2, 0.2, 1.4}) low(-1.4, y + r.Around(.2));
	}
	if (art.lamp) put(LampOf(art.year, art.clime), 1.5, -2.0, 0);
	return out;
}

std::vector<Placement> SampleNooks(Shape &body)
{
	std::vector<Placement> out;
	const auto ground = [](double x, double) { return x < 3 ? 0. : -2.6 * std::clamp((x - 3) / 4, 0., 1.); };
	const auto keep = [&](const std::vector<Placement> &all) { out.insert(out.end(), all.begin(), all.end()); };
	Paint grass = Made(Surface::Plain, 0x86AE55, .95), stone = Made(Surface::Plain, 0xB9B2A2, .9);
	for (int j = -34; j < 34; j++) for (int i = -10; i < 22; i++) { const auto at = [&](int a, int b) { return V3{double(a), double(b), ground(a, b)}; }; body.Quad(at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1), grass); }
	body.Quad({-6.4, -34, .3}, {0, -34, .3}, {0, 34, .3}, {-6.4, 34, .3}, stone);
	for (int c = 0; c < 4; c++) {
		const Clime clime = static_cast<Clime>(c);
		const double y0 = -34 + c * 17;
		LedgeArt l; l.along = [y0](double s) { Frame f; f.o = {0, y0 + s, .3}; return f; }; l.length = 16; l.seed = 3 + c; l.clime = clime; l.city = c == 0; l.ground = ground;
		keep(BuildLedge(l));
		for (int k = 0; k < 2; k++) { NookArt q; q.frame.o = {11, y0 + 4 + k * 8, 0}; q.frame = q.frame.Turned(Pi); q.seed = c * 7 + k; q.clime = clime; q.lamp = k == 0; q.ground = ground; keep(BuildNook(q)); }
		TrailArt t; t.seed = c; t.clime = clime; t.ground = ground;
		for (int i = 0; i < 26; i++) { const double y = y0 + i * .6; t.line.push_back({16 + std::sin(y * .4), y, ground(16, y)}); }
		keep(BuildTrail(t, body));
	}
	return out;
}

} // namespace rv::art
