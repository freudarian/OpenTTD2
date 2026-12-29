// Riverfold: rules for building sites and streets that are dug up. See build.h.
#include "rvart/build.h"
#include "rvart/place.h"
#include <algorithm>
#include <array>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};
using List = std::vector<Placement>;
Random Dice(uint64_t a, uint64_t b) { Random r(a * 0x9E3779B97F4A7C15ull ^ (b + 1) * 0xC2B2AE3D27D4EB4Full); r.Bits(); return r; }
double Soft(double u) { u = std::clamp(u, 0.0, 1.0); return u * u * (3 - 2 * u); }
const V3 YELLOW = Rgb(0xF0AE2C);

class SiteMaker {
public:
	explicit SiteMaker(const BuildSiteArt &a) : a(a), r(Dice(a.seed, 41)), stage(StageOf(a.part)), X(a.depth / 2), Y(a.width / 2)
	{
		this->steel = a.height > 11.5 || a.width > 15;
		this->floors = std::clamp(a.floors, 1, 40); this->high = a.height / this->floors;
		this->left = a.left ? 0 : a.side; this->right = a.right ? 0 : a.side;
	}
	SiteLook Run()
	{
		this->Yard();
		switch (this->a.step) {
			case BuildSiteArt::Step::Ground: this->Ground(); break;
			case BuildSiteArt::Step::Frame: this->Foot(4); this->Bones(); break;
			case BuildSiteArt::Step::Scaffolding: this->Scaffold(); break;
		}
		return std::move(this->out);
	}

private:
	const BuildSiteArt &a;
	Random r;
	const int stage;
	const double X, Y;
	bool steel;
	int floors;
	double high, left, right;
	SiteLook out;

	double Land(double x, double y) const { return this->a.ground ? this->a.ground(x, y) : 0; }
	Frame On(double x, double y, double z, double yaw = 0) const { return this->a.frame.Moved({x, y, z}).Turned(yaw); }
	Frame OnLand(double x, double y, double yaw = 0) const { return this->On(x, y, this->Land(x, y), yaw); }
	void Add(int piece, const Frame &f, V3 tint = PLAIN, V3 stretch = {1, 1, 1}, double scale = 1) { this->out.still.push_back({piece, f, scale, tint, stretch}); }
	void Work(const Frame &f, Doing doing) { this->out.crew.push_back({f, doing}); }

