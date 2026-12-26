// Riverfold: trees with a real leaf for each leaf.
#include "kit.h"

namespace rv::art {

namespace {

struct Lobe { V3 c, r; };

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

/** Bent branch. */
void Branch(Shape &s, V3 a, V3 b, double r0, double r1, double bend, int sides, const Paint &p, Random &r)
{
	bend = std::min(bend, Len(b - a) * .15);
	V3 path[7];
	const V3 off{r.Around(bend), r.Around(bend), r.In(-.3, 1) * bend};
	for (int i = 0; i < 7; i++) { const double t = i / 6.0; path[i] = Mix(a, b, t) + off * std::sin(Pi * t); }
	s.Tube(path, r0, r1, sides, p);
}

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
	/* Trunk with a wide foot and roots. */
	const V3 trunk[] = {{0, 0, -.5}, {.02, 0, .3}, {.06, .03, 1.0}, {.03, .08, 1.8}, {-.03, .05, 2.6}, {0, 0, 3.3}};
	s.Tube(trunk, .42, .24, 14, bark);
	for (int i = 0; i < 6; i++) {
		const double a = i * Pi / 3 + r.Around(.25), l = r.In(.55, .85);
		const V3 root[] = {{.12 * std::cos(a), .12 * std::sin(a), .75}, {.33 * std::cos(a), .33 * std::sin(a), .25}, {l * std::cos(a), l * std::sin(a), -.02}, {l * 1.4 * std::cos(a), l * 1.4 * std::sin(a), -.25}};
		s.Tube(root, .16, .06, 8, bark);
	}
	std::vector<V3> forks;
	for (size_t k = 0; k < lobes.size(); k++) {
		const V3 from = k % 2 == 0 ? trunk[5] : trunk[4], to = lobes[k].c - V3{0, 0, lobes[k].r.z * .35};
		if (k < 7) Branch(s, from - V3{0, 0, .1}, to, .17, .07, .22, 9, bark, r); else Branch(s, forks[(k - 7) % 7], to, .07, .035, .10, 6, bark, r);
		forks.push_back(to);
	}
	const Paint shade = Made(Surface::Leaf, 0x35602C, .8), leaf = Made(Surface::Leaf, 0x5F9A35, .7), sun = Made(Surface::Leaf, 0x8DBB45, .7);
	for (const Twig &t : Twigs(lobes, .42)) {
		if (r.Chance(.35)) Branch(s, forks[t.lobe], t.at, .035, .010, .10, 4, bark, r);
		const double light = std::clamp((t.at.z - 3.6) / 4.2 * .7 + t.out.z * .3, 0.0, 1.0);
		for (int i = 0; i < 27; i++) {
			const bool deep = i % 3 == 0;
			const V3 off{r.Around(.30), r.Around(.30), r.Around(.26)}, p = t.at + off - t.out * (deep ? .34 : r.In(-.10, .12));
			const V3 way = Norm(t.out * r.In(.1, .9) + V3{r.Around(1), r.Around(1), r.Around(.7) - .2});
			const Paint c = deep ? shade : [&] { Paint m = leaf; m.rgb = Mix(leaf.rgb, sun.rgb, std::clamp(light + r.Around(.3), 0.0, 1.0)); return m; }();
			Leaf(s, p, way, Norm(t.out + V3{0, 0, .5}), (deep ? 1.25 : 1) * r.In(.17, .24), (deep ? 1.25 : 1) * r.In(.11, .15), Vary(c, r, .16));
		}
	}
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

} // namespace

void MakeTree(Shape &s, int index) { if (index == piece::OAK) Oak(s); else Birch(s); }

} // namespace rv::art
