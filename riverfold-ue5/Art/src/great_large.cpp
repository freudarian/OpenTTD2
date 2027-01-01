// Riverfold: models of the three larger great works, in the five worlds: botanical garden, museum and observation tower. Not for the game itself. great.cpp puts them together.
#include "great_kit.h"
#include "rvart/great.h"

namespace rv::art {

namespace {

using namespace colour;
using namespace greatwork;

enum class Section : int { Main, Right, Left, Thing, Basin, Bed, Rows, Lawn };
/** A whole work in its own place on the plot. MakeLarge() cuts it into the pieces. */
struct Large {
	Shape &s; const int w; const Manner m; Random r{77};
	static V3 P(double t, double q, double z) { return {q * std::cos(t), q * std::sin(t), z}; }
	/** Pane with plants behind it: greener near the ground. */
	Paint Green_(double up) { Random &q = this->r; const double g = std::clamp(1.25 - up * 1.25 + q.Around(.4), 0.0, 1.0); Paint p = Made(Surface::Glass, 0x93C0CA, .12); const Paint l = Made(Surface::Glass, q.Chance(.5) ? 0x3F7A3C : 0x6C9C4C, .14); p.rgb = Mix(p.rgb, l.rgb, g * .85); return p; }
	/** Glass or net of a round house. */
	void Net(V3 mid, std::span<const Cut> c, int n, const Paint &bar, double thick, bool glass, int ribs = 1)
	{
		const double top = c.back().z;
		auto at = [&](size_t i, int k) { return mid + P(2 * Pi * k / n, c[i].r, c[i].z); };
		for (size_t i = 0; i + 1 < c.size(); i++) for (int k = 0; k < n; k++) {
			if (glass) { const Paint p = this->Green_(c[i].z / top); if (c[i + 1].r < .01) this->s.Tri(at(i, k), at(i, k + 1), at(i + 1, k), p); else this->s.Quad(at(i, k), at(i, k + 1), at(i + 1, k + 1), at(i + 1, k), p); }
			if (k % ribs == 0) this->s.Bar(at(i, k), at(i + 1, k), thick, thick, 6, bar, false);
			this->s.Bar(at(i, k), at(i, k + 1), thick * .8, thick * .8, 6, bar, false);
		}
	}
	/** Crossing rods: a woven net. */
	void Weave(V3 mid, std::span<const Cut> c, int n, const Paint &bar, double thick)
	{
		auto at = [&](size_t i, double k) { return mid + P(2 * Pi * k / n, c[i].r, c[i].z); };
		for (size_t i = 0; i + 1 < c.size(); i++) for (int k = 0; k < n; k++) { const double o = i % 2 * .5; this->s.Bar(at(i, k + o), at(i + 1, k + o + .5), thick, thick, 6, bar, false); this->s.Bar(at(i, k + o), at(i + 1, k + o - .5), thick, thick, 6, bar, false); }
		for (size_t i : {size_t{0}, c.size() - 1}) for (int k = 0; k < n; k++) this->s.Bar(at(i, k), at(i, k + 1), thick * 1.6, thick * 1.6, 6, bar, false);
	}
	/** A long glass house along y, with `line` from its foot to the ridge (x is half the width). */
	void Long(V3 mid, std::span<const V3> line, double length, int bays, const Paint &bar, double thick, bool ends, double yaw = 0)
	{
		Frame f; f.o = mid; const Placed placed(this->s, f.Turned(yaw)); const double top = line.back().z, w = length / bays;
		auto put = [&](V3 a, V3 b, V3 c, V3 d, const Paint &p, bool flip) { if (flip) this->s.Quad(d, c, b, a, p); else this->s.Quad(a, b, c, d, p); };
		for (double e : {-1.0, 1.0}) for (size_t i = 0; i + 1 < line.size(); i++) for (int k = 0; k <= bays; k++) {
			const double y = -length / 2 + k * w; const V3 a{e * line[i].x, y, line[i].z}, b{e * line[i + 1].x, y, line[i + 1].z}, d{0, w, 0};
			this->s.Bar(a, b, thick, thick, 6, bar, false);
			if (k < bays) { put(a, a + d, b + d, b, this->Green_(line[i].z / top), e < 0); this->s.Bar(a, a + d, thick * .8, thick * .8, 6, bar, false); }
		}
		this->s.Bar({0, -length / 2, top}, {0, length / 2, top}, thick * 2, thick * 2, 8, bar);
		if (ends) for (double e : {-1.0, 1.0}) {
			const double y = e * length / 2;
			for (size_t i = 0; i + 1 < line.size(); i++) put({-line[i].x, y, line[i].z}, {line[i].x, y, line[i].z}, {line[i + 1].x, y, line[i + 1].z}, {-line[i + 1].x, y, line[i + 1].z}, this->Green_(line[i].z / top), e > 0);
			const int n = static_cast<int>(line[0].x);
			for (int q = -n; q <= n; q++) { const double x = q * line[0].x / (n + .5); double z = 0; for (size_t i = 0; i + 1 < line.size(); i++) if (line[i].x >= std::abs(x) && line[i + 1].x <= std::abs(x)) { const double d = line[i].x - line[i + 1].x; z = d < 1e-6 ? line[i + 1].z : line[i].z + (line[i + 1].z - line[i].z) * (line[i].x - std::abs(x)) / d; } this->s.Bar({x, y, line[0].z}, {x, y, z}, thick, thick, 6, bar, false); }
			for (size_t i = 1; i + 1 < line.size(); i++) this->s.Bar({-line[i].x, y, line[i].z}, {line[i].x, y, line[i].z}, thick, thick, 6, bar, false);
		}
	}
	/** Wall with one arch, in y and z, standing at x = 0. */
	void Arch(const Frame &f, double wide, double high, double half, double spring, double thick, const Paint &p, int bow = -1)
	{
		const Placed placed(this->s, f); const int kind = bow < 0 ? this->w : bow; constexpr int N = 14;
		for (double k : {-1.0, 1.0}) this->s.Box({-thick / 2, k > 0 ? half : -wide / 2, 0}, {thick / 2, k > 0 ? wide / 2 : -half, high}, p, .01);
		for (int i = 0; i < N; i++) {
			const double a = -1 + 2.0 * i / N, b = a + 2.0 / N, za = spring + half * Bow(kind, a), zb = spring + half * Bow(kind, b), h = thick / 2;
			this->s.Quad({h, a * half, za}, {h, b * half, zb}, {h, b * half, high}, {h, a * half, high}, p); this->s.Quad({-h, b * half, zb}, {-h, a * half, za}, {-h, a * half, high}, {-h, b * half, high}, p);
			this->s.Quad({-h, a * half, za}, {-h, b * half, zb}, {h, b * half, zb}, {h, a * half, za}, p.Times(.9)); this->s.Quad({h, a * half, high}, {h, b * half, high}, {-h, b * half, high}, {-h, a * half, high}, p);
		}
	}
	Frame Ring(V3 mid, double t, double q) const { Frame f; f.o = mid; return f.Turned(t).Moved({q, 0, 0}); }
	/** Large flower. */
	void Flower(V3 at, double high, double size, const Paint &petal, double lean = 0)
	{
		const V3 head = at + V3{lean, lean * .6, high}; std::vector<V3> stem; for (int i = 0; i <= 8; i++) { const double t = i / 8.0; stem.push_back(at + V3{lean * t * t, lean * .6 * t * t, high * t}); }
		this->s.Tube(stem, size * .11, size * .08, 10, Made(Surface::Plain, 0x5DB36A, .45));
		for (double k : {.35, .6}) { const double t = k * 9; Leaf(this->s, at + V3{lean * k * k, lean * .6 * k * k, high * k}, Norm({std::cos(t), std::sin(t), .35}), {0, 0, 1}, size * 1.1, size * .5, Made(Surface::Plain, 0x6CC47A, .45)); }
		for (int i = 0; i < 9; i++) { const double t = 2 * Pi * i / 9; Frame f; f.o = this->s.at.At(head); const Placed one(this->s, f.Turned(t).Tipped(-.35).Moved({size * .62, 0, 0})); this->s.Blob({0, 0, 0}, {size * .48, size * .27, size * .10}, 14, petal); }
		this->s.Blob(head + V3{0, 0, size * .1}, {size * .36, size * .36, size * .26}, 18, Made(Surface::Plain, 0xF7C948, .4));
	}

