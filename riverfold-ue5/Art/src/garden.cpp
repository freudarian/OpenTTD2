// Riverfold: fences, plants and things around a house.
#include "kit.h"

namespace rv::art {

void Leaf(Shape &s, V3 at, V3 way, V3 up, double length, double width, const Paint &paint)
{
	const V3 side = Norm(Cross(up, way)), top = Cross(way, side), mid = at + way * (length * .45), tip = at + way * length - top * (length * .12);
	const V3 a = mid - side * (width / 2) + top * (width * .14), b = mid + side * (width / 2) + top * (width * .14);
	const V3 na = Norm(top + side * .28), nb = Norm(top - side * .28);
	s.Tri(at, a, tip, na, na, na, paint);
	s.Tri(at, tip, b, nb, nb, nb, paint.Times(.93));
	/* The two halves above meet along the middle. Leaves are flat, so their material must show both sides. */
}

void Bloom(Shape &s, V3 at, V3 way, double size, const Paint &petals)
{
	const V3 u = Norm(Cross(std::abs(way.z) < .9 ? V3{0, 0, 1} : V3{1, 0, 0}, way)), v = Cross(way, u);
	for (int i = 0; i < 5; i++) {
		const double t = 2 * Pi * i / 5, w = .62;
		auto rim = [&](double a, double r) { return at + (u * std::cos(a) + v * std::sin(a)) * (size * r) + way * (size * .25 * r); };
		s.Quad(at, rim(t - w, .75), rim(t, 1.05), rim(t + w, .75), petals);
	}
	const Paint heart = Made(Surface::Leaf, 0xF5C945, .6);
	for (int i = 0; i < 5; i++) {
		auto rim = [&](int k) { const double a = 2 * Pi * k / 5; return at + (u * std::cos(a) + v * std::sin(a)) * (size * .27) + way * (size * .1); };
		s.Tri(at + way * (size * .28), rim(i), rim(i + 1), heart);
	}
}

namespace {

using namespace colour;

void Pickets(Shape &s, bool gate)
{
	Random r(71 + gate);
	const double half = gate ? .5 : .75;
	const Paint paint = Made(Surface::Wood, 0xFFFFFF, .65, true);
	const Placed placed(s, gate ? s.at.Moved({0, -.5, 0}).Turned(-.45).Moved({0, .5, 0}) : s.at); // The gate stands ajar.
	if (!gate) for (double y : {-half + .045}) {
		s.Box({-.05, y - .045, -.6}, {.05, y + .045, 1.02}, paint, .012);
		s.Lathe({0, y, 1.01}, {{.055, 0}, {.06, .03}, {.03, .06}, {.05, .10}, {.03, .15}, {0, .16}}, 10, paint);
	}
	for (double z : {.24, .68}) s.Box({-.045, -half + (gate ? 0 : .09), z}, {-.012, half, z + .07}, paint, .008);
	const int count = gate ? 7 : 10;
	for (int i = 0; i < count; i++) {
		const double y = -half + (gate ? .07 : .17) + i * (2 * half - (gate ? .14 : .24)) / (count - 1), arc = gate ? .12 * std::cos((i - 3) * .5) : 0, top = .84 + arc + r.Around(.012);
		const Paint p = Vary(paint, r, .05);
		const V3 o[] = {{0, y - .036, .07}, {0, y + .036, .07}, {0, y + .036, top}, {0, y, top + .06}, {0, y - .036, top}};
		s.Plate(o, -.012, .012, p);
	}
}

void Hedge(Shape &s)
{
	Random r(73);
	s.Box({-.20, -.75, -.3}, {.20, .75, .74}, DeepGreen.Times(.35), .08);
	for (int i = 0; i < 1500; i++) {
		const double y = r.Around(.77), t = r.In(0, 2.05);
		V3 p, n;
		if (t < .8) { p = {.22, y, t + .02}; n = {1, 0, .15}; }
		else if (t < 1.25) { p = {.22 - (t - .8), y, .80 + .04 * std::sin(y * 9)}; n = {0, 0, 1}; }
		else { p = {-.22, y, t - 1.24}; n = {-1, 0, .15}; }
		p = p + n * r.Around(.035);
		const V3 way = Norm(n * .5 + V3{r.Around(1), r.Around(1), r.Around(1)});
		Leaf(s, p, way, n, r.In(.07, .10), r.In(.045, .065), Vary(r.Chance(.3) ? Green : DeepGreen, r, .22));
	}
}

void Bush(Shape &s, bool flowers)
{
	Random r(79);
	struct Ball { V3 c; double q; };
	const Ball balls[] = {{{0, 0, .42}, .46}, {{.18, .36, .32}, .34}, {{-.1, -.38, .3}, .33}, {{.26, -.16, .26}, .3}};
	for (const Ball &b : balls) s.Blob(b.c, {b.q * .82, b.q * .82, b.q * .82}, 12, DeepGreen.Times(.35));
	for (const Ball &b : balls) {
		const int count = static_cast<int>(1500 * b.q * b.q * 4);
		for (int i = 0; i < count; i++) {
			const double z = 1 - 2 * (i + .5) / count, a = i * 2.399963, q = std::sqrt(1 - z * z);
			const V3 n{q * std::cos(a), q * std::sin(a), z}, p = b.c + n * (b.q * r.In(.86, 1.04));
			if (p.z < .02) continue;
			Leaf(s, p, Norm(n * .6 + V3{r.Around(1), r.Around(1), r.Around(.8)}), n, r.In(.08, .12), .06, Vary(Green, r, .24));
			if (flowers && n.z > -.1 && r.Chance(.055)) {
				/* Round heads of small flowers. */
				const V3 h = b.c + n * (b.q * 1.05);
				const Paint tint = Vary(Made(Surface::Leaf, r.Chance(.5) ? 0x8FA8E8 : 0xE79AC4, .65), r, .1);
				for (int k = 0; k < 16; k++) {
					const double hz = 1 - 2 * (k + .5) / 16, ha = k * 2.4, hq = std::sqrt(1 - hz * hz);
					const V3 d{hq * std::cos(ha), hq * std::sin(ha), hz};
					if (Dot(d, n) > -.35) Bloom(s, h + d * .06, d, .034, tint);
				}
			}
		}
	}
}

void FlowerBed(Shape &s)
{
	Random r(83);
	s.Lathe({0, 0, -.1}, {{.36, 0}, {.36, .11}, {.28, .15}, {0, .16}}, 18, Soil);
	constexpr uint32_t PETALS[] = {0xF2C230, 0xE4572E, 0xF7F2E8, 0xB565C9, 0xF08BAA};
	for (int i = 0; i < 34; i++) {
		const double a = i * 2.4, q = .33 * std::sqrt((i + .5) / 34), high = r.In(.24, .52);
		const V3 foot{q * std::cos(a), q * std::sin(a), .03}, top = foot + V3{r.Around(.05), r.Around(.05), high};
		s.Bar(foot, top, .006, .005, 4, Green, false);
		for (int k = 0; k < 6; k++) { const double t = r.In(0, 2 * Pi); Leaf(s, Mix(foot, top, r.In(.05, .7)), Norm({std::cos(t), std::sin(t), .8}), {0, 0, 1}, r.In(.12, .18), .045, Vary(Green, r, .2)); }
		Bloom(s, top, Norm({r.Around(.5), r.Around(.5), 1}), r.In(.05, .075), Vary(Made(Surface::Leaf, PETALS[r.Below(5)], .6), r, .08));
	}
}

void Barrel(Shape &s, V3 at, double k, bool water)
{
	const int sides = 18;
	s.Lathe(at, {{0, 0}, {.27 * k, 0}, {.325 * k, .22 * k}, {.34 * k, .42 * k}, {.325 * k, .62 * k}, {.27 * k, .84 * k}, {.235 * k, .84 * k}, {.235 * k, .76 * k}, {0, .76 * k}}, sides, Pine);
	for (double z : {.08, .24, .58, .74}) { const double q = (.27 + .07 * std::sin(Pi * z / .84)) * k; s.Lathe(at + V3{0, 0, z * k}, {{q, 0}, {q + .012 * k, 0}, {q + .012 * k, .045 * k}, {q, .045 * k}}, sides, Iron); }
	if (water) s.Lathe(at, {{.236 * k, .79 * k}, {0, .791 * k}}, sides, Glass);
}

void Bench(Shape &s)
{
	const Paint wood = Made(Surface::Wood, 0xFFFFFF, .6, true);
	for (double y : {-.62, .62}) {
		const V3 leg[] = {{.28, y, 0}, {.25, y, .2}, {.26, y, .4}, {.05, y, .41}, {-.17, y, .42}, {-.24, y, .65}, {-.28, y, .86}}, back[] = {{-.17, y, .42}, {-.2, y, .2}, {-.28, y, 0}}, arm[] = {{.26, y, .4}, {.27, y, .6}, {.12, y, .64}, {-.22, y, .62}};
		s.Tube(leg, .022, .02, 8, Iron);
		s.Tube(back, .022, .022, 8, Iron);
		s.Tube(arm, .018, .018, 8, Iron);
	}
	for (int i = 0; i < 4; i++) s.Box({-.14 + i * .11, -.75, .43}, {-.045 + i * .11, .75, .455}, wood, .008);
	for (int i = 0; i < 3; i++) s.Beam({-.195 - i * .034, -.75, .54 + i * .12}, {-.195 - i * .034, .75, .54 + i * .12}, {-.28, 0, 1}, .09, .024, wood, .008);
}

void Pots(Shape &s)
{
	Random r(89);
	struct { double x, y, k; } all[] = {{0, 0, 1}, {.10, .36, .72}, {.24, .16, .55}};
	int kind = 0;
	for (const auto &[x, y, k] : all) {
		const V3 at{x, y, 0};
		s.Lathe(at, {{0, 0}, {.13 * k, 0}, {.18 * k, .27 * k}, {.205 * k, .27 * k}, {.205 * k, .34 * k}, {.17 * k, .34 * k}, {.17 * k, .29 * k}, {0, .29 * k}}, 16, Vary(Made(Surface::Tile, 0xC9704A, .8), r, .12));
		if (kind == 0) { // Clipped ball on a stem.
			s.Bar(at + V3{0, 0, .28}, at + V3{0, 0, .75}, .02, .016, 6, Bark);
			s.Blob(at + V3{0, 0, .93}, {.22, .22, .22}, 12, DeepGreen.Times(.35));
			for (int i = 0; i < 420; i++) { const double z = 1 - 2 * (i + .5) / 420, a = i * 2.399963, q = std::sqrt(1 - z * z); const V3 n{q * std::cos(a), q * std::sin(a), z}; Leaf(s, at + V3{0, 0, .93} + n * .24, Norm(n * .5 + V3{r.Around(1), r.Around(1), r.Around(1)}), n, .065, .04, Vary(DeepGreen, r, .2)); }
		} else {
			for (int i = 0; i < 46; i++) { const double a = i * 2.4; Leaf(s, at + V3{0, 0, .29 * k}, Norm({std::cos(a), std::sin(a), r.In(.4, 2)}), {0, 0, 1}, r.In(.16, .30) * k * 1.3, .05, Vary(Green, r, .2)); }
			for (int i = 0; i < 12; i++) { const double a = i * 2.4; Bloom(s, at + V3{.11 * std::cos(a) * k * 1.2, .11 * std::sin(a) * k * 1.2, (.29 + r.In(.18, .34)) * k}, Norm({std::cos(a), std::sin(a), 1.5}), .042, Vary(Made(Surface::Leaf, kind == 1 ? 0xE8486A : 0xF7C23C, .6), r, .1)); }
		}
		kind++;
	}
}

void Logs(Shape &s)
{
	Random r(97);
	for (double y : {-.95, .95}) for (double x : {.06, .42}) s.Box({x - .03, y - .03, -.2}, {x + .03, y + .03, 1.05}, DarkOak, .01);
	int row = 0;
	for (double z = .1; z < .95; z += .145, row++) for (double y = -.82 + row % 2 * .08; y < .86; y += .168) {
		const double q = r.In(.064, .082), out = r.Around(.03);
		s.Bar({.03, y, z}, {.44 + out, y, z}, q, q, 10, Vary(Bark, r, .2), false);
		const V3 end{.44 + out, y, z};
		for (int i = 0; i < 10; i++) { const double a = i * Pi / 5, b = a + Pi / 5; s.Tri(end, end + V3{0, q * std::cos(a), q * std::sin(a)}, end + V3{0, q * std::cos(b), q * std::sin(b)}, Vary(Made(Surface::Wood, 0xDDB27A, .85), r, .03)); }
	}
	s.Beam({-.02, 0, 1.24}, {.62, 0, 1.06}, {0, 1, 0}, 2.2, .05, DarkOak, .012);
}

void Crates(Shape &s)
{
	Random r(101);
	auto crate = [&](V3 at, double turn, uint32_t fruit) {
		const Placed placed(s, s.at.Moved(at).Turned(turn));
		for (double k : {-1.0, 1.0}) for (int i = 0; i < 3; i++) {
			s.Box({k * .19 - .01, -.28, .02 + i * .095}, {k * .19 + .01, .28, .095 + i * .095}, Vary(Pine, r, .12), .006);
			s.Box({-.178, k * .27 - .01, .02 + i * .095}, {.178, k * .27 + .01, .095 + i * .095}, Vary(Pine, r, .12), .006);
		}
		s.Box({-.178, -.26, .02}, {.178, .26, .17}, DarkOak, .005);
		for (int i = 0; i < 4; i++) for (int j = 0; j < 6; j++) s.Blob({-.13 + i * .087, -.215 + j * .086, .215 + r.In(0, .05)}, {.045, .045, .043}, 8, Vary(Made(Surface::Plain, fruit, .45), r, .15));
	};
	crate({0, -.34, 0}, .06, 0xD8362B);
	crate({.02, .30, 0}, -.09, 0xF0952A);
	crate({-.02, -.05, .315}, .12, 0x8DB43C);
}

void Bicycle(Shape &s)
{
	/* Leans against the wall behind it. */
	const Placed placed(s, s.at.Moved({.30, 0, 0}).Tipped(-.16));
	const Paint paint = Made(Surface::Metal, 0xFFFFFF, .4, true);
	for (double y : {-.52, .52}) {
		std::vector<V3> tyre;
		for (int i = 0; i <= 28; i++) { const double t = 2 * Pi * i / 28; tyre.push_back({0, y + .33 * std::cos(t), .345 + .33 * std::sin(t)}); }
		s.Tube(tyre, .017, .017, 6, Iron.Times(.5));
		for (int i = 0; i < 14; i++) { const double t = 2 * Pi * i / 14; s.Bar({i % 2 * .03 - .015, y, .345}, {0, y + .32 * std::cos(t), .345 + .32 * std::sin(t)}, .0025, .0025, 3, Zinc, false); }
		s.Bar({-.04, y, .345}, {.04, y, .345}, .02, .02, 8, Zinc);
		const V3 guard[] = {{0, y - .30, .58}, {0, y - .13, .705}, {0, y + .09, .715}, {0, y + .27, .61}};
		s.Tube(guard, .024, .024, 6, paint);
	}
	const V3 seat{0, -.20, .84}, crank{0, -.06, .32}, head{0, .36, .80}, rear{0, -.52, .345}, front{0, .52, .345};
	for (auto [a, b] : {std::pair{seat, crank}, {crank, head}, {Mix(seat, crank, .15), head}, {rear, crank}, {rear, Mix(seat, crank, .15)}, {head, front}}) s.Bar(a, b, .017, .017, 8, paint);
	s.Bar(head, head + V3{0, -.04, .20}, .013, .013, 8, Zinc);
	const V3 bar[] = {{-.27, .16, .98}, {-.18, .28, 1.0}, {0, .32, 1.0}, {.18, .28, 1.0}, {.27, .16, .98}};
	s.Tube(bar, .012, .012, 8, Zinc);
	s.Blob(seat + V3{0, -.02, .06}, {.075, .13, .035}, 12, DarkOak);
	s.Bar({-.025, -.06, .32}, {.025, -.06, .32}, .09, .09, 16, Zinc);
	/* Basket with flowers. */
	s.Lathe({0, .50, .82}, {{.10, 0}, {.15, .20}, {.135, .20}, {.10, .08}, {0, .08}}, 12, Pine);
	Random r(103);
	for (int i = 0; i < 26; i++) { const double a = i * 2.4; Leaf(s, {.09 * std::cos(a), .5 + .09 * std::sin(a), .98}, Norm({std::cos(a), std::sin(a), 1.3}), {0, 0, 1}, .11, .05, Vary(Green, r, .2)); if (i % 2 == 0) Bloom(s, {.1 * std::cos(a), .5 + .1 * std::sin(a), 1.08}, Norm({std::cos(a), std::sin(a), 2}), .04, Made(Surface::Leaf, i % 4 == 0 ? 0xF26B8A : 0xFFF3E0, .6)); }
}

void Laundry(Shape &s)
{
	Random r(107);
	for (double y : {-1.9, 1.9}) { s.Box({-.045, y - .045, -.5}, {.045, y + .045, 1.95}, Pine, .012); s.Box({-.35, y - .035, 1.84}, {.35, y + .035, 1.91}, Pine, .012); }
	constexpr uint32_t CLOTH[] = {0xF7F3EA, 0x7FA7C9, 0xD9604C, 0xF0CF7A, 0xF7F3EA, 0x8FB68A};
	for (double x : {-.28, .28}) {
		auto rope = [&](double y) { return 1.93 - .12 * (1 - y * y / 3.61); };
		std::vector<V3> line;
		for (int i = 0; i <= 12; i++) { const double y = -1.9 + i * 3.8 / 12; line.push_back({x, y, rope(y)}); }
		s.Tube(line, .007, .007, 4, White);
		double y = -1.7;
		while (y < 1.2) {
			const double w = r.In(.38, .72), h = r.In(.5, 1.05), phase = r.In(0, 6);
			const Paint p = Made(Surface::Cloth, CLOTH[r.Below(6)], .9);
			auto on = [&](int i, int k, double d) { const double u = i / 8.0, t = k / 6.0; return V3{x + d + t * (.05 * std::sin(phase + u * 9) + .10 * t), y + w * u, rope(y + w * u) - h * t}; };
			for (int i = 0; i < 8; i++) for (int k = 0; k < 6; k++) {
				s.Quad(on(i, k + 1, .006), on(i + 1, k + 1, .006), on(i + 1, k, .006), on(i, k, .006), p);
				s.Quad(on(i, k, -.006), on(i + 1, k, -.006), on(i + 1, k + 1, -.006), on(i, k + 1, -.006), p);
			}
			for (double u : {.06, .94}) s.Box({x - .014, y + w * u - .01, rope(y + w * u) - .05}, {x + .014, y + w * u + .01, rope(y + w * u) + .035}, Pine, .004);
			y += w + r.In(.08, .25);
		}
	}
}

} // namespace

void MakeGarden(Shape &s, int index)
{
	switch (index) {
		case piece::PICKETS: Pickets(s, false); break;
		case piece::GATE: Pickets(s, true); break;
		case piece::HEDGE: Hedge(s); break;
		case piece::BUSH: Bush(s, true); break;
		case piece::FLOWERS: FlowerBed(s); break;
		case piece::BENCH: Bench(s); break;
		case piece::BARREL: Barrel(s, {}, 1, true); break;
		case piece::POTS: Pots(s); break;
		case piece::LOGS: Logs(s); break;
		case piece::CRATES: Crates(s); break;
		case piece::BICYCLE: Bicycle(s); break;
		case piece::LAUNDRY: Laundry(s); break;
		default: break;
	}
}

} // namespace rv::art