	/** Everything around the walls. */
	void Yard()
	{
		const bool ready = this->a.step == BuildSiteArt::Step::Scaffolding;
		const double x0 = -this->X - std::min(this->a.back, 6.0), x1 = this->X + this->a.front, y0 = -this->Y - this->left, y1 = this->Y + this->right;
		/* Bare earth in squares, so that it follows the land. */
		const int nx = std::max(1, static_cast<int>(std::ceil((x1 - x0) / 9))), ny = std::max(1, static_cast<int>(std::ceil((y1 - y0) / 9)));
		for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) {
			const double wx = (x1 - x0) / nx, wy = (y1 - y0) / ny, x = x0 + (i + .5) * wx, y = y0 + (k + .5) * wy;
			if (ready && std::abs(x) + wx / 2 < this->X && std::abs(y) + wy / 2 < this->Y) continue;
			const double top = std::max({this->Land(x - wx * .4, y - wy * .4), this->Land(x + wx * .4, y - wy * .4), this->Land(x - wx * .4, y + wy * .4), this->Land(x + wx * .4, y + wy * .4), this->Land(x, y)});
			if (top - this->Land(x, y) > .5) continue; // Too steep.
			this->Add(piece::SITE_GROUND, this->On(x, y, this->Land(x, y), Pi * this->r.Below(2)), PLAIN, {(wx + .5) / 10, (wy + .5) / 10, 1});
		}
		/* A fence along the street with an opening for carts, and along the sides. */
		constexpr V3 FENCES[] = {{.30, .52, .42}, {.72, .30, .20}, {.24, .40, .62}, {.86, .62, .20}};
		const V3 paint = FENCES[this->r.Below(4)];
		const double gate = this->r.Chance(.5) ? y0 + 2.0 : y1 - 2.0;
		if (this->a.front >= 1.2) this->Fence(x1 - .15, y0, y1, 0, paint, gate, 1.7);
		for (int k = 0; k < 2; k++) if ((k ? this->right : this->left) >= 1.2 && this->a.front >= 1.2) this->Fence(k ? y1 : y0, x0, x1 - .3, k ? Pi / 2 : -Pi / 2, paint, 1e9, 0);
		/* The new house on a board, near the opening. */
		if (this->a.front >= 1.2) { const double y = gate < 0 ? std::min(gate + 3.4, y1 - 1.3) : std::max(gate - 3.4, y0 + 1.3); this->Add(piece::SITE_BOARD, this->OnLand(x1 - .5, y).Moved({0, 0, .35}), paint); }
		/* Goods: against the front, and behind. With a scaffold there is less room before the house. */
		const double front = ready ? this->a.front - 1.5 : this->a.front - .3, behind = ready ? this->a.back - 1.5 : this->a.back - .3;
		std::vector<V3> spots; ///< z is the room.
		if (front >= 1.7) for (double y = y0 + 1.2; y < y1 - 1; y += 2.6) if (std::abs(y - gate) > 2.2) spots.push_back({this->X + (ready ? 1.3 : 0) + front / 2, y, std::min(front, 2.4)});
		const bool hut = behind >= 2.6 && y1 - y0 > 9;
		if (hut) { const double y = this->r.Chance(.5) ? y0 + 2.6 : y1 - 2.6; this->Add(piece::SITE_HUT, this->OnLand(x0 + 1.5, y, Pi / 2), paint); this->out.marks.push_back({Mark::Kind::Lamp, this->OnLand(x0 + 3, y + 1.5).At({0, 0, 2.2}), 5}); for (double q = y0 + 1; q < y1 - 1; q += 2.6) if (std::abs(q - y) > 3.4) spots.push_back({x0 + behind / 2, q, std::min(behind, 2.4)}); }
		else if (behind >= 1.7) for (double y = y0 + 1.2; y < y1 - 1; y += 2.6) spots.push_back({-this->X - (ready ? 1.3 : 0) - behind / 2, y, std::min(behind, 2.4)});
		for (int i = static_cast<int>(spots.size()) - 1; i > 0; i--) std::swap(spots[i], spots[this->r.Below(i + 1)]);
		const int kinds[] = {piece::BRICK_PALLET, piece::MIXER, piece::PLANKS, piece::PRIVY, piece::BRICK_PALLET, piece::CEMENT_BAGS, piece::BARROW, piece::STONES};
		int n = 0;
		for (const V3 &p : spots) {
			if (n >= 9) break;
			const int what = kinds[n++ % 8]; const double yaw = this->r.Around(.15);
			if (p.z < 2.0 && (what == piece::MIXER || what == piece::STONES)) { this->Add(piece::BARROW, this->OnLand(p.x, p.y, this->r.In(0, 6)), Rgb(0x4E7F5A)); continue; }
			if (what == piece::MIXER) { this->Add(what, this->OnLand(p.x, p.y - .6, Pi / 2), YELLOW, PLAIN, .8); this->Work(this->OnLand(p.x + 1.0, p.y + 1.35, -Pi / 2), Doing::Shovel); }
			else if (what == piece::PLANKS) this->Add(what, this->OnLand(p.x, p.y, Pi / 2 + yaw), PLAIN, {.55, .7, .45});
			else if (what == piece::STONES) this->Add(what, this->OnLand(p.x, p.y, yaw), Rgb(0xD9CDB6), PLAIN, .5);
			else if (what == piece::PRIVY) this->Add(what, this->OnLand(p.x, p.y, p.x > 0 ? Pi : 0), paint);
			else if (what == piece::BRICK_PALLET) { this->Add(what, this->OnLand(p.x, p.y, Pi / 2 + yaw), this->a.wall); if (n == 1 && p.z > 1.9) this->Add(what, this->OnLand(p.x, p.y + 1.3, Pi / 2 - yaw), this->a.wall, {1, 1, .7}); }
			else this->Add(what, this->OnLand(p.x, p.y, Pi / 2 + yaw), Rgb(0x4E7F5A));
		}
		if (this->a.front >= 1.6) this->Work(this->OnLand(x1 - .9, gate + (gate < 0 ? .9 : -.9), Pi), this->r.Chance(.5) ? Doing::Look : Doing::Point);
	}

	/** Along y at `x`, or along x at the side when `yaw` is a quarter. Parts of 2.5 m follow the land. */
	void Fence(double at, double from, double to, double yaw, V3 paint, double gap, double half)
	{
		const int n = std::max(1, static_cast<int>(std::lround((to - from) / 2.5))); const double step = (to - from) / n;
		for (int i = 0; i < n; i++) {
			const double u = from + (i + .5) * step;
			if (std::abs(u - gap) < half + .4 * step) continue;
			const V3 p = yaw == 0 ? V3{at, u, 0} : V3{u, at, 0}, q = yaw == 0 ? V3{0, step / 2, 0} : V3{step / 2, 0, 0};
			const double a0 = this->Land(p.x - q.x, p.y - q.y), a1 = this->Land(p.x + q.x, p.y + q.y);
			this->Add(piece::SITE_FENCE, this->On(p.x, p.y, (a0 + a1) / 2, yaw).Rolled(std::atan2(a1 - a0, step) * (yaw > 0 ? -1 : 1)), paint, {1, step / 2.5, 1});
		}
	}

	/** Calls f(frame, step, side) for each part of the outline: x outwards, y along it. */
	template <class F> void Round(double part, double grow, F f)
	{
		for (int side = 0; side < 4; side++) {
			const double yaw = side * Pi / 2, half = side % 2 ? this->X : this->Y, out_ = side % 2 ? this->Y : this->X;
			/* side 1 looks to y, side 3 to -y. */
			const bool shut = (side == 1 && this->a.right) || (side == 3 && this->a.left);
			double lo = -half, hi = half;
			if (side % 2 == 0) { const double plus = side == 0 ? 1 : -1; if (!this->a.right) (plus > 0 ? hi : lo) += plus * grow; if (!this->a.left) (plus > 0 ? lo : hi) -= plus * grow; }
			const int n = std::max(1, static_cast<int>(std::lround((hi - lo) / part))); const double step = (hi - lo) / n;
			for (int i = 0; i < n; i++) f(this->On(0, 0, 0, yaw).Moved({out_, lo + (i + .5) * step, 0}), step, side, i, n, shut);
		}
	}
	double LandAt(const Frame &f) const { const V3 d = f.o - this->a.frame.o; return this->Land(Dot(d, this->a.frame.x), Dot(d, this->a.frame.y)); }

	/** `parts` of 4 of the walls below the ground floor. */
	void Foot(int parts)
	{
		int n = 0;
		this->Round(2, 0, [&](const Frame &f, double step, int side, int i, int, bool) { if (side < parts && (parts == 4 || i % 7 != 5)) { this->Add(piece::SITE_FOOT, f.Moved({0, 0, .12 + (parts < 4 ? this->LandAt(f) : 0)}), PLAIN, {1, step / 2, 1}); n++; } });
	}

	void Ground()
	{
		if (this->stage == 0) {
			this->Round(2.6, 0, [&](const Frame &f, double step, int, int, int, bool) { this->Add(piece::SITE_STRING, f.Moved({0, 0, this->LandAt(f)}), PLAIN, {1, step / 2.6, 1}); });
			this->Work(this->OnLand(this->X * .4, 0, this->r.In(0, 6)), Doing::Point);
			this->Work(this->OnLand(this->X * .4 + .9, .5, this->r.In(0, 6)), Doing::Look);
		} else this->Foot(this->stage == 1 ? 2 : 4);
		const bool machine = this->a.year >= 1935 && this->X > 3.2 && this->Y > 3.2;
		if (this->stage < 2) {
			const double k = this->r.Chance(.5) ? 1 : -1;
			this->Add(piece::EARTH_HEAP, this->OnLand(-this->X * .45, k * this->Y * .55, this->r.In(0, 6)), PLAIN, {1, 1, this->stage ? 1.2 : .7});
			if (machine) {
				/* It stands still as part of the picture; its arm is up. */
				List all; PoseDigger(this->OnLand(-this->X * .25, -k * this->Y * .35, k * this->r.In(.1, .6)), 3.0 + this->r.In(0, 2), 0, all); for (const Placement &p : all) this->out.still.push_back(p);
			} else { this->Work(this->OnLand(-this->X * .45 + 1.9, k * this->Y * .55, Pi), Doing::Shovel); this->Add(piece::BARROW, this->OnLand(-this->X * .1, k * this->Y * .2, this->r.In(0, 6)), Rgb(0x4E7F5A)); }
			this->Work(this->OnLand(this->X * .75, -k * this->Y * .75, k * Pi / 2), Doing::Shovel);
		} else {
			/* The floor is poured from the back. */
			this->Floor(0, .62, true); this->Work(this->On(this->X * .3, this->Y * .3, .1, Pi), Doing::Sweep); this->Work(this->On(this->X * .3, -this->Y * .4, .1, Pi), Doing::Shovel);
			this->Add(piece::STEEL_STACK, this->On(-this->X * .3, 0, .16, Pi / 2), PLAIN, PLAIN, std::min(.5, this->Y / 8));
		}
		this->Tall();
	}

	/** Floor from the back to `part` of the depth. */
	void Floor(double z, double part, bool stone)
	{
		const double most = 2.0; const int nx = std::max(1, static_cast<int>(std::ceil((2 * this->X - .5) / most))), ny = std::max(1, static_cast<int>(std::ceil((2 * this->Y - .5) / most)));
		const double sx = (2 * this->X - .5) / nx, sy = (2 * this->Y - .5) / ny;
		for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) {
			if ((i + .5) / nx > part + (stone ? 0 : .25 * std::sin(k * 2.3 + z)) && part < 1) continue;
			this->Add(stone ? piece::SITE_SLAB : piece::SITE_BOARDS, this->On(-this->X + .25 + (i + .5) * sx, -this->Y + .25 + (k + .5) * sy, z + .08), PLAIN, {sx, sy, 1});
		}
	}

	void Bones()
	{
		const int post = this->steel ? piece::POST_STEEL : piece::POST_WOOD, joist = this->steel ? piece::JOIST_STEEL : piece::JOIST_WOOD;
		const double thick = this->steel ? 1.25 : 1;
		const double levels = this->floors * (this->stage + 1) / 3.0; const int full = this->stage == 2 ? this->floors : this->stage == 1 && this->floors == 1 ? 1 : std::clamp(static_cast<int>(std::floor(levels)), 0, this->floors - 1), posts = std::min(this->floors, std::max(1, static_cast<int>(std::ceil(levels))));
		this->Floor(0, 1, true);
		const double part = this->steel ? 4.2 : 2.7;
		const int nx = std::max(1, static_cast<int>(std::lround(2 * this->X / part))), ny = std::max(1, static_cast<int>(std::lround(2 * this->Y / part)));
		auto x = [&](int i) { return -this->X + .16 + i * (2 * this->X - .32) / nx; }; auto y = [&](int k) { return -this->Y + .16 + k * (2 * this->Y - .32) / ny; };
		for (int f = 0; f < posts; f++) {
			const double z = f * this->high + .1, top = (f + 1) * this->high; const bool closed = f < full;
			for (int i = 0; i <= nx; i++) for (int k = 0; k <= ny; k++) {
				const bool edge = i == 0 || k == 0 || i == nx || k == ny;
				if (!edge && !this->steel) continue;
				if (!closed && f > 0 && (i * 3 + k * 5 + f) % 4 == 3) continue; // Still to come.
				this->Add(post, this->On(x(i), y(k), z), PLAIN, {thick, thick, this->high - .1 + (!closed && f == posts - 1 ? .15 : 0)});
			}
			if (!closed) continue;
			for (int i = 0; i <= nx; i++) if (i == 0 || i == nx || this->steel) this->Add(joist, this->On((x(i)), 0, top), PLAIN, {thick, 2 * this->Y - .2, 1});
			const int beams = this->steel ? ny : std::max(ny, static_cast<int>(2 * this->Y / 1.1));
			for (int k = 0; k <= beams; k++) this->Add(joist, this->On(0, -this->Y + .16 + k * (2 * this->Y - .32) / beams, top - .01, Pi / 2), PLAIN, {this->steel ? 1 : .8, 2 * this->X - .2, this->steel ? 1 : .9});
			if (!this->steel) for (int side = 0; side < 2; side++) for (int k : {-1, 1}) this->Add(piece::KNEE_WOOD, this->On(side ? x(0) : x(nx), k * (this->Y - .16), z, k > 0 ? Pi : 0), PLAIN, {1, 1.4, this->high * .55});
			if (f + 1 < this->floors || !this->a.pitched) this->Floor(top - .05, this->stage == 2 ? 1 : f + 1 == full ? .5 : .85, this->steel);
		}
		/* Walls grow between the posts of the lowest floors. */
		for (int f = 0; f < std::min(2, full) && this->stage > 0; f++) this->Round(2, 0, [&](const Frame &g, double step, int side, int i, int, bool) {
			if (f == 1 && (this->stage < 2 || side > 1)) return;
			if ((i * 5 + side * 3 + this->a.seed) % 5 == 0) return; // A door or a window.
			this->Add(piece::BRICK_RUN, g.Moved({.02, 0, f * this->high + .12}), this->a.wall, {1, step / 2, (this->stage == 1 ? .7 : 1.25) + .25 * std::sin(i * 2.1 + side)});
		});
		if (this->stage == 2 && this->a.pitched) {
			const int n = std::max(3, static_cast<int>(2 * this->Y / 1.05)); const double rise = this->X * .85;
			for (int i = 0; i <= n; i++) if (i < n * 3 / 4 || i % 2 == 0) this->Add(piece::RAFTERS, this->On(0, -this->Y + .12 + i * (2 * this->Y - .24) / n, this->a.height), PLAIN, {this->X, i < n * 3 / 4 ? (2 * this->Y - .24) / n : .4, rise});
		}
		/* People and stacks on the floors. */
		const double top = full * this->high;
		if (full > 0 && !(this->a.pitched && full == this->floors)) { this->Work(this->On(-this->X * .5, this->Y * .5, top + .1, Pi / 2), Doing::Hammer); this->Work(this->On(-this->X * .4, -this->Y * .5, top + .1, Pi), Doing::Hammer); this->Add(piece::BRICK_PALLET, this->On(-this->X * .55, 0, top + .1), this->a.wall, {1, 1, .6}); }
		this->Work(this->On(this->X * .3, this->Y * .2, .14, this->r.In(0, 6)), Doing::Hammer); this->Work(this->On(-this->X * .2, -this->Y * .4, .14, this->r.In(0, 6)), Doing::Sweep);
		if (!this->steel) this->Add(piece::SCAFFOLD_LADDER, this->On(this->X * .1, -this->Y * .1, .12), PLAIN, {1, 1, this->high / 2.5});
		this->Tall();
	}

	void Scaffold()
	{
		/* It comes down from the top: all of it, then two thirds, then only the front. */
		const V3 pole = this->a.year < 1950 ? Rgb(0xB58A56) : Rgb(0xA9B4BC);
		const int all = std::max(1, static_cast<int>(std::ceil((this->a.height - 1.1) / 2))), levels = this->stage == 0 ? all : this->stage == 1 ? std::max(1, (all * 2 + 2) / 3) : std::max(1, (all + 1) / 2);
		const V3 net = this->a.year < 1960 ? Rgb(0xE6D8B4) : Rgb(this->r.Chance(.5) ? 0x4FA37A : 0x4F8FC0);
		const int ladder = this->r.Below(3); const uint64_t veil = this->r.Below(5);
		double hoist = 1e9; int number = 0;
		this->Round(2.5, 1.25, [&](const Frame &f, double step, int side, int i, int n, bool shut) {
			if (shut || (side == 1 && this->right < 1.3) || (side == 3 && this->left < 1.3) || (side == 0 && this->a.front < 1.3) || (side == 2 && this->a.back < 1.3)) return;
			if (this->stage == 2 && side != 0) return;
			const double foot = this->LandAt(f.Moved({.7, 0, 0})) + .05;
			for (int z = 0; z < levels; z++) {
				/* The lowest part reaches down to the land. */
				const double low = z == 0 ? foot : z * 2.0, tall = z == 0 ? (2 - foot) / 2 : 1;
				const Frame g = f.Moved({0, 0, low}); const V3 size{1, step / 2.5, tall};
				this->Add(piece::SCAFFOLD, g, pole, size);
				if (i == n - 1) this->Add(piece::SCAFFOLD_END, g.Moved({0, step, 0}), pole, {1, step / 2.5, tall});
				if (side == 0 && i == ladder % n) this->Add(piece::SCAFFOLD_LADDER, g, PLAIN, {1, 1, (tall * 2 + .7) / 2.75});
				if (side != 0 || z > 0) if ((i * 3 + z * 5 + side * 7 + veil) % 5 < (this->steel ? 3 : 2) && this->stage < 2) this->Add(piece::SCAFFOLD_NET, g, net, size);
				if (number++ % (this->steel ? 9 : 5) == 2 && z > 0 && this->out.crew.size() < 24) this->Work(f.Moved({.70, this->r.Around(.6), z * 2.0}).Turned(this->r.Chance(.6) ? Pi : Pi / 2), this->r.Chance(.7) ? Doing::Hammer : Doing::Sweep);
			}
			/* A row of poles on top, as a rail. */
			this->Add(piece::SCAFFOLD_END, f.Moved({0, 0, levels * 2.0}), pole, {1, step / 2.5, .5}); if (i == n - 1) this->Add(piece::SCAFFOLD_END, f.Moved({0, step, levels * 2.0}), pole, {1, step / 2.5, .5});
			if (side == 0 && i == (ladder + 1) % n && n > 1) {
				hoist = levels * 2.0; this->Add(piece::HOIST_ARM, f.Moved({0, 0, hoist}));
				this->out.moving.push_back({Mover::Way::Lift, {piece::HOIST_BUCKET, f.Moved({2.25, 0, foot + .05}), 1, PLAIN, PLAIN}, .55, std::max(.5, hoist + .2 - foot), this->r.In(0, 9), 0});
			}
			if (side == 0 && i == n / 2) this->Work(f.Moved({.72, .4, levels * 2.0}).Turned(Pi), Doing::Hammer);
		});
		if (this->a.back >= 5.5) this->Tall();
	}

	/** A crane over large buildings. */
	void Tall()
	{
		if (this->a.height < 13 || this->a.year < 1925) return;
		const double z = this->a.height + 6; const bool inside = this->a.back < 5.5;
		if (inside && this->a.step == BuildSiteArt::Step::Scaffolding) return;
		const Frame f = inside ? this->On(-this->X * .35, this->Y * .3, .1) : this->OnLand(-this->X - 3.4, 0);
		const double base = inside ? .1 : this->Land(-this->X - 3.4, 0); const int parts = std::max(2, static_cast<int>(std::lround((z - base - 1.2) / 3)));
		this->Add(piece::CRANE_FOOT, f, YELLOW); for (int i = 0; i < parts; i++) this->Add(piece::CRANE_MAST, f.Moved({0, 0, 1.2 + i * 3.0}), YELLOW);
		this->out.moving.push_back({Mover::Way::Swing, {piece::TOWER_JIB, f.Moved({0, 0, 1.2 + parts * 3.0}).Turned(this->r.In(-.5, .5)), 1, YELLOW, PLAIN}, .012, 1.4, this->r.Unit(), 0});
		this->out.marks.push_back({Mark::Kind::Lamp, f.At({0, 0, 1.2 + parts * 3.0 + 5}), 8});
	}
};

} // namespace