	/* ---- Botanical garden, 110 x 80 m. ---- */
	void Bed(double x, double y, double dx, double dy, int look) ///< Flowers in rings or in rows.
	{
		const Paint hedge = this->w == 2 ? Made(Surface::Stone, 0xE6CFA4, .9) : this->w == 4 ? Made(Surface::Plain, 0xFFFDF6, .5) : Made(Surface::Leaf, 0x3F7038, .85);
		this->s.Box({x - dx / 2, y - dy / 2, 0}, {x + dx / 2, y + dy / 2, .14}, Made(Surface::Plain, this->w == 2 ? 0xC59A68 : 0x6A4C38, .95), .01);
		for (double k : {-1.0, 1.0}) { this->s.Box({x - dx / 2, y + k * dy / 2 - .3, 0}, {x + dx / 2, y + k * dy / 2 + .3, .6}, hedge, .08); this->s.Box({x + k * dx / 2 - .3, y - dy / 2, 0}, {x + k * dx / 2 + .3, y + dy / 2, .6}, hedge, .08); }
		constexpr uint32_t ALL[5][4] = {{0xD94A5A, 0xF6D25A, 0xF3ECF4, 0x8C63B8}, {0x8E6CC0, 0xF2EFE6, 0xE8B33C, 0x5E86C8}, {0xE0623C, 0xD93B78, 0xF2C14A, 0x6FA36A}, {0xF0562E, 0xE93E86, 0xFFC23A, 0x5FA84A}, {0xF27BA0, 0x5B8BD9, 0xF7C948, 0xFFFFFF}};
		for (double u = -dx / 2 + .8; u < dx / 2 - .5; u += .62) for (double v = -dy / 2 + .8; v < dy / 2 - .5; v += .62) {
			const double q = std::hypot(u / (dx / 2), v / (dy / 2)); const int c = look % 2 ? static_cast<int>(q * 4) : static_cast<int>(std::floor((v + 100) / 1.5)); const V3 foot{x + u + this->r.Around(.1), y + v + this->r.Around(.1), .12}; const double tall = this->r.In(.26, .42);
			/* A plant: leaves around it, and some blossoms that look up and outwards. */
			for (int i = 0; i < 5; i++) { const double t = i * 1.26 + this->r.Around(.4); Leaf(this->s, foot, Norm({std::cos(t), std::sin(t), .55}), {0, 0, 1}, .36, .16, Vary(Made(Surface::Leaf, 0x55853A, .8), this->r, .18)); }
			for (int i = 0; i < 4; i++) { const double t = i * 2.1 + this->r.Around(.5), q = i ? .2 : 0; Bloom(this->s, foot + V3{q * std::cos(t), q * std::sin(t), tall - .3 * q}, Norm({.5 * std::cos(t) * (i ? 1 : 0), .5 * std::sin(t) * (i ? 1 : 0), 1}), this->r.In(.17, .23), Vary(Made(Surface::Leaf, ALL[this->w][c & 3], .8), this->r, .14)); }
		}
	}
	void Basin() ///< With giant lily pads.
	{
		const Paint rim = this->w == 1 ? Made(Surface::Stone, 0x9B968E, .9) : this->w == 4 ? Made(Surface::Plain, 0xE9536F, .42) : this->w == 2 ? this->m.roof : this->m.base;
		this->s.Box({-10.5, -7, 0}, {10.5, 7, .12}, this->m.base, .01);
		{ std::vector<V3> edge; for (int i = 0; i <= 48; i++) { const double t = 2 * Pi * i / 48; edge.push_back({8.6 * std::cos(t), 5.6 * std::sin(t), .35}); } this->s.Tube(edge, .34, .34, 8, rim); for (int i = 0; i < 48; i++) this->s.Tri({0, 0, .3}, edge[i] + V3{0, 0, -.05}, edge[i + 1] + V3{0, 0, -.05}, Made(Surface::Glass, 0x4F9FB2, .06)); }
		for (int i = 0; i < 13; i++) { const double t = i * 2.4, q = .3 + .62 * (i % 5) / 5.0, size = this->r.In(.55, 1.05); const V3 p{7.4 * q * std::cos(t) + 1, 4.6 * q * std::sin(t), .34}; this->s.Lathe(p, {{size * .96, 0}, {size, .14}, {size * .9, .05}, {0, .05}}, 16, Vary(Made(Surface::Leaf, 0x6FA648, .7), this->r, .15)); if (i % 3 == 0) Bloom(this->s, p + V3{0, 0, .16}, {0, 0, 1}, .55, Made(Surface::Leaf, i % 2 ? 0xF3A8C0 : 0xFFF6E6, .7)); }
	}
	void Sundial()
	{
		const Paint stone = this->w == Dry ? this->m.roof : this->m.trim; this->s.Lathe({}, {{1.9, 0}, {1.9, .2}, {1.5, .22}, {1.5, .4}, {.55, .45}, {.36, .8}, {.34, 1.5}, {.9, 1.75}, {.9, 1.9}}, 20, stone);
		const V3 hand[] = {{0, -.55, 1.9}, {0, .6, 1.9}, {0, .6, 2.75}}; this->s.Plate(hand, -.03, .03, Brass); for (int i = 0; i < 12; i++) { const V3 p = P(i * Pi / 6, .74, 1.9); this->s.Box(p - V3{.05, .05, .01}, p + V3{.05, .05, .03}, Brass, .005); }
	}
	void Garden(Section part)
	{
		if (part == Section::Bed || part == Section::Rows) return this->Bed(0, 0, 8.6, 12, part == Section::Bed ? 1 : 0);
		if (part == Section::Basin) return this->Basin();
		const bool main = part == Section::Main, wing = part == Section::Right, end = part == Section::Left, thing = part == Section::Thing;
		constexpr double hx = 0; constexpr V3 mid{};
		switch (this->w) {
			case Mild: {
				const Paint iron = Made(Surface::Metal, 0xF2F0E6, .5), stone = this->m.base;
				if (thing) return this->Sundial();
				if (main) {
				this->s.Lathe(mid, {{13.6, 0}, {13.6, .9}, {13, 1}, {0, 1}}, 24, stone);
				const Cut hall[] = {{13, 1}, {13, 5}, {13, 9}, {12.6, 11}, {11.2, 13.2}, {8.8, 15.2}, {6, 16.8}, {3.6, 18}, {3.3, 20.6}, {2.9, 21.6}, {1.6, 22.8}, {.5, 23.8}, {0, 24.2}}; this->Net(mid, hall, 32, iron, .11, true);
				this->s.Lathe(mid + V3{0, 0, 9}, {{13.3, -.3}, {13.5, .1}, {13.1, .3}}, 32, iron); this->s.Lathe(mid + V3{0, 0, 24}, {{.25, 0}, {.5, .5}, {.1, 1}, {.08, 3}, {0, 3.4}}, 12, Brass);
				}
				std::vector<V3> bow{{7, 0, 1}, {7, 0, 5}}; for (int i = 1; i <= 8; i++) { const double t = i * Pi / 16; bow.push_back({7 * std::cos(t), 0, 5 + 5.4 * std::sin(t)}); }
				if (main) {this->s.Box({hx + 12, -3.4, 0}, {hx + 16, 3.4, 1}, stone, .05); std::vector<V3> porch{{3, 0, 1}, {3, 0, 4}}; for (int i = 1; i <= 6; i++) { const double t = i * Pi / 12; porch.push_back({3 * std::cos(t), 0, 4 + 2.8 * std::sin(t)}); } this->Long({hx + 14, 0, 0}, porch, 4, 3, iron, .10, true, Pi / 2); }
				{
					if (wing) { this->s.Box({-7.5, -8.5, 0}, {7.5, 9.5, 1}, stone, .05); this->Long({}, bow, 19, 10, iron, .09, false); }
					if (!end) break; const V3 e{}; this->s.Lathe(e, {{9.1, 0}, {9.1, .9}, {8.6, 1}, {0, 1}}, 20, stone); const Cut end[] = {{8.6, 1}, {8.6, 4}, {8.6, 7}, {8.1, 9}, {6.8, 11}, {4.6, 12.8}, {2.2, 14}, {1.9, 15.4}, {1, 16.4}, {0, 16.9}}; this->Net(e, end, 22, iron, .10, true); this->s.Lathe(e + V3{0, 0, 16.7}, {{.2, 0}, {.35, .4}, {.06, .8}, {0, 2.2}}, 10, Brass);
				}
				break;
			}
			case North: {
				const Paint wood = Made(Surface::Wood, 0xC58F55, .8), stone = Made(Surface::Stone, 0x8F8B84, .92);
				auto house = [&](double x, double y, double half, double wall, double top, double length, int bays, double yaw) { Frame f; f.o = {x, y, 0}; { const Placed p(this->s, f.Turned(yaw)); this->s.Box({-half - .3, -length / 2 - .3, 0}, {half + .3, length / 2 + .3, 1.4}, stone, .06); for (double e : {-1.0, 1.0}) { const V3 peak{0, e * (length / 2 + .2), top}; for (double k : {-1.0, 1.0}) this->s.Beam({k * (half + .9), peak.y + k * .05, wall - 1.1}, {k * -.7, peak.y + k * .05, top + .9}, {0, 1, 0}, .35, .55, wood, .03); } }
					std::vector<V3> line{{half, 0, 1.4}, {half, 0, wall}}; for (int i = 1; i <= 5; i++) line.push_back({half * (1 - i / 5.0), 0, wall + (top - wall) * i / 5}); this->Long({x, y, 0}, line, length, bays, wood, .15, true, yaw); };
				if (main) house(0, 0, 9, 7, 24, 26, 9, Pi / 2);
				if (wing) house(0, 0, 7, 5, 14.5, 23, 9, 0);
				if (end) house(0, 0, 6.5, 6, 17.5, 20, 7, Pi / 2);
				if (!thing) break;
				this->s.Box({-3, -5, 0}, {3, 5, 5}, Made(Surface::Wood, 0xA5432F, .85), .05); for (double k : {-1.0, 1.0}) { this->s.Bar({0, k * 3, 0}, {0, k * 3, 17}, 1, .7, 16, Made(Surface::Brick, 0xA5533F, .9)); this->s.Lathe({0, k * 3, 16.6}, {{.9, 0}, {1, .4}, {.6, .9}}, 16, stone); }
				break;
			}
			case Dry: {
				const Paint sand = Made(Surface::Stone, 0xEBCF9E, .92), white = Made(Surface::Plaster, 0xF8EFDC, .9), blue = this->m.roof;
				auto shade = [&](V3 at, double R, double drum, int n) {
					for (int i = 0; i < n; i++) this->Arch(this->Ring(at, 2 * Pi * (i + .5) / n, R * std::cos(Pi / n)), 2 * R * std::sin(Pi / n) + .1, drum, R * std::sin(Pi / n) * .72, drum * .45, .7, sand);
					this->s.Lathe(at + V3{0, 0, drum}, {{R + .3, -.2}, {R + .5, .15}, {R + .5, .5}, {R - .1, .7}}, n * 2, blue);
					std::vector<Cut> c; for (int i = 0; i <= 11; i++) { const double t = i / 11.0 * .96; c.push_back({R * .97 * std::pow(std::cos(t * Pi / 2), .8), drum + .6 + R * 1.02 * std::sin(t * Pi / 2)}); } this->Weave(at, c, n * 2, white, R * .011 + .06);
					const double top = drum + .6 + R * 1.02; this->s.Lathe(at + V3{0, 0, top - .25}, {{R * .16, -.2}, {R * .17, .1}, {R * .12, R * .09}, {R * .02, R * .13}, {R * .03, R * .2}, {0, R * .34}}, 18, blue);
					this->s.Lathe(at, {{R + .6, 0}, {R + .6, .3}, {0, .3}}, n * 2, white);
				};
				if (thing) return this->Sundial();
				if (main) shade({}, 14, 8, 16); else if (wing) shade({}, 8.4, 5.5, 12); else shade({}, 7, 4.5, 10);
				break;
			}
			case Wet: {
				const Paint cane = Made(Surface::Wood, 0xCFA65C, .8), straw = Made(Surface::Wood, 0xB08F55, .97);
				auto nest = [&](V3 at, double R, double high, int n) {
					std::vector<Cut> c; for (int i = 0; i <= 10; i++) { const double t = i / 10.0; c.push_back({R * (std::pow(std::cos(t * Pi / 2 * .86), .7)), .2 + high * std::sin(t * Pi / 2 * .86) / std::sin(Pi / 2 * .86)}); } this->Weave(at, c, n, cane, .15); this->Weave(at, c, n / 2, cane.Times(.8), .22);
					for (int layer = 0; layer < 3; layer++) { const double q = R * (.56 - layer * .16), z = high * (.86 + layer * .13); this->s.Lathe(at, {{q, z - .8}, {q + .15, z - .5}, {q * .45, z + high * .13}, {.1, z + high * .2}}, 20, straw.Times(1 + .08 * (layer % 2))); } this->s.Blob(at + V3{0, 0, high * 1.34}, {.5, .5, .8}, 12, this->m.accent);
				};
				if (main) nest({}, 15, 19, 26);
				if (wing) nest({}, 11, 13.5, 20);
				if (end) { /* A hut on a tree trunk, where the walk between the crowns begins. */
					const Paint plank = Made(Surface::Wood, 0x9E7B4F, .9); this->s.Bar({}, {0, 0, 7}, .9, .7, 14, this->m.frame); for (int i = 0; i < 6; i++) this->s.Bar(P(i * Pi / 3, .6, 4), P(i * Pi / 3, 2.7, 6.9), .2, .16, 8, this->m.frame);
					this->s.Lathe({0, 0, 6.9}, {{3.2, 0}, {3.2, .25}, {0, .25}}, 16, plank); for (int i = 0; i < 8; i++) this->s.Bar(P(i * Pi / 4, 2.8, 7.1), P(i * Pi / 4, 2.8, 10), .12, .1, 8, cane); this->s.Lathe({0, 0, 9.6}, {{3.9, -.2}, {4, .1}, {1.9, 1.7}, {.1, 3.4}}, 18, straw); this->s.Blob({0, 0, 13}, {.35, .35, .55}, 10, this->m.accent);
					for (int i = 0; i < 26; i++) { const double t = i * .32, z = (i + 1) * 7.0 / 26; this->s.Beam(P(t, 3.3, z), P(t, 4.9, z), P(t + Pi / 2, 1, 0), .9, .12, plank, .02); if (i % 3 == 0) this->s.Bar(P(t, 4.8, z < 1 ? 0 : z - 1), P(t, 4.8, z + 1.1), .07, .07, 6, cane); }
				}
				if (!thing) break;
				/* A walk between the crowns. */
				auto way = [&](double t) { return V3{2 + 13 * std::cos(t), 46 * std::sin(t), 7.2 + .8 * std::sin(5 * t)}; }; constexpr int N = 90;
				for (int i = 0; i < N; i++) { const double a = -1.45 + 2.9 * i / N, b = a + 2.9 / N; const V3 p = way(a), q = way(b), side = Norm(Cross(q - p, {0, 0, 1})); this->s.Beam(p, p + (q - p) * .92, side, 2, .14, Made(Surface::Wood, 0x9E7B4F, .9), .02); for (double k : {-1.0, 1.0}) { this->s.Bar(p + side * k + V3{0, 0, 1.1}, q + side * k + V3{0, 0, 1.1}, .05, .05, 6, cane, false); if (i % 3 == 0) this->s.Bar(p + side * k, p + side * k + V3{0, 0, 1.15}, .06, .06, 6, cane); } if (i % 9 == 4) { this->s.Bar({p.x, p.y, 0}, p, .3, .22, 10, this->m.frame); for (double k : {-1.0, 1.0}) this->s.Bar({p.x, p.y, p.z - 2.5}, p + side * k * .9, .12, .1, 8, this->m.frame); } }
				break;
			}
			default: {
				const Paint pot = Made(Surface::Plain, 0xFFFFFF, .42, true); ///< Each has its own colour.
				constexpr double R[] = {9.5, 7, 6}, H[] = {15, 11, 9}; (void)hx;
				const Paint petals[] = {Made(Surface::Plain, 0xF27BA0, .42), this->m.trim, Sweet(3), this->m.roof, Sweet(4)};
				if (!thing) {
					const int i = static_cast<int>(part); const V3 at = mid; const double q = R[i], h = H[i];
					this->s.Lathe(at, {{q * .72, 0}, {q * .95, h * .78}}, 36, pot); this->s.Lathe(at + V3{0, 0, h * .78}, {{q * .95, 0}, {q * 1.12, .02}, {q * 1.15, h * .22}, {q * 1.0, h * .22}, {q * .98, h * .14}, {0, h * .14}}, 36, pot.Times(.97)); this->s.Lathe(at + V3{0, 0, h * .30}, {{q * .805, 0}, {q * .835, h * .07}}, 36, this->m.trim);
					this->s.Blob(at + V3{0, 0, h * .9}, {q * .97, q * .97, q * .22}, 24, Made(Surface::Plain, 0x7B5140, .9));
					for (int k = 0; k < 7; k++) { const double t = (k - 3) * .5; const Frame f = this->Ring(at + V3{0, 0, h * .56}, t, q * .885); const Placed w_(this->s, f); this->s.Bar({-.3, 0, 0}, {.22, 0, 0}, q * .15, q * .15, 20, this->m.trim); this->s.Bar({0, 0, 0}, {.27, 0, 0}, q * .11, q * .11, 20, Glow.Times(.8)); }
					{ const Placed door(this->s, this->Ring(at, 0, q * .74)); this->s.Box({-.5, -1.3, 0}, {.5, 1.3, 2.4}, this->m.trim, .1); this->s.Bar({-.5, 0, 2.4}, {.48, 0, 2.4}, 1.3, 1.3, 24, this->m.trim); this->s.Box({0, -.95, 0}, {.58, .95, 2.4}, this->m.accent, .05); this->s.Bar({0, 0, 2.4}, {.56, 0, 2.4}, .95, .95, 24, this->m.accent); }
					this->Flower(at + V3{0, 0, h * .9}, h * .85, q * 1.05, petals[i], i == 1 ? 1.2 : 0); if (i == 0) for (double k : {-1.0, 1.0}) this->Flower(at + V3{k * 1.5, k * 5, h * .9}, h * .5, 4, petals[k > 0 ? 3 : 4], k);
				}
				if (!thing) break;
				/* A watering can as large as a house. */
				const Paint tin = this->m.frame; const V3 c{}; this->s.Lathe(c, {{4.2, 0}, {4.3, .3}, {3.6, 6.6}, {3.8, 7}, {3.4, 7.1}, {3.2, 6}, {0, 6}}, 30, tin); this->s.Lathe(c + V3{0, 0, 3}, {{4.0, 0}, {3.92, .8}}, 30, this->m.ridge);
				{ const V3 spout[] = {c + V3{-3, 0, 1.6}, c + V3{-6, -.4, 4}, c + V3{-8.5, -1, 8}, c + V3{-10.4, -1.4, 9.4}}; this->s.Tube(spout, .9, .5, 14, tin); this->s.Bar(spout[3], spout[3] + V3{-1.5, -.3, .9}, .5, 1.5, 20, this->m.ridge); const V3 ear[] = {c + V3{3.7, 0, 6}, c + V3{6.6, 0, 6.4}, c + V3{7, 0, 3.4}, c + V3{4.1, 0, 1.4}}; this->s.Tube(ear, .4, .4, 12, this->m.roof); const V3 grip[] = {c + V3{-3, 0, 7}, c + V3{-1.6, 0, 10}, c + V3{1.6, 0, 10}, c + V3{3, 0, 7}}; this->s.Tube(grip, .4, .4, 12, this->m.roof); }
				break;
			}
		}
	}

