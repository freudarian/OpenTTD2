// Riverfold: trees with a real leaf for each leaf.
#include "kit.h"

namespace rv::art {

namespace {

/** Places spread evenly over the outside of a set of round lobes, and not inside another one. */
struct Twig { V3 at, out; int lobe; };
std::vector<Twig> Twigs(const std::vector<Lobe> &lobes, double spacing)
{
	std::vector<Twig> all;
	for (int k = 0; k < static_cast<int>(lobes.size()); k++) {
		const auto &[c, r] = lobes[k];
		const double area = 4 * Pi * std::pow((std::pow(r.x * r.y, 1.6) + std::pow(r.x * r.z, 1.6) + std::pow(r.y * r.z, 1.6)) / 3, 1 / 1.6);
		const int count = static_cast<int>(area / (spacing * spacing));
		for (int i = 0; i < count; i++) {
			const double z = 1 - 2 * (i + .5) / count, a = i * 2.399963, q = std::sqrt(1 - z * z);
			const V3 d{q * std::cos(a), q * std::sin(a), z}, p = c + V3{d.x * r.x, d.y * r.y, d.z * r.z};
			bool inside = false;
			for (int m = 0; m < static_cast<int>(lobes.size()); m++) {
				const V3 e = p - lobes[m].c, f = lobes[m].r;
				inside |= m != k && Dot({e.x / f.x, e.y / f.y, e.z / f.z}, {e.x / f.x, e.y / f.y, e.z / f.z}) < .8;
			}
			if (!inside) all.push_back({p, Norm({d.x / r.x, d.y / r.y, d.z / r.z}), k});
		}
	}
	return all;
}

} // namespace

void Branch(Shape &s, V3 a, V3 b, double r0, double r1, double bend, int sides, const Paint &p, Random &r)
{
	bend = std::min(bend, Len(b - a) * .15);
	V3 path[7];
	const V3 off{r.Around(bend), r.Around(bend), r.In(-.3, 1) * bend};
	for (int i = 0; i < 7; i++) { const double t = i / 6.0; path[i] = Mix(a, b, t) + off * std::sin(Pi * t); }
	s.Tube(path, r0, r1, sides, p);
}

void Foliage(Shape &s, const std::vector<Lobe> &lobes, const std::vector<V3> &forks, const Leafage &style, const Paint &bark, Random &r)
{
	const double k = style.spacing / .42;
	for (const Twig &t : Twigs(lobes, style.spacing)) {
		if (r.Chance(.35)) Branch(s, forks[t.lobe], t.at, .035 * k, .010 * k, .10, 4, bark, r);
		const double light = std::clamp((t.at.z - style.low) / (style.high - style.low) * .7 + t.out.z * .3, 0.0, 1.0);
		for (int i = 0; i < style.count; i++) {
			const bool deep = i % 3 == 0;
			const double x = r.Around(.30), y = r.Around(.30), z = r.Around(.26), back = deep ? .34 : r.In(-.10, .12);
			const V3 p = t.at + (V3{x, y, z} - t.out * back) * k;
			const double out = r.In(.1, .9), u = r.Around(1), v = r.Around(1), w = r.Around(.7) - .2;
			Paint c = deep ? style.shade : style.leaf;
			if (!deep) c.rgb = Mix(style.leaf.rgb, style.sun.rgb, std::clamp(light + r.Around(.3), 0.0, 1.0));
			const double size = deep ? 1.25 : 1, length = r.In(.85, 1.2), width = r.In(.85, 1.15);
			Leaf(s, p, Norm(t.out * out + V3{u, v, w}), Norm(t.out + V3{0, 0, .5}), size * style.length * length, size * style.width * width, Vary(c, r, .16));
		}
	}
}

void Trunk(Shape &s, std::span<const V3> path, double r0, double r1, int roots, const Paint &bark, Random &r)
{
	s.Tube(path, r0, r1, 14, bark);
	const double k = r0 / .42;
	for (int i = 0; i < roots; i++) {
		const double a = i * 2 * Pi / roots + r.Around(.25), l = r.In(.55, .85) * k, c = std::cos(a), d = std::sin(a);
		const V3 root[] = {{.12 * k * c, .12 * k * d, .75 * k}, {.33 * k * c, .33 * k * d, .25 * k}, {l * c, l * d, -.02}, {l * 1.4 * c, l * 1.4 * d, -.25}};
		s.Tube(root, .16 * k, .06 * k, 8, bark);
	}
}

namespace {

void Oak(Shape &s)
{
	Random r(211);
	/* Large lobes in a ring and above it, each with smaller ones on its outside, so that light and dark take turns. */
	std::vector<Lobe> lobes{{{.1, -.1, 6.5}, {1.5, 1.5, 1.15}}};
	for (int i = 0; i < 6; i++) {
		const double a = i * Pi / 3 + r.Around(.3), q = r.In(1.75, 2.25), high = i % 2 == 0 ? r.In(5.1, 5.6) : r.In(4.2, 4.6), size = r.In(1.05, 1.35);
		lobes.push_back({{q * std::cos(a), q * std::sin(a), high}, {size, size, size * .72}});
	}
	for (int i = 0, large = static_cast<int>(lobes.size()); i < 15; i++) {
		const Lobe &on = lobes[i % large];
		const double a = i * 2.4 + r.Around(.4), size = r.In(.5, .78);
		lobes.push_back({on.c + V3{on.r.x * .95 * std::cos(a), on.r.y * .95 * std::sin(a), on.r.z * r.In(-.1, .95)}, {size, size, size * .75}});
	}
	const Paint bark = colour::Bark;
	const V3 trunk[] = {{0, 0, -.5}, {.02, 0, .3}, {.06, .03, 1.0}, {.03, .08, 1.8}, {-.03, .05, 2.6}, {0, 0, 3.3}};
	Trunk(s, trunk, .42, .24, 6, bark, r);
	std::vector<V3> forks;
	for (size_t k = 0; k < lobes.size(); k++) {
		const V3 from = k % 2 == 0 ? trunk[5] : trunk[4], to = lobes[k].c - V3{0, 0, lobes[k].r.z * .35};
		if (k < 7) Branch(s, from - V3{0, 0, .1}, to, .17, .07, .22, 9, bark, r); else Branch(s, forks[(k - 7) % 7], to, .07, .035, .10, 6, bark, r);
		forks.push_back(to);
	}
	Foliage(s, lobes, forks, {Made(Surface::Leaf, 0x35602C, .8), Made(Surface::Leaf, 0x5F9A35, .7), Made(Surface::Leaf, 0x8DBB45, .7), 3.6, 7.8}, bark, r);
}

void Birch(Shape &s)
{
	Random r(223);
	const Paint white = Made(Surface::Wood, 0xEFEBE0, .8), dark = Made(Surface::Wood, 0x3A3633, .9);
	V3 trunk[12];
	for (int i = 0; i < 12; i++) { const double t = i / 11.0; trunk[i] = {.16 * std::sin(t * 4), .10 * std::sin(t * 5 + 1) - .084, -.4 + 8.2 * t}; }
	s.Tube(trunk, .17, .025, 12, white);
	/* Dark marks on the bark. */
	for (int i = 0; i < 46; i++) {
		const double t = r.In(.05, .7), a = r.In(0, 2 * Pi), f = t * 11, q = .17 - .145 * t;
		const int k = static_cast<int>(f);
		const V3 c = Mix(trunk[k], trunk[k + 1], f - k), wide{-std::sin(a), std::cos(a), 0}, out{std::cos(a), std::sin(a), 0};
		s.Blob(c + out * (q - .006), {.02 + std::abs(wide.x) * .05, .02 + std::abs(wide.y) * .05, r.In(.012, .03)}, 8, dark);
	}
	/* Thin branches go up and then hang down, with leaves along the hanging part. */
	for (int i = 0; i < 74; i++) {
		const double t = .30 + .68 * (i + .5) / 74, a = i * 2.399963, f = t * 11, reach = (1.75 * std::sin(Pi * std::pow((t - .16) / .88, .8)) + .15) * r.In(.75, 1.12);
		const int k = static_cast<int>(f);
		const V3 from = Mix(trunk[k], trunk[std::min(k + 1, 11)], f - k), out{std::cos(a), std::sin(a), 0};
		const double hang = r.In(.7, 1.5) * std::min(1.0, reach);
		V3 path[9];
		for (int j = 0; j < 9; j++) { const double u = j / 8.0; path[j] = from + out * (reach * std::sin(u * Pi / 2)) + V3{0, 0, .75 * reach * std::sin(Pi * std::min(1.0, u * 1.25)) * .6 - hang * u * u}; }
		s.Tube(path, .028, .005, 5, dark);
		const int leaves = static_cast<int>(105 * reach) + 30;
		for (int j = 0; j < leaves; j++) {
			const double u = r.In(.22, 1.0) * 8;
			const int m = std::min(7, static_cast<int>(u));
			const V3 p = Mix(path[m], path[m + 1], u - m) + V3{r.Around(.20), r.Around(.20), r.Around(.16) - .06};
			Paint c = Made(Surface::Leaf, 0x7FAE3E, .65);
			c.rgb = Mix(c.rgb, Rgb(0xC3CF55), std::clamp(p.z / 9 - .2 + r.Around(.3), 0.0, 1.0));
			Leaf(s, p, Norm({out.x * .4 + r.Around(.8), out.y * .4 + r.Around(.8), r.In(-1.2, .1)}), Norm(out * .6 + V3{0, 0, 1}), r.In(.12, .17), r.In(.085, .115), Vary(c, r, .16));
		}
	}
}

void Spruce(Shape &s)
{
	Random r(227);
	const Paint bark = Made(Surface::Wood, 0x6B4F3C, .95), dark = Made(Surface::Leaf, 0x2C5A3C, .8), light = Made(Surface::Leaf, 0x5C8F4E, .75);
	constexpr double HIGH = 9.6;
	const V3 trunk[] = {{0, 0, -.5}, {0, 0, .4}, {.02, .01, 3}, {-.01, .02, 6}, {0, 0, HIGH}};
	Trunk(s, trunk, .24, .02, 5, bark, r);
	/* Rings of branches that hang, with needles on both sides, in layers with shadow between them. */
	int ring = 0;
	for (double z = 1.1; z < HIGH - .1; z += .24 + .16 * (1 - z / HIGH), ring++) {
		const double up = (z - 1.1) / (HIGH - 1.1), reach = 2.35 * std::pow(1 - up, .85) + .12;
		const int count = 5 + static_cast<int>(8 * (1 - up));
		for (int i = 0; i < count; i++) {
			const double a = 2 * Pi * i / count + ring * 1.3 + r.Around(.2), l = reach * r.In(.78, 1.12), c = std::cos(a), d = std::sin(a), sag = .36 * l * r.In(.8, 1.2);
			auto on = [&](double t) { return V3{c * l * t, d * l * t, z + .10 * l * t - sag * std::sin(t * 1.9)}; };
			const V3 path[] = {on(0), on(.35), on(.7), on(1)};
			s.Tube(path, .035 * (1 - up) + .008, .005, 4, bark);
			const V3 side{-d, c, 0};
			const int sprigs = 4 + static_cast<int>(l * 7);
			for (int k = 0; k < sprigs; k++) for (double way : {-1.0, 1.0}) {
				const double t = (k + .6) / sprigs, wide = (.10 + .30 * std::sin(Pi * std::min(1.0, .18 + t * .8))) * std::min(1.0, l), length = wide * r.In(.9, 1.3) + .10, turn = r.Around(.12);
				Paint p = dark;
				p.rgb = Mix(dark.rgb, light.rgb, std::clamp(t * .75 - .1 + up * .2 + r.Around(.2), 0.0, 1.0));
				Leaf(s, on(t), Norm(V3{c, d, 0} * .75 + side * (way * (.8 + turn)) + V3{0, 0, -.45}), {0, 0, 1}, length, .11 + .04 * l, Vary(p, r, .14));
			}
			Leaf(s, on(.93), Norm({c, d, -.35}), {0, 0, 1}, .24, .12, Vary(light, r, .14));
		}
	}
	for (int i = 0; i < 7; i++) { const double a = i * 2.4; Leaf(s, {0, 0, HIGH - .25 + i * .03}, Norm({std::cos(a), std::sin(a), 1.7}), Norm({-std::cos(a), -std::sin(a), .6}), .28, .07, light); }
	for (int i = 0; i < 26; i++) { // Cones, high in the tree.
		const double a = i * 2.4, z = r.In(6.2, 8.8), q = (2.35 * std::pow(1 - (z - 1.1) / (HIGH - 1.1), .85)) * .82;
		const V3 at{q * std::cos(a), q * std::sin(a), z - q * .28};
		s.Lathe(at - V3{0, 0, .22}, {{0, 0}, {.035, .03}, {.045, .10}, {.03, .19}, {0, .22}}, 7, Made(Surface::Wood, 0x9C6B42, .85));
	}
}

void Pine(Shape &s)
{
	Random r(229);
	const Paint low = Made(Surface::Wood, 0x7A5E4E, .95), high = Made(Surface::Wood, 0xC47A4A, .9), dark = Made(Surface::Leaf, 0x34603F, .8), light = Made(Surface::Leaf, 0x6E9C5A, .75);
	const V3 foot[] = {{0, 0, -.5}, {.03, 0, .4}, {.12, .05, 1.6}, {.16, .16, 2.9}}, top[] = {{.16, .16, 2.85}, {.12, .26, 4.2}, {.22, .22, 5.6}, {.42, .10, 6.8}, {.50, .02, 7.6}};
	Trunk(s, foot, .30, .20, 5, low, r);
	/* The bark turns from grey to orange on the way up. */
	for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) {
		const double t0 = i + k / 4.0, t1 = t0 + .25;
		Paint p = high;
		p.rgb = Mix(low.rgb, high.rgb, std::min(1.0, (t0 + .15) / 1.6));
		s.Bar(Mix(top[i], top[i + 1], k / 4.0), Mix(top[i], top[i + 1], (k + 1) / 4.0), .20 - .0325 * t0, .20 - .0325 * t1, 12, p, false);
	}
	/* Flat clouds of needles at the ends of a few strong branches. */
	struct Cloud { V3 c; double wide, tall; int from; };
	const Cloud clouds[] = {{{.5, 0, 7.9}, 1.35, .55, 4}, {{1.75, .5, 7.0}, 1.15, .45, 3}, {{-.85, .75, 7.1}, 1.2, .48, 3}, {{.35, -1.45, 6.7}, 1.15, .45, 3}, {{-1.35, -.55, 6.0}, 1.0, .40, 2}, {{1.55, 1.55, 5.8}, .95, .38, 2}, {{1.9, -.9, 5.7}, .85, .34, 2}, {{-.4, 1.9, 5.5}, .8, .32, 1}};
	for (const Cloud &q : clouds) {
		Branch(s, top[q.from], q.c - V3{0, 0, q.tall * .8}, .085, .04, .25, 8, high, r);
		const int tufts = static_cast<int>(q.wide * q.wide * 62);
		for (int i = 0; i < tufts; i++) {
			const double z = 1 - 1.55 * (i + .5) / tufts, a = i * 2.399963, m = std::sqrt(1 - z * z), bump = 1 + .13 * std::sin(a * 3 + q.c.x * 7) + r.Around(.06);
			const V3 out = Norm({m * std::cos(a) / q.wide, m * std::sin(a) / q.wide, z / q.tall}), p = q.c + V3{m * std::cos(a) * q.wide * bump, m * std::sin(a) * q.wide * bump, z * q.tall * bump};
			if (i % 4 == 0) Branch(s, q.c - V3{0, 0, q.tall * .8}, p, .022, .008, .08, 4, high, r);
			Paint c = dark;
			c.rgb = Mix(dark.rgb, light.rgb, std::clamp(.42 + z * .5 + r.Around(.2), 0.0, 1.0));
			const V3 u = Norm(Cross(out, {.3, .1, 1})), v = Cross(out, u);
			for (int k = 0; k < 11; k++) { // A brush of needles.
				const double b = k * 2.4, w = .25 + .95 * (k % 4) / 3;
				Leaf(s, p - out * .08, Norm(out + (u * std::cos(b) + v * std::sin(b)) * w), Norm(out + V3{0, 0, .4}), r.In(.24, .34), .045, Vary(c, r, .13));
			}
		}
	}
	for (int i = 0; i < 4; i++) { const double a = i * 1.9 + .5, z = 3.4 + i * .5; s.Bar({.14, .2, z}, {.14 + .5 * std::cos(a), .2 + .5 * std::sin(a), z + .12}, .03, .012, 6, low); } // Dead stubs.
}

void Poplar(Shape &s)
{
	Random r(233);
	const Paint bark = Made(Surface::Wood, 0x8A7A66, .95);
	const V3 trunk[] = {{0, 0, -.5}, {0, 0, .5}, {.03, 0, 3}, {0, .02, 7}, {0, 0, 10.4}};
	Trunk(s, trunk, .27, .04, 6, bark, r);
	std::vector<Lobe> lobes;
	std::vector<V3> forks;
	for (int i = 0; i < 17; i++) {
		const double t = i / 16.0, z = 1.9 + 8.6 * t, wide = .95 * std::pow(std::sin(Pi * (.13 + .82 * t)), .65), a = i * 2.4;
		lobes.push_back({{.30 * wide * std::cos(a), .30 * wide * std::sin(a), z}, {wide * .82, wide * .82, .95}});
		forks.push_back({0, 0, z - .9});
	}
	/* Branches go steeply up along the trunk. */
	for (int i = 0; i < 30; i++) { const double a = i * 2.4, z = 1.0 + i * .27, q = .55 * std::sin(Pi * (.2 + .75 * i / 30)); Branch(s, {0, 0, z}, {q * std::cos(a), q * std::sin(a), z + 1.5}, .05, .012, .06, 5, bark, r); }
	Foliage(s, lobes, forks, {Made(Surface::Leaf, 0x3F6B2E, .8), Made(Surface::Leaf, 0x6A9C38, .68), Made(Surface::Leaf, 0xA3BF4C, .65), 1.5, 11, .16, .13, .38, 24}, bark, r);
}

void Willow(Shape &s)
{
	Random r(239);
	const Paint bark = Made(Surface::Wood, 0x7D6B55, .95), deep = Made(Surface::Leaf, 0x5D8440, .75), light = Made(Surface::Leaf, 0xB4C765, .68);
	const V3 trunk[] = {{0, 0, -.5}, {.05, .02, .4}, {.22, .05, 1.2}, {.20, .15, 2.1}, {.10, .12, 2.7}};
	Trunk(s, trunk, .48, .32, 7, bark, r);
	for (int i = 0; i < 9; i++) {
		const double a = i * 2 * Pi / 9 + r.Around(.2), q = i % 3 == 0 ? .7 : r.In(1.4, 1.9), top = i % 3 == 0 ? 5.7 : r.In(4.7, 5.3);
		const V3 end{.1 + q * std::cos(a), .12 + q * std::sin(a), top};
		Branch(s, trunk[4] - V3{0, 0, .25}, end, .16, .05, .25, 8, bark, r);
	}
	/* Long strands fall from a dome, and nearly touch the ground. */
	constexpr int STRANDS = 250;
	for (int i = 0; i < STRANDS; i++) {
		const double t = std::sqrt((i + .5) / STRANDS), a = i * 2.399963, q = 2.45 * t * r.In(.9, 1.08), c = std::cos(a), d = std::sin(a), top = 6.1 - 1.65 * t * t + r.Around(.15) + .2 * std::sin(a * 4), end = std::max(r.In(.35, 1.3), top - r.In(2.4, 5.0) - (t > .75 ? 1 : 0));
		V3 path[8];
		for (int k = 0; k < 8; k++) { const double u = k / 7.0; path[k] = {.1 + c * (q + .42 * std::sin(u * Pi * .55)), .12 + d * (q + .42 * std::sin(u * Pi * .55)), top + .22 * std::sin(u * Pi * 1.3) * (u < .7) - (top - end) * u * u * (1.6 - .6 * u)}; }
		s.Tube(path, .014, .004, 3, Made(Surface::Wood, 0xA39A4E, .8));
		const int leaves = static_cast<int>((top - end) * 15) + 8;
		for (int k = 0; k < leaves; k++) {
			const double u = std::sqrt((k + r.Unit()) / leaves) * 6.999;
			const int m = static_cast<int>(u);
			const double x = r.Around(.07), y = r.Around(.07), vx = r.Around(.6), vy = r.Around(.6);
			Paint p = deep;
			p.rgb = Mix(deep.rgb, light.rgb, std::clamp(.55 - .25 * (1 - t) + r.Around(.35), 0.0, 1.0));
			Leaf(s, Mix(path[m], path[m + 1], u - m) + V3{x, y, 0}, Norm({c * .3 + vx, d * .3 + vy, -1}), Norm({c, d, .4}), r.In(.17, .25), .055, Vary(p, r, .13));
		}
	}
}

void Apple(Shape &s)
{
	Random r(241);
	const Paint bark = Made(Surface::Wood, 0x7C6552, .95);
	const V3 trunk[] = {{0, 0, -.4}, {.02, 0, .25}, {-.05, .03, .7}, {.03, .05, 1.25}};
	Trunk(s, trunk, .20, .15, 5, bark, r);
	std::vector<Lobe> lobes{{{0, 0, 2.95}, {.95, .95, .7}}};
	for (int i = 0; i < 5; i++) { const double a = i * 1.257 + r.Around(.25), q = r.In(.85, 1.1), z = r.In(2.0, 2.5), size = r.In(.68, .88); lobes.push_back({{q * std::cos(a), q * std::sin(a), z}, {size, size, size * .76}}); }
	for (int i = 0; i < 8; i++) { const Lobe on = lobes[i % 6]; const double a = i * 2.4, size = r.In(.35, .5); lobes.push_back({on.c + V3{on.r.x * std::cos(a) * .9, on.r.y * std::sin(a) * .9, on.r.z * r.In(-.2, .9)}, {size, size, size * .8}}); }
	std::vector<V3> forks;
	for (size_t i = 0; i < lobes.size(); i++) {
		const V3 to = lobes[i].c - V3{0, 0, lobes[i].r.z * .3};
		Branch(s, i < 6 ? trunk[3] - V3{0, 0, .1} : forks[(i - 6) % 6], to, i < 6 ? .09 : .04, .03, .14, 7, bark, r);
		forks.push_back(to);
	}
	Foliage(s, lobes, forks, {Made(Surface::Leaf, 0x3E6B34, .8), Made(Surface::Leaf, 0x6BA043, .7), Made(Surface::Leaf, 0x9CC25A, .7), 1.4, 3.8, .14, .09, .29, 22}, bark, r);
	for (int i = 0; i < 95; i++) {
		const Lobe &on = lobes[r.Below(static_cast<int>(lobes.size()))];
		const double a = r.In(0, 2 * Pi), z = r.In(-.75, .55), m = std::sqrt(1 - z * z), k = r.In(1.0, 1.12), size = r.In(.048, .062);
		const V3 p = on.c + V3{on.r.x * m * std::cos(a), on.r.y * m * std::sin(a), on.r.z * z} * k;
		bool inside = false;
		for (const Lobe &q : lobes) { const V3 e = p - q.c; inside |= e.x * e.x / (q.r.x * q.r.x) + e.y * e.y / (q.r.y * q.r.y) + e.z * e.z / (q.r.z * q.r.z) < .9; }
		if (inside) continue;
		s.Blob(p, {size, size, size * .92}, 9, Vary(Made(Surface::Plain, r.Chance(.75) ? 0xD23A2A : 0xE8A33A, .4), r, .12));
		s.Bar(p + V3{0, 0, size * .8}, p + V3{.01, 0, size + .05}, .005, .004, 4, bark, false);
	}
}

} // namespace