int StageOf(double part) { return std::clamp(static_cast<int>(std::clamp(part, 0.0, 1.0) * 3), 0, 2); }
SiteLook BuildSite(const BuildSiteArt &site) { return SiteMaker(site).Run(); }

/* ---- Machines. ---- */

void PoseDigger(const Frame &frame, double seconds, uint64_t seed, List &out)
{
	/* Time, way of the cabin, angles of the boom (up), the stick (down) and the scoop (down), all seen from the ground. */
	struct Key { double t, yaw, boom, stick, scoop; };
	constexpr double CYCLE = 12.4;
	constexpr Key keys[] = {{0, 0, .38, .70, 1.0}, {1.2, 0, .16, .88, 1.3}, {3.2, 0, .30, 1.65, 2.9}, {4.6, 0, .62, 1.40, 3.1}, {7.0, 1.75, .66, 1.10, 2.9}, {8.2, 1.75, .66, .85, 1.2}, {9.0, 1.75, .66, .95, 1.4}, {11.6, 0, .50, .70, 1.1}, {CYCLE, 0, .38, .70, 1.0}};
	Random r = Dice(seed, 61);
	double t = seconds + r.In(0, CYCLE); t -= std::floor(t / CYCLE) * CYCLE;
	size_t i = 0; while (i + 2 < std::size(keys) && keys[i + 1].t <= t) i++;
	const Key &a = keys[i], &b = keys[i + 1]; const double u = Soft((t - a.t) / (b.t - a.t));
	auto mix = [&](double p, double q) { return p + (q - p) * u; };
	const double yaw = mix(a.yaw, b.yaw), boom = mix(a.boom, b.boom), stick = mix(a.stick, b.stick), scoop = mix(a.scoop, b.scoop);
	auto add = [&](int piece, const Frame &f) { out.push_back({piece, f, 1, YELLOW, PLAIN}); };
	add(piece::DIGGER_TRACKS, frame);
	const Frame body = frame.Moved({0, 0, .72}).Turned(yaw), arm = body.Moved({.95, -.25, .55});
	add(piece::DIGGER_BODY, body);
	const Frame first = arm.Tipped(-boom), at = arm; Frame second = at.Tipped(stick); second.o = first.At({2.6, 0, 0});
	Frame third = at.Tipped(scoop); third.o = second.At({1.5, 0, 0});
	add(piece::DIGGER_BOOM, first); add(piece::DIGGER_STICK, second); add(piece::DIGGER_SCOOP, third);
}

