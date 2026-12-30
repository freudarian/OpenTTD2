// Riverfold: what nature puts along the water: stones, reeds, sedge, irises, dune grass and what the waves leave behind. z = 0 is the ground, or the water for plants that stand in it.
#include "kit.h"

namespace rv::art {

namespace {

constexpr uint32_t STONES[] = {0x8E8A82, 0xA39A8B, 0x76746F, 0xB4A894, 0x86796A, 0x9C9C98, 0x6E6A66};

/** A leaf that bends over: four parts, thin at its end. */
void Bent(Shape &s, V3 foot, double yaw, double reach, double high, double width, double droop, const Paint &p)
{
	const V3 way{std::cos(yaw), std::sin(yaw), 0}, side{-way.y, way.x, 0};
	constexpr int N = 5;
	auto at = [&](double t) { return foot + way * (reach * (.25 * t + .75 * t * t)) + V3{0, 0, high * std::sin(t * Pi * .5 * (1 + droop))}; };
	V3 a = at(0);
	double wide = width * .7;
	for (int i = 1; i <= N; i++) {
		const double t = static_cast<double>(i) / N, next = i == N ? .001 : width * (t < .45 ? .7 + .6 * t : 1.4 * (1 - t) + .2);
		const V3 b = at(t);
		V3 n = Norm(Cross(b - a, side));
		if (n.z < 0) n = -n;
		n = Norm(n * .6 + V3{0, 0, .8}); // Lit like the meadow around it.
		const Paint q = p.Times(.60 + .40 * t);
		V3 c[] = {a - side * (wide / 2), a + side * (wide / 2), b + side * (next / 2), b - side * (next / 2)};
		if (Dot(Cross(c[1] - c[0], c[2] - c[0]), n) < 0) { std::swap(c[0], c[1]); std::swap(c[2], c[3]); }
		s.Tri(c[0], c[1], c[2], n, n, n, q);
		if (i < N) s.Tri(c[0], c[2], c[3], n, n, n, q);
		a = b; wide = next;
	}
}

/** A stone that the water has made round. Below `wet` it is dark and shines. Above `moss` it can be green on top. */
void Round(Shape &s, V3 c, V3 size, double yaw, int sides, const Paint &paint, Random &r, double wet = -1, double moss = 1e9)
{
	const int rows = std::max(4, sides / 2);
	const double a1 = r.In(0, 9), a2 = r.In(0, 9), a3 = r.In(0, 9), flat = r.In(.75, 1.0), lump = r.In(.05, .13);
	/* Flat sides where it has been broken long ago, only on larger ones. */
	std::vector<std::pair<V3, double>> cuts;
	if (sides >= 14) for (int i = 0; i < 7; i++) { const double z = r.In(-.5, .9), a = i * 2.4 + r.Around(.5), m = std::sqrt(1 - z * z), d = r.In(.72, .95); cuts.push_back({V3{m * std::cos(a), m * std::sin(a), z}, d}); }
	auto place = [&](int row, int i) {
		const double b = Pi * row / rows - Pi / 2, a = 2 * Pi * (i % sides) / sides;
		V3 w{std::cos(b) * std::cos(a), std::cos(b) * std::sin(a), std::sin(b)};
		double l = 1 + lump * (std::sin(w.x * 2.3 + a1) + std::sin(w.y * 2.7 + a2) + .7 * std::sin(w.z * 3.1 + w.x * 1.7 + a3));
		double sum = std::pow(1 / l, 9);
		for (const auto &[n, d] : cuts) if (const double t = Dot(w, n) / d; t > 0) sum += std::pow(t, 9);
		l = std::pow(sum, -1.0 / 9);
		w = {w.x * l * size.x, w.y * l * size.y, (w.z > 0 ? w.z * flat : w.z) * l * size.z};
		return c + V3{w.x * std::cos(yaw) - w.y * std::sin(yaw), w.x * std::sin(yaw) + w.y * std::cos(yaw), w.z};
	};
	auto normal = [&](int row, int i) {
		if (row == 0) return V3{0, 0, -1};
		if (row == rows) return V3{0, 0, 1};
		return Norm(Cross(place(row, i + 1) - place(row, i + sides - 1), place(row + 1, i) - place(row - 1, i)));
	};
	for (int row = 0; row < rows; row++) for (int i = 0; i < sides; i++) {
		const V3 p[] = {place(row, i), place(row, i + 1), place(row + 1, i + 1), place(row + 1, i)}, n[] = {normal(row, i), normal(row, i + 1), normal(row + 1, i + 1), normal(row + 1, i)};
		const double z = (p[0].z + p[2].z) / 2, up = (n[0].z + n[2].z) / 2;
		Paint q = paint;
		if (z > moss && up > .72 + .16 * std::sin(i * .9 + a1) + .12 * std::sin(i * 2.3 + row * 1.9 + a2) + r.Around(.10)) q = Made(Surface::Plain, r.Chance(.5) ? 0x66753C : 0x59692F, .95).Times(.85 + .3 * r.Unit());
		else if (z < wet) { q = q.Times(.50); q.rough = .22; }
		if (row > 0) s.Tri(p[0], p[1], p[2], n[0], n[1], n[2], q);
		if (row < rows - 1) s.Tri(p[0], p[2], p[3], n[0], n[2], n[3], q);
	}
}
Paint StoneOf(Random &r) { const uint32_t hex = STONES[r.Below(static_cast<int>(std::size(STONES)))]; return Vary(Made(Surface::Stone, hex, .85), r, .12); }

/** Small round stones on the ground, 2 m across. Many in the middle, few at the edge. */
void Pebbles(Shape &s)
{
	Random r(1201);
	for (int i = 0; i < 64; i++) {
		const double a = r.In(0, 2 * Pi), q = 1.05 * std::pow(r.Unit(), .75), size = r.In(.025, .075) * (r.Chance(.12) ? 1.7 : 1), wide = r.In(.65, .95), high = r.In(.40, .65), yaw = r.In(0, Pi);
		Round(s, {q * std::cos(a), q * std::sin(a) * .8, size * high * .35}, {size, size * wide, size * high}, yaw, 8, StoneOf(r), r);
	}
}

/** Stones of the size of a head or a loaf, half in the water. */
void Stones(Shape &s)
{
	Random r(1213);
	for (int i = 0; i < 13; i++) {
		const double a = i * 2.4 + r.Around(.4), q = .95 * std::sqrt((i + .4) / 13), size = r.In(.10, .27) * (1.15 - .4 * q), wide = r.In(.65, .95), high = r.In(.5, .75), yaw = r.In(0, Pi);
		Round(s, {q * std::cos(a) * .8, q * std::sin(a) * 1.25, size * high * .25}, {size, size * wide, size * high}, yaw, 14, StoneOf(r), r, .06);
	}
	for (int i = 0; i < 22; i++) {
		const double a = r.In(0, 2 * Pi), q = r.In(.4, 1.25), size = r.In(.03, .07), yaw = r.In(0, Pi);
		Round(s, {q * std::cos(a) * .8, q * std::sin(a) * 1.2, size * .2}, {size, size * .8, size * .55}, yaw, 8, StoneOf(r), r, .02);
	}
}

/** A few large ones with moss on their backs, and small ones at their feet. */
void Boulders(Shape &s)
{
	Random r(1217);
	struct Big { double x, y, size, yaw; };
	for (const Big &b : {Big{0, 0, .72, .4}, {.35, 1.15, .50, 1.9}, {-.45, -.95, .42, 2.7}, {.75, -.55, .30, .9}}) Round(s, {b.x, b.y, b.size * .22}, {b.size, b.size * .78, b.size * .62}, b.yaw, 40, StoneOf(r), r, .07, b.size * .55);
	for (int i = 0; i < 18; i++) {
		const double a = r.In(0, 2 * Pi), q = r.In(.8, 1.7), size = r.In(.04, .13), yaw = r.In(0, Pi);
		Round(s, {q * std::cos(a) * .8, q * std::sin(a), size * .2}, {size, size * .8, size * .6}, yaw, 9, StoneOf(r), r, .04);
	}
}

/** Bulrushes: broad leaves and thick brown heads, taller than the thin reeds. */
void Cattails(Shape &s)
{
	Random r(1223);
	for (int i = 0; i < 46; i++) {
		const double a = r.In(0, 2 * Pi), q = .55 * std::sqrt(r.Unit()), way = a + r.Around(.9), reach = r.In(.10, .55), high = r.In(1.1, 1.9), droop = r.In(0, .35);
		Bent(s, {q * std::cos(a), q * std::sin(a), -.25}, way, reach, high, .042, droop, Vary(Made(Surface::Leaf, r.Chance(.15) ? 0xB0A45C : 0x6E9145, .7), r, .18));
	}
	for (int i = 0; i < 9; i++) {
		const double a = i * 2.4, q = .45 * std::sqrt((i + .5) / 9), x = r.Around(.12), y = r.Around(.12), high = r.In(1.55, 2.15);
		const V3 foot{q * std::cos(a), q * std::sin(a), -.25}, top = foot + V3{x, y, high};
		s.Bar(foot, top, .011, .007, 6, Made(Surface::Leaf, 0x8B9A55, .8), false);
		s.Lathe(top - V3{0, 0, .34}, {{0, 0}, {.030, .012}, {.033, .05}, {.033, .21}, {.028, .235}, {.006, .245}, {.005, .34}, {0, .345}}, 9, Vary(Made(Surface::Cloth, 0x6A3F24, .95), r, .12));
	}
}

/** Sedge: a tuft that hangs over on all sides. */
void Sedge(Shape &s)
{
	Random r(1229);
	for (int i = 0; i < 74; i++) {
		const double a = r.In(0, 2 * Pi), q = .10 * std::sqrt(r.Unit()), reach = r.In(.18, .55), high = r.In(.28, .58), droop = r.In(.35, .85);
		Bent(s, {q * std::cos(a), q * std::sin(a), -.04}, a + r.Around(.35), reach, high, .020, droop, Vary(Made(Surface::Leaf, r.Chance(.16) ? 0xC0B266 : 0x7C9C43, .75), r, .18));
	}
	for (int i = 0; i < 7; i++) {
		const double a = r.In(0, 2 * Pi), lean = r.In(.05, .2), high = r.In(.5, .72);
		const V3 top{lean * std::cos(a), lean * std::sin(a), high};
		s.Bar({0, 0, 0}, top, .005, .003, 4, Made(Surface::Leaf, 0x8F9A50, .8), false);
		s.Blob(top, {.011, .011, .035}, 6, Made(Surface::Leaf, 0x7B5B33, .9));
	}
}

/** Yellow irises: leaves like swords, and flowers with three petals. */
void Iris(Shape &s)
{
	Random r(1231);
	for (int i = 0; i < 34; i++) {
		const double a = r.In(0, 2 * Pi), q = .32 * std::sqrt(r.Unit()), reach = r.In(.04, .22), high = r.In(.55, .95), droop = r.In(0, .15);
		Bent(s, {q * std::cos(a), q * std::sin(a), -.1}, a + r.Around(.8), reach, high, .048, droop, Vary(Made(Surface::Leaf, 0x5F8F4A, .65), r, .15));
	}
	for (int i = 0; i < 8; i++) {
		const double a = i * 2.4, q = .26 * std::sqrt((i + .5) / 8), x = r.Around(.07), y = r.Around(.07), high = r.In(.72, 1.05), turn = r.In(0, 2);
		const V3 foot{q * std::cos(a), q * std::sin(a), -.1}, top = foot + V3{x, y, high};
		s.Bar(foot, top, .008, .006, 5, Made(Surface::Leaf, 0x6F9447, .8), false);
		const Paint petal = Vary(Made(Surface::Leaf, 0xF3C81F, .6), r, .08);
		for (int k = 0; k < 3; k++) { const double b = turn + k * 2 * Pi / 3; Bent(s, top, b, .075, .035, .055, .9, petal); Bent(s, top, b + Pi / 3, .02, .075, .025, 0, petal); }
		s.Blob(top + V3{0, 0, .012}, {.014, .014, .018}, 6, Made(Surface::Leaf, 0xC98A18, .7));
	}
}

/** Pale grass that holds the sand of a dune. */
void DuneGrass(Shape &s)
{
	Random r(1237);
	for (int i = 0; i < 88; i++) {
		const double a = r.In(0, 2 * Pi), q = .30 * std::sqrt(r.Unit()), way = a * .5 + r.Around(1.3), reach = r.In(.12, .50), high = r.In(.35, .82), droop = r.In(.1, .5);
		Bent(s, {q * std::cos(a), q * std::sin(a), -.05}, way, reach, high, .015, droop, Vary(Made(Surface::Leaf, r.Chance(.3) ? 0xD3C48A : 0xA3AE6C, .85), r, .15));
	}
	for (int i = 0; i < 9; i++) {
		const double a = r.In(0, 2 * Pi), lean = r.In(.05, .25), high = r.In(.75, 1.0);
		const V3 top{lean * std::cos(a), lean * std::sin(a), high};
		s.Bar({0, 0, 0}, top, .005, .003, 4, Made(Surface::Leaf, 0xC7B878, .85), false);
		s.Blob(top, {.014, .014, .075}, 6, Made(Surface::Leaf, 0xDCCB92, .9));
	}
}

/** What the last high water left: weed, sticks and shells, 2.4 m along y. */
void Wrack(Shape &s)
{
	Random r(1249);
	auto bend = [](double y) { return .12 * std::sin(y * 2.1) + .05 * std::sin(y * 5.3); };
	for (int i = 0; i < 90; i++) {
		const double y = r.In(-1.2, 1.2), x = bend(y) + r.Around(.11) * (1.25 - std::abs(y) * .6), way = r.In(0, 2 * Pi), reach = r.In(.06, .20), high = r.In(.012, .05);
		Bent(s, {x, y, .004}, way, reach, high, .022, .8, Vary(Made(Surface::Leaf, r.Chance(.3) ? 0x5A6B2C : r.Chance(.5) ? 0x4A3A22 : 0x6E5A2E, .5), r, .2));
	}
	for (int i = 0; i < 7; i++) {
		const double y = r.In(-1.1, 1.1), x = bend(y) + r.Around(.15), way = r.In(0, Pi), half = r.In(.06, .22);
		const V3 d{half * std::cos(way), half * std::sin(way), .01};
		s.Bar(V3{x, y, .025} - d, V3{x, y, .025} + d, .010, .006, 6, Vary(Made(Surface::Wood, 0xB9A88E, .9), r, .12));
	}
	for (int i = 0; i < 12; i++) {
		const double y = r.In(-1.15, 1.15), x = bend(y) + r.Around(.35), size = r.In(.018, .035), yaw = r.In(0, Pi);
		Round(s, {x, y, size * .2}, {size, size * .85, size * .45}, yaw, 8, Vary(Made(Surface::Stone, r.Chance(.4) ? 0xF1D9C4 : 0xF6F1E6, .45), r, .06), r);
	}
}

} // namespace

void MakeBank(Shape &s, int index)
{
	switch (index) {
		case piece::PEBBLES: Pebbles(s); break;
		case piece::BANK_STONES: Stones(s); break;
		case piece::BANK_BOULDERS: Boulders(s); break;
		case piece::CATTAILS: Cattails(s); break;
		case piece::SEDGE: Sedge(s); break;
		case piece::WATER_IRIS: Iris(s); break;
		case piece::DUNE_GRASS: DuneGrass(s); break;
		default: Wrack(s);
	}
}

} // namespace rv::art
