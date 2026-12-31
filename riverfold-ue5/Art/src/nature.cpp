// Riverfold: wild plants and rocks.
#include "kit.h"

namespace rv::art {

namespace {

/** Blade of grass or a long narrow leaf that bends over. */
void Blade(Shape &s, V3 foot, V3 lean, double high, double width, const Paint &p)
{
	const V3 side = Norm(Cross(lean, {0, 0, 1})) * (width / 2), out = Norm(Cross(side, Norm(lean + V3{0, 0, high})));
	const V3 a = foot + lean * .25 + V3{0, 0, high * .55}, b = foot + lean + V3{0, 0, high};
	const V3 n = Norm(out * (out.z < 0 ? -.6 : .6) + V3{0, 0, .8}); // Lit like the meadow around it.
	const Paint dark = p.Times(.62);
	V3 q[] = {foot - side, foot + side, a + side * .8, a - side * .8};
	if (Dot(Cross(q[1] - q[0], q[2] - q[0]), n) < 0) { std::swap(q[0], q[1]); std::swap(q[2], q[3]); }
	s.Tri(q[0], q[1], q[2], n, n, n, dark);
	s.Tri(q[0], q[2], q[3], n, n, n, dark);
	s.Tri(q[3], q[2], b, n, n, n, p);
}

void Hazel(Shape &s)
{
	Random r(301);
	std::vector<Lobe> lobes;
	std::vector<V3> forks;
	for (int i = 0; i < 9; i++) {
		const double a = i * 2.4, q = i == 0 ? 0 : r.In(.45, .85), z = i == 0 ? 1.65 : r.In(.65, 1.45), size = r.In(.45, .66);
		lobes.push_back({{q * std::cos(a), q * std::sin(a), z}, {size, size, size * .85}});
		forks.push_back(lobes.back().c - V3{0, 0, .2});
		Branch(s, {q * .15 * std::cos(a), q * .15 * std::sin(a), -.2}, forks.back(), .035, .015, .12, 5, colour::Bark, r);
	}
	Foliage(s, lobes, forks, {Made(Surface::Leaf, 0x3B652F, .8), Made(Surface::Leaf, 0x5E9238, .72), Made(Surface::Leaf, 0x92B84C, .7), .2, 2.2, .15, .11, .29, 20}, colour::Bark, r);
}

void Gorse(Shape &s)
{
	Random r(307);
	/* Prickly, with yellow flowers on the outside. */
	const V3 balls[] = {{0, 0, .45}, {.45, .25, .32}, {-.35, .4, .35}, {-.2, -.48, .3}, {.4, -.35, .28}};
	for (const V3 &b : balls) {
		const double q = b.z * 1.15;
		s.Blob(b, {q * .72, q * .72, q * .72}, 10, Made(Surface::Leaf, 0x2E4A2A, .9));
		const int count = static_cast<int>(2600 * q * q);
		for (int i = 0; i < count; i++) {
			const double z = 1 - 2 * (i + .5) / count, a = i * 2.399963, m = std::sqrt(1 - z * z), u = r.Around(.5), v = r.Around(.5);
			const V3 n{m * std::cos(a), m * std::sin(a), z}, p = b + n * (q * .78);
			if (p.z < .03) continue;
			Leaf(s, p, Norm(n + V3{u, v, .2}), {-n.y, n.x, .3}, r.In(.14, .24) * q * 2, .035, Vary(Made(Surface::Leaf, 0x567A3A, .8), r, .2));
			if (z > -.2 && r.Chance(.5)) Leaf(s, b + n * (q * r.In(.95, 1.12)), Norm(n + V3{v, u, .4}), {-n.y, n.x, .5}, .065, .055, Vary(Made(Surface::Leaf, 0xF3C321, .6), r, .1));
		}
	}
}

void Fern(Shape &s)
{
	Random r(311);
	for (int i = 0; i < 11; i++) {
		const double a = i * 2 * Pi / 11 + r.Around(.2), l = r.In(.55, .85), high = r.In(.42, .62), c = std::cos(a), d = std::sin(a);
		auto on = [&](double t) { return V3{c * l * t, d * l * t, high * std::sin(t * 2.35) - .03}; };
		const V3 path[] = {on(0), on(.25), on(.5), on(.75), on(1)}, side{-d, c, 0};
		s.Tube(path, .010, .003, 4, Made(Surface::Leaf, 0x7A8C3C, .8));
		const Paint p = Vary(Made(Surface::Leaf, 0x5F963A, .72), r, .2);
		for (int k = 2; k < 17; k++) for (double way : {-1.0, 1.0}) {
			const double t = k / 17.0, wide = .23 * std::sin(Pi * std::pow(t, .7)) + .02;
			const V3 along = Norm(on(t + .02) - on(t - .02)), up = Norm(Cross(along, side));
			Leaf(s, on(t), Norm(side * way + along * .45), up.z < 0 ? -up : up, wide, .058, p.Times(.85 + .3 * t));
		}
	}
}

void Reeds(Shape &s)
{
	Random r(313);
	for (int i = 0; i < 85; i++) {
		const double a = r.In(0, 2 * Pi), q = .5 * std::sqrt(r.Unit()), x = r.Around(.35), y = r.Around(.35), high = r.In(.9, 1.55);
		Blade(s, {q * std::cos(a), q * std::sin(a), -.1}, {x, y, 0}, high, .035, Vary(Made(Surface::Leaf, 0x7C9A4A, .75), r, .2));
	}
	for (int i = 0; i < 11; i++) {
		const double a = i * 2.4, q = .42 * std::sqrt((i + .5) / 11), x = r.Around(.10), y = r.Around(.10), high = r.In(1.3, 1.75);
		const V3 foot{q * std::cos(a), q * std::sin(a), -.1}, top = foot + V3{x, y, high};
		s.Bar(foot, top, .010, .007, 5, Made(Surface::Leaf, 0x8B9A55, .8), false);
		s.Lathe(top - V3{0, 0, .22}, {{0, 0}, {.030, .015}, {.032, .17}, {0, .19}}, 8, Vary(Made(Surface::Wood, 0x5C3B25, .95), r, .15));
	}
}

void Grass(Shape &s, bool flowers)
{
	Random r(flowers ? 317 : 331);
	for (int i = 0; i < (flowers ? 70 : 110); i++) {
		const double a = r.In(0, 2 * Pi), q = .42 * std::sqrt(r.Unit()), lean = r.In(.05, .22), b = a + r.Around(1.2), high = r.In(.16, flowers ? .34 : .42) * (1 - q * .7);
		Blade(s, {q * std::cos(a), q * std::sin(a), -.03}, {lean * std::cos(b), lean * std::sin(b), 0}, high, .024, Vary(Made(Surface::Leaf, r.Chance(.12) ? 0xC2B561 : 0x7FA341, .8), r, .2));
	}
	if (!flowers) return;
	constexpr uint32_t PETALS[] = {0xD8352A, 0xFBF6EA, 0x5B78D8, 0xF1C52E};
	for (int i = 0; i < 17; i++) {
		const double a = i * 2.4, q = .40 * std::sqrt((i + .5) / 17), x = r.Around(.05), y = r.Around(.05), high = r.In(.24, .46);
		const V3 foot{q * std::cos(a), q * std::sin(a), 0}, top = foot + V3{x, y, high};
		s.Bar(foot, top, .004, .003, 3, colour::Green, false);
		const double u = r.Around(.5), v = r.Around(.5);
		const Paint p = Vary(Made(Surface::Leaf, PETALS[r.Below(4)], .6), r, .08);
		Bloom(s, top, Norm({u, v, 1}), r.In(.03, .045), p);
	}
}

/** 1 m along the foot of a wall: thickest against it, in uneven tufts. */
void WallGrass(Shape &s, bool weeds)
{
	Random r(weeds ? 353 : 349);
	for (int i = 0; i < (weeds ? 26 : 62); i++) {
		const double y = r.Around(.48), x = .02 + .15 * r.Unit() * r.Unit(), tuft = .55 + .45 * std::sin(y * 11 + 1), high = r.In(.14, .42) * tuft * (1 - 1.2 * std::abs(y) * std::abs(y));
		if (high < .04) continue;
		Blade(s, {x, y, -.05}, {r.In(.03, .16), r.Around(.09), 0}, high + .05, .026, Vary(Made(Surface::Leaf, r.Chance(.22) ? 0xB9AE62 : 0x7F9C45, .8), r, .2));
	}
	if (!weeds) return;
	/* Flat stars of leaves, two with yellow flowers. */
	for (int i = 0; i < 4; i++) {
		const V3 foot{r.In(.07, .15), -.36 + i * .24 + r.Around(.04), .01};
		const int n = 7;
		for (int k = 0; k < n; k++) { const double a = k * 2 * Pi / n + r.Around(.3); Leaf(s, foot, Norm({std::cos(a), std::sin(a), r.In(.25, .8)}), {0, 0, 1}, r.In(.10, .19), .045, Vary(k % 3 ? colour::DeepGreen : colour::Green, r, .18)); }
		if (i % 2) continue;
		const V3 top = foot + V3{r.Around(.03), r.Around(.03), r.In(.14, .22)};
		s.Bar(foot, top, .004, .003, 3, colour::Green, false);
		Bloom(s, top, Norm({.4, r.Around(.3), 1}), .026, Vary(Made(Surface::Leaf, 0xF1C52E, .6), r, .06));
	}
}

/** A vine that spreads like a fan: 5.4 m high, and 2.3 m wide in its upper part. */
void Vine(Shape &s)
{
	Random r(359);
	std::vector<V3> places;
	for (int stem = 0; stem < 9; stem++) {
		const double to = -1 + stem * .25, high = 5.15 - 1.5 * std::abs(to) * std::abs(to) - r.In(0, .7);
		std::vector<V3> path;
		for (double z = -.3; z < high; z += .22) {
			const double t = std::max(0.0, z) / high;
			path.push_back({.05, r.Around(.05) + to * .98 * std::pow(t, .7) * (.55 + .45 * t) + .05 * std::sin(z * 3 + stem), z});
			if (z > .25) places.push_back(path.back());
		}
		s.Tube(path, .026, .006, 5, colour::Bark);
	}
	for (const V3 &at : places) for (int i = 0; i < 6; i++) {
		if (r.Chance(.12)) continue;
		const double turn = r.Around(1.1);
		const V3 p = at + V3{r.In(.03, .15), r.Around(.17), r.Around(.15)};
		Leaf(s, {p.x, std::clamp(p.y, -1.12, 1.12), std::max(p.z, .1)}, Norm({.45, std::sin(turn) * .8, -std::cos(turn) * .8}), {1, 0, .3}, r.In(.12, .18), r.In(.11, .16), Vary(r.Chance(.35) ? colour::Green : colour::DeepGreen, r, .24));
	}
}

/** Stone with worn edges: the space within a number of planes, with soft corners. */
void Rock(Shape &s, V3 c, V3 size, int cuts, double sharp, const Paint &paint, Random &r, bool block = false)
{
	struct Cut { V3 n; double d; };
	std::vector<Cut> planes;
	for (int i = 0; i < cuts; i++) {
		const double z = 1 - 2 * (i + .5) / cuts + r.Around(.12), a = i * 2.399963 + r.Around(.35), m = std::sqrt(std::max(0.0, 1 - z * z)), d = r.In(.74, 1.0);
		planes.push_back({Norm({m * std::cos(a), m * std::sin(a), z}), d});
	}
	if (block) { // Broken along straight lines, with some corners gone.
		for (Cut &q : planes) q.d = q.d * .3 + .98;
		for (const V3 &n : {V3{1, 0, 0}, V3{-1, 0, 0}, V3{0, 1, 0}, V3{0, -1, 0}, V3{0, 0, 1}, V3{0, 0, -1}}) {
			const double x = r.Around(.13), y = r.Around(.13), z = r.Around(.10), d = r.In(.84, .96);
			planes.push_back({Norm(n + V3{x, y, z}), d});
		}
	}
	const double turn = r.In(0, 9);
	constexpr int SIDES = 56, ROWS = 28;
	std::vector<V3> p((ROWS + 1) * SIDES), n(p.size());
	for (int row = 0; row <= ROWS; row++) for (int i = 0; i < SIDES; i++) {
		const double b = Pi * row / ROWS - Pi / 2, a = 2 * Pi * i / SIDES;
		const V3 w{std::cos(b) * std::cos(a), std::cos(b) * std::sin(a), std::sin(b)};
		double sum = 0;
		V3 out;
		for (const Cut &q : planes) {
			const double t = Dot(w, q.n) / q.d;
			if (t <= 0) continue;
			sum += std::pow(t, sharp);
			out = out + q.n * (std::pow(t, sharp - 1) / q.d);
		}
		/* Small dents. */
		const double l = std::pow(sum, -1 / sharp) * (1 + .012 * std::sin(w.x * 13 + turn) * std::sin(w.y * 11 + turn) + .010 * std::sin(w.z * 19 + w.x * 7));
		p[row * SIDES + i] = c + V3{w.x * l * size.x, w.y * l * size.y, w.z * l * size.z};
		n[row * SIDES + i] = Norm({out.x / size.x, out.y / size.y, out.z / size.z});
	}
	const Paint moss = Made(Surface::Leaf, 0x7B8F45, .95);
	for (int row = 0; row < ROWS; row++) for (int i = 0; i < SIDES; i++) {
		const size_t a = row * SIDES + i, b = row * SIDES + (i + 1) % SIDES, d = a + SIDES, e = b + SIDES;
		const V3 m = (p[a] + p[e]) * .5;
		const double green = n[e].z * 1.25 - .62 + .28 * std::sin(m.x * 5 + turn) * std::sin(m.y * 6 + turn);
		/* Layers in the stone. */
		Paint q = paint.Times(1 + .10 * std::sin(m.z * 14 / size.z * .4 + m.x * 1.7 + turn) + r.Around(.035));
q.rgb = Mix(q.rgb, moss.rgb, std::clamp(green * 1.5 + .1, 0.0, .85));
		/* At a sharp edge the light may not come from behind the face. */
		const V3 face = Norm(Cross(p[e] - p[a], p[d] - p[b]));
		auto lit = [&](size_t k) { return Dot(n[k], face) > .3 ? n[k] : Norm(n[k] + face * 1.5); };
		s.Quad({p[a], p[b], p[e], p[d]}, {lit(a), lit(b), lit(e), lit(d)}, q);
	}
}

void Rocks(Shape &s, int index)
{
	Random r(400 + index);
	const Paint grey = Made(Surface::Stone, 0xA39C90, .92, true), warm = Made(Surface::Stone, 0xB9A68C, .92, true);
	switch (index) {
		case piece::BOULDER: Rock(s, {0, 0, .55}, {1.25, 1.0, .95}, 15, 40, grey, r); break;
		case piece::ROCKS:
			Rock(s, {0, 0, .30}, {.75, .60, .58}, 14, 36, warm, r);
			Rock(s, {.78, .42, .15}, {.42, .50, .34}, 12, 32, warm, r);
			Rock(s, {-.30, .82, .10}, {.38, .32, .26}, 12, 32, warm, r);
			Rock(s, {.62, -.58, .06}, {.28, .24, .20}, 11, 30, warm, r);
			Rock(s, {-.75, -.35, .05}, {.22, .26, .16}, 11, 30, warm, r);
			break;
		default: // Slabs that stick out of a hillside.
			for (int i = 0; i < 9; i++) {
				const int row = i / 3;
				const double x = -.62 * row + r.Around(.16), y = (i % 3 - 1) * 1.15 + (row % 2) * .45 + r.Around(.15), high = r.In(.40, .55), wide = r.In(.62, .85), deep = r.In(.65, .9), turn = r.Around(.22), tip = r.In(-.14, -.02);
				const Placed placed(s, s.at.Moved({x, y, .12 + row * .55}).Turned(turn).Tipped(tip));
				Rock(s, {}, {deep, wide, high}, 11, 34, Vary(grey, r, .07), r, true);
			}
			break;
	}
}

void Stump(Shape &s)
{
	Random r(337);
	const Paint bark = colour::Bark;
	s.Lathe({0, 0, -.2}, {{.40, 0}, {.33, .28}, {.28, .55}, {.27, .62}}, 16, bark);
	for (int i = 0; i < 6; i++) { const double a = i * 1.047 + r.Around(.2), l = r.In(.5, .75); const V3 root[] = {{.2 * std::cos(a), .2 * std::sin(a), .25}, {.36 * std::cos(a), .36 * std::sin(a), .08}, {l * std::cos(a), l * std::sin(a), -.12}}; s.Tube(root, .11, .04, 7, bark); }
	for (int i = 0; i < 6; i++) s.Lathe({0, 0, .42 + (5 - i) * .001}, {{.27 - i * .045, 0}, {i == 5 ? 0 : .27 - (i + 1) * .045, 0.0005}}, 16, Made(Surface::Wood, i % 2 == 0 ? 0xD9AE78 : 0xC0915C, .9));
	for (int i = 0; i < 4; i++) { // Mushrooms.
		const double a = 2.2 + i * .38, q = .42 + r.Around(.05), k = r.In(.7, 1.2);
		const V3 at{q * std::cos(a), q * std::sin(a), -.02};
		s.Lathe(at, {{.022 * k, 0}, {.017 * k, .10 * k}}, 8, Made(Surface::Plain, 0xF3E8D2, .8));
		s.Lathe(at + V3{0, 0, .09 * k}, {{0, 0}, {.075 * k, 0}, {.07 * k, .025 * k}, {.04 * k, .055 * k}, {0, .065 * k}}, 12, Made(Surface::Plain, 0xC8472E, .5));
	}
}

} // namespace

void MakeNature(Shape &s, int index)
{
	switch (index) {
		case piece::HAZEL: Hazel(s); break;
		case piece::GORSE: Gorse(s); break;
		case piece::FERN: Fern(s); break;
		case piece::REEDS: Reeds(s); break;
		case piece::GRASS: Grass(s, false); break;
		case piece::WALL_GRASS: WallGrass(s, false); break;
		case piece::WALL_WEEDS: WallGrass(s, true); break;
		case piece::VINE: Vine(s); break;
		case piece::MEADOW: Grass(s, true); break;
		case piece::STUMP: Stump(s); break;
		default: Rocks(s, index); break;
	}
}

} // namespace rv::art