void PoseRoller(const Frame &frame, double range, double seconds, List &out)
{
	constexpr double SPEED = .9; const double turn = std::max(range, .1) / SPEED + 1.2;
	const double t = seconds / turn, leg = std::floor(t), u = Soft((t - leg) * turn / (turn - 1.2)); const bool back = static_cast<int64_t>(leg) % 2 != 0;
	const double x = (back ? 1 - u : u) * range; const Frame f = frame.Moved({x, 0, 0});
	auto add = [&](int piece, const Frame &g) { out.push_back({piece, g, 1, YELLOW, PLAIN}); };
	add(piece::ROLLER_BODY, f); for (double k : {1.05, -1.05}) add(piece::ROLLER_DRUM, f.Moved({k, 0, .55}).Tipped(x / .55));
}

/* ---- A street that is dug up. ---- */

RoadWorksLook BuildRoadWorks(const RoadWorksArt &a)
{
	RoadWorksLook out;
	const double L = a.to - a.from, H = a.half;
	if (!a.along || L < 8) return out;
	Random r = Dice(a.seed, 71);
	auto at = [&](double s, double y, double z = 0, double yaw = 0) { return a.along(std::clamp(s, a.from, a.to)).Moved({0, y, z}).Turned(yaw); };
	auto add = [&](int piece, const Frame &f, V3 tint = PLAIN, V3 stretch = {1, 1, 1}, double scale = 1) { out.still.push_back({piece, f, scale, tint, stretch}); };
	const bool machines = a.year >= 1935;
	/* Closed at both ends: trestles over the whole width, a sign before them and lamps. */
	for (int end = 0; end < 2; end++) {
		const double s = end ? a.to - 1.6 : a.from + 1.6, yaw = end ? 0 : Pi; const int n = std::max(2, static_cast<int>(std::ceil((2 * H + .4) / 2.7)));
		for (int i = 0; i < n; i++) { const double y = -H + (i + .5) * 2 * H / n; add(piece::WARNING_FENCE, at(s, y, 0, yaw + r.Around(.07))); out.marks.push_back({Mark::Kind::Lamp, at(s, y).At({0, 0, 1.3}), 4}); }
		add(piece::WORKS_SIGN, at(end ? a.to - .5 : a.from + .5, (end ? 1 : -1) * H * .5, 0, yaw));
		for (int i = 0; i < 4; i++) add(piece::ROAD_CONE, at(s + (end ? -1 : 1) * (1.2 + i * 1.1), (end ? 1 : -1) * (H - .3 - .15 * i), 0, r.In(0, 1)));
	}
	/* Parts of 7 m, each with its own work. The side with the trench stays the same over the whole street. */
	const double side = r.Chance(.5) ? 1 : -1, first = a.from + 6.5, last = a.to - 6.5; ///< y of the trench is side * H / 2.
	const Paint earth = Made(Surface::Plain, 0x86603F, .95), deep = Made(Surface::Plain, 0x4B3323, .95), broken = Made(Surface::Plain, 0x3B3A3E, .95), fresh = Made(Surface::Plain, 0x2C2B30, .85);
	const double digs = first + (last - first) * .62; ///< Until here the trench is open, and then it is closed again with new asphalt.
	/* Rows across the trench. The hole is painted dark, for the road below stays whole. */
	const int n = std::max(2, static_cast<int>((last - first) / .5)); const double mid = side * H * .42;
	auto edge = [&](int i, int k) { Random q = Dice(a.seed * 131 + i, k + 3); return q.Around(.12); };
	auto row = [&](int i) { const double s = first + (last - first) * i / n; const double w = 1.0; std::array<V3, 6> v; const double y[] = {-w - .45, -w, -w * .55, w * .55, w, w + .45}, z[] = {.012, .07, .035, .035, .07, .012}; for (int k = 0; k < 6; k++) v[k] = at(s, mid + y[k] + edge(i, k), z[k] + (k == 1 || k == 4 ? edge(i, k + 9) * .2 : 0)).o; return v; };
	for (int i = 0; i < n; i++) {
		const auto p = row(i), q = row(i + 1); const bool open = first + (last - first) * (i + .5) / n < digs;
		if (open) for (int k = 0; k < 5; k++) { const Paint c = k == 2 ? deep : k == 0 || k == 4 ? broken : earth; out.surface.Quad(p[k], q[k], q[k + 1], p[k + 1], c.Times(.94 + .12 * std::abs(edge(i, k + 20)) / .12)); }
		else { const double s0 = first + (last - first) * i / n, s1 = first + (last - first) * (i + 1) / n; out.surface.Quad(at(s0, mid - 1.3, .014).o, at(s1, mid - 1.3, .014).o, at(s1, mid + 1.3, .014).o, at(s0, mid + 1.3, .014).o, fresh); }
	}
	const double other = -side * H * .5;
	if (machines && digs - first > 8) { const Frame d = at(digs - 3.2, mid, .05, Pi); out.machines.push_back({d, 0}); }
	if (machines && last - digs > 7) out.machines.push_back({at(digs + 2.4, mid, .015), last - digs - 4.2});
	int k = 0;
	for (double s = first + 1.5; s < last - 1.5; s += 4.6, k++) {
		const double y = other + r.Around(.15);
		if (s < digs) {
			switch (machines && std::abs(s - (digs - 3.2)) < 5.2 ? 0 : k % 4) { // Beside the digger only what it digs.
				case 0: add(piece::EARTH_HEAP, at(s, other * 1.05, 0, r.In(0, 6)), PLAIN, {1, .9, 1}, .85); out.crew.push_back({at(s, mid - side * .2, .04, r.Chance(.5) ? 0 : Pi), Doing::Shovel}); break;
				case 1: add(piece::CLAY_TUBES, at(s, y)); break;
				case 2: add(piece::WORKS_TENT, at(s, y, 0, side > 0 ? Pi / 2 : -Pi / 2), Rgb(r.Chance(.5) ? 0xD8503C : 0x3F7FB0), PLAIN, .9); out.marks.push_back({Mark::Kind::Lamp, at(s, y).At({0, 0, 1.9}), 4}); break;
				default: add(piece::BARROW, at(s, y, 0, r.In(0, 6)), Rgb(0x4E7F5A)); out.crew.push_back({at(s + 1.3, y, 0, side > 0 ? Pi / 2 : -Pi / 2), r.Chance(.5) ? Doing::Point : Doing::Look}); break;
			}
			/* Cones between the trench and the people. */
			add(piece::ROAD_CONE, at(s - 1.1, side * .05 * H, 0, r.In(0, 1))); add(piece::ROAD_CONE, at(s + 1.2, side * .05 * H, 0, r.In(0, 1)));
		} else if (k % 2 == 0) { add(piece::TAR_POT, at(s, y, 0, r.Chance(.5) ? 0 : Pi)); out.marks.push_back({Mark::Kind::Smoke, at(s, y).At({0, 0, 1.8}), .12}); out.crew.push_back({at(s + 1.5, y, 0, side > 0 ? Pi / 2 : -Pi / 2), Doing::Sweep}); }
		else add(piece::CEMENT_BAGS, at(s, y));
	}
	if (digs - first > 5) out.crew.push_back({at(first + 1.0, mid, .04), Doing::Shovel});
	return out;
}
void PoseMachines(const RoadWorksLook &works, double seconds, uint64_t seed, List &out)
{
	int i = 0;
	for (const auto &m : works.machines) { if (m.range > 0) PoseRoller(m.at, m.range, seconds, out); else PoseDigger(m.at, seconds, seed + i, out); i++; }
}

