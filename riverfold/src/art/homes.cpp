/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file homes.cpp Rules that put a small house together from parts, with its garden. */

#include "houses.h"

namespace rf::art {

using enum Material;

static bool Chance(Dice &d, double p) { return d.Next() < p; }
template <typename T, size_t N> static const T &Choose(Dice &d, const T (&list)[N]) { return list[d.Pick(N)]; }

/** Frame of beams that leaves the windows free. */
static void AddTimbers(Builder &b, int style, P3 o, P3 u, double width, double z0, double z1, const Openings &openings, Tint wood)
{
	if (b.Far()) return;
	constexpr double T = .16, OUT = .035;
	const Finish f{Paint, wood};
	const P3 n = Cross(u, UP);
	auto bar = [&](double x0, double a, double x1, double c) { if (x1 - x0 > .02 && c - a > .02) b.Box({x0, 0, a}, {x1, OUT, c}, f, b.Near() ? "b" : "blrtd", o, u); };
	const double low = z0 + .18, high = z1 - .2;
	bar(0, z0, width, low);
	bar(0, high, width, z1);
	std::vector<double> posts{0, width - T};
	for (const Opening &w : openings) posts.insert(posts.end(), {w.x - T, w.Right()});
	std::sort(posts.begin(), posts.end());
	for (size_t i = 0, count = posts.size(); i + 1 < count; i++) {
		const double from = posts[i] + T, gap = posts[i + 1] - from;
		const bool window = std::any_of(openings.begin(), openings.end(), [&](const Opening &w) { return w.Middle() > from && w.Middle() < posts[i + 1]; });
		if (!window && gap > 1.9) posts.push_back(posts[i] + (gap + T) / 2);
	}
	std::erase_if(posts, [&](double p) { return p < -.01 || p > width - T + .01; });
	std::sort(posts.begin(), posts.end());
	for (double p : posts) bar(p, low, p + T, high);
	if (!b.Near()) return;
	for (size_t i = 0; i + 1 < posts.size(); i++) {
		const double x0 = posts[i] + T, x1 = posts[i + 1];
		const auto hole = std::find_if(openings.begin(), openings.end(), [&](const Opening &w) { return w.x < (x0 + x1) / 2 && w.Right() > (x0 + x1) / 2; });
		if (hole != openings.end()) {
			bar(x0, hole->z - .15, x1, hole->z - .02);
			bar(x0, hole->Top() + .02, x1, hole->Top() + .15);
			continue;
		}
		if (x1 - x0 < .35) continue;
		auto p = [&](double x, double z) { return o + u * x + UP * z + n * .012; };
		if (style == 0) {
			bar(x0, (low + high) / 2 - .07, x1, (low + high) / 2 + .07);
		} else {
			b.Beam(p(x0, low), p(x1, high), .045, .13, f);
			if (style == 1) b.Beam(p(x1, low), p(x0, high), .045, .13, f);
		}
	}
}

/** Something nice in the triangle under the roof. */
static void AddCrown(Builder &b, int kind, P3 o, P3 u, double width, double eaves, double top, bool timber, Tint wood, Tint frame, Tint verge, bool finial)
{
	if (b.Far()) return;
	const P3 n = Cross(u, UP);
	const double c = width / 2, rise = top - eaves;
	if (b.Near()) {
		const Finish f{Paint, wood};
		if (timber || kind == 2) {
			auto p = [&](double x, double z) { return o + u * x + UP * z + n * .03; };
			b.Box({0, 0, eaves - .1}, {width, .06, eaves + .1}, f, "b", o, u);
			const double z = eaves + rise * .48, half = c * .52;
			b.Box({c - half, 0, z - .08}, {c + half, .05, z + .08}, f, "b", o, u);
			for (double s : {-1.0, 1.0}) b.Beam(p(c + s * c * .55, eaves), p(c + s * .12, z), .07, .14, f);
			if (kind == 2) b.Box({c - .08, 0, z}, {c + .08, .05, top - .15}, f, "b", o, u);
		}
		if (finial) {
			const P3 e = o + u * c + n * (.22 * look::TRIM) + UP * (top + .1);
			b.Cylinder(e - UP * .6, e + UP * .65, .05, .035, 6, {Paint, verge});
			b.Cylinder(e + UP * .6, e + UP * .85, .10, .01, 6, {Paint, verge});
		}
	}
	const double z = eaves + rise * (width > 4.6 ? .27 : .24);
	if (kind == 0 || (kind == 1 && width < 4.6)) {
		b.Attic(o, u, c, z, .72, .72, frame, true);
	} else if (kind == 1) {
		b.Attic(o, u, c, z + .1, .9, 1.05, frame, false);
	} else if (kind == 3 && b.Near()) { // Holes for doves.
		for (int i = 0; i < 3; i++) b.Box({c - .42 + i * .32, 0, z}, {c - .22 + i * .32, .03, z + .28}, {Paint, {.12, .12, .14}}, "b", o, u);
		b.Box({c - .55, 0, z - .1}, {c + .55, .22, z - .03}, {Paint, verge}, "b", o, u);
	}
}

/** A small train that turns with the wind. */
static void AddWeatherVane(Builder &b, P3 at, double turn)
{
	const Finish f{Paint, look::DARK};
	b.Cylinder(at - UP * .2, at + UP * 1.2, .03, .02, 6, f);
	const P3 u{std::cos(turn), std::sin(turn), 0}, n = Cross(u, UP), o = at + UP * 1.2;
	struct Piece { double x0, z0, x1, z1; };
	for (const Piece &p : {Piece{-.45, 0, .45, .06}, Piece{-.42, .12, -.12, .48}, Piece{-.48, .48, -.06, .53}, Piece{-.12, .12, .36, .34}, Piece{.2, .34, .28, .52}}) {
		b.Box({p.x0, -.015, p.z0}, {p.x1, .015, p.z1}, f, "", o, u);
	}
	for (double x : {-.3, -.02, .24}) b.Cylinder(o + u * x + UP * .06 - n * .02, o + u * x + UP * .06 + n * .02, .09, .09, 8, f);
}

void AddHome(Builder &b, uint64_t seed, const Place &place, const HomeStyle &style)
{
	Dice plan(seed * 0xD1B54A32D192ED03ull | 1);
	auto chance = [&](double p) { return Chance(plan, p); };
	const Scheme scheme = style.schemes[plan.Pick(style.schemes.size())];
	const Finish roof = style.roofs[plan.Pick(style.roofs.size())];
	const double pitch = plan.Between(style.low_pitch, style.high_pitch);
	const Tint plaster = Choose(plan, look::PLASTERS), boards = Choose(plan, look::PAINTS), paint = Choose(plan, look::PAINTS), wood = Choose(plan, look::TIMBERS);
	auto finish = [&](Material m) {
		if (style.wall && style.wall->material == m) return *style.wall;
		return Finish{m, m == Plaster ? plaster : m == Boards ? boards : PLAIN};
	};
	const Finish low = finish(scheme.low), high = finish(scheme.high);
	const Tint verge = std::array{look::WHITE, wood, paint}[plan.Pick(3)];
	const Tint frame = chance(.6) ? look::WHITE : paint;
	const Tint trim = scheme.low == Stone || scheme.low == BrickRed ? look::STONE : look::WHITE;
	b.shutters = chance(.55) ? std::optional(Choose(plan, look::PAINTS)) : std::nullopt;
	b.flowers = std::array{0.0, .25, .5, .8}[plan.Pick(4)];
	if (b.shutters) b.flowers = std::min(b.flowers, .4);

	/* Plan: a main house, and maybe a wing at the street and a low part beside it. */
	const double hx = place.half_x, hy = place.half_y;
	const double room = 2 * hx - 1.1;
	const size_t wing = style.wings && room > 7 ? std::array{0, 1, 2, 2, 1}[plan.Pick(5)] : 0; // 1 is left and 2 is right.
	double annex = plan.Between(2.2, 2.8);
	if (!style.wings || room < 9.6 || chance(.5)) annex = 0;
	const double width = std::min(room - annex, annex > 0 ? plan.Between(6.8, 7.8) : plan.Between(.70, .88) * 2 * hx), side = chance(.5) ? 1 : -1;
	const double x0 = -(width + annex) / 2 + (side < 0 ? annex : 0), x1 = x0 + width;
	const double depth = plan.Between(.53, .62) * 2 * hy, y1 = hy - .65, y0 = y1 - depth;
	const double one = style.storey + .05, h = style.floors == 1 ? one + .1 : one + plan.Between(2.1, 2.6) * style.storey / 2.6;
	const double jetty = scheme.timber && style.floors > 1 && chance(.7) ? .24 : 0;

	auto window_style = [&](bool plain) {
		Opening w;
		w.frame = frame;
		w.trim = trim;
		switch (plan.Pick(plain ? 3 : 5)) {
			case 1: w.rows = 3; break;
			case 2: w.columns = 3; break;
			case 3: w.arch = .28; break;
			case 4: w.rows = 3; w.arch = .5; break;
			default: break;
		}
		return w;
	};
	const Opening below = window_style(false);
	Opening above = window_style(scheme.timber);
	if (scheme.timber) above.head = false;
	auto window = [&](double c, bool up, double w = 0) {
		Opening o = up ? above : below;
		o.width = w > 0 ? w : std::array{.95, 1.1, 1.1, 1.3}[plan.Pick(4)];
		o.height = (up ? plan.Between(1.15, 1.3) : plan.Between(1.25, 1.4)) * style.storey / 2.6;
		o.x = c - o.width / 2;
		o.z = up ? one + .68 : .92;
		return o;
	};

	const int bays = width < 6 ? 2 : width < 8.4 ? 3 : 4;
	const double step = width / bays;
	double wx0 = 0, wx1 = 0;
	if (wing != 0) {
		const double w = step * (bays == 4 ? 1.75 : 1.45);
		wx0 = wing == 1 ? x0 : x1 - w;
		wx1 = wx0 + w;
	}
	auto covered = [&](int i, double space) { const double c = x0 + step * (i + .5); return wing != 0 && c > wx0 - space && c < wx1 + space; };
	int door = static_cast<int>(plan.Pick(bays));
	for (int i = 0; covered(door, .55) && i < bays; i++) door = (door + 1) % bays;
	if (covered(door, .55)) door = wing == 1 ? bays - 1 : 0;

	const Tint leaf = chance(.5) ? Choose(plan, look::DOORS) : look::PAINTS[plan.Pick(5)];
	Openings front0, front1, back0, back1;
	for (int i = 0; i < bays; i++) {
		const double c = step * (i + .5);
		if (i == door) {
			Opening o = below;
			o.door = true;
			o.arch = 0;
			o.x = c - .52;
			o.z = .16;
			o.width = 1.04;
			o.height = std::min(chance(.5) ? 2.2 : 2.32, one - .3);
			o.leaf = leaf;
			front0.push_back(o);
		} else if (!covered(i, .45)) {
			front0.push_back(window(c, false));
		}
		if (!covered(i, .45) && chance(.92)) front1.push_back(window(c, true));
		if (chance(.8)) back0.push_back(window(step * (i + .5), false));
		if (chance(.8)) back1.push_back(window(step * (i + .5), true));
	}
	auto side_windows = [&](bool up, bool blocked) {
		Openings list;
		const size_t count = 1 + (plan.Pick(3) > 0);
		for (size_t i = 0; i < count; i++) list.push_back(window(depth * (i + .5) / count, up));
		return blocked ? Openings{} : list;
	};
	const Openings left0 = side_windows(false, place.left || (annex > 0 && side < 0)), right0 = side_windows(false, place.right || (annex > 0 && side > 0));
	const Openings left1 = side_windows(true, place.left), right1 = side_windows(true, place.right);
	const int pattern = static_cast<int>(plan.Pick(3));

	b.Body({x0, y0, 0}, {x1, y1, style.floors == 1 ? h : one}, low, front0, right0, back0, left0);
	const double rx0 = x0 - jetty, rx1 = x1 + jetty, ry0 = y0 - jetty;
	if (style.floors > 1) {
		auto move = [&](Openings list) { for (Opening &w : list) w.x += jetty; return list; };
		const Openings f = move(front1), r = move(right1), k = move(back1);
		b.Body({rx0, ry0, one}, {rx1, y1, h}, high, f, r, k, left1);
		if (scheme.timber) {
			AddTimbers(b, pattern, {rx0, ry0, 0}, RIGHT, rx1 - rx0, one, h, f, wood);
			AddTimbers(b, pattern, {rx1, ry0, 0}, AWAY, y1 - ry0, one, h, r, wood);
			AddTimbers(b, pattern, {rx1, y1, 0}, -RIGHT, rx1 - rx0, one, h, k, wood);
			AddTimbers(b, pattern, {rx0, y1, 0}, -AWAY, y1 - ry0, one, h, left1, wood);
		}
		if (jetty > 0 && !b.Far()) {
			b.Polygon({{rx0, y1, one}, {rx1, y1, one}, {rx1, ry0, one}, {rx0, ry0, one}}, {Boards, wood});
			for (int i = 0; b.Near() && i < static_cast<int>(width / .55); i++) b.Block({x0 + .1 + i * .55, ry0 - .05, one - .16}, {x0 + .24 + i * .55, y0, one}, {Paint, wood}, "bt");
		} else if (b.Near() && (scheme.low != scheme.high)) {
			b.Block({x0 - .05, y0 - .05, one - .06}, {x1 + .05, y1 + .05, one + .10}, {Plaster, trim});
		}
	}
	const Finish wall = style.floors == 1 ? low : high;
	const double top = b.AddGable({rx0, rx1, ry0, y1, h, pitch, wall, roof, verge});
	b.Foot(place, x0, x1, y0, y1);

	struct Side { P3 origin; double width, height; Openings openings; };
	std::vector<Side> climb{{{x0, y0, 0}, width, style.floors == 1 || jetty > 0 ? one : h, jetty > 0 || style.floors == 1 ? front0 : front0 + front1}};
	const double slope = std::tan(pitch * PI / 180);

	if (wing != 0) { // Wing with a gable at the street.
		const double g = y0 - std::min(plan.Between(.7, 1.5), hy + y0 - .15), hw = style.floors == 1 ? h : h - (chance(.35) ? .5 : 0), w = wx1 - wx0;
		Opening big = below;
		big.arch = 0;
		big.columns = 3;
		big.width = std::min(w - .9, plan.Between(1.5, 2));
		big.x = (w - big.width) / 2;
		big.z = .85;
		big.height = 1.45 * style.storey / 2.6;
		const Openings q0{big}, q1{window(w / 2, true, 1.2)};
		const double split = style.floors == 1 ? hw : one;
		b.Wall({wx0, g, 0}, RIGHT, w, 0, split, low, q0);
		for (auto [o, u] : {std::pair{P3{wx1, g, 0}, AWAY}, std::pair{P3{wx0, y0, 0}, -AWAY}}) {
			b.Wall(o, u, y0 - g, 0, split, low);
			if (style.floors > 1) b.Wall(o, u, y0 - g, split, hw, high);
		}
		if (style.floors > 1) {
			b.Wall({wx0, g, 0}, RIGHT, w, split, hw, high, q1);
			if (scheme.timber) AddTimbers(b, pattern, {wx0, g, 0}, RIGHT, w, split, hw, q1, wood);
		}
		b.Foot(place, wx0, wx1, g, y0);
		const double t = b.AddGable({wx0, wx1, g, y0 + depth / 2 - .1, hw, pitch, wall, roof, verge, false, true, false});
		AddCrown(b, static_cast<int>(plan.Pick(4)), {wx0, g, 0}, RIGHT, w, hw, t, scheme.timber, wood, frame, verge, true);
		climb.push_back({{wx0, g, 0}, w, hw, style.floors == 1 ? q0 : q0 + q1});
	} else if (style.floors == 1 || chance(.75)) { // Windows in the roof instead.
		const size_t count = 1 + plan.Pick(width > 7 ? 3 : 2);
		for (size_t i = 0; i < count; i++) {
			const double c = rx0 + (rx1 - rx0) * (i + .5) / count, y = ry0 + .95, z = h + .95 * slope;
			if (top - z < 1.5) break;
			if (b.Far()) { b.Dormer({c, y, z}, RIGHT, 1.2, 1, 0); continue; }
			Opening w{.17, z + .05, .86, .9};
			w.frame = frame;
			w.sill = w.head = w.dress = false;
			w.deep = .06;
			b.Wall({c - .6, y, 0}, RIGHT, 1.2, z - .15, z + 1.05, {Paint, look::WHITE}, {w});
			b.Wall({c + .6, y, 0}, AWAY, 1.6, z - .15, z + 1.05, {Boards, look::WHITE});
			b.Wall({c - .6, y + 1.6, 0}, -AWAY, 1.6, z - .15, z + 1.05, {Boards, look::WHITE});
			b.AddGable({c - .6, c + .6, y, y + 1.2 + .6, z + 1.05, 45, {Paint, look::WHITE}, roof, verge, false, true, false, .14});
		}
	}
	const int crown = static_cast<int>(plan.Pick(4));
	if (!place.right) AddCrown(b, crown, {rx1, ry0, 0}, AWAY, y1 - ry0, h, top, scheme.timber, wood, frame, verge, wing == 0);
	if (!place.left) AddCrown(b, crown, {rx0, y1, 0}, -AWAY, y1 - ry0, h, top, scheme.timber, wood, frame, verge, wing == 0);

	if (annex > 0) { // Low part beside the house.
		const double a = side > 0 ? x1 : x0 - annex, e = a + annex, c = y0 + plan.Between(.5, 1.2), d = y1 - plan.Between(0, .8), tall = 2.35, rise = 1.35;
		const Finish f = finish(std::array{scheme.low, Boards, Stone}[plan.Pick(3)]);
		Openings hole{window(annex / 2, false)};
		if (chance(.5)) {
			hole[0].door = true;
			hole[0].arch = 0;
			hole[0].x = annex / 2 - .85;
			hole[0].z = .1;
			hole[0].width = 1.7;
			hole[0].height = 2.05;
			hole[0].leaf = wood;
		} else {
			hole[0].height = 1.2;
		}
		Opening small = window((d - c) / 2, false);
		small.height = 1.2;
		b.Wall({a, c, 0}, RIGHT, annex, 0, tall, f, hole);
		b.Wall({e, d, 0}, -RIGHT, annex, 0, tall, f);
		if (side > 0) b.Wall({e, c, 0}, AWAY, d - c, 0, tall, f, place.right ? Openings{} : Openings{small});
		if (side < 0) b.Wall({a, d, 0}, -AWAY, d - c, 0, tall, f, place.left ? Openings{} : Openings{small});
		const double inner = side > 0 ? a : e, outer = side > 0 ? e : a, low_z = tall - .17 + look::ROOF, high_z = tall + rise + look::ROOF, lip = .3;
		if (side > 0) {
			b.Polygon({{inner, c, tall}, {outer, c, tall}, {inner, c, tall + rise}}, f);
			b.Polygon({{outer, d, tall}, {inner, d, tall}, {inner, d, tall + rise}}, f);
			const P3 q[] = {{outer + lip, c - lip, low_z}, {outer + lip, d + lip, low_z}, {inner, d + lip, high_z}, {inner, c - lip, high_z}};
			b.Slab(q, look::ROOF, roof.material, verge, roof.tint);
		} else {
			b.Polygon({{outer, c, tall}, {inner, c, tall}, {inner, c, tall + rise}}, f);
			b.Polygon({{inner, d, tall}, {outer, d, tall}, {inner, d, tall + rise}}, f);
			const P3 q[] = {{outer - lip, d + lip, low_z}, {outer - lip, c - lip, low_z}, {inner, c - lip, high_z}, {inner, d + lip, high_z}};
			b.Slab(q, look::ROOF, roof.material, verge, roof.tint);
		}
		b.Foot(place, a, e, c, d);
	}

	if (style.chimney) {
		const size_t which = plan.Pick(3);
		for (size_t i = 0; i < 2; i++) {
			if (which != 2 && which != i) continue;
			const double d = std::array{.7, 1.0}[plan.Pick(2)];
			b.Chimney(i == 0 ? rx1 - .75 : rx0 + .75, (ry0 + y1) / 2 + (chance(.5) ? -.3 : .5), h + 1, top + plan.Between(.8, 1.4), scheme.low == Stone ? Stone : BrickRed, .62, d, d < .8 ? 1 : 2);
		}
	}
	if (chance(.3) && b.Near()) AddWeatherVane(b, {rx0 + (rx1 - rx0) * plan.Between(.35, .6), (ry0 + y1) / 2, top + look::ROOF}, plan.Between(0, 3));
	const double edge = h - look::EAVES * slope + look::ROOF * .8;
	b.Gutter({wing == 1 ? wx1 + .5 : rx0 - .1, ry0 - look::EAVES, edge}, {wing == 2 ? wx0 - .5 : rx1 + .1, ry0 - look::EAVES, edge}, -AWAY);

	/* Door: roof, lamp and steps. */
	const double c = x0 + step * (door + .5);
	const size_t porch = style.verandah ? 3 : plan.Pick(4); // 0 is none, 1 a small roof, 2 and 3 with posts.
	double landing = .7;
	if (style.verandah && !b.Far() && wing == 0) {
		landing = std::min(1.7, hy + y0 - .1);
		const P3 q[] = {{x0 - .2, y0 - landing - .2, 2.35}, {x1 + .2, y0 - landing - .2, 2.35}, {x1 + .2, y0, 2.62}, {x0 - .2, y0, 2.62}};
		b.Slab(q, .1, roof.material, verge, roof.tint);
		b.Block({x0, y0 - landing, std::min(0.0, place.Ground(c, y0 - landing)) - .6}, {x1, y0, .13}, {Boards, wood}, "db");
		const int posts = std::max(3, bays + 1);
		for (int i = 0; i < posts; i++) {
			const double x = x0 + .1 + (width - .2) * i / (posts - 1);
			b.Beam({x, y0 - landing + .1, .1}, {x, y0 - landing + .1, 2.4}, .12, .12, {Paint, look::WHITE});
			if (i + 1 < posts && b.Near()) {
				const double next = x0 + .1 + (width - .2) * (i + 1) / (posts - 1);
				if (c < x - .4 || c > next + .4) b.Rail({x, y0 - landing + .1, .13}, {next, y0 - landing + .1, .13}, .8, look::WHITE);
			}
		}
	} else if (porch != 0 && !b.Far()) {
		const double out = porch == 1 ? .75 : 1.15, z = std::min(porch == 1 ? 2.62 : 2.5, one + .3);
		if (porch == 1) {
			const P3 q[] = {{c - .85, y0 - out, z}, {c + .85, y0 - out, z}, {c + .85, y0, z + .42}, {c - .85, y0, z + .42}};
			b.Slab(q, .09, roof.material, verge, roof.tint);
		} else {
			b.AddGable({c - .8, c + .8, y0 - out, y0, z, 46, {Boards, verge.r > .9 ? paint : look::WHITE}, roof, verge, false, true, false, .16});
			landing = 1.35;
		}
		for (double s : {-.68, .68}) {
			if (porch == 1) b.Beam({c + s, y0 - .02, 2.05}, {c + s, y0 - out + .12, z}, .08, .08, {Paint, verge});
			else b.Beam({c + s, y0 - out + .1, .1}, {c + s, y0 - out + .1, z}, .12, .12, {Paint, verge});
		}
	}
	b.Lamp({c + (chance(.5) ? .85 : -.85), y0, 1.72}, -AWAY);
	const double end = b.Steps(place, c, y0, landing > 1 ? 1.5 : 1.3, landing);

	AddGarden(b, plan, place, c, end, x0 - (side < 0 ? annex : 0), x1 + (side > 0 ? annex : 0), y0);
	if (chance(.6)) { // A climbing plant avoids doors and windows.
		const Side &s = climb[plan.Pick(climb.size())];
		b.Climber(place, s.origin, RIGHT, s.width, s.height, s.openings);
	}
}

/* ---- Gardens. ---- */

void AddBoundary(Builder &b, const Place &place, int kind, Vec2 from, Vec2 to, Tint colour, bool first_post, bool last_post)
{
	const double length = Distance(from, to);
	if (b.Far() || length < .4) return;
	const Vec2 along = (to - from) * (1 / length);
	const P3 u{along.x, along.z, 0}, side = Cross(u, UP);
	auto at = [&](double s, double z) { const Vec2 p = from + along * s; return P3{p.x, p.z, place.Ground(p.x, p.z) + z}; };
	const int count = std::max(1, static_cast<int>(std::lround(length / 1.6)));
	const Finish paint{Paint, colour};
	for (int i = 0; i < count; i++) {
		const double s = length * i / count, t = length * (i + 1) / count;
		if (kind == 1) {
			b.Beam(at(s, .11), at(t, .11), .26, 1.22, {Stone, {}});
			if (b.Near()) b.Beam(at(s, .76), at(t, .76), .36, .09, {Plaster, look::STONE});
			continue;
		}
		if (kind == 2) {
			b.Beam(at(s, .25), at(t, .25), .6, 1.5, {Foliage, {.95, 1, .9}});
			for (int k = 0; b.Near() && k < 16; k++) {
				const double way = static_cast<double>(b.dice.Pick(3)) - 1;
				b.Leaf(at(b.dice.Between(s, t), way != 0 ? b.dice.Between(.15, .95) : 1.02) + side * (way * .3), Unit(side * way + UP * .35), .33, {.82, .92, .8});
			}
			continue;
		}
		if (i > 0) b.Beam(at(s, -.3), at(s, 1), .1, .1, paint);
		for (double z : {.32, .74}) b.Beam(at(s, z), at(t, z), .035, .08, paint);
		if (kind != 0 || !b.Near()) continue;
		for (int k = 0; k < 8; k++) {
			const P3 p = at(s + (t - s) * (k + .5) / 8, .1) + side * .03, w = u * .045, back = side * -.02;
			b.Polygon({p - w, p + w, p + w + UP * .75, p + UP * .86, p - w + UP * .75}, paint);
			b.Polygon({p - w + UP * .75 + back, p + UP * .86 + back, p + w + UP * .75 + back, p + w + back, p - w + back}, paint);
		}
	}
	if (kind == 1 || kind == 2) return;
	if (first_post) b.Beam(at(0, -.3), at(0, 1), .11, .11, paint);
	if (last_post) b.Beam(at(length, -.3), at(length, 1), .11, .11, paint);
}

/* Things that people left outside. */

static void AddBarrel(Builder &b, P3 at)
{
	const Finish wood{Paint, b.Any(look::TIMBERS)};
	b.Turned(at, {{.27, -.2}, {.36, .45}, {.28, .9}, {0, .9}}, 10, wood);
	for (double z : {.18, .68}) b.Turned(at, {{.35, z}, {.36, z + .06}}, 10, {Paint, look::DARK});
}

static void AddPots(Builder &b, P3 at)
{
	for (int i = 0; i < 3; i++) {
		const P3 p = at + P3{i * .5 - .5, b.dice.Between(-.2, .2), 0};
		const double s = b.dice.Between(.7, 1.1);
		b.Cylinder(p - UP * .1, p + UP * (.32 * s), .12 * s, .19 * s, 8, {Plaster, look::POT});
		const Tint c = b.Any(look::BLOSSOMS);
		for (int k = 0; k < 3; k++) b.Leaf(p + UP * (.42 * s), UP, .24 * s);
		for (int k = 0; k < 6; k++) b.Flower(p + P3{b.dice.Between(-.18, .18), b.dice.Between(-.18, .18), b.dice.Between(.45, .75) * s}, Unit({b.dice.Between(-.5, .5), -.5, 1}), .06, c);
	}
}

static void AddWoodPile(Builder &b, P3 at)
{
	for (int row = 0; row < 4; row++) {
		for (int i = 0; i < 6 - row; i++) {
			const P3 p = at + P3{-.55 + i * .22 + row * .11, 0, .1 + row * .19};
			b.Cylinder(p + AWAY * .35, p - AWAY * .35, .11, .11, 6, {Bark, {}}, false);
			b.Flower(p - AWAY * .35, -AWAY, .11, {.90, .72, .50});
		}
	}
}

static void AddSeat(Builder &b, P3 at)
{
	const Finish f{Paint, b.Any(look::PAINTS)};
	for (double y : {-.18, .02}) b.Block(at + P3{-.7, y, .42}, at + P3{.7, y + .17, .47}, f);
	for (double z : {.62, .80}) b.Block(at + P3{-.7, .24, z}, at + P3{.7, .28, z + .12}, f);
	for (double x : {-.6, .6}) {
		b.Block(at + P3{x - .04, -.16, -.2}, at + P3{x + .04, .24, .42}, f);
		b.Block(at + P3{x - .045, .20, .47}, at + P3{x + .045, .30, .97}, f);
	}
}

static void AddVegetables(Builder &b, P3 at)
{
	b.Block(at + P3{-.85, -.6, -.3}, at + P3{.85, .6, .1}, {Plaster, {.42, .30, .22}}, "d");
	for (double y : {-.38, 0.0, .38}) for (int i = 0; i < 5; i++) b.Leaf(at + P3{-.65 + i * .32, y, .22}, UP, .17, {.95, 1, .8}, .5);
}

static void AddBirdHouse(Builder &b, P3 at)
{
	const Tint c = b.Any(look::PAINTS);
	b.Beam(at - UP * .3, at + UP * 1.9, .08, .08, {Paint, b.Any(look::TIMBERS)});
	b.Block(at + P3{-.2, -.18, 1.9}, at + P3{.2, .18, 2.2}, {Paint, c});
	b.AddGable({at.x - .2, at.x + .2, at.y - .18, at.y + .18, at.z + 2.2, 45, {Paint, c}, {Slate, {}}, look::WHITE, false, true, true, .07});
	b.Flower(at + P3{0, -.185, 2.07}, -AWAY, .06, look::DARK);
}

static void AddBeehive(Builder &b, P3 at)
{
	const Tint c = b.Any(look::PAINTS);
	for (int i = 0; i < 3; i++) b.Block(at + P3{-.25 + i * .015, -.25 + i * .015, .25 + i * .24}, at + P3{.25 - i * .015, .25 - i * .015, .47 + i * .24}, {Paint, c});
	b.Block(at + P3{-.3, -.3, .97}, at + P3{.3, .3, 1.05}, {Paint, look::DARK});
	for (double x : {-.2, .2}) b.Block(at + P3{x - .04, -.2, -.2}, at + P3{x + .04, .2, .25}, {Paint, look::TIMBERS[0]});
}

static void AddLaundry(Builder &b, const Place &place, P3 at)
{
	const double x = at.x < 0 ? at.x : at.x - 1.3;
	const P3 p{x, at.y, place.Ground(x, at.y)}, q{x + 1.3, at.y, place.Ground(x + 1.3, at.y)};
	for (P3 e : {p, q}) b.Beam(e - UP * .3, e + UP * 1.75, .06, .06, {Paint, look::TIMBERS[0]});
	b.Beam(p + UP * 1.68, q + UP * 1.68, .015, .015, {Paint, look::WHITE});
	const P3 u = Unit(q - p);
	for (double t = .1; t < 1;) {
		const double w = b.dice.Between(.22, .4), h = b.dice.Between(.45, .8);
		const Tint c = b.dice.Next() < .5 ? look::WHITE : b.Any(look::PAINTS);
		const P3 a = p + u * t + UP * 1.68, e = p + u * (t + w) + UP * 1.68, low = UP * -h - AWAY * .06, back = AWAY * .01;
		b.Polygon({a + low, e + low, e, a}, {Plaster, c});
		b.Polygon({a + back, e + back, e + low + back, a + low + back}, {Plaster, c});
		t += w + .06;
	}
}

void AddGarden(Builder &b, Dice &plan, const Place &place, double door, double path, double x0, double x1, double y0)
{
	const double hx = place.half_x, hy = place.half_y, front = -hy - place.front + .15, side_y = y0 + 1.2;
	constexpr double GATE = .62;
	auto at = [&](double x, double y, double z = 0) { return P3{x, y, place.Ground(x, y) + z}; };
	const int kind = std::array{0, 0, 1, 2, 3}[plan.Pick(5)];
	const Tint colour = std::array{look::WHITE, look::WHITE, look::PAINTS[plan.Pick(6)], look::TIMBERS[0]}[plan.Pick(4)];
	const bool arch = Chance(plan, .45);
	const Tint roses = Choose(plan, look::BLOSSOMS);
	if (b.Far()) return;

	for (double y = path - .3; b.Near() && y > front - .1; y -= .62) { // Flat stones from the steps to the gate.
		const double w = b.dice.Between(.42, .6), x = door + b.dice.Between(-.1, .1), turn = b.dice.Between(-.3, .3);
		P3 p[6];
		for (int k = 0; k < 6; k++) {
			const double px = x + w * std::cos(k * PI / 3 + turn) * b.dice.Between(.85, 1.1), py = y + .27 * std::sin(k * PI / 3 + turn) * b.dice.Between(.9, 1.1);
			p[k] = at(px, py, .06);
		}
		b.Polygon(p, {Paving, {}});
		for (int k = 0; k < 6; k++) b.Polygon({p[k] - UP * .16, p[(k + 1) % 6] - UP * .16, p[(k + 1) % 6], p[k]}, {Paving, PLAIN * .8});
	}
	AddBoundary(b, place, kind, {-hx + .1, front}, {door - GATE, front}, colour);
	AddBoundary(b, place, kind, {door + GATE, front}, {hx - .1, front}, colour);
	if (!place.left) AddBoundary(b, place, kind, {-hx + .1, side_y}, {-hx + .1, front}, colour, true, false);
	AddBoundary(b, place, kind, {hx - .1, front}, {hx - .1, side_y}, colour, false);

	/* Gate where the path meets the fence, sometimes under an arch with roses. */
	for (double s : {-1.0, 1.0}) {
		if (kind != 1 && kind != 2) break;
		const P3 p = at(door + s * GATE, front);
		b.Block(p + P3{-.19, -.19, -.6}, p + P3{.19, .19, 1.25}, {kind == 1 ? Stone : BrickRed, {}}, "d");
		b.Block(p + P3{-.24, -.24, 1.25}, p + P3{.24, .24, 1.35}, {Plaster, look::STONE});
	}
	const double low = at(door, front).z;
	if (b.Near()) {
		const double turn = b.dice.Between(.2, 1.2);
		const P3 o = at(door - GATE + .1, front, .12), u{std::cos(turn), std::sin(turn), 0};
		for (int i = 0; i < 6; i++) { const P3 p = o + u * (.1 + i * .17); b.Beam(p, p + UP * (.78 + .1 * std::sin(i * .63)), .06, .04, {Paint, colour}); }
		for (double z : {.18, .62}) b.Beam(o + UP * z, o + u * 1.02 + UP * z, .03, .07, {Paint, colour});
	}
	if (arch) {
		const int count = b.Near() ? 9 : 5;
		auto on = [&](double t) { return P3{door - .72 * std::cos(t), front + .05, low + 1.55 + .85 * std::sin(t)}; };
		for (int i = 0; i < count; i++) {
			const double t0 = PI * i / count, t1 = PI * (i + 1) / count;
			const P3 p = on(t0), q = on(t1), m = (p + q) * .5;
			b.Beam(p, q, .3, .05, {Paint, colour});
			for (int k = 0; k < (b.Near() ? 3 : 1); k++) b.Leaf(m + P3{0, b.dice.Between(-.15, .15), .05}, Unit({-std::cos(t0), -.6, std::sin(t0) + .2}), .3, {.85, .95, .8});
			for (int k = 0; b.Near() && k < 4; k++) b.Flower(m + P3{b.dice.Between(-.2, .2), b.dice.Between(-.35, -.1), b.dice.Between(-.1, .25)}, Unit({0, -1, .5}), .08, roses);
		}
		for (double s : {-.72, .72}) b.Beam(at(door + s, front + .05), {door + s, front + .05, low + 1.6}, .3, .05, {Paint, colour});
	}

	/* Bushes, and one or two things that people left outside. */
	std::array<Vec2, 4> spots{{{-hx + 1, front + 1}, {hx - 1, front + 1}, {-hx + 1, y0 - 1.3}, {hx - 1, y0 - 1.3}}};
	for (size_t i = spots.size(); i-- > 1;) std::swap(spots[i], spots[plan.Pick(i + 1)]);
	size_t thing = plan.Pick(9);
	for (Vec2 s : spots) {
		thing = (thing + 1 + plan.Pick(3)) % 9;
		if (std::abs(s.x - door) < 1.3 || s.z > y0 - .7) continue;
		const P3 p = at(s.x, s.z);
		if (thing < 2) b.Bush(p, 1);
		if (!b.Near()) continue;
		switch (thing) {
			case 2: AddBarrel(b, p); break;
			case 3: AddPots(b, p); break;
			case 4: AddWoodPile(b, p); break;
			case 5: AddSeat(b, p); break;
			case 6: AddVegetables(b, p); break;
			case 7: if (std::abs(s.x - door) > 3) AddLaundry(b, place, p); else AddBirdHouse(b, p); break;
			case 8: AddBeehive(b, p); break;
			default: break;
		}
	}
	if (!b.Near()) return;
	const size_t beds = 5 + b.dice.Pick(7);
	for (size_t i = 0; i < beds; i++) { // Flowers along the wall.
		const double x = b.dice.Between(x0 + .3, x1 - .3), y = y0 - b.dice.Between(.3, .6), s = b.dice.Between(.22, .42);
		if (std::abs(x - door) < 1.3) continue;
		const Tint c = b.Any(look::BLOSSOMS);
		for (int k = 0; k < 3; k++) b.Leaf(at(x + b.dice.Between(-.2, .2), y + b.dice.Between(-.15, .15), s * .7), Unit({0, -.5, 1}), s, {.85, .95, .85});
		for (int k = 0; k < 7; k++) b.Flower(at(x + b.dice.Between(-.35, .35), y - b.dice.Between(-.1, .3), s * b.dice.Between(1, 1.9)), Unit({b.dice.Between(-.4, .4), -.5, 1}), b.dice.Between(.05, .08), c);
	}
}

} // namespace rf::art