	/* ---- Museum, 90 x 60 m. ---- */
	void Stand_(double x, double y, double wide, double deep, double high, const Paint &p) { this->s.Box({x - deep / 2, y - wide / 2, 0}, {x + deep / 2, y + wide / 2, high}, p, .05); this->s.Box({x - deep / 2 - .2, y - wide / 2 - .2, high - .25}, {x + deep / 2 + .2, y + wide / 2 + .2, high + .03}, p.Times(1.08), .04); }
	void Steps(double x, double wide, double high, const Paint &p) { const int n = static_cast<int>(high / .25); for (int i = 0; i < n; i++) this->s.Box({x - .5, -wide / 2 + i * .03, i * .25}, {x + (n - i) * .55, wide / 2 - i * .03, (i + 1) * .25}, p.Times(i % 2 ? 1 : .96), .02); }
	void Museum(Section part)
	{
		const bool main = part == Section::Main, thing = part == Section::Thing; const double side = part == Section::Right ? 1 : -1; ///< Right is where y is large.
		switch (this->w) {
			case Mild: {
				const Paint stone = Limestone, dark = Made(Surface::Glass, 0x35525F, .1), lead = this->m.ridge, glass = Made(Surface::Glass, 0x9CC4CE, .1);
				if (thing) return this->Dinosaur();
				if (!main) { const double k = side; this->s.Box({-26, k > 0 ? 12.0 : -39.0, 0}, {8, k > 0 ? 39.0 : -12.0, 2}, this->m.base, .05); this->s.Box({-26.2, k > 0 ? 12.0 : -39.2, 1.75}, {8.2, k > 0 ? 39.2 : -12.0, 2.03}, this->m.base.Times(1.08), .04);
					/* A long wing with pillars and tall windows, and a house of glass on it. */
					const double a = k > 0 ? 12 : -38, b = k > 0 ? 38 : -12; this->s.Box({-25, a, 2}, {6, b, 12.4}, stone.Times(.96), .05);
					auto front = [&](const Frame &f, double wide, int n) { const Placed p(this->s, f); for (int i = 0; i < n; i++) { const double y = -wide / 2 + (i + .5) * wide / n; Opening(this->s, this->m, y, 3.2, 1.05, 8.2, 3, dark); } for (int i = 0; i <= n; i++) { const double y = -wide / 2 + i * wide / n; this->s.Bar({.35, y, 2.5}, {.35, y, 10.9}, .48, .40, 16, stone); this->s.Box({-.1, y - .6, 2}, {1, y + .6, 2.55}, stone, .04); this->s.Box({-.1, y - .58, 10.85}, {.95, y + .58, 11.3}, stone, .04); } this->s.Box({-.3, -wide / 2 - .4, 11.3}, {1.1, wide / 2 + .4, 12.5}, stone, .04); this->s.Box({-.3, -wide / 2 - .6, 12.5}, {1.5, wide / 2 + .6, 12.9}, stone.Times(1.06), .04); for (int i = 0; i < n * 5; i++) { const double y = -wide / 2 + (i + .5) * wide / n / 5; this->s.Box({1.05, y - .16, 12.2}, {1.35, y + .16, 12.5}, stone, .01); } };
					Frame f; f.o = {6, (a + b) / 2, 0}; front(f, 26, 6); f.o = {-9.5, k * 38, 0}; front(f.Turned(k * Pi / 2), 31, 7);
					std::vector<V3> line{{6, 0, 13}, {6, 0, 14.2}, {3, 0, 16.1}, {0, 0, 18}}; const Paint frame = lead; for (double e : {-1.0, 1.0}) for (int i = 0; i < 12; i++) { const double y0 = (a + b) / 2 - 11 + i * 22.0 / 12, y1 = y0 + 22.0 / 12; const V3 o{-9.5, 0, 0}; for (size_t q = 0; q + 1 < line.size(); q++) { const V3 p0 = o + V3{e * line[q].x, y0, line[q].z}, p1 = o + V3{e * line[q + 1].x, y0, line[q + 1].z}, d{0, y1 - y0, 0}; if (e > 0) this->s.Quad(p0, p0 + d, p1 + d, p1, Vary(glass, this->r, .15)); else this->s.Quad(p1, p1 + d, p0 + d, p0, Vary(glass, this->r, .15)); this->s.Bar(p0, p1, .1, .1, 6, frame, false); this->s.Bar(p0, p0 + d, .09, .09, 6, frame, false); } }
					const V3 gable[] = {{0, -6, 13}, {0, 6, 13}, {0, 6, 14.2}, {0, 0, 18}, {0, -6, 14.2}}; for (double e : {-1.0, 1.0}) { Frame g; g.o = {-9.5, (a + b) / 2 + e * 11, 0}; const Placed p(this->s, g.Turned(Pi / 2)); this->s.Plate(gable, -.1, .1, stone); }
					this->s.Box({-25.6, a - .5, 12.9}, {6, b + .5, 13.05}, lead.Times(.8), .02); break;
				}
				/* The temple front. */
				this->s.Box({-26, -12, 0}, {8, 12, 2}, this->m.base, .05); this->s.Box({-25, -12, 2}, {7, 12, 14}, stone, .05); this->Steps(13.6, 24, 2, this->m.base); this->s.Box({6, -12.6, 0}, {14, 12.6, 2.2}, this->m.base, .05);
				for (int i = 0; i < 8; i++) for (int row = 0; row < 2; row++) { const double y = -11 + i * 22.0 / 7; if (row && i != 0 && i != 7) continue; const V3 f{row ? 9.4 : 12.8, y, 2.2}; this->s.Lathe(f, {{.98, 0}, {.98, .25}, {.8, .5}, {.82, 3}, {.66, 10.2}, {.72, 10.3}, {1.0, 10.9}}, 20, stone.Times(1.04)); this->s.Box({f.x - 1, y - 1, 13.1}, {f.x + 1, y + 1, 13.5}, stone, .04); }
				for (int d = 0; d < 3; d++) { Frame f; f.o = {7, (d - 1) * 6.3, 0}; const Placed p(this->s, f); Opening(this->s, this->m, 0, 2.2, 1.5, 7.6, 3, dark); this->s.Box({.1, -1.3, 2.2}, {.25, 1.3, 5.4}, this->m.accent, .03); }
				{ this->s.Box({-25, -12.6, 13.5}, {14, 12.6, 14.8}, stone, .05); const V3 face[] = {{0, -13, 14.8}, {0, 13, 14.8}, {0, 0, 20}}; this->s.Plate(face, 6, 13.2, stone.Times(.92)); for (double k : {-1.0, 1.0}) { this->s.Beam({13.4, k * 13.4, 14.75}, {13.4, 0, 20.2}, {1, 0, 0}, 1.5, .55, stone.Times(1.06), .04); this->s.Beam({3.4, k * 13.3, 14.9}, {3.4, -k * .1, 20.35}, {1, 0, 0}, 20.4, .25, lead, .03); } this->s.Box({12.9, -13.4, 14.5}, {14.2, 13.4, 15}, stone.Times(1.06), .04);
					this->s.Bar({13, 0, 17}, {13.5, 0, 17}, 1.25, 1.25, 28, Brass); this->s.Bar({13.2, 0, 17}, {13.56, 0, 17}, .95, .95, 28, lead); for (int i = -4; i <= 4; i++) if (i) { const double y = i * 1.9, h = 3.3 - std::abs(i) * .55; this->s.Blob({13.4, y, 15 + h * .4}, {.4, .5, h * .4}, 10, stone.Times(1.1)); this->s.Blob({13.45, y, 15 + h * .86}, {.3, .3, .34}, 10, stone.Times(1.1)); } }
				/* A flat dome of glass on a ring of windows. */
				this->s.Lathe({-10, 0, 14.5}, {{9.6, 0}, {9.6, .8}, {9.2, .9}, {9.2, 5}, {9.9, 5.2}, {9.9, 5.8}, {9, 6}}, 40, stone); for (int i = 0; i < 20; i++) { const Placed p(this->s, this->Ring({-10, 0, 14.5}, 2 * Pi * i / 20, 9.12)); this->s.Box({0, -.8, 1.4}, {.16, .8, 4.3}, dark, .02); }
				{ const Cut c[] = {{9.1, 0}, {8.6, 1.7}, {7.3, 3.4}, {5.2, 4.9}, {2.6, 5.8}, {1.6, 6}}; const V3 o{-10, 0, 20.4}; for (size_t i = 0; i + 1 < std::size(c); i++) for (int k = 0; k < 32; k++) { auto at = [&](size_t q, int n) { return o + P(2 * Pi * n / 32, c[q].r, c[q].z); }; this->s.Quad(at(i, k), at(i, k + 1), at(i + 1, k + 1), at(i + 1, k), k % 4 == 0 ? lead : Vary(glass, this->r, .12)); this->s.Bar(at(i, k), at(i + 1, k), .09, .09, 6, lead, false); this->s.Bar(at(i, k), at(i, k + 1), .08, .08, 6, lead, false); } this->s.Lathe(o + V3{0, 0, 5.9}, {{1.9, 0}, {1.9, 1.6}, {2.2, 1.7}, {1, 2.6}, {.1, 3}, {.08, 4.6}, {0, 4.8}}, 20, lead); }
				break;
			}
			case North: {
				const Paint tar = Made(Surface::Wood, 0x5B3E2C, .88), shingle = Made(Surface::Wood, 0x54585A, .9), red = Made(Surface::Wood, 0xA5432F, .85), pale = Made(Surface::Wood, 0xD9AE74, .8), stone = Made(Surface::Stone, 0x9B968E, .92), glass = Made(Surface::Glass, 0x5E8796, .1);
				/* Three halls like ships that lie with their keels up. */
				auto hall = [&](double y, double half, double top, double back, double front) {
					auto edge = [&](double t) { return V3{0, half * std::pow(1 - t, .74) * (1 + .18 * std::sin(t * Pi)), 1.6 + (top - 1.6) * t}; };
					auto lift = [&](double x) { const double u = (x - (back + front) / 2) / ((front - back) / 2); return 1 + .16 * u * u * u * u + .03 * u * u; };
					constexpr int ROWS = 18, COLS = 16; this->s.Box({back - .4, y - half - .7, 0}, {front + .4, y + half + .7, 1.7}, stone, .08);
					auto at = [&](int c, int q, double e, double up) { const double x = back + (front - back) * c / COLS; const V3 p = edge(static_cast<double>(q) / ROWS); return V3{x, y + e * (p.y + up), 1.6 + (p.z - 1.6) * lift(x) + up * .4}; };
					for (double e : {-1.0, 1.0}) for (int c = 0; c < COLS; c++) for (int q = 0; q < ROWS; q++) { const Paint p = Vary(q < 4 ? tar : shingle, this->r, .12); const V3 a = at(c, q, e, .22), b = at(c + 1, q, e, .22), d = at(c, q + 1, e, .05), f = at(c + 1, q + 1, e, .05); if (e > 0) { this->s.Quad(b, a, d, f, p); this->s.Quad(at(c + 1, q, e, .05), at(c, q, e, .05), a, b, p.Times(.7)); } else { this->s.Quad(a, b, f, d, p); this->s.Quad(at(c, q, e, .05), at(c + 1, q, e, .05), b, a, p.Times(.7)); } }
					/* Ends of glass between timbers, and a beam that rises to a curl. */
					for (double end : {-1.0, 1.0}) {
						const int c = end > 0 ? COLS : 0; const double x = end > 0 ? front : back;
						for (int q = 0; q < ROWS; q++) { const V3 a = at(c, q, -1, 0), b = at(c, q, 1, 0), d = at(c, q + 1, 1, 0), f = at(c, q + 1, -1, 0); const V3 in{-end * .5, 0, 0}; const Paint p = q < 3 ? red : glass; if (end > 0) this->s.Quad(a + in, b + in, d + in, f + in, p); else this->s.Quad(f + in, d + in, b + in, a + in, p); for (double e : {-1.0, 1.0}) this->s.Beam(at(c, q, e, .1), at(c, q + 1, e, .1), {1, 0, 0}, 1.3, .7, pale, .03); if (q % 3 == 0) this->s.Bar(a + in, b + in, .16, .16, 8, pale); }
						for (int i = -3; i <= 3; i++) { const double v = i * half / 3.9; double z = 1.6; for (int q = 0; q < ROWS; q++) if (at(c, q, 1, 0).y - y >= std::abs(v)) z = at(c, q, 1, 0).z; this->s.Box({x - end * .5 - .14, y + v - .14, 1.6}, {x - end * .5 + .14, y + v + .14, z}, pale, .02); }
						std::vector<V3> curl; const double z = at(c, ROWS, 1, 0).z; for (int i = 0; i <= 14; i++) { const double t = i / 14.0, a = -Pi / 2 + t * 4.4, q = 1.9 * (1 - t * .62); curl.push_back({x + end * (1.1 + q * std::cos(a)), y, z + 1.9 + q * std::sin(a)}); } curl.insert(curl.begin(), {x - end * 3, y, z - .1}); this->s.Tube(curl, .42, .2, 10, pale);
					}
					for (int c = 0; c < COLS; c++) this->s.Beam(at(c, ROWS, 1, 0) + V3{0, 0, .1}, at(c + 1, ROWS, 1, 0) + V3{0, 0, .1}, {0, 1, 0}, .7, .5, pale, .03);
					{ Frame f; f.o = {front - .45, y, 0}; const Placed p(this->s, f); this->s.Box({0, -2.4, 1.6}, {.7, 2.4, 5.4}, pale, .05); this->s.Box({.3, -1.9, 1.6}, {.85, 1.9, 4.9}, Made(Surface::Plain, 0x2F5F73, .5), .04); this->s.Box({0, -3.2, 5.4}, {2.4, 3.2, 5.8}, shingle, .04); }
				};
				if (main) { hall(0, 11.5, 22, -26, 13); this->Steps(13, 9, 1.5, stone); break; }
				if (!thing) { const double k = side; hall(k * 27, 9, 16.5, -24, 7); this->s.Box({-20, k > 0 ? 10.0 : -20.0, 0}, {1, k > 0 ? 20.0 : -10.0, 5.4}, red, .05); this->s.Box({-20.5, k > 0 ? 10.0 : -20.0, 5.4}, {1.6, k > 0 ? 20.0 : -10.0, 5.9}, pale, .05); for (int i = 0; i < 5; i++) this->s.Box({.9, k * (12 + i * 1.5) - .5, 1}, {1.12, k * (12 + i * 1.5) + .5, 4.4}, glass, .02); break; }
				/* An old ship on stones. */
				{ Frame f; f.o = {0, 0, 1.9}; const Placed p(this->s, f.Turned(Pi / 2)); constexpr int N = 20; auto rib = [&](double u, double a) { const double w_ = 2.1 * std::pow(std::max(0.0, 1 - u * u), .6), z = 2.0 * std::pow(std::abs(u), 3) + .2; return V3{u * 9, w_ * std::sin(a), z + 1.3 - 1.5 * std::cos(a) * (1 - .6 * u * u)}; };
					for (int i = 0; i < N; i++) { const double u = .98 * (-1 + 2.0 * i / N), v = u + 1.96 / N; for (int k = 0; k < 8; k++) { const double a = -1.5 + k * 3.0 / 8, b = a + 3.0 / 8; const Paint c = k % 2 ? tar : tar.Times(1.35); this->s.Quad(rib(u, a), rib(u, b), rib(v, b), rib(v, a), c); this->s.Quad(rib(v, a), rib(v, b), rib(u, b), rib(u, a), c.Times(1.2)); } }
					for (double k : {-1.0, 1.0}) { std::vector<V3> q; for (int i = 0; i <= 12; i++) { const double t = i / 12.0, a = -1 + t * 4.6; q.push_back({k * (9 + 1.1 * std::cos(a) * (1 - t * .6)), 0, 4.6 + t * 1.2 + 1.1 * (1 - t * .6) * std::sin(a)}); } q.insert(q.begin(), {k * 8.6, 0, 2}); this->s.Tube(q, .22, .1, 8, pale); for (int i = 0; i < 9; i++) { const double x = -5.6 + i * 1.4; const V3 c = rib(x / 9, k * 1.35); this->s.Bar(c + V3{0, k * .02, .2}, c + V3{0, k * .18, .2}, .6, .6, 16, i % 2 ? this->m.ridge : Brass); } }
					this->s.Bar({0, 0, .4}, {0, 0, 11}, .18, .12, 10, pale); this->s.Bar({0, -4, 9.6}, {0, 4, 9.6}, .1, .1, 8, pale); for (int i = 0; i < 8; i++) { const double y0 = -3.8 + i * .95; this->s.Quad({.25, y0, 3.6}, {.25, y0 + .95, 3.6}, {.05, y0 + .95, 9.5}, {.05, y0, 9.5}, Made(Surface::Cloth, i % 2 ? 0xF1E8D4 : 0xB5432F, .9)); this->s.Quad({.05, y0, 9.5}, {.05, y0 + .95, 9.5}, {.25, y0 + .95, 3.6}, {.25, y0, 3.6}, Made(Surface::Cloth, i % 2 ? 0xF1E8D4 : 0xB5432F, .9)); } }
				for (double x : {-5.0, 0.0, 5.0}) this->s.Box({-1.5, x - .6, 0}, {1.5, x + .6, 1.9}, stone, .15);
				break;
			}
			case Dry: {
				const Paint sand = Made(Surface::Stone, 0xDFB27A, .93), pale = Made(Surface::Plaster, 0xF0D3A2, .93), rose = Made(Surface::Stone, 0xD8A374, .93), blue = this->m.roof, dark = Made(Surface::Glass, 0x35525F, .1);
				if (thing) { /* A sphere of the stars. */
				{ const V3 c{0, 0, 5.2}; this->s.Lathe({c.x, c.y, 0}, {{2.4, 0}, {2.4, .5}, {1.1, .8}, {.6, 1.8}}, 20, rose); for (int q = 0; q < 4; q++) { std::vector<V3> ring; for (int i = 0; i <= 40; i++) { const double t = 2 * Pi * i / 40; const V3 o = q < 3 ? V3{3.5 * std::cos(t) * std::cos(q * 1.05), 3.5 * std::cos(t) * std::sin(q * 1.05), 3.5 * std::sin(t)} : V3{3.7 * std::cos(t), 3.7 * std::sin(t), 1.5 * std::cos(t)}; ring.push_back(c + o); } this->s.Tube(ring, q == 3 ? .22 : .13, q == 3 ? .22 : .13, 8, Brass); } this->s.Blob(c, {1, 1, 1}, 18, blue); this->s.Bar(c + V3{-1.6, 0, -4}, c + V3{1.6, 0, 4}, .07, .07, 8, Brass); }
				break; }
				/* Blocks that turn and grow smaller, with a lantern on top. The lowest one and its arches are in the pieces beside the middle. */
				struct Block { double x, y, hx, hy, z0, z1, yaw; }; const Block all[] = {{-8, 0, 18, 37, 0, 9, 0}, {-9, 0, 15, 24, 9, 16.5, 0}, {-9, 0, 12.6, 12.6, 16.5, 23.5, Pi / 4}, {-9, 0, 10, 10, 23.5, 29.5, 0}};
				int level = 0;
				for (const Block &b : all) {
					if ((level == 0) == main) { level++; continue; }
					Frame f; f.o = {b.x, b.y, 0}; const Placed p(this->s, f.Turned(b.yaw)); const Paint c = level % 2 ? pale : sand; this->s.Box({-b.hx, -b.hy, b.z0}, {b.hx, b.hy, b.z1}, c, .08);
					for (int side = 0; side < 4; side++) {
						const double away = side % 2 ? b.hy : b.hx, half = side % 2 ? b.hx : b.hy; const Frame g = this->s.at.Turned(side * Pi / 2).Moved({away, 0, 0}); const Placed q(this->s, g);
						this->s.Box({-.2, -half - .3, b.z1 - .9}, {.35, half + .3, b.z1 + .9}, c.Times(1.06), .05); const int n = static_cast<int>(half * 2 / 1.5); for (int i = 0; i < n; i++) { const double y = -half + (i + .5) * 2 * half / n; this->s.Box({-.2, y - .42, b.z1 + .85}, {.3, y + .42, b.z1 + 1.6}, c.Times(1.06), .04); this->s.Box({-.2, y - .2, b.z1 + 1.55}, {.3, y + .2, b.z1 + 2.0}, c.Times(1.06), .03); Frame t = this->s.at.Moved({.35, y, b.z1 - .05}); const Placed tile(this->s, t.Rolled(Pi / 4)); this->s.Box({-.02, -.3, -.3}, {.06, .3, .3}, i % 2 ? blue : this->m.accent, .01); }
						if (level == 0 && side == 0) continue;
						const int w_ = std::max(2, static_cast<int>(half * 2 / 4.2)); for (int i = 0; i < w_; i++) { const double y = -half + (i + .5) * 2 * half / w_; Opening(this->s, this->m, y, b.z0 + 1.7, .8, b.z0 + 1.7 + (b.z1 - b.z0) * .36, 3, dark); }
					}
					level++;
				}
				for (int i = 0; i < 13; i++) { const double y = -34.2 + i * 5.7; if ((i == 6) != main) continue; Frame f; f.o = {14.2, y, 0}; this->Arch(f, 5.72, i == 6 ? 12.5 : 9.4, i == 6 ? 2.0 : 1.85, i == 6 ? 5 : 3.6, .9, i == 6 ? blue : pale); this->s.Box({9.6, y - 2.86, 0}, {10.1, y + 2.86, 9}, rose.Times(.55), .02); }
				if (!main) { this->s.Box({9.5, -37, 9.2}, {14.4, -2.85, 9.6}, pale, .03); this->s.Box({9.5, 2.85, 9.2}, {14.4, 37, 9.6}, pale, .03); break; }
				/* A long pool before the door. */ this->s.Box({16.5, -2.4, 0}, {28.5, 2.4, .5}, blue, .05); this->s.Box({17, -1.9, .45}, {28, 1.9, .53}, Made(Surface::Glass, 0x4F9FB2, .06), .01);
				{ Frame f; f.o = {14.9, 0, 0}; const Placed p(this->s, f); for (int i = 0; i < 9; i++) for (int k = 0; k < 3; k++) { const double y = -2.4 + i * .6, z = 10.2 + k * .6; Frame t = this->s.at.Moved({-.24, y, z}); const Placed q(this->s, t.Rolled(Pi / 4)); this->s.Box({0, -.2, -.2}, {.06, .2, .2}, (i + k) % 2 ? Brass : this->m.trim, .01); } }
				{ Frame f; f.o = {-9, 0, 0}; const Placed p(this->s, f); this->s.Lathe({0, 0, 29.5}, {{7.4, 0}, {7.4, .6}, {6.9, .8}, {6.9, 3}, {7.3, 3.2}, {7.3, 3.6}}, 8, pale); for (int i = 0; i < 8; i++) { const Placed q(this->s, this->s.at.Turned((i + .5) * Pi / 4).Moved({6.4, 0, 30.4})); this->s.Box({0, -1.6, 0}, {.12, 1.6, 1.9}, Glow.Times(.7), .01); } std::vector<Cut> c; for (int i = 0; i <= 10; i++) { const double t = i / 10.0; c.push_back({6.6 * std::cos(t * Pi / 2), 33 + 4.6 * std::sin(t * Pi / 2)}); } c.back().r = 0; this->Net({0, 0, 0}, c, 24, this->m.trim, .1, false); for (size_t i = 0; i + 1 < c.size(); i++) for (int k = 0; k < 24; k++) { auto at = [&](size_t q, int n) { return P(2 * Pi * n / 24, c[q].r - .03, c[q].z); }; const Paint t = (k + i) % 3 ? blue : this->m.accent; if (c[i + 1].r < .01) this->s.Tri(at(i, k), at(i, k + 1), at(i + 1, k), t); else this->s.Quad(at(i, k), at(i, k + 1), at(i + 1, k + 1), at(i + 1, k), t); } this->s.Lathe({0, 0, 37.5}, {{.5, 0}, {.1, .6}, {.45, 1.2}, {.08, 1.7}, {0, 3}}, 12, Brass); }
				break;
			}
			case Wet: {
				const Paint wood = Made(Surface::Wood, 0x8A5A36, .85), straw = Made(Surface::Wood, 0xB08F55, .97), red = Made(Surface::Wood, 0xC24F30, .8), cream = Made(Surface::Wood, 0xF1DEB4, .8), black = Made(Surface::Wood, 0x3A2A22, .85);
				const double low = main ? -14 : side > 0 ? 14.0 : -41.0, high = main ? 14 : side > 0 ? 41.0 : -14.0;
				if (!thing) { this->s.Box({-27, low, 3.1}, {12.5, high, 3.6}, wood.Times(1.2), .04); for (double x = -26; x < 13; x += 5.4) for (double y = low + (main ? 2.9 : side > 0 ? 3.1 : 1); y < high; y += 5.7) this->s.Bar({x, y, 0}, {x, y, 3.2}, .3, .26, 10, black); this->s.Box({-24, std::max(-38.0, low), 0}, {9, std::min(38.0, high), 3.1}, Made(Surface::Stone, 0x6F6B5C, .95), .1); }
				/* Long houses whose roofs rise at both ends. */
				auto house = [&](double y, double half, double wall, double rise, double back, double front) {
					const double mid = (back + front) / 2, len = (front - back) / 2; constexpr int COLS = 26, ROWS = 9; const double z0 = 3.6;
					this->s.Box({back + 5, y - half * .66, z0}, {front - 5, y + half * .66, z0 + wall}, cream, .05);
					auto ridge = [&](double u) { return z0 + wall + rise * (1 + .62 * std::pow(std::abs(u), 2.3)); }; auto reach = [&](double u) { return half * (1 - .30 * u * u); };
					auto at = [&](int c, double t, double e, double up) { const double u = -1 + 2.0 * c / COLS; const double lean = u * 1.6 * (1 - t), x = mid + len * u - lean; return V3{x, y + e * reach(u) * (1 - t) * (1 - .25 * std::sin(t * Pi)), z0 + wall * .72 + .5 * u * u + (ridge(u) - z0 - wall * .72 - .5 * u * u) * t + up}; };
					for (double e : {-1.0, 1.0}) for (int c = 0; c < COLS; c++) for (int q = 0; q < ROWS; q++) { const double t0 = static_cast<double>(q) / ROWS, t1 = static_cast<double>(q + 1) / ROWS; const V3 a = at(c, t0, e, .45), b = at(c + 1, t0, e, .45), d = at(c, t1, e, .2), f = at(c + 1, t1, e, .2); const Paint p = Vary(straw, this->r, .1); if (e > 0) { this->s.Quad(b, a, d, f, p); this->s.Quad(at(c + 1, t0, e, 0), at(c, t0, e, 0), a, b, p.Times(.7)); this->s.Quad(at(c, t0, e, 0), at(c + 1, t0, e, 0), at(c + 1, t1, e, 0), at(c, t1, e, 0), black); } else { this->s.Quad(a, b, f, d, p); this->s.Quad(at(c, t0, e, 0), at(c + 1, t0, e, 0), b, a, p.Times(.7)); this->s.Quad(at(c + 1, t0, e, 0), at(c, t0, e, 0), at(c, t1, e, 0), at(c + 1, t1, e, 0), black); } }
					for (int c = 0; c < COLS; c++) this->s.Beam(at(c, 1, 1, .35), at(c + 1, 1, 1, .35), {0, 1, 0}, .8, .5, black, .03);
					for (double end : {-1.0, 1.0}) {
						const int c = end > 0 ? COLS : 0; for (double e : {-1.0, 1.0}) for (int q = 0; q < ROWS; q++) this->s.Beam(at(c, q / 9.0, e, .25), at(c, (q + 1) / 9.0, e, .25), {1, 0, 0}, .5, .8, q % 2 ? red : cream, .03);
						const int in = end > 0 ? COLS - 3 : 3; /* A painted gable below the roof. */ for (int q = 0; q < ROWS; q++) { const V3 a = at(in, q / 9.0, -1, 0), b = at(in, q / 9.0, 1, 0), d = at(in, (q + 1) / 9.0, 1, 0), f = at(in, (q + 1) / 9.0, -1, 0); const Paint p = q % 3 == 0 ? red : q % 3 == 1 ? cream : black; if (end > 0) this->s.Quad(a, b, d, f, p); else this->s.Quad(f, d, b, a, p); if (q < 7) { const int n = 9 - q; for (int i = 0; i < n; i++) { const V3 m_ = Mix((a + f) * .5, (b + d) * .5, (i + .5) / n); this->s.Bar(m_ - V3{.1, 0, 0}, m_ + V3{.1, 0, 0}, .28, .28, 10, q % 3 == 1 ? red : Brass); } } }
						const V3 tip = at(c, 1, 1, .3); this->s.Bar({tip.x - end * 3.5, y, z0}, {tip.x - end * 3.5, y, tip.z - 1.5}, .36, .28, 10, red);
					}
					for (double e : {-1.0, 1.0}) for (double x = back + 6; x < front - 5; x += 3) { this->s.Bar({x, y + e * half * .74, z0}, {x, y + e * half * .74, z0 + wall * .9}, .2, .2, 8, red); this->s.Box({x + .6, y + e * half * .66 - .1, z0 + .9}, {x + 2.3, y + e * half * .66 + .1, z0 + 2.8}, Made(Surface::Glass, 0x35525F, .1), .02); }
					this->s.Box({front - 5.1, y - 1.5, z0}, {front - 4.8, y + 1.5, z0 + 3}, black, .03);
				};
				if (!main && !thing) { house(side * 27, 9, 5, 7, -26, 11); break; }
				if (main) { house(0, 10.5, 6, 9.5, -29, 17); for (int i = 0; i < 14; i++) this->s.Box({12.4, -5, i * .257}, {12.5 + (14 - i) * .5, 5, (i + 1) * .257}, wood.Times(i % 2 ? 1.1 : 1), .02); break; }
				/* An old head of stone among ferns. */
				{ const V3 c{}; const Paint rock = Made(Surface::Stone, 0x8A8877, .95); this->s.Box({c.x - 2.1, c.y - 2.3, 0}, {c.x + 1.5, c.y + 2.3, 1}, rock.Times(.9), .15); this->s.Blob(c + V3{-.3, 0, 4}, {2, 2.2, 3.1}, 22, rock); this->s.Box(c + V3{-1.9, -2.3, 5.2}, c + V3{1.5, 2.3, 6.3}, rock.Times(1.06), .3); for (int i = -2; i <= 2; i++) this->s.Box(c + V3{-.9, i * .9 - .35, 6.2}, c + V3{.9, i * .9 + .35, 7.6 - .25 * std::abs(i)}, rock, .2); this->s.Beam(c + V3{1.4, 0, 5}, c + V3{2.2, 0, 3.4}, {0, 1, 0}, .8, .7, rock.Times(1.08), .15); for (double k : {-1.0, 1.0}) { this->s.Blob(c + V3{1.45, k * .95, 4.6}, {.3, .5, .3}, 12, rock.Times(.55)); this->s.Bar(c + V3{-.2, k * 2.1, 3.8}, c + V3{-.2, k * 2.5, 3.8}, .8, .8, 16, rock.Times(1.1)); } this->s.Blob(c + V3{1.45, 0, 2.5}, {.35, 1, .2}, 12, rock.Times(.55)); this->s.Blob(c + V3{1.4, 0, 2.15}, {.4, 1, .22}, 12, rock.Times(1.08)); }
				break;
			}
			default: {
				const Paint red = this->m.roof, yellow = this->m.ridge, blue = this->m.frame, green = this->m.accent, white = this->m.trim;
				const Paint all[] = {red, yellow, blue, green};
				auto cube = [&](double x, double y, double z, double q, int c) { this->s.Box({x - q / 2, y - q / 2, z}, {x + q / 2, y + q / 2, z + q}, all[c & 3], .25); for (double k : {1.0}) { this->s.Box({x + q / 2 - .1, y - q * .38, z + q * .12}, {x + q / 2 + .08, y + q * .38, z + q * .88}, white, .03); const V3 m_{x + k * (q / 2), y, z + q / 2}; switch ((c + static_cast<int>(std::abs(y))) % 3) { case 0: this->s.Bar(m_, m_ + V3{.25, 0, 0}, q * .26, q * .26, 24, all[(c + 1) & 3]); break; case 1: { const V3 t[] = {{0, y - q * .28, z + q * .24}, {0, y + q * .28, z + q * .24}, {0, y, z + q * .76}}; this->s.Plate(t, m_.x, m_.x + .25, all[(c + 1) & 3]); break; } default: for (int i = 0; i < 5; i++) { const double t = Pi / 2 + i * 2 * Pi / 5; this->s.Bar(m_ + V3{0, q * .17 * std::cos(t), q * .17 * std::sin(t)}, m_ + V3{.2 + i * .02, q * .17 * std::cos(t), q * .17 * std::sin(t)}, q * .13, q * .13, 16, all[(c + 1) & 3]); } } } };
				/* A temple of wooden blocks. */
				if (thing) { /* A rocking horse. */
				{ Frame f; const Placed p(this->s, f); for (double k : {-1.0, 1.0}) { std::vector<V3> q; for (int i = 0; i <= 16; i++) { const double t = -1 + i / 8.0; q.push_back({t * 5, k * 1.2, .35 + 1.5 * t * t}); } this->s.Tube(q, .3, .3, 10, red); for (double a : {-1.0, 1.0}) this->s.Bar({a * 2.7, k * 1.15, .8}, {a * 1.6, k * .75, 4.2}, .32, .48, 12, white); } for (double a : {-2.0, 2.0}) this->s.Bar({a, -1.2, .6}, {a, 1.2, .6}, .2, .2, 10, yellow); this->s.Blob({0, 0, 4.9}, {2.7, 1.15, 1.25}, 22, white); this->s.Bar({1.7, 0, 5.2}, {3, 0, 7.6}, 1, .62, 16, white); this->s.Blob({3.5, 0, 7.9}, {1.25, .58, .68}, 18, white); this->s.Box({-.9, -1.22, 5}, {.9, 1.22, 6.3}, red, .35); for (int i = 0; i < 6; i++) this->s.Blob({1.35 + i * .28, 0, 6.3 + i * .45}, {.5, .3, .5}, 10, yellow); for (double k : {-1.0, 1.0}) { this->s.Bar({3, k * .3, 8.3}, {2.95, k * .4, 9}, .2, .03, 8, white); this->s.Blob({3.8, k * .52, 8.1}, {.13, .08, .13}, 10, Dark); } const V3 tail[] = {{-2.4, 0, 5.2}, {-3.5, 0, 5.4}, {-4, 0, 4.2}, {-4.1, 0, 3}}; this->s.Tube(tail, .4, .25, 10, yellow); } break; }
				this->s.Box({-25, main ? -12 : side > 0 ? 12.0 : -38.0, 0}, {12, main ? 12 : side > 0 ? 38.0 : -12.0, 1.5}, green, .2);
				if (!main) { const double k = side; for (int i = 0; i < 3; i++) { for (int row = 0; row < 4; row++) cube(3.4 - row * 7.6, k * (16 + i * 7.6), 1.5, 7.4, i + row + (k > 0 ? 1 : 0)); }
				this->s.Box({-24, k > 0 ? 12 : -35.6, 8.9}, {7.6, k > 0 ? 35.6 : -12, 11}, k > 0 ? yellow : blue, .2); for (int i = 0; i < 2; i++) { const double y = k * (17.5 + i * 12); Frame f; f.o = {0, y, 11}; const Placed p(this->s, f); const V3 roof[] = {{0, -5.6, 0}, {0, 5.6, 0}, {0, 0, 5.6}}; this->s.Plate(roof, -14, 6.5, i ? red : green); this->s.Bar({6.4, 0, 2}, {6.75, 0, 2}, 1.1, 1.1, 22, white); } break; }
				for (int i = 0; i < 6; i++) { const double y = -10 + i * 4.0; this->s.Bar({9, y, 1.5}, {9, y, 13}, 1.35, 1.35, 28, i % 2 ? yellow : red); this->s.Box({7.3, y - 1.7, 1.5}, {10.7, y + 1.7, 2.3}, white, .15); this->s.Box({7.3, y - 1.7, 12.6}, {10.7, y + 1.7, 13.4}, white, .15); }
				this->s.Box({-22, -11.6, 1.5}, {5.5, 11.6, 13.4}, Sweet(1), .2); this->s.Box({-22.5, -12.6, 13.4}, {11.2, 12.6, 15.6}, blue, .25); { const V3 roof[] = {{0, -13.2, 15.6}, {0, 13.2, 15.6}, {0, 0, 24}}; this->s.Plate(roof, -3, 11, red); this->s.Bar({10.9, 0, 18.7}, {11.3, 0, 18.7}, 2, 2, 28, white); this->s.Bar({11, 0, 18.7}, {11.5, 0, 18.7}, 1.5, 1.5, 28, yellow); }
				{ Frame f; f.o = {5.7, 0, 1.5}; this->Arch(f, 9, 10, 2.9, 4.4, .6, green, 0); this->s.Box({5.6, -2.9, 1.5}, {5.75, 2.9, 9}, Glow.Times(.7), .01); }
				for (double k : {-1.0, 1.0}) { this->s.Bar({-15, k * 8, 15.6}, {-15, k * 8, 25}, 3.4, 3.4, 30, k > 0 ? yellow : blue); this->s.Lathe({-15, k * 8, 25}, {{4.2, 0}, {0, 7.5}}, 30, k > 0 ? green : red); for (int i = 0; i < 6; i++) { const Placed p(this->s, this->Ring({-15, k * 8, 20.6}, i * Pi / 3, 3.3)); this->s.Bar({0, 0, 0}, {.25, 0, 0}, .9, .9, 20, white); this->s.Bar({0, 0, 0}, {.3, 0, 0}, .65, .65, 20, Pane); } this->s.Blob({-15, k * 8, 32.6}, {.9, .9, .9}, 16, white); }
				for (int i = 0; i < 6; i++) this->s.Box({12 - .5, -9, i * .25}, {12.3 + (6 - i) * .55, 9, (i + 1) * .25}, i % 2 ? yellow : white, .05);
				break;
			}
		}
	}
	void Dinosaur() ///< Of bronze.
	{
		const Paint b = Made(Surface::Metal, 0x5E7F6C, .55); this->Stand_(0, 0, 17, 5, 1, this->m.base); Frame f; f.o = {0, 0, 1}; const Placed p(this->s, f.Turned(-Pi / 2));
		const V3 back[] = {{8.6, 0, 2.2}, {6, 0, 2.3}, {3.4, 0, 3.4}, {1.5, 0, 4}, {-1, 0, 4.2}, {-3, 0, 5.2}, {-4.4, 0, 7.2}, {-5.2, 0, 9.4}, {-6.3, 0, 10.6}}; const double q[] = {.08, .28, .75, 1.3, 1.4, .9, .55, .42, .36};
		for (size_t i = 0; i + 1 < std::size(back); i++) { this->s.Bar(back[i], back[i + 1], q[i], q[i + 1], 16, b, false); this->s.Blob(back[i + 1], {q[i + 1], q[i + 1], q[i + 1]}, 14, b); } this->s.Blob(back[8] + V3{-.5, 0, 0}, {.95, .42, .42}, 14, b); for (double x : {-1.6, 1.9}) for (double k : {-1.0, 1.0}) { this->s.Bar({x + k * .35, k * .85, 3.4}, {x + k * .6, k * 1, .1}, .55, .36, 12, b); this->s.Bar({x + k * .6, k, 0}, {x + k * .6, k, .25}, .5, .42, 12, b); }
	}