/* ---- Examples. ---- */

static void Ground(Shape &s, double x0, double x1, double y0, double y1, uint32_t c, double z = -.03) { s.Quad({x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}, Made(Surface::Plain, c, .95)); }
std::vector<Placement> SampleBuild(int which, double seconds, Shape &body)
{
	List out; LifeView v; v.far = 1e9; v.seconds = seconds; v.year = 1965;
	auto show = [&](const SiteLook &l, uint64_t seed) { out.insert(out.end(), l.still.begin(), l.still.end()); for (const Mover &m : l.moving) { Placement p = m.part; p.frame = MovedAt(m, seconds); out.push_back(p); } PoseCrew(l.crew, true, seed, v, out); };
	Ground(body, -60, 60, -120, 120, 0x9BBE62);
	if (which == 0 || which == 1) {
		int i = 0;
		const int shows = which == 0 ? 8 : 4;
		for (int n = 0; n < shows; n++, i++) {
			TownArt t; t.kind = which == 0 ? (n % 2 ? Town::Merchant : Town::Cottage) : Town::Offices; if (which == 0) t.kind = Town::Cottage;
			t.seed = 30 + (which ? 1 : n / 8); t.year = 1955; t.varied = true; t.width = which ? 18 : 11; t.depth = which ? 14 : 9; t.floors = which ? 5 : 2; t.front = 4;
			const double pitch = which ? 27 : 17; t.frame.o = {0, (n - (shows - 1) / 2.0) * pitch, 0};
			BuildSiteArt a = SiteOf(t); a.front = 4; a.back = 6; a.side = 2;
			constexpr BuildSiteArt::Step S[] = {BuildSiteArt::Step::Ground, BuildSiteArt::Step::Frame, BuildSiteArt::Step::Scaffolding};
			const int at = which == 0 ? n : std::array{1, 4, 5, 6}[n];
			if (at < 8) { a.step = S[at / 3]; a.part = (at % 3 + .5) / 3; }
			if (at >= 6) { TownArt house = t; house.front = 0; const TownLook l = BuildTown(house); out.insert(out.end(), l.still.begin(), l.still.end()); }
			show(BuildSite(a), n + 3);
		}
		const double x = which ? 11.5 : 9.5; Ground(body, x, x + 2.4, -120, 120, 0xCFC4AE, .02); Ground(body, x + 2.4, x + 10.4, -120, 120, 0x57565C, -.01);
		return out;
	}
	RoadWorksArt a; a.along = [](double s) { Frame f; f.o = {0, s - 30, 0}; return f.Turned(Pi / 2); }; a.year = 1965; a.seed = 5;
	Ground(body, -4, 4, -45, 45, 0x57565C, -.005); for (double k : {-1.0, 1.0}) Ground(body, k > 0 ? 4 : -6.4, k > 0 ? 6.4 : -4, -45, 45, 0xCFC4AE, .12);
	const RoadWorksLook l = BuildRoadWorks(a); show(l, 9); PoseMachines(l, seconds, 4, out); body.triangles.insert(body.triangles.end(), l.surface.triangles.begin(), l.surface.triangles.end());
	return out;
}

} // namespace rv::art