void MakeTree(Shape &s, int index)
{
	switch (index) {
		case piece::OAK: Oak(s); break;
		case piece::BIRCH: Birch(s); break;
		case piece::SPRUCE: Spruce(s); break;
		case piece::PINE: Pine(s); break;
		case piece::POPLAR: Poplar(s); break;
		case piece::WILLOW: Willow(s); break;
		default: Apple(s); break;
	}
}

Shape LightTree(int index, int fewer)
{
	const Shape full = MakePiece(index);
	Shape s;
	const double larger = std::sqrt(static_cast<double>(fewer));
	Random r(977 + index);
	auto same = [](V3 a, V3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; };
	const auto &all = full.triangles;
	int left = 0, kept = 0; // Of each group of `fewer` leaves one stays, and which one is chance: so no part of the crown gets bare.
	for (size_t i = 0; i < all.size(); i++) {
		const Triangle &t = all[i];
		/* The two halves of a leaf, as Leaf makes them. */
		if (t.paint.surface == Surface::Leaf && i + 1 < all.size() && same(t.p[0], all[i + 1].p[0]) && same(t.p[2], all[i + 1].p[1])) {
			if (left == 0) { left = fewer; kept = 1 + r.Below(fewer); }
			if (left-- == kept) {
				const V3 middle = Mix(t.p[0], t.p[2], .5);
				for (int k = 0; k < 2; k++) {
					s.triangles.push_back(all[i + k]);
					for (V3 &p : s.triangles.back().p) p = middle + (p - middle) * larger;
				}
			}
			i++;
			continue;
		}
		if (t.paint.surface == Surface::Wood && index != piece::PINE && index != piece::PINE_SNOW) { // The red twigs of a pine are part of its colour.
			const double longest = std::max({Len(t.p[1] - t.p[0]), Len(t.p[2] - t.p[1]), Len(t.p[0] - t.p[2])});
			if (Len(Cross(t.p[1] - t.p[0], t.p[2] - t.p[0])) < .045 * longest) continue; // A twig.
		}
		s.triangles.push_back(t);
	}
	return s;
}

