/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file sites.cpp Rules for industries that are still being built. */

#include "industries.h"

#include "sim/world.h"

namespace rf::art {

using enum Material;
using Motion = Piece::Motion;

static constexpr Tint EARTH{.70, .53, .38}, TIMBER{.80, .60, .38}, YELLOW{.98, .76, .22}, IRON{.34, .38, .42};

namespace {

class Site {
public:
	Site(Builder &b, const Building &building, uint64_t seed, const Place &place, double done) : b(b), plan(seed * 0xA24BAED4963EE407ull | 1), place(place), hx(place.half_x), hy(place.half_y), high(std::clamp(building.height, 2.5, 22.0)), done(std::clamp(done, 0.0, 1.0)) {}

	void OnLand();
	void AtSea();

private:
	Builder &b;
	Dice plan;
	const Place &place;
	const double hx, hy, high, done;

	int Round(int near, int middle, int far) const { return b.Near() ? near : b.Far() ? far : middle; }
	P3 Ground(double x, double y) const { return {x, y, this->place.Ground(x, y)}; }

	void Earth();
	void Walls();
	void Scaffold(P3 a, P3 e, double top);
	void Crane(P3 foot, double height, double arm);
	void Things();
};

/** Bare earth with heaps, and a fence of planks around it. */
void Site::Earth()
{
	const int nx = std::max(1, static_cast<int>(this->hx / 2)), ny = std::max(1, static_cast<int>(this->hy / 2));
	auto at = [&](int i, int k) { P3 p = this->Ground(-this->hx + 2 * this->hx * i / nx, -this->hy + 2 * this->hy * k / ny); p.z += .06; return p; };
	for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) b.Polygon({at(i, k), at(i + 1, k), at(i + 1, k + 1), at(i, k + 1)}, {Plaster, EARTH * (1 - .06 * ((i * 7 + k * 3) % 3))});
	const int heaps = 1 + static_cast<int>(this->plan.Pick(2));
	for (int i = 0; i < heaps; i++) {
		const P3 c = this->Ground((i == 0 ? 1 : -1) * this->hx * .78, this->hy * .78);
		const double r = std::min({1.8, this->hx * .3, this->hy * .3});
		b.Turned(c - UP * .3, {{r * 1.15, 0}, {r * .8, r * .45}, {r * .35, r * .75}, {0, r * .8}}, this->Round(9, 6, 4), {Plaster, EARTH * .85});
	}
	/* The fence leaves a gate open on the side of the road. */
	const P3 c[] = {{-this->hx, -this->hy, 0}, {this->hx, -this->hy, 0}, {this->hx, this->hy, 0}, {-this->hx, this->hy, 0}};
	for (int k = 0; k < 4; k++) {
		const P3 a = c[k], d = c[(k + 1) % 4] - a;
		const int posts = std::max(3, static_cast<int>(Length(d) / (b.Far() ? 8 : b.Near() ? 2.4 : 4)));
		for (int i = 0; i < posts; i++) {
			const P3 u = a + d * (static_cast<double>(i) / posts), v = a + d * ((i + 1.0) / posts), p = this->Ground(u.x, u.y), q = this->Ground(v.x, v.y);
			if (!b.Far()) b.Beam(p - UP * .4, p + UP * 1.15, .11, .11, {Boards, TIMBER});
			if (k == 0 && i == posts / 2) continue;
			for (double z : {.5, .98}) if (!b.Far() || z > .9) b.Beam(p + UP * z, q + UP * z, .05, .17, {Paint, i % 2 == 0 ? Tint{.95, .45, .25} : look::WHITE});
		}
	}
}

/** Two rows of poles with floors between them. */
void Site::Scaffold(P3 a, P3 e, double top)
{
	const P3 d = e - a, u = Unit(d), out = Cross(u, UP);
	const int bays = std::max(1, static_cast<int>(std::lround(Length(d) / (b.Far() ? 8 : b.Near() ? 2.4 : 4)))), floors = std::max(1, static_cast<int>(top / 2.1));
	for (int i = 0; i <= bays; i++) for (double k : {.35, 1.15}) {
		if (b.Far() && k < 1) continue;
		const P3 p = a + d * (static_cast<double>(i) / bays) + out * k;
		b.Beam({p.x, p.y, this->place.Ground(p.x, p.y) - .2}, {p.x, p.y, top + 1.0}, .08, .08, {Boards, TIMBER});
	}
	for (int f = 1; f <= floors; f++) {
		const double z = top * f / floors;
		const P3 p = a + out * .3 + UP * z, q = e + out * .3 + UP * z;
		b.Polygon({p + out * .9, q + out * .9, q, p}, {Boards, TIMBER * 1.1});
		b.Polygon({p - UP * .07, q - UP * .07, q + out * .9 - UP * .07, p + out * .9 - UP * .07}, {Boards, TIMBER * .7});
		b.Polygon({p + out * .9 - UP * .07, q + out * .9 - UP * .07, q + out * .9, p + out * .9}, {Boards, TIMBER});
		if (!b.Far()) b.Beam(p + out * .85 + UP * .85, q + out * .85 + UP * .85, .06, .06, {Boards, TIMBER});
	}
	if (b.Near()) for (int i = 0; i < bays; i += 2) {
		const P3 p = a + d * (static_cast<double>(i) / bays) + out * 1.2, q = a + d * ((i + 1.0) / bays) + out * 1.2;
		b.Beam({p.x, p.y, .1}, {q.x, q.y, top}, .05, .05, {Boards, TIMBER * .9});
	}
}

/** Walls grow from the foundation, one course after the other. */
void Site::Walls()
{
	const double x = this->hx * .68, y = this->hy * .62, low = std::min({0.0, this->place.Ground(-x, -y), this->place.Ground(x, -y), this->place.Ground(x, y), this->place.Ground(-x, y)}) - .6;
	b.Block({-x, -y, low}, {x, y, .22}, {Concrete, {.95, .92, .86}}, "d");
	const double rise = std::clamp((this->done - .12) / .7, 0.0, 1.0), top = .22 + (std::min(this->high, 9.0) - .22) * rise;
	const Finish brick{this->plan.Next() < .5 ? BrickRed : BrickBuff, {}};
	const P3 c[] = {{-x, -y, 0}, {x, -y, 0}, {x, y, 0}, {-x, y, 0}};
	if (rise < .05) { // Strings and iron rods for the first course.
		for (int k = 0; k < 4 && !b.Far(); k++) {
			const int rods = this->Round(8, 4, 0);
			for (int i = 0; i < rods; i++) b.Beam(c[k] + (c[(k + 1) % 4] - c[k]) * ((i + .5) / rods) + UP * .2, c[k] + (c[(k + 1) % 4] - c[k]) * ((i + .5) / rods) + UP * 1.1, .05, .05, {Paint, IRON});
		}
		return;
	}
	for (int k = 0; k < 4; k++) {
		const double corner = k % 2 == 1 ? .3 : 0; // The longer walls reach around the corners.
		const P3 d = c[(k + 1) % 4] - c[k], u = Unit(d), a = c[k] + u * corner;
		const double width = Length(d) - 2 * corner;
		const int bays = std::max(2, static_cast<int>(width / (b.Far() ? 7 : 3.2)));
		for (int i = 0; i < bays; i++) { // The top is uneven, and each bay keeps a hole for its window.
			const double x0 = width * i / bays, x1 = width * (i + 1) / bays, m = (x0 + x1) / 2, w = std::min(.65, width / bays * .28);
			const double z = std::max(.4, top - (rise < 1 ? .5 * ((i * 5 + k * 3) % 4) / 3 : 0)), sill = std::min(z, 1.2), head = std::min(z, 2.9);
			auto piece = [&](double p, double q, double z0, double z1) { if (z1 - z0 > .02) b.Box({p, -.3, z0}, {q, 0, z1}, brick, "d", a, u); };
			piece(x0, m - w, .22, z);
			piece(m + w, x1, .22, z);
			piece(m - w, m + w, .22, k == 0 && i == bays / 2 ? .23 : sill);
			piece(m - w, m + w, head, z);
		}
	}
	if (rise > .15 && rise < 1.01) {
		this->Scaffold(c[0], c[1], top);
		if (!b.Far()) this->Scaffold(c[1], c[2], top);
		if (!b.Far()) this->Scaffold(c[3], c[0], top);
	}
	if (this->done > .8) { // Rafters.
		const double ridge = top + y * .75;
		const int count = std::max(3, static_cast<int>(2 * x / (b.Far() ? 4 : 1.5)));
		for (int i = 0; i <= count; i++) {
			const double at = -x + .1 + (2 * x - .2) * i / count;
			for (double s : {-1.0, 1.0}) b.Beam({at, s * (y + .2), top - .1}, {at, 0, ridge}, .12, .18, {Boards, TIMBER * 1.1});
		}
		b.Beam({-x, 0, ridge}, {x, 0, ridge}, .16, .2, {Boards, TIMBER});
	}
}

/** Tower crane that turns slowly while people work. */
void Site::Crane(P3 foot, double height, double arm)
{
	const Finish f{Paint, YELLOW};
	const double r = .55;
	b.Block(foot + P3{-1.2, -1.2, -.6}, foot + P3{1.2, 1.2, .4}, {Concrete, {}}, "d");
	auto mast = [&](P3 a, P3 d, P3 u, P3 v, double size, double length) {
		const int panels = std::max(2, static_cast<int>(length / (b.Near() ? 1.3 : 3.2)));
		const P3 q[] = {u * size + v * size, v * size - u * size, u * -size - v * size, u * size - v * size};
		if (b.Far()) {
			b.Beam(a, a + d * length, size * 1.5, size * 1.5, f);
			return;
		}
		for (const P3 &p : q) b.Beam(a + p, a + p + d * length, .1, .1, f);
		for (int i = 0; i < panels; i++) for (int k = 0; k < 4; k++) b.Beam(a + q[k] + d * (length * i / panels), a + q[(k + 1) % 4] + d * (length * (i + 1) / panels), .055, .055, f);
	};
	mast(foot + UP * .4, UP, RIGHT, AWAY, r, height - .4);
	const P3 top = foot + UP * height;
	b.Start(Motion::Swing, top, UP, 46, 1.4);
	b.Block(top + P3{-.7, -.7, 0}, top + P3{.7, .7, .3}, {Paint, IRON});
	b.Block(top + P3{.2, -1.6, .1}, top + P3{1.4, -.6, 1.6}, {Paint, YELLOW});
	if (!b.Far()) b.Block(top + P3{1.38, -1.5, .7}, top + P3{1.43, -.7, 1.45}, {Window, {}});
	mast(top + UP * .75, RIGHT, AWAY, UP, .4, arm);
	mast(top + UP * .75, -RIGHT, AWAY, UP, .4, arm * .32);
	b.Block(top + P3{-arm * .34, -.6, -.5}, top + P3{-arm * .24, .6, .5}, {Concrete, {.9, .88, .84}});
	const P3 peak = top + UP * 2.9;
	b.Beam(top + UP * 1.1, peak, .2, .2, f);
	b.Beam(peak, top + P3{arm * .72, 0, 1.15}, .05, .05, {Paint, IRON});
	b.Beam(peak, top + P3{-arm * .3, 0, 1.15}, .05, .05, {Paint, IRON});
	const P3 hook = top + P3{arm * .62, 0, .35};
	const double drop = height * .35;
	b.Beam(hook, hook - UP * drop, .05, .05, {Paint, IRON});
	b.Block(hook + P3{-.9, -.25, -drop - .5}, hook + P3{.9, .25, -drop}, {Boards, TIMBER});
	b.Stop();
	b.Mark(Anchor::Kind::Lamp, peak);
}

/** Bricks, planks, a mixer and a hut. */
void Site::Things()
{
	if (b.Far()) return;
	const double y = -this->hy * .82;
	P3 p = this->Ground(-this->hx * .72, y);
	for (int i = 0; i < 3; i++) b.Block(p + P3{i * .95 - .4, -.35, -.2}, p + P3{i * .95 + .4, .35, .45 + .22 * ((i * 2) % 3)}, {i == 1 ? BrickBuff : BrickRed, {}}, "d");
	p = this->Ground(this->hx * .45, y);
	for (int i = 0; i < this->Round(5, 2, 0); i++) b.Block(p + P3{-1.3 + .05 * (i % 2), -.35, i * .12}, p + P3{1.3 - .07 * (i % 3), .35, i * .12 + .09}, {Boards, TIMBER * (i % 2 == 0 ? 1.1 : .95)}, "d");
	/* Mixer that turns. */
	p = this->Ground(this->hx * .84, -this->hy * .3) + UP * 1.0;
	for (double k : {-.45, .45}) b.Beam(p + P3{k, 0, 0}, p + P3{k * 1.4, 0, -1.1}, .08, .08, {Paint, IRON});
	const P3 way = Unit({0, -.8, .6});
	b.Start(Motion::Turn, p, way, 3);
	b.Cylinder(p - way * .5, p, .28, .48, this->Round(10, 6, 0), {Paint, YELLOW});
	b.Cylinder(p, p + way * .45, .48, .26, this->Round(10, 6, 0), {Paint, YELLOW});
	b.Beam(p + P3{.46, 0, 0} - way * .3, p + P3{.46, 0, 0} + way * .2, .06, .06, {Paint, look::DARK});
	b.Stop();
	/* Hut of the foreman. */
	if (this->hx < 5 || this->hy < 5) return;
	p = this->Ground(-this->hx * .8, this->hy * .15);
	b.Block(p + P3{-1.0, -1.6, -.3}, p + P3{1.0, 1.6, 2.2}, {Boards, {.42, .62, .66}}, "d");
	b.Block(p + P3{-1.15, -1.75, 2.2}, p + P3{1.15, 1.75, 2.34}, {Paint, look::WHITE});
	b.Block(p + P3{1.0, -1.2, .05}, p + P3{1.05, -.4, 1.9}, {Paint, {.95, .70, .25}});
	b.Block(p + P3{1.0, .1, 1.0}, p + P3{1.04, 1.1, 1.75}, {Window, {}});
}

void Site::OnLand()
{
	this->Earth();
	this->Walls();
	this->Things();
	if (this->hx * this->hy < 45) return;
	this->Crane(this->Ground(this->hx * .84, this->hy * .4), std::max(11.0, this->high + 6), std::min(17.0, this->hx + this->hy * .6));
}

/** Legs come first, then the deck. */
void Site::AtSea()
{
	const double x = this->hx * .7, y = this->hy * .7, top = 3 + 5 * std::min(1.0, this->done * 2);
	for (double i : {-1.0, 1.0}) for (double k : {-1.0, 1.0}) b.Cylinder({i * x, k * y, -14}, {i * x, k * y, top}, .7, .7, this->Round(12, 7, 4), {Paint, YELLOW});
	for (double k : {-1.0, 1.0}) {
		b.Beam({-x, k * y, .8}, {x, k * y, top - .8}, .3, .3, {Paint, YELLOW});
		b.Beam({k * x, -y, .8}, {k * x, y, top - .8}, .3, .3, {Paint, YELLOW});
	}
	if (this->done < .4) return;
	b.Block({-this->hx * .9, -this->hy * .9, top}, {this->hx * .9, this->hy * .9, top + .5}, {Paint, IRON});
	b.Block({-this->hx * .6, -this->hy * .5, top + .5}, {-this->hx * .1, this->hy * .5, top + .5 + 3.5 * (this->done - .4) / .6}, {Paint, look::WHITE}, "d");
	b.Rail({-this->hx * .88, -this->hy * .88, top + .5}, {this->hx * .88, -this->hy * .88, top + .5}, 1.1, YELLOW);
}

} // namespace

Model BuildSite(const Building &building, uint64_t seed, const Place &place, double done, Detail detail)
{
	Builder b(detail, seed);
	b.snow = place.snow;
	Site site(b, building, seed, place, done);
	if (building.kind == BuildingKind::RigPlatform) site.AtSea(); else site.OnLand();
	return std::move(b.model);
}

Model BuildSite(const World &world, uint32_t building, Detail detail)
{
	const Building &b = world.Buildings()[building];
	const Industry *industry = nullptr;
	for (const Industry &i : world.Industries()) if (!i.closed && std::find(i.buildings.begin(), i.buildings.end(), building) != i.buildings.end()) industry = &i;
	const double done = industry == nullptr ? 0 : 1 - static_cast<double>(industry->unfinished) / Industry::BUILDING_PERIODS;
	return BuildSite(b, SeedOf(b), PlaceOf(world, b), done, detail);
}

} // namespace rf::art
