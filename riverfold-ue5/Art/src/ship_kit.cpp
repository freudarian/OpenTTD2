// Riverfold: hulls of ships, and what stands on their decks.
#include "ship_kit.h"

namespace rv::art {

using namespace ship;

/* ---- The hull. ---- */

double Keel::Edge(double x) const
{
	const double u = x / (this->length / 2);
	return this->edge + (u > 0 ? this->bow * std::pow(std::min(1.0, u), 2.4) : this->stern * std::pow(std::min(1.0, -u), 2.4));
}
double Keel::Part(double z) const { return std::clamp((z + this->draught) / (this->edge + this->draught), 0.0, 1.0); }
double Keel::Front(double z) const { return this->length / 2 - this->rake * std::pow(1 - this->Part(z), 1.25); }
double Keel::Back(double z) const { return -this->length / 2 + this->over * std::pow(1 - this->Part(z), 1.4); }

double Keel::Half(double x, double z) const
{
	const double t = this->Part(z), x1 = this->Front(z), x0 = this->Back(z);
	double half = this->beam / 2 * (1 - .24 * std::pow(std::max(0.0, 1 - t / .32), 2));
	const double q = std::clamp((x - (x1 - this->fore)) / this->fore, 0.0, 1.0), p = std::clamp((x0 + this->aft - x) / this->aft, 0.0, 1.0);
	half *= std::pow(std::max(0.0, 1 - std::pow(q, 1.55 + t * .95 + this->full * 1.5)), .95 - .25 * t - .2 * this->full);
	half *= std::pow(std::max(0.0, 1 - this->closed * std::pow(p, 1.7 + 2.2 * t)), this->closed < 1 ? 1 : .55);
	return half;
}

V3 Keel::Out(double x, double z, double k) const
{
	const double d = .02, x1 = this->Front(z), x0 = this->Back(z), a = std::clamp(x - d, x0, x1 - 2 * d), b = a + 2 * d;
	const double dx = (this->Half(b, z) - this->Half(a, z)) / (2 * d), dz = (this->Half(std::clamp(x, x0, x1 - d), z + d) - this->Half(std::clamp(x, x0, x1 - d), z - d)) / (2 * d);
	return Norm({-dx, k, -std::clamp(dz, -1.5, 1.5)});
}
V3 Keel::On(double x, double z, double k, double lift) const { return V3{x, k * this->Half(x, z), z} + this->Out(x, z, k) * lift; }

namespace {
/** Places along the ship, close together where it bends. 0 is the stern and 1 the bow; with a border for each part. */
struct Column { int part; double q; };
std::vector<Column> Columns()
{
	std::vector<Column> c;
	for (int i = 0; i <= 14; i++) c.push_back({0, std::sin(Pi / 2 * (1 - i / 14.0))});
	for (int i = 1; i < 16; i++) c.push_back({1, i / 16.0});
	for (int i = 0; i <= 18; i++) c.push_back({2, std::sin(Pi / 2 * i / 18.0)});
	return c;
}
double PlaceOf(const Column &c, double x0, double x1, double aft, double fore)
{
	return c.part == 0 ? x0 + aft * (1 - c.q) : c.part == 1 ? x0 + aft + (x1 - fore - x0 - aft) * c.q : x1 - fore + fore * c.q;
}
}

void Keel::Skin(Shape &s, const Look &look) const
{
	const std::vector<Column> cs = Columns();
	const double d = this->draught, line = look.boot + look.line_high;
	const double fixed[] = {-d, -.85 * d, -.6 * d, -.3 * d, look.boot, line};
	const double parts[] = {.2, .4, .6, .8, 1};
	constexpr int ROWS = 6 + 5 + 1;
	auto place = [&](int row, const Column &c, double k, V3 *n) {
		double x = 0, z = row < 6 ? fixed[row] : 0;
		for (int i = 0; i < 4; i++) { if (row >= 6) { const double e = this->Edge(x), low = e - look.top_high; z = row == ROWS - 1 ? e : line + (low - line) * parts[row - 6]; } x = PlaceOf(c, this->Back(z), this->Front(z), this->aft, this->fore); }
		*n = this->Out(x, z, k);
		return V3{x, k * this->Half(x, z), z};
	};
	for (double k : {1.0, -1.0}) {
		for (int r = 0; r + 1 < ROWS; r++) {
			const Paint &p = r < 4 ? look.below : r == 4 ? look.line : r < ROWS - 2 ? look.body : look.top;
			for (size_t j = 0; j + 1 < cs.size(); j++) { V3 n[4]; const V3 a = place(r, cs[j], k, n), b = place(r, cs[j + 1], k, n + 1), c = place(r + 1, cs[j + 1], k, n + 2), e = place(r + 1, cs[j], k, n + 3); Facing(s, a, b, c, e, n[0], n[1], n[2], n[3], p); }
			/* The flat end of a cut off stern. */
			if (this->closed < 1) { V3 n; const V3 a = place(r, cs[0], k, &n), b = place(r + 1, cs[0], k, &n), mid = Norm(Cross(V3{0, 1, 0}, b - a) * (Cross(V3{0, 1, 0}, b - a).x < 0 ? 1.0 : -1.0)); Facing(s, a, b, {b.x, 0, b.z}, {a.x, 0, a.z}, Norm({-1, 0, mid.z * .5}), Norm({-1, 0, mid.z * .5}), Norm({-1, 0, mid.z * .5}), Norm({-1, 0, mid.z * .5}), p); }
		}
		for (size_t j = 0; j + 1 < cs.size(); j++) {
			V3 n;
			const V3 a = place(0, cs[j], k, &n), b = place(0, cs[j + 1], k, &n), down{0, 0, -1}, up{0, 0, 1};
			Facing(s, a, b, {b.x, 0, b.z}, {a.x, 0, a.z}, down, down, down, down, look.below);
			/* The edge, the inside of the wall, and the deck. */
			const V3 e = place(ROWS - 1, cs[j], k, &n), f = place(ROWS - 1, cs[j + 1], k, &n);
			const double thick = .14;
			auto inside = [&](V3 p, double z) { const double y = std::max(0.0, std::abs(p.y) - thick); return V3{p.x, k * y, z}; };
			/* The deck ends where the hull is at its own height. */
			auto low = [&](const Column &c, V3 p) { const double z = p.z - this->wall, x = PlaceOf(c, this->Back(z) + (this->closed < 1 ? thick : 0), this->Front(z), this->aft, this->fore); return V3{x, k * std::max(0.0, this->Half(x, z) - thick), z}; };
			const V3 ei = inside(e, e.z), fi = inside(f, f.z), ed = low(cs[j], e), fd = low(cs[j + 1], f);
			Facing(s, e, f, fi, ei, up, up, up, up, look.top);
			if (this->wall > .02 && (std::abs(ei.y) > 1e-9 || std::abs(fi.y) > 1e-9)) { const V3 in = Norm(V3{(fi.y - ei.y) * k * (fi.x > ei.x ? 1.0 : -1.0), -k * std::abs(fi.x - ei.x), 0} + V3{0, -k * 1e-6, 0}); Facing(s, ei, fi, fd, ed, in, in, in, in, look.top); }
			Facing(s, ed, fd, {fd.x, 0, fd.z}, {ed.x, 0, ed.z}, up, up, up, up, look.deck);
		}
		if (this->closed < 1 && this->wall > .02) { V3 n; const V3 e = place(ROWS - 1, cs[0], k, &n), in{1, 0, 0}, back{-1, 0, 0}, up{0, 0, 1}; const double z = e.z - this->wall, y = e.y - k * .14; const V3 a{e.x + .14, 0, z}, b{e.x + .14, y, z}, c{e.x + .14, y, e.z}, g{e.x + .14, 0, e.z}; Facing(s, a, b, c, g, in, in, in, in, look.top); Facing(s, {e.x, 0, e.z + .004}, {e.x, y, e.z + .004}, c + V3{0, 0, .004}, g + V3{0, 0, .004}, up, up, up, up, look.top); (void)back; }
	}
}

void Keel::Raise(Shape &s, double x0, double x1, double high, const Paint &body, const Paint &deck, const Paint &wall) const
{
	const double end1 = std::min(x1, this->length / 2), end0 = std::max(x0, -this->length / 2);
	const bool bow = x1 >= this->length / 2, back = x0 <= -this->length / 2;
	const V3 up{0, 0, 1};
	std::vector<double> xs;
	constexpr int N = 26;
	for (int i = 0; i <= N; i++) { const double t = static_cast<double>(i) / N; xs.push_back(end0 + (end1 - end0) * (bow && back ? .5 - .5 * std::cos(Pi * t) : bow ? std::sin(Pi / 2 * t) : back ? 1 - std::cos(Pi / 2 * t) : t)); }
	auto top = [&](double x) { return this->Edge(x) + high; };
	for (double k : {1.0, -1.0}) {
		for (int i = 0; i < N; i++) {
			const double a = xs[i], b = xs[i + 1];
			auto on = [&](double x, double z) { return V3{x, k * this->Half(x, this->edge), z}; };
			const V3 na = this->Out(a, this->edge, k), nb = this->Out(b, this->edge, k), fa = Norm({na.x, na.y, 0}), fb = Norm({nb.x, nb.y, 0});
			Facing(s, on(a, this->Edge(a)), on(b, this->Edge(b)), on(b, top(b)), on(a, top(a)), fa, fb, fb, fa, body);
			const V3 c = on(a, top(a)), d = on(b, top(b));
			Facing(s, c, d, {d.x, 0, d.z}, {c.x, 0, c.z}, up, up, up, up, deck);
		}
		for (int end = 0; end < 2; end++) {
			if (end == 0 ? back && this->closed >= 1 : bow) continue;
			const double x = end == 0 ? end0 : end1, y = k * (this->Half(x, this->edge) - .001), low = end == 0 && back ? this->Edge(x) : this->Deck(x);
			const V3 n{end == 0 ? -1.0 : 1.0, 0, 0};
			Facing(s, {x, 0, low}, {x, y, low}, {x, y, top(x)}, {x, 0, top(x)}, n, n, n, n, wall);
		}
	}
}

void Keel::Porthole(Shape &s, double x, double z, double r) const
{
	for (double k : {1.0, -1.0}) {
		Frame f;
		f.z = this->Out(x, z, k); f.x = Norm(Cross({0, 0, 1}, f.z)); f.y = Cross(f.z, f.x); f.o = this->On(x, z, k);
		Frame g; g.o = s.at.At(f.o); g.x = s.at.Way(f.x); g.y = s.at.Way(f.y); g.z = s.at.Way(f.z);
		const Placed p(s, g);
		s.Lathe({0, 0, -.05}, {{r * 1.35, 0}, {r * 1.35, .08}, {r * 1.2, .10}, {r, .08}}, 16, colour::Brass);
		s.Lathe({0, 0, -.05}, {{r, .075}, {r * .5, .082}, {0, .084}}, 16, colour::Glass);
	}
}

void Keel::Strake(Shape &s, double x0, double x1, double under, double thick, const Paint &paint) const
{
	for (double k : {1.0, -1.0}) {
		std::vector<V3> path;
		constexpr int N = 40;
		for (int i = 0; i <= N; i++) { const double t = static_cast<double>(i) / N, x = x0 + (x1 - x0) * (.5 - .5 * std::cos(Pi * t)), z = this->Edge(x) - under; path.push_back({x, k * this->Half(x, z), z}); }
		s.Tube(path, thick, thick, 8, paint);
	}
}

std::vector<V3> Keel::Border(double x0, double x1, double k, double inset, double up) const
{
	std::vector<V3> out;
	const int n = std::max(2, static_cast<int>(std::ceil((x1 - x0) / 1.5)));
	for (int i = 0; i <= n; i++) { const double x = x0 + (x1 - x0) * i / n; out.push_back({x, k * std::max(0.0, this->Half(x, this->edge) - inset), this->Edge(x) + up}); }
	return out;
}

/* ---- On the deck. ---- */

void Railing(Shape &s, std::span<const V3> path, double high, const Paint &paint, int bars, bool ends)
{
	for (size_t i = 0; i < path.size(); i++) {
		if (ends || (i > 0 && i + 1 < path.size())) s.Bar(path[i] - V3{0, 0, .04}, path[i] + V3{0, 0, high}, .028, .028, 6, paint);
		if (i + 1 < path.size()) for (int b = 1; b <= bars; b++) s.Bar(path[i] + V3{0, 0, high * b / bars}, path[i + 1] + V3{0, 0, high * b / bars}, b == bars ? .032 : .018, b == bars ? .032 : .018, 6, b == bars ? colour::Oak : paint, false);
	}
}
void DeckRails(Shape &s, const Keel &keel, double x0, double x1, double up, double high, const Paint &paint)
{
	for (double k : {1.0, -1.0}) Railing(s, keel.Border(x0, x1, k, .12, up), high, paint);
}

void DeckHouse(Shape &s, const House &h)
{
	Hull b;
	b.step = .6;
	b.levels = {{h.z - .05, h.x1, h.x0, h.half, h.round}, {h.z + .12, h.x1, h.x0, h.half, h.round}, {h.z + h.high, h.x1, h.x0, h.half, h.round}};
	b.Skin(s, [&](double z) { return z < h.z + .1 ? Grey : h.body; });
	Hull roof;
	const double l = h.lip;
	roof.levels = {{h.z + h.high - .02, h.x1 + l, h.x0 - l, h.half + l, h.round + l}, {h.z + h.high + .12, h.x1 + l, h.x0 - l, h.half + l, h.round + l}};
	roof.Skin(s, [&](double) { return h.body; });
	Hull top;
	top.levels = {{h.z + h.high + .10, h.x1 + l - .10, h.x0 - l + .10, h.half + l - .10, h.round + l - .10}, {h.z + h.high + .135, h.x1 + l - .10, h.x0 - l + .10, h.half + l - .10, h.round + l - .10}};
	top.Skin(s, [&](double) { return h.roof; });
	const double low = h.z + h.sill, high = low + h.tall;
	const double flat0 = h.x0 + h.round + .1 + (h.doors ? 1.3 : 0), flat1 = h.x1 - h.round - .1;
	if (h.window > 0) {
		const int n = static_cast<int>((flat1 - flat0 + h.window - h.wide) / h.window);
		const double start = (flat0 + flat1) / 2 - (n - 1) * h.window / 2;
		const double w = h.holes ? .20 : h.wide / 2, round = h.holes ? .20 : .12, z0 = h.holes ? (low + high) / 2 - .20 : low, z1 = h.holes ? (low + high) / 2 + .20 : high;
		const Paint frame = h.holes ? colour::Brass : h.frame;
		for (double k : {1.0, -1.0}) for (int i = 0; i < n; i++) b.Window(s, k, start + i * h.window - w, start + i * h.window + w, z0, z1, round, frame);
		if (h.front) { const int m = std::max(1, static_cast<int>((2 * (h.half - h.round) + h.window - h.wide) / h.window)); for (int i = 0; i < m; i++) { const double y = (i - (m - 1) / 2.0) * h.window; b.EndWindow(s, false, y - w, y + w, z0, z1, round, frame); } }
	}
	if (h.doors) for (double k : {1.0, -1.0}) {
		const double x = h.x0 + h.round + .55;
		b.Side(s, k, x - .45, x + .45, h.z + .12, h.z + 2.12, .14, .020, colour::Oak);
		b.Side(s, k, x - .24, x + .24, h.z + 1.25, h.z + 1.85, .10, .032, colour::Glass);
		s.Blob({x + .33, k * (h.half + .05), h.z + 1.05}, {.04, .04, .04}, 8, colour::Brass);
	}
}

void Bridge(Shape &s, double x0, double x1, double half, double z, double high, double wing, const Paint &body)
{
	Hull b;
	b.levels = {{z - .05, x1, x0, half, .35}, {z + high * .42, x1, x0, half, .35}, {z + high * .86, x1 + .22, x0, half + .05, .35}, {z + high, x1 + .24, x0, half + .05, .35}};
	b.Skin(s, [&](double) { return body; });
	Hull roof;
	roof.levels = {{z + high - .02, x1 + .55, x0 - .25, half + .35, .5}, {z + high + .10, x1 + .55, x0 - .25, half + .35, .5}, {z + high + .16, x1 + .40, x0 - .10, half + .20, .5}};
	roof.Skin(s, [&](double) { return White; });
	const double low = z + high * .46, top = z + high * .84;
	const int m = std::max(2, static_cast<int>(std::lround(2 * (half - .2) / 1.0)));
	const double w = 2 * (half - .25) / m;
	for (int i = 0; i < m; i++) { const double y = (i - (m - 1) / 2.0) * w; b.EndWindow(s, false, y - w / 2 + .07, y + w / 2 - .07, low, top, .06, White); }
	const int n = std::max(1, static_cast<int>((x1 - x0 - .9) / 1.05));
	for (double k : {1.0, -1.0}) for (int i = 0; i < n; i++) { const double x = x1 - .45 - (i + .5) * 1.0; b.Window(s, k, x - .42, x + .42, low, top, .06, White); }
	for (int i = -1; i <= 1; i += 2) b.EndWindow(s, true, i * half * .5 - .4, i * half * .5 + .4, low, top, .06, White);
	/* Open wings at both sides, to look back along the ship. */
	if (wing > .3) for (double k : {1.0, -1.0}) {
		const double y0 = half - .05, y1 = half + wing, a = x1 - 1.5, c = x1 - .1;
		s.Box({a, std::min(k * y0, k * y1), z - .10}, {c, std::max(k * y0, k * y1), z + .02}, Teak, .02);
		s.Box({c - .08, std::min(k * y0, k * y1), z}, {c, std::max(k * y0, k * y1), z + 1.05}, body, .02); s.Box({a, std::min(k * y1, k * (y1 - .08)), z}, {c - .02, std::max(k * y1, k * (y1 - .08)), z + 1.05}, body, .02);
		s.Box({a + .02, std::min(k * y0, k * y1), z}, {a + .08, std::max(k * y0, k * y1), z + 1.05}, body, .02);
		s.Beam({c - .3, k * y0, z - 1.0}, {c - .3, k * (y1 - .1), z - .10}, {1, 0, 0}, .10, .12, body, .01);
		RoundLamp(s, {c + .02, k * (y1 - .25), z + .85}, .09, .12, k > 0 ? Made(Surface::Metal, 0xB43328, .5) : Made(Surface::Metal, 0x2F8F55, .5), colour::Light);
	}
}

void Funnel(Shape &s, V3 at, double r, double high, double lean, double flat, bool modern)
{
	/* Rings of an ellipse that lean back. */
	struct Row { double t, grow; };
	const Row rows[] = {{0, 1.12}, {.03, 1.12}, {.05, 1}, {.42, .98}, {.46, .98}, {.72, .97}, {.74, .97}, {.97, .96}, {.975, 1.04}, {1, 1.04}, {1, .80}, {.90, .80}};
	constexpr int N = 32;
	auto p = [&](int i, int j) { const double a = 2 * Pi * j / N, c = std::cos(a), q = std::sin(a), e = modern ? .7 : 1; const double rr = r * rows[i].grow; return at + V3{rr * std::copysign(std::pow(std::abs(c), e), c) - lean * rows[i].t * high, rr * flat * std::copysign(std::pow(std::abs(q), e), q), rows[i].t * high}; };
	for (int i = 0; i + 1 < static_cast<int>(std::size(rows)); i++) {
		const Paint paint = i < 2 ? White : i < 3 ? Livery : i < 5 ? White : i < 6 ? Livery : i < 11 && i >= 6 ? Black : Dark;
		for (int j = 0; j < N; j++) {
			auto n = [&](int k) { const double a = 2 * Pi * k / N; V3 v = Norm({std::cos(a) * flat, std::sin(a), 0}); if (i == 9) return V3{0, 0, 1}; if (i == 10) return -v; if (i == 8) return v; return v; };
			Facing(s, p(i, j), p(i, j + 1), p(i + 1, j + 1), p(i + 1, j), n(j), n(j + 1), n(j + 1), n(j), i == 10 ? Dark : paint);
		}
	}
	const V3 mid = at + V3{-lean * .9 * high, 0, .9 * high};
	for (int j = 0; j < N; j++) { const V3 up{0, 0, 1}; Facing(s, p(11, j), p(11, j + 1), mid, mid, up, up, up, up, Dark); }
	/* A round sign of the company on both sides, a pipe with a whistle, and steps. */
	for (double k : {1.0, -1.0}) { const Placed c(s, AlongY(k > 0 ? s.at.Moved(at + V3{-lean * .235 * high, r * flat * .985, high * .235}) : s.at.Moved(at + V3{-lean * .235 * high, -r * flat * .985, high * .235}).Turned(Pi))); const double q = std::min(r * .42, high * .12); s.Lathe({0, 0, -.05}, {{q, 0}, {q, .09}, {q * .8, .11}, {0, .11}}, 20, White); }
	const V3 front = at + V3{r * 1.06, 0, 0}, tip = at + V3{r * 1.06 - lean * high, 0, high * 1.02};
	s.Bar(front, tip, .055, .055, 8, colour::Brass); s.Blob(tip + V3{0, 0, .05}, {.09, .09, .12}, 10, colour::Brass);
	for (double z = .3; z < high * .95; z += .35) s.Bar(at + V3{-r * 1.02 - lean * z, -.16, z}, at + V3{-r * 1.02 - lean * z, .16, z}, .02, .02, 6, Grey);
	for (double y : {-.16, .16}) s.Bar(at + V3{-r * 1.03, y, .1}, at + V3{-r * 1.03 - lean * high * .95, y, high * .95}, .02, .02, 6, Grey);
}

void Mast(Shape &s, V3 at, double high, double r, const Paint &paint, bool lamp)
{
	s.Bar(at, at + V3{0, 0, high * .72}, r, r * .75, 14, paint); s.Bar(at + V3{0, 0, high * .70}, at + V3{0, 0, high}, r * .55, r * .3, 12, paint);
	s.Lathe(at + V3{0, 0, high * .69}, {{r * .7, 0}, {r * 1.8, .10}, {r * 1.8, .16}, {r * .5, .18}}, 14, White);
	s.Blob(at + V3{0, 0, high}, {r * .7, r * .7, r * .7}, 10, colour::Brass);
	if (lamp) { const V3 p = at + V3{r + .10, 0, high * .60}; s.Box(p + V3{-.2, -.05, -.16}, p + V3{.1, .05, -.12}, Grey, .008); s.Lathe(p + V3{0, 0, -.12}, {{.08, 0}, {.10, .03}, {.10, .22}, {.05, .28}, {0, .29}}, 14, colour::Light); }
}
void Stay(Shape &s, V3 a, V3 b) { s.Bar(a, b, .018, .018, 5, Black, false); }
void Pennants(Shape &s, V3 a, V3 b, int many)
{
	constexpr uint32_t ALL[] = {0xD8433C, 0xF2C230, 0x3D7A9E, 0xF6F1E4, 0x4E9A5B};
	const double sag = Len(b - a) * .05;
	auto on = [&](double t) { return Mix(a, b, t) - V3{0, 0, 4 * sag * t * (1 - t)}; };
	for (int i = 0; i < many; i++) {
		const double t0 = (i + .15) / many, t1 = (i + .85) / many;
		const V3 p = on(t0), q = on(t1), m = (p + q) * .5 - V3{0, 0, Len(q - p) * .95}, n = Norm(Cross(q - p, m - p)) * .004;
		const Paint cloth = Made(Surface::Cloth, ALL[i % 5], .8);
		if (Dot(Cross(q - p, m - p), n) > 0) { s.Tri(p + n, q + n, m + n, cloth); s.Tri(q - n, p - n, m - n, cloth); }
		s.Bar(on(static_cast<double>(i) / many), on((i + 1.0) / many), .012, .012, 5, White, false);
	}
}
void ShipFlag(Shape &s, V3 at, double high, double size)
{
	s.Bar(at, at + V3{-high * .25, 0, high}, .045, .03, 10, colour::Oak); s.Blob(at + V3{-high * .25, 0, high}, {.06, .06, .06}, 10, colour::Brass);
	const Paint cloth = Made(Surface::Cloth, 0xFFFFFF, .8, true), white = Made(Surface::Cloth, 0xF6F1E4, .8);
	constexpr int N = 12;
	auto on = [&](double u, double v) { const double z = high * .97 - v * size * .62; return at + V3{-z * .25 - u * size, .14 * size * u * std::sin(u * 7), z - .10 * size * u * u}; };
	for (int i = 0; i < N; i++) for (int j = 0; j < 3; j++) { const double u0 = i / double(N), u1 = (i + 1) / double(N), v0 = j / 3.0, v1 = (j + 1) / 3.0; const V3 a = on(u0, v0), b = on(u1, v0), c = on(u1, v1), d = on(u0, v1), n = Norm(Cross(b - a, d - a)); const V3 o = n * .006; const Paint &p = j == 1 && i > 2 && i < 9 ? white : cloth; Facing(s, a + o, b + o, c + o, d + o, n, n, n, n, p); Facing(s, a - o, b - o, c - o, d - o, -n, -n, -n, -n, p); }
}

void LifeBoat(Shape &s, V3 at, double length, bool covered, double k)
{
	/* `at` is the middle of its keel. */
	const Placed p(s, s.at.Moved(at));
	const double half = length * .16, high = length * .17;
	auto wide = [&](double x, double z) { const double u = std::abs(x) / (length / 2); return half * std::pow(std::max(0.0, 1 - std::pow(u, 2.4)), .7) * std::pow(z, .45); };
	constexpr int N = 18, M = 6;
	const Paint body = White, cover = covered ? Orange : Made(Surface::Cloth, 0x3D7A9E, .8);
	auto out = [&](double x, double z, double y) { const double u = x / (length / 2); return Norm({u * std::abs(u) * 1.2 * (half / length * 4), y, -.9 * (1 - z)}); };
	for (double side : {1.0, -1.0}) for (int i = 0; i < N; i++) {
		const double x0 = -length / 2 * std::cos(Pi * i / N), x1 = -length / 2 * std::cos(Pi * (i + 1) / N);
		for (int j = 0; j < M; j++) { const double a = std::max(.001, j / double(M)), b = (j + 1) / double(M); Facing(s, {x0, side * wide(x0, a), a * high}, {x1, side * wide(x1, a), a * high}, {x1, side * wide(x1, b), b * high}, {x0, side * wide(x0, b), b * high}, out(x0, a, side), out(x1, a, side), out(x1, b, side), out(x0, b, side), body); }
		const double top = covered ? high * .75 : high * .28;
		for (int j = 0; j < 5; j++) { const double a = Pi / 2 * j / 5, b = Pi / 2 * (j + 1) / 5; auto on = [&](double x, double t) { const double w = wide(x, 1); return V3{x, side * w * std::cos(t), high + top * std::sin(t) * std::pow(w / half, .6)}; }; auto n = [&](double t) { return Norm({0, side * std::cos(t) * .8, std::sin(t) + .15}); }; Facing(s, on(x0, a), on(x1, a), on(x1, b), on(x0, b), n(a), n(a), n(b), n(b), cover); }
	}
	std::vector<V3> rim;
	for (int i = 0; i <= 14; i++) { const double x = -length / 2 * .99 * std::cos(Pi * i / 14); rim.push_back({x, k * wide(x, 1), high}); }
	s.Tube(rim, .035, .035, 6, colour::Oak);
	if (covered) for (double x : {-.22, 0.0, .22}) s.Blob({x * length, k * half * .86, high + high * .33}, {.13, .04, .10}, 10, colour::Glass);
	/* Arms at both ends, over it. */
	for (double e : {-1.0, 1.0}) { const double x = e * length * .36; const V3 arm[] = {{x, -k * (half + .35), -.55}, {x, -k * (half + .35), high * 1.5}, {x, -k * (half + .1), high * 2.3}, {x, -k * half * .4, high * 2.7}, {x, 0, high * 2.7}}; s.Tube(arm, .07, .055, 8, White); s.Bar({x, 0, high * 2.7}, {x, 0, high * 1.05}, .015, .015, 5, Rope, false); s.Box({x - .10, -k * (half + .35) - .10, -.60}, {x + .10, -k * (half + .35) + .10, -.40}, Grey, .01); }
}

void LifeRing(Shape &s, V3 at, double yaw, double r)
{
	const Placed p(s, s.at.Moved(at).Turned(yaw));
	for (int part = 0; part < 8; part++) { std::vector<V3> o; for (int i = 0; i <= 4; i++) { const double a = Pi / 4 * part + Pi / 4 * i / 4 + Pi / 8; o.push_back({.05, r * std::cos(a), r * std::sin(a)}); } s.Tube(o, r * .24, r * .24, 9, part % 2 ? White : Orange); }
}

void Vent(Shape &s, V3 at, double r, double high, double yaw)
{
	const Placed p(s, s.at.Moved(at).Turned(yaw));
	s.Lathe({0, 0, 0}, {{r * 1.2, 0}, {r * 1.2, .06}, {r * .8, .08}, {r * .8, high}}, 16, White);
	const V3 bend[] = {{0, 0, high - .02}, {0, 0, high + r * .5}, {r * .35, 0, high + r * 1.05}, {r * .9, 0, high + r * 1.25}};
	s.Tube(bend, r * .8, r * 1.02, 16, White);
	const Placed f(s, FaceForward(s.at.Moved({r * .75, 0, high + r * 1.2})));
	s.Lathe({0, 0, 0}, {{r * 1.05, 0}, {r * 1.45, r * .35}, {r * 1.5, r * .45}, {r * 1.36, r * .45}, {r * .9, .02}}, 18, White); s.Lathe({0, 0, 0}, {{r * 1.0, r * .10}, {0, r * .10}}, 18, Made(Surface::Metal, 0xC23B2C, .5));
}

void Hatch(Shape &s, double x0, double x1, double half, double z, double high, const Paint &paint)
{
	const double t = .16;
	s.Box({x0 - t, -half - t, z - .1}, {x0, half + t, z + high}, paint, .03); s.Box({x1, -half - t, z - .1}, {x1 + t, half + t, z + high}, paint, .03);
	for (double k : {1.0, -1.0}) {
		s.Box({x0 - .02, std::min(k * half, k * (half + t)), z - .1}, {x1 + .02, std::max(k * half, k * (half + t)), z + high - .004}, paint, .03);
		for (double x = x0 + .8; x < x1; x += 1.6) s.Box({x - .05, std::min(k * (half + t - .02), k * (half + t + .14)), z}, {x + .05, std::max(k * (half + t - .02), k * (half + t + .14)), z + high * .8}, paint.Times(.9), .01);
		s.Bar({x0, k * (half + t + .02), z + high * .97}, {x1, k * (half + t + .02), z + high * .97}, .05, .05, 8, paint.Times(1.08));
	}
	s.Quad({x0 - .01, -half - .01, z + .06}, {x1 + .01, -half - .01, z + .06}, {x1 + .01, half + .01, z + .06}, {x0 - .01, half + .01, z + .06}, Dark);
}

void Winch(Shape &s, V3 at, double yaw, double size)
{
	const Placed p(s, s.at.Moved(at).Turned(yaw));
	const double q = size;
	s.Box({-.5 * q, -.7 * q, 0}, {.5 * q, .7 * q, .12 * q}, Grey, .02);
	for (double k : {-1.0, 1.0}) s.Box({-.22 * q, k * .55 * q - .05 * q, .1 * q}, {.22 * q, k * .55 * q + .05 * q, .75 * q}, colour::DeepGreen, .02);
	const Placed w(s, AlongY(s.at.Moved({0, 0, .5 * q})));
	s.Lathe({0, 0, -.5 * q}, {{.34 * q, 0}, {.34 * q, .06 * q}, {.20 * q, .08 * q}, {.20 * q, .92 * q}, {.34 * q, .94 * q}, {.34 * q, 1.0 * q}}, 18, Grey);
	for (int i = 0; i < 9; i++) s.Lathe({0, 0, (-.38 + i * .085) * q}, {{.20 * q, 0}, {.25 * q, .025 * q}, {.25 * q, .055 * q}, {.20 * q, .08 * q}}, 14, Rope);
	for (double k : {-1.0, 1.0}) s.Lathe({0, 0, k > 0 ? .58 * q : -.88 * q}, {{0, 0}, {.17 * q, .01 * q}, {.12 * q, .15 * q}, {.17 * q, .29 * q}, {0, .30 * q}}, 14, Grey);
}
void Bitts(Shape &s, V3 at, double yaw, double q)
{
	const Placed p(s, s.at.Moved(at).Turned(yaw));
	s.Box({-.45 * q, -.16 * q, 0}, {.45 * q, .16 * q, .07 * q}, Black, .015);
	for (double x : {-.25, .25}) s.Lathe({x * q, 0, .05 * q}, {{.10 * q, 0}, {.09 * q, .30 * q}, {.13 * q, .34 * q}, {.13 * q, .40 * q}, {0, .43 * q}}, 14, Black);
}

void Anchor(Shape &s, const Keel &keel, double x, double z, double q)
{
	for (double k : {1.0, -1.0}) {
		const V3 n = keel.Out(x, z, k);
		Frame f; f.o = s.at.At(keel.On(x, z, k, .04 * q)); f.z = s.at.Way(n); f.x = s.at.Way(Norm(Cross({0, 0, 1}, n))); f.y = Cross(f.z, f.x);
		const Placed p(s, f); // y is up, z looks out.
		s.Lathe({0, .35 * q, -.12 * q}, {{.34 * q, 0}, {.34 * q, .14 * q}, {.26 * q, .20 * q}, {.18 * q, .14 * q}}, 16, Black);
		s.Bar({0, .40 * q, .10 * q}, {0, -.65 * q, .10 * q}, .07 * q, .08 * q, 10, Black);
		const V3 arms[] = {{-.52 * q, -.18 * q, .14 * q}, {-.42 * q, -.50 * q, .12 * q}, {0, -.70 * q, .10 * q}, {.42 * q, -.50 * q, .12 * q}, {.52 * q, -.18 * q, .14 * q}};
		s.Tube(arms, .075 * q, .075 * q, 9, Black);
		for (double e : {-1.0, 1.0}) s.Beam({e * .52 * q, -.32 * q, .15 * q}, {e * .52 * q, .02 * q, .15 * q}, {1, 0, 0}, .20 * q, .06 * q, Black, .02);
	}
}

void DeckStairs(Shape &s, V3 low, V3 high, double wide, const Paint &paint)
{
	const V3 way = high - low, flat = Norm({way.x, way.y, 0}), side = Cross({0, 0, 1}, flat);
	const int n = std::max(2, static_cast<int>(std::lround(way.z / .24)));
	for (int i = 1; i <= n; i++) { const V3 p = low + way * ((i - .5) / n); s.Beam(p - side * (wide / 2), p + side * (wide / 2), flat, .26, .05, Teak, .008); }
	for (double k : {-1.0, 1.0}) { const V3 o = side * (k * wide / 2); s.Beam(low + o, high + o, side, .05, .22, paint, .008); s.Bar(low + o, low + o + V3{0, 0, .95}, .022, .022, 6, paint); s.Bar(high + o, high + o + V3{0, 0, .95}, .022, .022, 6, paint); s.Bar(low + o + V3{0, 0, .95}, high + o + V3{0, 0, .95}, .028, .028, 7, colour::Oak); }
}

void SeatedRow(Shape &s, V3 at, double half, double way, Random &r, double taken)
{
	Bench(s, at, half, way);
	constexpr uint32_t COATS[] = {0xC6503F, 0x3F6FA0, 0xE0B04A, 0x5C8A5A, 0x8C5A86, 0xEDE3CF, 0x4B5563, 0xD98A5A};
	const int seats = std::max(1, static_cast<int>(2 * half / .62));
	const Placed p(s, way > 0 ? s.at.Moved(at) : s.at.Moved(at).Turned(Pi));
	for (int i = 0; i < seats; i++) { const bool there = r.Chance(taken); const Paint coat = Made(Surface::Cloth, COATS[r.Below(8)], .85), hat = Made(Surface::Cloth, COATS[r.Below(8)], .85); const bool cap = r.Chance(.3); if (there) Person(s, {-.05, (i - (seats - 1) / 2.0) * .62, .42}, coat, hat, cap); }
}

void Tyres(Shape &s, const Keel &keel, double x0, double x1, double step, double z)
{
	for (double x = x0; x <= x1; x += step) for (double k : {1.0, -1.0}) {
		const double y = k * (keel.Half(x, z) + .10), e = keel.Edge(x);
		const Placed p(s, AlongY(s.at.Moved({x, y, z})));
		s.Lathe({0, 0, -.10}, {{.17, .02}, {.28, 0}, {.34, .05}, {.34, .15}, {.28, .20}, {.17, .18}, {.17, .02}}, 18, vehicle::Rubber);
		s.Bar({.3, 0, 0}, {std::max(.35, e - z), 0, -k * .03}, .015, .015, 5, Rope, false);
	}
}

void Pots(Shape &s, V3 at, int many, double step, Random &r)
{
	constexpr uint32_t PETALS[] = {0xD8433C, 0xF2C230, 0xF3B9CC, 0xF6F1E4, 0x8C6FC0};
	for (int i = 0; i < many; i++) {
		const V3 p = at + V3{i * step, 0, 0};
		s.Lathe(p, {{.11, 0}, {.15, .22}, {.17, .23}, {.17, .27}, {.13, .27}, {.13, .23}, {0, .23}}, 14, colour::Clay);
		const Paint petals = Made(Surface::Leaf, PETALS[r.Below(5)], .6);
		for (int j = 0; j < 9; j++) { const V3 q = p + V3{r.Around(.07), r.Around(.07), .24}, way = Norm({r.Around(.7), r.Around(.7), 1}); const double l = r.In(.16, .30); Leaf(s, q, way, {0, 1, .1}, l, .09, Vary(colour::Green, r, .15)); if (j % 2 == 0) Bloom(s, q + way * l, way, .085, petals); }
	}
}

} // namespace rv::art