	/* ---- Observation tower, 50 x 50 m. ---- */
	void Tower()
	{
		const Paint glass = Made(Surface::Glass, 0x6FA3B4, .08);
		auto rail = [&](double R, double z, int n, const Paint &p) { for (int i = 0; i < n; i++) { const double a = 2 * Pi * i / n, b = 2 * Pi * (i + 1) / n; this->s.Bar(P(a, R, z), P(a, R, z + 1.3), .05, .05, 6, p); for (double h : {.7, 1.3}) this->s.Bar(P(a, R, z + h), P(b, R, z + h), .05, .05, 6, p, false); } };
		auto panes = [&](double R0, double R1, double z0, double z1, int n, const Paint &bar, const Paint &g) { for (int i = 0; i < n; i++) { const double a = 2 * Pi * i / n, b = 2 * Pi * (i + 1) / n; this->s.Quad(P(a, R0, z0), P(b, R0, z0), P(b, R1, z1), P(a, R1, z1), i % 7 == 3 ? Glow.Times(.55) : Vary(g, this->r, .15)); this->s.Bar(P(a, R0 + .03, z0), P(a, R1 + .03, z1), .09, .09, 6, bar, false); } };
		switch (this->w) {
			case Mild: {
				const Paint white = Made(Surface::Plain, 0xF2EEE2, .6), grey = Made(Surface::Stone, 0xCFC8BA, .9), green = this->m.ridge, red = Made(Surface::Plain, 0xD9483B, .5);
				this->s.Lathe({}, {{15, 0}, {15, .8}, {14.4, .9}, {0, .9}}, 40, this->m.base); panes(13.4, 13.4, .9, 5, 40, green, glass); this->s.Lathe({0, 0, 5}, {{13.4, -.1}, {15.4, .2}, {15.6, .7}, {13, 1.1}, {5, 1.9}}, 48, green); this->s.Box({12, -3, 0}, {17.5, 3, 4.4}, white, .1); this->s.Box({17.4, -2.3, .1}, {17.6, 2.3, 3.4}, glass, .02); this->s.Box({11, -3.8, 4.4}, {19, 3.8, 4.9}, green, .08);
				this->s.Lathe({0, 0, .9}, {{5.2, 0}, {4, 12}, {3.1, 32}, {2.6, 56}, {2.5, 84}}, 32, white); for (int i = 0; i < 4; i++) { Frame f; const Placed p(this->s, f.Turned(Pi / 4 + i * Pi / 2)); for (int q = 0; q < 14; q++) { const double z = q * 4, a = 3 + 7.5 * std::pow(1 - q / 14.0, 2.1), b = 3 + 7.5 * std::pow(1 - (q + 1) / 14.0, 2.1) - (q == 13 ? .8 : 0); const V3 o[] = {{0, 1, z}, {0, a, z}, {0, b, z + 4}, {0, 1, z + 4}}; this->s.Plate(o, -.5, .5, grey); } }
				for (int i = 0; i < 20; i++) this->s.Box({2.3, -.35, 20 + i * 3.1}, {3.4 - i * .035, .35, 21.6 + i * 3.1}, glass, .02);
				/* Three round floors. */
				this->s.Lathe({0, 0, 80}, {{2.6, 0}, {5, 2.6}, {9.6, 4.8}, {10.8, 5.4}, {10.8, 6.2}}, 48, white); panes(10.5, 11.6, 86.2, 89.4, 44, green, glass); this->s.Lathe({0, 0, 89.4}, {{11.6, -.1}, {12.2, .1}, {12.2, .9}, {10, 1.1}, {0, 1.1}}, 48, white); rail(11.6, 90.5, 44, green); panes(8.2, 8.8, 90.5, 93.5, 36, green, glass); this->s.Lathe({0, 0, 93.5}, {{8.8, -.1}, {9.6, .2}, {9.4, .8}, {5, 2.6}, {3, 3.4}, {2.6, 6.4}, {1.3, 7.4}}, 48, green); this->s.Lathe({0, 0, 81.5}, {{4.1, 0}, {4.35, .35}}, 48, green); this->s.Lathe({0, 0, 87}, {{2, 0}, {2, 3}}, 24, white);
				for (int i = 0; i < 9; i++) this->s.Bar({0, 0, 100.5 + i * 3.4}, {0, 0, 103.9 + i * 3.4}, .95 - i * .09, .86 - i * .09, 14, i % 2 ? white : red, false); this->s.Blob({0, 0, 131.4}, {.35, .35, .35}, 12, Glow); for (double z : {103.0, 106.5}) for (int i = 0; i < 4; i++) { const V3 a = P(i * Pi / 2 + z, 1.2, z); this->s.Bar(a, a + P(i * Pi / 2 + z, .5, 0), .7, .8, 16, white); }
				break;
			}
			case North: {
				const Paint larch = Made(Surface::Wood, 0xC78F52, .8), tar = Made(Surface::Wood, 0x6A4630, .88), slate = this->m.roof, stone = Made(Surface::Stone, 0x9B968E, .92);
				auto R = [](double z) { const double u = (z - 46) / 46; return 5.6 + 6.6 * u * u + (z > 46 ? 1.4 * u * u : 0); }; constexpr double TOP = 86; constexpr int N = 22, H = 24;
				this->s.Lathe({}, {{15, 0}, {15, 1.2}, {14.4, 1.4}, {0, 1.4}}, 24, stone);
				for (double way : {-1.0, 1.0}) for (int k = 0; k < N; k++) for (int i = 0; i < H; i++) { const double z0 = 1.4 + (TOP - 1.4) * i / H, z1 = 1.4 + (TOP - 1.4) * (i + 1) / H, t = 2 * Pi * k / N; auto turn = [&](double z) { return t + way * 1.9 * z / TOP; }; const double e = way * .16; this->s.Beam(P(turn(z0), R(z0) + e, z0), P(turn(z1), R(z1) + e, z1), P(turn(z0), 1, 0), .26, .46, way > 0 ? larch : tar, .02); }
				for (int i = 1; i < 12; i++) { const double z = 1.4 + (TOP - 1.4) * i / 12; for (int k = 0; k < 36; k++) this->s.Bar(P(2 * Pi * k / 36, R(z), z), P(2 * Pi * (k + 1) / 36, R(z), z), .16, .16, 6, larch.Times(1.1), false); }
				/* The way up turns around a post inside. */
				this->s.Bar({0, 0, 1.4}, {0, 0, TOP}, 1.5, 1.5, 18, tar); constexpr int S = 440; for (int i = 0; i < S; i++) { const double z = 1.4 + (TOP - 1.4) * i / S, t = i * 2 * Pi / 42, q = R(z) - .6; this->s.Beam(P(t, q - 2.2, z), P(t, q, z), P(t + Pi / 2, 1, 0), .72 * (q / 7 + .25), .14, larch.Times(i % 2 ? 1 : .9), .01); this->s.Bar(P(t, q, z + 1.1), P(t + 2 * Pi / 42, q, z + 1.1 + (TOP - 1.4) / S), .05, .05, 5, larch, false); }
				this->s.Lathe({0, 0, TOP}, {{R(TOP) + .2, -.4}, {R(TOP) + 1.4, 0}, {R(TOP) + 1.4, .4}, {0, .4}}, 36, larch); const double q = R(TOP) + 1.1; rail(q, TOP + .4, 36, tar); for (int i = 0; i < 12; i++) this->s.Bar(P(i * Pi / 6, q - 1, TOP), P(i * Pi / 6, q - 1, TOP + 5), .26, .22, 10, larch); panes(6, 6, TOP + .4, TOP + 4.6, 24, larch, glass);
				{ const Cut c[] = {{q + 1.4, TOP + 4}, {q * .66, TOP + 8}, {q * .6, TOP + 8.1}, {q * .6, TOP + 9.6}, {q * .78, TOP + 9.3}, {q * .36, TOP + 14}, {q * .32, TOP + 14.1}, {q * .32, TOP + 15.4}, {q * .46, TOP + 15.2}, {.15, TOP + 25}}; for (size_t i = 0; i + 1 < std::size(c); i++) { const int rows = i % 4 == 0 ? 7 : 1; for (int row = 0; row < rows; row++) for (int k = 0; k < 24; k++) { const double a = static_cast<double>(row) / rows, b = static_cast<double>(row + 1) / rows, lift = rows > 1 ? .18 : 0; auto at = [&](double t, int n, double up) { return P(2 * Pi * n / 24, c[i].r + (c[i + 1].r - c[i].r) * t + up, c[i].z + (c[i + 1].z - c[i].z) * t); }; this->s.Quad(at(a, k, lift), at(a, k + 1, lift), at(b, k + 1, 0), at(b, k, 0), rows > 1 ? Vary(slate, this->r, .12) : larch); } } for (size_t i : {size_t{0}, size_t{4}, size_t{8}}) for (int k = 0; k < 24; k++) this->s.Tri({0, 0, c[i].z + .5}, P(2 * Pi * (k + 1) / 24, c[i].r, c[i].z), P(2 * Pi * k / 24, c[i].r, c[i].z), larch.Times(.8)); this->s.Lathe({0, 0, TOP + 24.6}, {{.3, 0}, {.1, .8}, {.4, 1.5}, {.06, 2.2}, {0, 4.4}}, 10, Brass); }
				/* A small house at its foot. */
				this->s.Box({14.5, -4, 0}, {21, 4, 4.4}, Made(Surface::Wood, 0xA5432F, .85), .05); { const V3 g[] = {{0, -4, 4.4}, {0, 4, 4.4}, {0, 0, 8.4}}; this->s.Plate(g, 14.6, 20.9, Made(Surface::Wood, 0xA5432F, .85)); for (double k : {-1.0, 1.0}) this->s.Beam({17.8, k * 5, 3.7}, {17.8, -k * .15, 8.75}, {1, 0, 0}, 7.8, .28, slate, .03); } this->s.Box({20.9, -1.4, 0}, {21.15, 1.4, 2.8}, this->m.trim, .03); this->s.Box({21.1, -1.1, 0}, {21.25, 1.1, 2.5}, this->m.accent, .03); for (double k : {-1.0, 1.0}) { this->s.Box({20.9, k * 2.8 - .6, 1.3}, {21.15, k * 2.8 + .6, 2.9}, this->m.trim, .03); this->s.Box({21.1, k * 2.8 - .45, 1.45}, {21.22, k * 2.8 + .45, 2.75}, Glow.Times(.6), .02); }
				break;
			}
			case Dry: {
				const Paint sand = Made(Surface::Stone, 0xEED3A4, .92), pale = Made(Surface::Plaster, 0xFAF1DE, .9), blue = this->m.roof, deep = this->m.accent;
				this->s.Lathe({}, {{17, 0}, {17, .5}, {14, .6}, {14, 1}, {0, 1}}, 8, sand); for (int i = 0; i < 8; i++) { this->Arch(this->Ring({0, 0, 1}, i * Pi / 4 + Pi / 8, 12.4), 10.2, 9, 3, 3.6, 1, pale); } this->s.Lathe({0, 0, 10}, {{13.8, 0}, {14.2, .3}, {14.2, 1}, {12, 1.2}, {0, 1.2}}, 8, blue); this->s.Lathe({0, 0, 1}, {{9, 0}, {9, 9}}, 24, sand.Times(.7));
				/* A flower of eight leaves of stone, closed below and open at the top. */
				auto R = [](double z) { const double t = z / 92; return 6.4 - 5.2 * t + 15.5 * std::pow(t, 5.5) + 1.4 * std::sin(t * Pi); }; constexpr int H = 34;
				for (int i = 0; i < H; i++) { const double z0 = 11 + 78.0 * i / H, z1 = 11 + 78.0 * (i + 1) / H; for (int k = 0; k < 32; k++) { const double a = 2 * Pi * k / 32, b = 2 * Pi * (k + 1) / 32; const double in = std::min(.9, R(z0) * .22), in1 = std::min(.9, R(z1) * .22); if (z1 < 76) this->s.Quad(P(a, R(z0) - in, z0), P(b, R(z0) - in, z0), P(b, R(z1) - in1, z1), P(a, R(z1) - in1, z1), (i + k) % 2 ? blue : (i + 2 * k) % 6 == 0 ? deep : Made(Surface::Tile, 0x6FBBC2, .45)); } }
				for (int k = 0; k < 8; k++) for (int i = 0; i < H + 4; i++) { const double z0 = 11 + 78.0 * i / H, z1 = 11 + 78.0 * (i + 1) / H, t0 = (i / (H + 4.0)), t1 = (i + 1) / (H + 4.0), mid = k * Pi / 4; auto half = [&](double z, double t) { return Pi / 8 * (z < 70 ? .58 + .1 * std::sin(t * 9) : std::max(.02, .62 + .33 * std::sin((z - 70) / 27 * Pi) - .62 * std::pow(std::max(0.0, (z - 84) / 14), 1.6))); }; const double h0 = half(z0, t0), h1 = half(z1, t1); for (int side = 0; side < 2; side++) { const double in = side ? .55 : 0; const V3 a = P(mid - h0, R(z0) - in, z0), b = P(mid, R(z0) + .5 - in, z0), c = P(mid + h0, R(z0) - in, z0), d = P(mid - h1, R(z1) - in, z1), e = P(mid, R(z1) + .5 - in, z1), f = P(mid + h1, R(z1) - in, z1); if (!side) { this->s.Quad(a, b, e, d, pale); this->s.Quad(b, c, f, e, pale); } else { this->s.Quad(d, e, b, a, sand); this->s.Quad(e, f, c, b, sand); } } this->s.Bar(P(mid, R(z0) + .5, z0), P(mid, R(z1) + .5, z1), .14, .14, 6, Brass, false); }
				{ const double z = 82, q = R(z) - .8; this->s.Lathe({0, 0, z}, {{1, -4}, {q * .7, -1.2}, {q, -.3}, {q, .2}, {0, .2}}, 32, sand); panes(q * .8, q * .8, z + .2, z + 4, 28, Brass, glass); this->s.Lathe({0, 0, z + 4}, {{q * .8, 0}, {q * .9, .2}, {q * .9, .6}, {0, .6}}, 32, pale); rail(q - .2, z + .2, 32, Brass); rail(q * .85, z + 4.6, 28, Brass); this->s.Lathe({0, 0, z + 4.6}, {{3.2, 0}, {3.2, 2.6}, {3.5, 2.8}, {3.5, 3.2}, {1, 4.4}, {.3, 5.4}, {.25, 12}}, 24, blue); this->s.Blob({0, 0, z + 18}, {1.9, 1.9, 1.9}, 24, Brass); this->s.Bar({0, 0, z + 19.5}, {0, 0, z + 26}, .14, .05, 8, Brass); }
				break;
			}
			case Wet: {
				const Paint bark = Made(Surface::Wood, 0x8B6242, .9), leafs[] = {Made(Surface::Leaf, 0x5FA346, .7), Made(Surface::Leaf, 0x4B8A3C, .75), Made(Surface::Leaf, 0x7DB84E, .7)}, deck = Made(Surface::Wood, 0xC79A5C, .85), rope = Made(Surface::Wood, 0xE2C58C, .9);
				/* Roots, and five stems that wind around a lift of glass. */
				for (int k = 0; k < 10; k++) { std::vector<V3> root; const double t = k * Pi / 5; for (int i = 0; i <= 8; i++) { const double u = i / 8.0; root.push_back(P(t + .5 * u * (k % 2 ? 1 : -1), 3.5 + 12 * u * u, 9 * (1 - u) * (1 - u) + .1)); } this->s.Tube(root, 1.3, .3, 10, Vary(bark, this->r, .12)); }
				this->s.Bar({0, 0, 0}, {0, 0, 92}, 1.7, 1.7, 20, Made(Surface::Glass, 0x7FB0B0, .1)); for (int k = 0; k < 6; k++) { std::vector<V3> stem; for (int i = 0; i <= 70; i++) { const double z = i * 92.0 / 70, q = 4.2 - 1.5 * std::sin(std::min(1.0, z / 92) * Pi) + .2; stem.push_back(P(k * Pi / 3 + z * .05, q, z)); } this->s.Tube(stem, 1.15, .65, 12, Vary(bark, this->r, .14)); }
				struct Crown_ { double z, r; }; const Crown_ crowns[] = {{36, 12}, {60, 14.5}, {87, 17.5}};
				for (const Crown_ &c : crowns) {
					this->s.Lathe({0, 0, c.z}, {{2, -.5}, {c.r * .6, 0}, {c.r * .6, .35}, {0, .35}}, 32, deck); rail(c.r * .58, c.z + .35, 30, rope);
					for (int k = 0; k < 9; k++) { const double t = 2 * Pi * k / 9; this->s.Bar(P(t, 3, c.z - 8), P(t, c.r * .56, c.z - .2), .5, .25, 10, bark); }
					for (int ring = 0; ring < 2; ring++) for (int k = 0; k < 11; k++) { /* Large leaves as a roof. */ const double t = 2 * Pi * (k + ring * .5) / 11, len = c.r * (ring ? .86 : 1), z = c.z + 5.2 + ring * 1.3; const Paint p = Vary(leafs[(k + ring) % 3], this->r, .1); constexpr int N = 8; auto at = [&](double u, double v) { const double wide = c.r * .30 * std::pow(std::sin(std::min(1.0, u * .93 + .07) * Pi), .7); const V3 o = P(t, 1 + len * u, z + 2.6 * std::sin(u * 2.5) - 1.9 * u * u - std::abs(v) * wide * .22); return o + P(t + Pi / 2, v * wide, 0); }; for (int i = 0; i < N; i++) for (double v : {-1.0, 0.0}) { const V3 a = at(i / 8.0, v), b = at((i + 1) / 8.0, v), d = at(i / 8.0, v + 1), e = at((i + 1) / 8.0, v + 1); const V3 dn{0, 0, -.12}; this->s.Quad(a, b, e, d, p); this->s.Quad(d + dn, e + dn, b + dn, a + dn, p.Times(.7)); } for (int i = 0; i < N; i++) this->s.Bar(at(i / 8.0, 0), at((i + 1) / 8.0, 0), .14, .12, 6, p.Times(1.4), false); }
					for (int k = 0; k < 12; k++) this->s.Bar(P(k * Pi / 6, c.r * .5, c.z), P(k * Pi / 6, c.r * .5, c.z + 6), .16, .14, 8, bark);
					for (int k = 0; k < 20; k++) { const double t = this->r.In(0, 2 * Pi), q = c.r * .6, l = this->r.In(3, 9); const V3 a = P(t, q, c.z); this->s.Bar(a, a - V3{0, 0, l}, .07, .04, 5, leafs[1]); for (double h = .8; h < l; h += .8) Leaf(this->s, a - V3{0, 0, h}, Norm(P(t + h * 3, 1, -.6)), {0, 0, 1}, .8, .42, leafs[k % 3]); if (k % 4 == 0) this->s.Blob(a - V3{0, 0, l}, {.35, .35, .45}, 8, this->m.accent); }
				}
				Leaf(this->s, {0, 0, 94}, {.15, 0, 1}, {1, 0, 0}, 8, 3, leafs[2]); Leaf(this->s, {0, 0, 94}, {-.3, .2, 1}, {-1, 0, 0}, 6, 2.6, leafs[0]); this->s.Blob({0, 0, 95}, {.9, .9, 1.5}, 14, this->m.accent);
				break;
			}
			default: {
				const Paint red = this->m.roof, yellow = this->m.ridge, blue = this->m.frame, green = this->m.accent, white = this->m.trim; auto R = [](double z) { return 11.5 - 6.3 * z / 72; }; constexpr int H = 36, N = 32;
				this->s.Lathe({}, {{17, 0}, {17, 1}, {16.4, 1.3}, {0, 1.3}}, 40, yellow);
				for (int i = 0; i < H; i++) for (int k = 0; k < N; k++) { const double z0 = 1.3 + 72.0 * i / H, z1 = z0 + 2, a = 2 * Pi * (k - i * .32) / N, b = a + 2 * Pi / N, c = 2 * Pi * (k - (i + 1) * .32) / N, d = c + 2 * Pi / N; this->s.Quad(P(a, R(z0), z0), P(b, R(z0), z0), P(d, R(z1), z1), P(c, R(z1), z1), k % 8 < 4 ? red : white); }
				/* A slide goes around it, all the way down. */
				constexpr int S = 240; for (int i = 0; i < S; i++) { auto at = [&](int n, double in, double up) { const double u = static_cast<double>(n) / S, z = 72 - 69 * u, t = u * 2 * Pi * 4.5; return P(-t, R(z) + .2 + in, z + up); }; const V3 a = at(i, 0, 0), b = at(i, 3, 0), c = at(i + 1, 3, 0), d = at(i + 1, 0, 0), h{0, 0, .9}, l{0, 0, -.35}; this->s.Quad(a, d, c, b, blue);  this->s.Quad(a + l, b + l, c + l, d + l, blue.Times(.7)); this->s.Quad(d + l, c + l, b + l, a + l, blue.Times(.7)); this->s.Quad(c + l, b + l, b + h, c + h, yellow); this->s.Quad(b + l, c + l, c + h, b + h, yellow); this->s.Bar(b + h, c + h, .2, .2, 8, yellow, false); if (i % 12 == 0) this->s.Bar(b + l, at(i, .0, -3.2), .16, .16, 8, white); }
				for (int i = 0; i < 9; i++) { const double z = 10 + i * 7, t = i * 2.1; for (int k = 0; k < 3; k++) { const Placed p(this->s, this->Ring({0, 0, z}, t + k * 2 * Pi / 3, R(z) - .15)); this->s.Bar({0, 0, 0}, {.35, 0, 0}, 1.05, 1.05, 20, yellow); this->s.Bar({0, 0, 0}, {.42, 0, 0}, .75, .75, 20, Glow.Times(.75)); } }
				{ const Placed door(this->s, this->Ring({0, 0, 1.3}, 0, 11.2)); this->s.Box({-.5, -2.4, 0}, {.9, 2.4, 3.6}, yellow, .15); this->s.Bar({-.5, 0, 3.6}, {.87, 0, 3.6}, 2.4, 2.4, 28, yellow); this->s.Box({0, -1.8, 0}, {1, 1.8, 3.6}, green, .05); this->s.Bar({0, 0, 3.6}, {.97, 0, 3.6}, 1.8, 1.8, 28, green); }
				/* On top a roundabout below a tent. */
				this->s.Lathe({0, 0, 72}, {{5.2, 0}, {9.5, 2.6}, {10.2, 2.7}, {10.2, 3.6}, {0, 3.6}}, 40, yellow); for (int i = 0; i < 20; i++) this->s.Blob(P(2 * Pi * i / 20, 10.2, 75.1), {.42, .42, .42}, 10, i % 2 ? Glow : white); rail(9.8, 75.6, 30, white); this->s.Bar({0, 0, 75.6}, {0, 0, 83}, 1.6, 1.6, 20, Sweet(2)); for (int i = 0; i < 10; i++) { this->s.Bar(P(i * Pi / 5, 8.6, 75.6), P(i * Pi / 5, 8.6, 82.4), .2, .2, 10, i % 2 ? red : white); const Placed p(this->s, this->Ring({0, 0, 78 + .5 * (i % 2)}, (i + .5) * Pi / 5, 6).Turned(Pi / 2)); this->s.Blob({0, 0, 0}, {1.1, .5, .6}, 12, Sweet(i)); this->s.Blob({1, 0, .9}, {.45, .28, .36}, 10, Sweet(i)); this->s.Bar({0, 0, -2}, {0, 0, 4}, .07, .07, 6, Brass); }
				{ const Cut c[] = {{11, 81.6}, {10.6, 83}, {7, 86}, {4, 90}, {1.6, 95.5}, {.3, 100}}; for (size_t i = 0; i + 1 < std::size(c); i++) for (int k = 0; k < 32; k++) { auto at = [&](size_t q, int n) { return P(2 * Pi * n / 32, c[q].r, c[q].z); }; const Paint p = k % 4 < 2 ? blue : white; this->s.Quad(at(i, k), at(i, k + 1), at(i + 1, k + 1), at(i + 1, k), p); if (i == 0) this->s.Quad(at(0, k + 1), at(0, k), {0, 0, 83}, {0, 0, 83}, p.Times(.6)); } for (int i = 0; i < 32; i++) this->s.Blob(P(2 * Pi * i / 32, 11, 81.6), {.45, .45, .45}, 8, i % 2 ? yellow : red); this->s.Blob({0, 0, 100.6}, {1.5, 1.5, 1.5}, 18, yellow); this->s.Bar({0, 0, 102}, {0, 0, 108}, .14, .1, 8, white); const V3 flag[] = {{0, 0, 108}, {0, 4.4, 106.6}, {0, 0, 105.2}}; this->s.Plate(flag, -.05, .05, red); }
				break;
			}
		}
	}
};

/** Adds what stands between two heights, or two other planes across `way`, moved by `off`. What lies exactly in the cut belongs to the lower part. */
void Slice(Shape &out, const Shape &in, V3 off, double low, double high, V3 way = {0, 0, 1})
{
	struct Corner { V3 p, n; };
	for (const Triangle &t : in.triangles) {
		std::vector<Corner> poly{{t.p[0], t.n[0]}, {t.p[1], t.n[1]}, {t.p[2], t.n[2]}}, next;
		for (int side = 0; side < 2 && !poly.empty(); side++) {
			auto in_ = [&](V3 p) { return side ? high - Dot(p, way) : Dot(p, way) - low; }; next.clear();
			for (size_t i = 0; i < poly.size(); i++) {
				const Corner &a = poly[i], &b = poly[(i + 1) % poly.size()]; const double u = in_(a.p), v = in_(b.p);
				if (u >= 0) next.push_back(a);
				if ((u > 0 && v < 0) || (u < 0 && v > 0)) { const double k = u / (u - v); next.push_back({Mix(a.p, b.p, k), Norm(Mix(a.n, b.n, k))}); }
			}
			poly.swap(next);
		}
		for (size_t i = 1; i + 1 < poly.size(); i++) if (Len(Cross(poly[i].p - poly[0].p, poly[i + 1].p - poly[0].p)) > 1e-7) out.Tri(poly[0].p + off, poly[i].p + off, poly[i + 1].p + off, poly[0].n, poly[i].n, poly[i + 1].n, t.paint);
	}
}

} // namespace

void MakeLarge(Shape &s, int index)
{
	if (index == piece::GARDEN_LAWN) { Random r(5); const Paint p = Made(Surface::Plain, 0xFFFFFF, .95, true); for (int i = 0; i < 10; i++) for (int k = 0; k < 10; k++) s.Quad({i - 5.0, k - 5.0, 0}, {i - 4.0, k - 5.0, 0}, {i - 4.0, k - 4.0, 0}, {i - 5.0, k - 4.0, 0}, Vary(p, r, .035)); return; }
	const int at = index - piece::GLASS_MAIN, world = at % GREAT_WORLDS, kind = at / GREAT_WORLDS;
	Shape whole; Large l{whole, world, MannerOf(world), Random(17000 + world)}; constexpr double ALL = 1e6;
	if (kind < 6) { l.Garden(static_cast<Section>(kind / 2)); const double cut = LARGE_CUTS[kind / 2][world]; Slice(s, whole, {}, kind % 2 ? cut : -ALL, kind % 2 ? ALL : cut); }
	else if (kind < 10) { constexpr Section PARTS[] = {Section::Thing, Section::Basin, Section::Bed, Section::Rows}; l.Garden(PARTS[kind - 6]); Slice(s, whole, {}, -ALL, ALL); }
	else if (kind < 16) { const int part = (kind - 10) / 2; l.Museum(static_cast<Section>(part)); const double cut = LARGE_CUTS[3 + part][world];
		if (part && world == Dry) { Shape half; Slice(half, whole, {}, 0, ALL, {0, part == 1 ? 1.0 : -1.0, 0}); whole.triangles.swap(half.triangles); } // One long house in two halves.
		 Slice(s, whole, {0, part == 1 ? -MUSEUM_SIDE : part == 2 ? MUSEUM_SIDE : 0, 0}, kind % 2 ? cut : -ALL, kind % 2 ? ALL : cut); }
	else if (kind == 16) { l.Museum(Section::Thing); Slice(s, whole, {}, -ALL, ALL); }
	else { l.Tower(); const int part = kind - 17; Slice(s, whole, {}, part ? TOWER_CUTS[part - 1][world] : -ALL, part < 3 ? TOWER_CUTS[part][world] : ALL); }
}

} // namespace rv::art