int SeasonalOf(int index)
{
	switch (index) {
		case piece::OAK: return 1;
		case piece::BEECH: return 2;
		case piece::BIRCH: case piece::BIRCH_SNOW: case piece::POPLAR: return 3;
		case piece::WILLOW: case piece::WILLOW_SNOW: return 4;
		case piece::APPLE: return 5;
		case piece::HAZEL: case piece::HAZEL_SNOW: return 6;
		default: return 0;
	}
}

Shape WinterTree(int index)
{
	const Shape full = MakePiece(index);
	const int kind = SeasonalOf(index);
	/* The twigs of a birch are nearly purple, those of a willow golden. */
	constexpr uint32_t TWIGS[SEASONAL] = {0x6B5A4A, 0x6E5B4A, 0x7A6455, 0x6A4F4C, 0xA58A4B, 0x6B5148, 0x7D6549}, DRY[SEASONAL] = {0x8A6238, 0x8C6236, 0xA8683A, 0xB08A40, 0xA89550, 0x84502E, 0x9A7B45};
	const Paint twig = Made(Surface::Leaf, TWIGS[kind], .85), dry = Made(Surface::Leaf, DRY[kind], .8);
	const double keeps = kind == 1 || kind == 2 ? .035 : .012;
	Shape s;
	Random r(1409 + index);
	auto same = [](V3 a, V3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; };
	const auto &all = full.triangles;
	for (size_t i = 0; i < all.size(); i++) {
		const Triangle &t = all[i];
		if (t.paint.surface == Surface::Leaf) {
			if (i + 1 < all.size() && same(t.p[0], all[i + 1].p[0]) && same(t.p[2], all[i + 1].p[1])) {
				const V3 at = t.p[0], way = t.p[2] - t.p[0], side = all[i + 1].p[2] - t.p[1];
				if (r.Chance(keeps)) Leaf(s, at, Norm(way), t.n[0], Len(way) * .9, Len(side) * .7, Vary(dry, r, .2));
				else if (r.Chance(kind == 4 ? .13 : .24)) Leaf(s, at - way * .6, Norm(way + V3{0, 0, .35 * Len(way)}), t.n[0], Len(way) * r.In(2.0, 3.2), std::max(.010, Len(side) * .10), Vary(twig, r, .16));
				i++;
			}
			continue; // Also other green things, such as grass around the foot.
		}
		if (index == piece::APPLE && t.paint.surface == Surface::Plain) continue; // The apples.
		s.triangles.push_back(t);
	}
	return s;
}

V3 SeasonLeaf(int kind, V3 rgb, double autumn, double bloom)
{
	if (kind <= 0 || kind >= SEASONAL) return rgb;
	constexpr V3 GOLD[SEASONAL] = {{0, 0, 0}, {.340, .175, .038}, {.400, .150, .030}, {.520, .370, .042}, {.400, .330, .060}, {.420, .085, .026}, {.380, .260, .045}};
	/* A leaf stays as light or dark as it was, and the light ones turn first: so a crown changes from the outside. */
	const double light = .3 * rgb.x + .6 * rgb.y + .1 * rgb.z;
	rgb = Mix(rgb, GOLD[kind] * (.45 + 2.6 * light), std::clamp(autumn * (1.25 + 1.5 * light) - .25, 0.0, 1.0));
	const V3 fresh{rgb.x * 1.14, rgb.y * 1.12, rgb.z * .85};
	rgb = Mix(rgb, fresh, bloom);
	if (kind == 5) rgb = Mix(rgb, V3{.74, .50, .52}, std::clamp(bloom * 1.4 - .1, 0.0, 1.0) * std::clamp(light * 5.5 - .25, 0.0, .92));
	return rgb;
}

} // namespace rv::art
