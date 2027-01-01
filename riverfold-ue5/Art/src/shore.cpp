// Riverfold: what stands along the water, and small boats that make their rounds. See shore.h.
#include "rvart/shore.h"
#include "rvart/safe.h"
#include <algorithm>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};
using List = std::vector<Placement>;
void Add(List &out, int piece, const Frame &f, V3 tint = PLAIN, double scale = 1, V3 stretch = {1, 1, 1}) { out.push_back({piece, f, scale, tint, stretch}); }
Random Dice(uint64_t a, uint64_t b) { Random r(a * 0x9E3779B97F4A7C15ull ^ (b + 1) * 0xC2B2AE3D27D4EB4Full); r.Bits(); return r; }
double Soft(double u) { u = std::clamp(u, 0.0, 1.0); return u * u * (3 - 2 * u); }
bool Near(V3 p, const LifeView &v) { const V3 d = p - v.eye; return Dot(d, d) < v.far * v.far; }

constexpr uint32_t HULLS[] = {0x3F7A9A, 0xC75A41, 0x4E8A5E, 0xE8C45A, 0xF4EEDF, 0x8C3F55, 0x2F5F7A}, SAILS[] = {0xFBF6EA, 0xFBF6EA, 0xC8553F, 0xE9A93C, 0x4E8FA8}, COATS[] = {0xB8473A, 0x3F6F9E, 0x4E7F5A, 0xD9A441, 0x2F4858, 0xC98A5B}, HUTS[] = {0xA83A2C, 0x5C7F93, 0x7C8F6A, 0xD9A441}, CANDY[] = {0xF28FB0, 0x7FCBE0, 0xF6D35A, 0x9ADB8C, 0xF5A562, 0xB79BE0}, STRIPES[] = {0xE0785A, 0x4E9FC0, 0xF0C04A, 0x6FB08A, 0xE58FA8};
template <size_t N> V3 Pick(const uint32_t (&all)[N], Random &r) { return Rgb(all[r.Below(static_cast<int>(N))]); }

class Bank {
public:
	explicit Bank(const BankArt &art) : art(art), r(Dice(art.seed, 17)), toy(art.land == LifeLand::Toy) {}
	List Run()
	{
		if (!this->art.along || this->art.length < 4) return {};
		/* One larger thing in each part of the bank, and plants between them. */
		const double part = 22;
		for (double s = this->r.In(2, part); s < this->art.length - 2; s += part * this->r.In(.7, 1.3)) this->Large(s);
		for (double s = this->r.In(1, 4); s < this->art.length - 1;) s += this->Wild(s);
		if (this->art.lush > 0 && this->art.water != Water::Sea) this->Lush();
		return std::move(this->out);
	}

private:
	const BankArt &art;
	Random r;
	const bool toy;
	List out;
	double pier = -1000, hut = -1000; ///< The last ones: not one beside the other.
	std::vector<std::pair<double, double>> used; ///< Parts of the bank with something on it.

	double Height(double s, double x) const { return this->art.height ? this->art.height(s, x) : x < 0 ? -x * .12 : -x * .22; }
	Frame At(double s, double x, double z) const { const Frame f = this->art.along(std::clamp(s, 0.0, this->art.length)); return f.Moved({x, 0, z}); }
	Frame OnLand(double s, double x) const { return this->At(s, x, this->Height(s, x)); }
	bool Free(double s, double half, double x0, double x1) const
	{
		if (s - half < 0 || s + half > this->art.length) return false;
		for (const auto &[a, b] : this->used) if (s + half > a && s - half < b) return false;
		if (this->art.taken) for (double q : {s - half, s, s + half}) for (int i = 0; i <= 3; i++) { const V3 p = this->At(q, x0 + (x1 - x0) * i / 3, 0).o; if (this->art.taken(p.x, p.y)) return false; }
		return true;
	}
	void Use(double s, double half) { this->used.push_back({s - half, s + half}); }
	V3 Hull() { return this->toy ? Pick(CANDY, this->r) : Pick(HULLS, this->r); }

	void Large(double s)
	{
		const double pick = this->r.Unit(), near = this->art.houses;
		const bool sea = this->art.water == Water::Sea;
		const double back = this->Height(s, -5);
		if (sea && back < 1.4 && near > .15 && (pick > .58 || s - this->hut < 60) && this->art.land != LifeLand::North) this->Beach(s);
		else if (pick < .06 + .34 * near && s - this->pier > 55) this->Pier(s);
		else if (pick < .10 + .50 * near && s - this->hut > 60) this->Hut(s);
		else if (pick < .62 && this->art.people && this->r.Chance(.35 + .5 * near)) this->Fisher(s);
		else if (this->r.Chance(.25 + .4 * near)) this->Moored(s);
	}
	/** Planks from the bank into the water, as far as a boat needs. */
	void Pier(double s)
	{
		double from = 0;
		while (from > -3 && this->Height(s, from) < JETTY_ABOVE - .15) from -= .25;
		if (this->Height(s, from) > JETTY_ABOVE + .5) from = 0; // A steep bank: it begins right at the edge.
		int parts = 1;
		while (parts < 4 && this->Height(s, from + parts * 4) > -.8) parts++;
		const double end = from + parts * 4 + 3;
		/* In a river the middle stays free for boats, also when a jetty comes from the other bank. */
		double other = end;
		while (other < 60 && this->Height(s, other) < -.2) other += 2;
		if (other < 60 && end + 1 > other * .4) return;
		if (this->Height(s, end) > -.5 || this->Height(s, end) < -6 || !this->Free(s, 4, from, end + 3)) return;
		this->Use(s, 4);
		this->pier = s;
		for (int i = 0; i < parts; i++) Add(this->out, piece::JETTY, this->At(s, from + i * 4, 0));
		Add(this->out, piece::JETTY_HEAD, this->At(s, end - 3, 0));
		const double k = this->r.Chance(.5) ? 1 : -1;
		Add(this->out, piece::ROW_BOAT, this->At(s, end - 1.6, 0).Moved({0, k * 2.75, 0}).Turned(this->r.Around(.12) + (this->r.Chance(.5) ? Pi : 0)), this->Hull());
		if (this->art.houses > .3 && this->r.Chance(.6)) this->SailRolled(this->At(s, end - 4.2, 0).Moved({0, -k * 2.2, 0}).Turned(this->r.Around(.08)));
		if (this->art.people && this->r.Chance(.6)) Add(this->out, piece::ANGLER, this->At(s, end - .75, JETTY_ABOVE).Moved({0, k * -.7, 0}).Turned(this->r.Around(.25)), this->toy ? Pick(CANDY, this->r) : Pick(COATS, this->r));
		if (this->art.water == Water::Sea && this->r.Chance(.7)) Add(this->out, piece::CRAB_POTS, this->At(s, end - 2.2, JETTY_ABOVE).Moved({0, k * .75, 0}));
	}
	void SailRolled(const Frame &f) { const V3 c = this->Hull(); Add(this->out, piece::DINGHY, f, c); } // Its sail is down.
	void Hut(double s)
	{
		if (this->Height(s, -5.5) > 1.6 || this->Height(s, 1.5) > -.15 || !this->Free(s, 3.6, -7, 4)) return;
		this->Use(s, 3.6);
		this->hut = s;
		Add(this->out, piece::BOAT_HUT, this->At(s, .6, 0), this->toy ? Pick(CANDY, this->r) : this->art.land == LifeLand::North ? Rgb(HUTS[0]) : Pick(HUTS, this->r));
		const double low = this->Height(s + 3.1, -1.2), high = this->Height(s + 3.1, -4), turn = this->r.Around(.15);
		if (this->r.Chance(.5) && high - low < .7) Add(this->out, piece::ROW_BOAT, this->At(s + 3.1, -2.6, std::max(this->Height(s + 3.1, -2.6), (low + high) / 2) + .14).Turned(turn).Tipped(std::atan2(high - low, 2.8)), this->Hull());
	}
	/** Huts with stripes, and chairs that look at the sea. */
	void Beach(double s)
	{
		if (!this->Free(s, 7, -10, 0)) return;
		this->Use(s, 7);
		for (int i = -1; i <= 1; i++) { const Frame f = this->OnLand(s + i * 2.7 - 2, -8.4); Add(this->out, piece::BEACH_HUT, f, this->toy ? Pick(CANDY, this->r) : Pick(STRIPES, this->r)); }
		for (int i = 0; i < 2; i++) { const double q = s - 3.4 + i * 5.2 + this->r.Around(.6), x = -3.6 + this->r.Around(.6); const V3 c = Pick(STRIPES, this->r); Add(this->out, piece::PARASOL, this->OnLand(q, x), c, .9); Add(this->out, piece::DECK_CHAIR, this->OnLand(q + .9, x + .7).Turned(this->r.Around(.3)), c); }
	}
	void Fisher(double s)
	{
		double x = -.2;
		while (x > -2.5 && this->Height(s, x) < .35) x -= .1;
		const double z = this->Height(s, x);
		if (z > 1.1 || !this->Free(s, 1.4, x - .6, 3)) return;
		this->Use(s, 1.4);
		Add(this->out, piece::ANGLER, this->At(s, x, z).Turned(this->r.Around(.3)), this->toy ? Pick(CANDY, this->r) : Pick(COATS, this->r));
	}
	/** A boat on the bank, half in the water. */
	void Moored(double s)
	{
		if (this->Height(s, -2) > .9 || !this->Free(s, 1.6, -3, 2)) return;
		this->Use(s, 1.6);
		const double slope = std::atan2(this->Height(s, -1.8) - std::max(-.05, this->Height(s, 1.4)), 3.2);
		Add(this->out, piece::ROW_BOAT, this->At(s, -.3, .16 + std::max(0.0, this->Height(s, -.3))).Turned(this->r.Around(.4)).Tipped(slope), this->Hull());
		if (this->art.water == Water::Sea && this->r.Chance(.5)) Add(this->out, piece::CRAB_POTS, this->OnLand(s + 1.4, -3.2).Turned(this->r.Around(1)));
	}
	/** Plants, wood and birds. Returns how far it is to the next. */
	double Wild(double s)
	{
		const bool sea = this->art.water == Water::Sea, river = this->art.water == Water::River;
		const double next = this->r.In(2.5, 6.5) / std::max(.15, this->art.wild);
		if (!this->Free(s, .8, -.8, .8)) return next;
		this->Stony(s);
		if (sea) {
			if (this->r.Chance(.22)) Add(this->out, piece::DRIFTWOOD, this->OnLand(s, -1.6 + this->r.Around(.5)).Turned(this->r.Around(.4)), this->toy ? Pick(CANDY, this->r) : PLAIN);
			else if (this->r.Chance(.12)) Add(this->out, piece::BOULDER, this->At(s, this->r.In(-.5, 1.5), std::min(0.0, this->Height(s, .5))).Turned(this->r.In(0, 6)), PLAIN, this->r.In(.4, .8));
			return next * 1.5;
		}
		if (this->Height(s, .6) < -1.6) return next; // Too deep for reeds.
		const int many = 1 + this->r.Below(river ? 3 : 5);
		for (int i = 0; i < many; i++) { const double x = this->r.In(-.1, 1.3); Add(this->out, piece::REEDS, this->At(s + (i - many / 2.0) * .7 + this->r.Around(.2), x, std::max(-.8, this->Height(s, x)) - .02).Turned(this->r.In(0, 2 * Pi)), PLAIN, this->r.In(.85, 1.3)); }
		if (!river && this->r.Chance(.4) && this->Free(s, 1.2, 1.5, 3.4)) Add(this->out, piece::LILIES, this->At(s, 2.7, .015).Turned(this->r.In(0, 2 * Pi)));
		if (this->r.Chance(.10)) Add(this->out, piece::GREY_HERON, this->At(s + many * .5 + .5, .5, std::clamp(this->Height(s, .5), -.25, 0.0)).Turned(this->r.Around(1.2)), this->toy ? Pick(CANDY, this->r) : PLAIN);
		/* Other plants between the reeds: bulrushes in the water, irises at the line and sedge on the bank. */
		if (this->art.land != LifeLand::Toy) {
			const double pick = this->r.Unit(), at = s + many * .4 + .6;
			if (pick < .34 && this->Height(at, .4) > -1) for (int i = 0; i < 2; i++) { const double x = this->r.In(-.05, .8), q = at + i * .9; this->Plant(piece::CATTAILS, q, x, std::max(-.6, this->Height(q, x)), .8, 1.2); }
			else if (pick < .52 && this->art.land != LifeLand::South) this->Plant(piece::WATER_IRIS, at, this->r.In(-.35, .15), std::max(-.15, this->Height(at, 0)), .8, 1.15);
			for (int i = 0, n = 1 + this->r.Below(3); i < n; i++) { const double q = at + this->r.Around(1.6), x = -this->r.In(.35, 1.7); this->Plant(piece::SEDGE, q, x, this->Height(q, x), .7, 1.25); }
		}
		return next + many * .5;
	}
	void Plant(int kind, double s, double x, double z, double small, double large)
	{
		const Frame f = this->At(s, x, z - .02).Turned(this->r.In(0, 2 * Pi));
		const double size = this->r.In(small, large);
		if (s < 0 || s > this->art.length || (this->art.taken && this->art.taken(f.o.x, f.o.y))) return;
		Add(this->out, kind, f, PLAIN, size);
	}
	/** Stones and what the waves bring. They come in groups, with empty places between them. */
	void Stony(double s)
	{
		const bool sea = this->art.water == Water::Sea;
		const double group = .5 + .5 * std::sin(s * .11 + static_cast<double>(this->art.seed % 97)); // 0 to 1, slowly along the bank.
		if (sea) {
			/* The line of the last high water, and pale grass where the dunes begin. */
			if (this->r.Chance(.55)) { const double x = -3.3 - .5 * std::sin(s * .4) + this->r.Around(.2); if (this->Height(s, x) < .9) this->Flat(piece::SEA_WRACK, s, x, .9, 1.15, 0); }
			if (group > .6 && this->r.Chance(.5)) this->Flat(piece::PEBBLES, s, this->r.In(-2.4, .3), .9, 1.6, Pi);
			if (group > .85 && this->r.Chance(.45)) this->Flat(piece::BANK_STONES, s, this->r.In(-.8, 1.0), .8, 1.3, Pi);
			for (int i = 0, n = this->r.Below(4); i < n; i++) { const double q = s + this->r.Around(2.5), x = -this->r.In(9, 17); this->Plant(piece::DUNE_GRASS, q, x, this->Height(q, x), .8, 1.4); }
			return;
		}
		if (this->r.Chance(.32 + .55 * group)) this->Flat(piece::BANK_STONES, s + this->r.Around(1), this->r.In(-.5, .5), .75, 1.35, Pi);
		if (this->r.Chance(.30 + .45 * group)) this->Flat(piece::PEBBLES, s + this->r.Around(1.5), this->r.In(-1.1, .1), .8, 1.3, Pi);
		if (group > .7 && this->r.Chance(.28)) this->Flat(piece::BANK_BOULDERS, s + this->r.Around(1), this->r.In(-.4, .7), .6, 1.15, Pi);
	}
	/** Nobody mows along the water: bushes with tall grass around them, in groups, with open meadow between them for who wants to see the river. */
	void Lush()
	{
		const LifeLand land = this->art.land;
		const bool south = land == LifeLand::South, toy = land == LifeLand::Toy;
		for (double s = .6; s < this->art.length; s += 1.25) for (double back = 1.5; back < 14; back += 1.5) {
			const double q = s + this->r.Around(.7), x = -back - this->r.Around(.7), pick = this->r.Unit(), luck = this->r.Unit();
			const V3 p = this->At(q, x, 0).o;
			const double group = LandNoise(p.x / 17, p.y / 17) - .018 * back, high = this->Height(q, x);
			if (q < 0 || q > this->art.length || high < .15 || high > 6 || std::abs(this->Height(q, x - 1) - this->Height(q, x + 1)) > 1.6 || luck > this->art.lush) continue;
			if (this->art.sandy && this->art.sandy(p.x, p.y) > .4) continue;
			if (std::any_of(this->used.begin(), this->used.end(), [q](const auto &u) { return q > u.first - 1.5 && q < u.second + 1.5; })) continue; // A way to jetties, huts and anglers.
			if (group > .52 && pick < .10) this->Plant(toy ? piece::MEADOW : south ? piece::GORSE : pick < .065 ? piece::HAZEL : piece::BRAMBLE, q, x, high, .45, .95);
			else if (group > .42 && pick < .55) this->Plant(pick < .38 || south ? piece::SEDGE : toy || pick < .48 ? piece::MEADOW : piece::FERN, q, x, high, 1.0, 1.7);
		}
	}
	/** Lies on the ground, and leans with it. */
	void Flat(int kind, double s, double x, double small, double large, double turn)
	{
		const double yaw = this->r.Around(turn), size = this->r.In(small, large);
		if (s < 1 || s > this->art.length - 1) return;
		const double z = std::max(-.10, this->Height(s, x)), slope = std::atan2(std::max(-.12, this->Height(s, x - .6)) - std::max(-.12, this->Height(s, x + .6)), 1.2), side = std::atan2(std::max(-.12, this->Height(s + .6, x)) - std::max(-.12, this->Height(s - .6, x)), 1.2);
		if (slope > .75) return;
		const Frame f = this->At(s, x, z).Tipped(slope).Rolled(side).Turned(yaw);
		if (this->art.taken && this->art.taken(f.o.x, f.o.y)) return;
		Add(this->out, kind, f, PLAIN, size);
	}
};

/** Where a boat is after so many seconds, and the way it looks. */
Frame OnCourse(const Course &c, double seconds)
{
	const double a = c.long_, b = c.wide, h = (a - b) * (a - b) / ((a + b) * (a + b)), round = Pi * (a + b) * (1 + 3 * h / (10 + std::sqrt(4 - 3 * h)));
	/* Slower in the turns than on the long sides. */
	const double t = std::remainder(seconds * c.speed / round, 1.0) * 2 * Pi + static_cast<double>(c.seed % 997) / 997 * 2 * Pi, k = c.speed < 0 ? -1 : 1;
	const V3 p{a * std::cos(t), b * std::sin(t), 0}, d{-a * std::sin(t) * k, b * std::cos(t) * k, 0};
	Frame f; f.o = c.middle; f = f.Turned(c.turn).Moved(p);
	return f.Turned(std::atan2(d.y, d.x));
}

} // namespace

std::vector<Placement> BuildBank(const BankArt &bank) { return Bank(bank).Run(); }

/* ---- The strip where land and water meet. ---- */

ShoreStrip BuildShoreStrip(const BankArt &bank, const SafeFunction<bool(double x, double y)> &there)
{
	ShoreStrip out;
	if (!bank.along || bank.length < 4) return out;
	/* Finer at the line. On a beach the waves reach further. */
	constexpr double XS[] = {-5.5, -4, -2.8, -1.9, -1.2, -.7, -.3, 0, .35, .8, 1.5, 2.5, 4, 6, 8.5, 11};
	constexpr int N = static_cast<int>(std::size(XS));
	const int rows = std::max(2, static_cast<int>(std::lround(bank.length / 1.25)));
	const float waves = bank.water == Water::Sea ? 1.f : bank.water == Water::Lake ? .5f : .22f;
	for (int j = 0; j <= rows; j++) {
		const double s = bank.length * j / rows, near = std::max(0.0, s - 2.5), far = std::min(bank.length, s + 2.5);
		/* The way across from a longer piece of the line, so that rows don't cross in a bend. */
		Frame f = bank.along(s);
		const V3 way = bank.along(far).o - bank.along(near).o;
		f.x = Norm(V3{-way.y, way.x, 0}) * (Dot(V3{-way.y, way.x, 0}, f.x) < 0 ? -1 : 1);
		for (double x : XS) {
			ShorePoint p;
			p.at = f.o + f.x * x;
			const V3 own = bank.along(s).o;
			p.there = !there || there(p.at.x, p.at.y) ? 1.f : 0.f;
			p.high = static_cast<float>(bank.height && p.there > 0 ? bank.height(s, x) : x < 0 ? -x * .12 : -x * .22);
			p.across = static_cast<float>(x);
			p.at.z = own.z + std::max(0.0, static_cast<double>(p.high)) + .03;
			p.sand = static_cast<float>(bank.sandy && x <= 0 && p.there > 0 ? std::clamp(bank.sandy(p.at.x, p.at.y), 0.0, 1.0) : bank.water == Water::Sea ? 1 : 0);
			p.waves = waves;
			out.points.push_back(p);
		}
		/* The ground below the water counts as the bank beside it. */
		ShorePoint *row = &out.points[out.points.size() - N];
		for (int i = 8; i < N; i++) row[i].sand = row[6].sand;
	}
	for (int j = 0; j < rows; j++) for (int i = 0; i + 1 < N; i++) {
		const uint32_t a = static_cast<uint32_t>(j * N + i), b = a + 1, c = b + N, d = a + N;
		if (out.points[a].there + out.points[b].there + out.points[c].there + out.points[d].there <= 0) continue;
		const V3 u = out.points[b].at - out.points[a].at, v = out.points[d].at - out.points[a].at;
		if (u.x * v.y - u.y * v.x > 0) out.triangles.insert(out.triangles.end(), {a, b, c, a, c, d}); else out.triangles.insert(out.triangles.end(), {a, c, b, a, d, c});
	}
	return out;
}

double LandHash(double x, double y)
{
	uint32_t h = static_cast<uint32_t>(static_cast<int32_t>(std::floor(x))) * 0x9E3779B1u + static_cast<uint32_t>(static_cast<int32_t>(std::floor(y))) * 0x85EBCA77u;
	h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 13; h *= 0x297A2D39u; h ^= h >> 15;
	return (h >> 8) / 16777216.0;
}
double LandNoise(double x, double y)
{
	const double i = std::floor(x), j = std::floor(y);
	double u = x - i, v = y - j;
	u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
	return std::lerp(std::lerp(LandHash(i, j), LandHash(i + 1, j), u), std::lerp(LandHash(i, j + 1), LandHash(i + 1, j + 1), u), v);
}

ShoreLook ShoreAt(const ShorePoint &p, double t, double white)
{
	/* Keep this the same as M_Shore in SHORE.md and RvMakeAssets. */
	const auto &noise = LandNoise;
	auto step = [](double a, double b, double x) { const double q = std::clamp((x - a) / (b - a), 0.0, 1.0); return q * q * (3 - 2 * q); };
	auto sat = [](double x) { return std::clamp(x, 0.0, 1.0); };
	const double x = p.at.x, y = p.at.y, u = p.across, S = p.sand, W = p.waves;
	const double n1 = noise(x * .35, y * .35), n2 = noise(x * 1.7, y * 1.7), n3 = noise(x * 7, y * 7), wide = noise(x / 14, y / 14);
	/* The last wave runs up the ground and back. */
	const double run = .5 + .5 * std::sin(6.2832 * (t / 6.5 + wide * 2)), edge = -std::lerp(.10, 1.5, W) * run * (.5 + n1);
	const double reach = std::lerp(.8, 3.2, W) * (.6 + .8 * n1);
	/* Ice grows out from the bank while snow lies, where the water is calm. Open water stays in the middle, for boats and ships. */
	const double cold = step(.45, 1, white) * (1 - .85 * step(.25, .7, W)), shelf = cold * (1.2 + 3.4 * n1 + 1.1 * n2), far = u - shelf;
	const double ice = u >= -.3 && cold > .01 ? step(.12, -.12, far) : 0;
	const double floe = u >= 0 && far > 0 ? step(.58, .68, n2 * .55 + n3 * .45) * step(1.5, .2, far) * cold : 0; // Loose pieces before it.
	const double wet = step(reach, reach * .3, -u) * step(std::lerp(.30, .55, W), .10, p.high) * (u < 0 ? 1 : 0) * (1 - .7 * white);
	const double film = u < 0 ? step(-.10, .06, u - edge) * step(.12 + .3 * W, .02, p.high) : 0;
	/* Water that is not deep yet shows its ground. */
	const double shallow = u >= 0 ? .80 * sat(1 - u / (std::lerp(1.3, 6.5, S * W) * (.7 + .6 * n1))) : 0;
	/* Rows of small waves that come in, broken along their length. */
	const double row = u / 3.1 + t / 4.2 + wide * 2.4 + n1 * .25, crest = row - std::floor(row);
	const double lace = step(.30, .62, n3 * .55 + n2 * .45);
	const double wave = u >= 0 ? step(.80, .93, crest) * step(1, .955, crest) * step(.38, .60, noise(x / 3.5 + std::floor(row) * 7.3, y / 3.5)) * step(9.5 * W + .5, 2.5 * W, u) * step(.1, .7, u) * W * std::lerp(.45, 1.0, lace) : 0;
	const double rim = step(std::lerp(.10, .28, W), .02, std::abs(u - edge)) * std::lerp(.08, .95, W) * lace * step(.4, .1, p.high);
	const double behind = u > edge ? .40 * W * step(1.8 * W + .01, .4 * W, u - 1.2 * W * (n2 - .5)) * step(.50, .72, n3 * .6 + n2 * .4) : 0; // Foam that is left behind a wave.
	ShoreLook out;
	const V3 ground = Mix(V3{.058, .046, .028}, V3{.205, .150, .090}, S) * (.85 + .3 * n2), low = Mix(V3{.036, .056, .034}, V3{.105, .200, .170}, S * std::min(1.0, W * 2));
	out.colour = ground; out.opacity = wet * .82; out.rough = std::lerp(.42, .22, S);
	auto over = [&](V3 colour, double a, double rough) { a = sat(a); const double both = a + out.opacity * (1 - a); if (both < 1e-4) return; const double k = a / both; out.colour = Mix(out.colour, colour, k); out.rough = std::lerp(out.rough, rough, k); out.opacity = both; };
	over(ground * .8, film * .55, .06);
	over(low, shallow, .08);
	over({.72, .76, .76}, std::max({wave, rim, behind}), .65);
	/* Grey-green ice with old snow blown over it, and a bright broken edge. */
	const double drift = step(.42, .66, n1 * .5 + n2 * .5 + .12 * n3) * .85, brim = step(.5, .0, std::abs(far + .12));
	const V3 frozen = Mix(Mix(V3{.30, .40, .42}, V3{.72, .76, .82}, drift), V3{.66, .74, .78}, brim * .6);
	over(frozen, std::max(ice * .93, floe * .85), std::lerp(.22, .62, drift));
	out.opacity *= p.there;
	return out;
}

std::vector<Course> PlanBoats(const Pond &pond)
{
	std::vector<Course> all;
	Random r = Dice(pond.seed, 5);
	for (int i = 0; i < pond.most; i++) {
		Course best;
		double size = 0;
		for (int j = 0; j < 10; j++) {
			const double a = r.In(0, 2 * Pi), d = pond.radius * .8 * std::sqrt(r.Unit()), flat = r.In(.25, .6), turn = r.In(0, Pi);
			Course c; c.middle = pond.middle + V3{d * std::cos(a), d * std::sin(a), 0}; c.turn = turn;
			if (pond.free && !pond.free(c.middle.x, c.middle.y)) continue;
			/* The largest that fits. */
			for (double half : {pond.radius * .5, pond.radius * .35, pond.radius * .25, 24.0, 15.0}) {
				if (half <= size || half > pond.radius * .6) continue;
				c.long_ = half; c.wide = std::max(5.0, half * flat);
				bool ok = true;
				for (const Course &o : all) ok = ok && Len(o.middle - c.middle) > o.long_ + c.long_ + 6;
				const int steps = std::max(16, static_cast<int>(half * 5 / 6));
				const Frame f = [&] { Frame q; q.o = c.middle; return q.Turned(turn); }();
				for (int k = 0; ok && pond.free && k < steps; k++) { const double t = 2 * Pi * k / steps; const V3 p = f.At({c.long_ * std::cos(t), c.wide * std::sin(t), 0}); ok = pond.free(p.x, p.y); }
				if (ok) { best = c; size = half; break; }
			}
		}
		const uint64_t own = r.Bits();
		const double pick = r.Unit(), pace = r.In(.85, 1.15) * (r.Chance(.5) ? 1 : -1);
		if (size <= 0) continue;
		const bool wide = size > 22, sea = pond.water == Water::Sea;
		if (pond.land == LifeLand::Toy && pick < .5) best.boat = SmallBoat::Swan;
		else if (sea) best.boat = pick < .45 || !wide ? SmallBoat::Fishing : SmallBoat::Sailing;
		else if (pond.water == Water::River) best.boat = pick < .5 ? SmallBoat::Rowing : SmallBoat::Canoe;
		else best.boat = wide && pick < .5 ? SmallBoat::Sailing : pick < .8 ? SmallBoat::Rowing : SmallBoat::Canoe;
		constexpr double SPEED[] = {.8, 1.9, 1.5, 1.2, .6};
		best.speed = SPEED[static_cast<int>(best.boat)] * pace;
		best.seed = own; best.land = pond.land;
		all.push_back(best);
	}
	return all;
}

void PoseBoats(std::span<const Course> all, const LifeView &v, double wind, List &out)
{
	const double t = v.seconds;
	for (const Course &c : all) {
		Frame f = OnCourse(c, t);
		if (!Near(f.o, v)) continue;
		Random r = Dice(c.seed, 3);
		const double shift = r.In(0, 100);
		const V3 hull = c.land == LifeLand::Toy ? Pick(CANDY, r) : Pick(HULLS, r), other = c.land == LifeLand::Toy ? Pick(CANDY, r) : Pick(SAILS, r), coat = Pick(COATS, r);
		/* Small waves. */
		const double size = c.boat == SmallBoat::Fishing ? .6 : 1;
		f = f.Moved({0, 0, .03 * std::sin(t * 1.5 + shift)}).Tipped(size * .025 * std::sin(t * 1.25 + shift * 2)).Rolled(size * .035 * std::sin(t * 1.05 + shift * 3));
		switch (c.boat) {
			case SmallBoat::Rowing: {
				/* A stroke of 2.6 seconds: the blades go back in the water, and forward above it. */
				const double u = std::fmod(t / 2.6 + shift, 1.0), pull = u < .45 ? Soft(u / .45) : 1 - Soft((u - .45) / .55), swing = .55 - 1.15 * pull, lift = u < .45 ? .20 : .20 - .34 * std::sin(Pi * (u - .45) / .55);
				Add(out, piece::ROW_BOAT, f, hull);
				Add(out, piece::ROWER, f.Moved({-.15, 0, .36}).Turned(Pi).Tipped(.22 - .40 * pull), coat);
				for (double k : {-1.0, 1.0}) Add(out, piece::OAR, f.Moved({.22, k * .70, .50}).Turned(k > 0 ? -swing : swing + Pi).Rolled(-lift));
				break;
			}
			case SmallBoat::Sailing: {
				/* The boom lies away from the wind, and the boat leans to the same side. */
				const double head = std::atan2(f.x.y, f.x.x), side = std::remainder(wind - head - Pi, 2 * Pi), far = std::abs(side), way = side > 0 ? 1 : -1;
				const double out_ = way * 1.3 * std::sin(far / 2) * Soft((Pi - far) / .3) * (1 - .06 * std::sin(t * 1.7 + shift)), lean = -way * .15 * std::sin(far) * Soft(far / .5);
				f = f.Rolled(lean);
				Add(out, piece::DINGHY, f, hull);
				Add(out, piece::ROWER, f.Moved({-1.95, way * -.45, .40}).Turned(way * .5), coat); // On the side of the wind.
				Add(out, side > 0 ? piece::SAIL_RIGHT : piece::SAIL_LEFT, f.Moved({1.0, 0, .75}).Turned(out_), other);
				break;
			}
			case SmallBoat::Fishing: {
				Add(out, piece::FISHING_BOAT, f, hull);
				/* Gulls follow it. */
				Herd h; h.kind = Animal::Gulls; h.count = 3; h.radius = 7; h.seed = c.seed; h.middle = f.o - V3{0, 0, 10}; h.land = c.land;
				PoseAnimals(h, v, out);
				break;
			}
			case SmallBoat::Canoe: Add(out, piece::CANOE, f, hull); break;
			default: Add(out, piece::SWAN_BOAT, f, c.land == LifeLand::Toy ? Mix(hull, PLAIN, .45) : PLAIN); break;
		}
	}
}

void PoseFish(V3 middle, double radius, const SafeFunction<bool(double x, double y)> &free, uint64_t seed, const LifeView &v, List &out)
{
	constexpr double EACH = 9, AIR = .95;
	const double u = v.seconds + static_cast<double>(seed % 89) / 10, n = std::floor(u / EACH), q = u - n * EACH;
	if (q > AIR) return;
	Random r = Dice(seed, static_cast<uint64_t>(n) + 40);
	const double a = r.In(0, 2 * Pi), d = radius * std::sqrt(r.Unit()), yaw = r.In(0, 2 * Pi), k = q / AIR * 2 - 1;
	Frame f; f.o = middle + V3{d * std::cos(a), d * std::sin(a), 0};
	if (!Near(f.o, v) || (free && !free(f.o.x, f.o.y))) return;
	Add(out, piece::FISH, f.Turned(yaw).Moved({k * .55, 0, .75 * (1 - k * k) - .2}).Tipped(std::atan(k * 2.4)), PLAIN, 1.5);
}

std::vector<Placement> SampleShore(int which, double seconds, Shape &body)
{
	List out;
	LifeView v; v.seconds = seconds; v.far = 1000;
	if (which == 4) { // Every boat and thing by itself.
		body.Quad({-60, -60, 0}, {60, -60, 0}, {60, 60, 0}, {-60, 60, 0}, Made(Surface::Glass, 0x3F7F8C, .12));
		std::vector<Course> all;
		for (int i = 0; i < 5; i++) { Course c; c.boat = static_cast<SmallBoat>(i); c.middle = {i % 2 * 5.0, i * 5.6 - 11, 0}; c.long_ = c.wide = .01; c.speed = 1e-9; c.seed = 997 * (i + 3); all.push_back(c); }
		PoseBoats(all, v, -2.4, out);
		constexpr int THINGS[] = {piece::BEACH_HUT, piece::DECK_CHAIR, piece::CRAB_POTS, piece::GREY_HERON, piece::DRIFTWOOD, piece::FLOAT_MARK, piece::FISH, piece::ANGLER};
		for (int i = 0; i < 8; i++) { Frame f; f.o = {13, i * 2.6 - 10, i == 6 ? .5 : 0}; Add(out, THINGS[i], f, Rgb(STRIPES[i % 5])); }
		return out;
	}
	if (which == 5) { // Everything that nature puts there.
		body.Quad({-60, -60, 0}, {60, -60, 0}, {60, 60, 0}, {-60, 60, 0}, Made(Surface::Plain, 0xD8C49A, .95));
		for (int i = piece::PEBBLES; i <= piece::SEA_WRACK; i++) { Frame f; const int k = i - piece::PEBBLES; f.o = {k / 4 * -3.2, (k % 4) * 3.2 - 4.8, 0}; Add(out, i, f); }
		return out;
	}
	const bool sea = which == 2, river = which == 1;
	const Paint grass = Made(Surface::Plain, which == 3 ? 0x9CCF6A : 0x7FA84E, .95), sand = Made(Surface::Plain, 0xEAD6A6, .95), water = Made(Surface::Glass, sea ? 0x3F8FA0 : 0x3F7F8C, .12), mud = Made(Surface::Plain, 0x9A8560, .95);
	/* The bank runs along y, with soft bays. x is where the water begins. */
	auto line = [=](double y) { return 2.5 * std::sin(y * .09) + 1.2 * std::sin(y * .23 + 1); };
	auto height = [=](double x) { return sea ? (x < 0 ? .9 * (1 - std::exp(x / 9)) : -x * .10) : x < 0 ? 1.0 * (1 - std::exp(x / 3.0)) : -x * .30; };
	constexpr double XS[] = {-45, -25, -14, -9, -6, -4, -2.6, -1.6, -.8, 0, .8, 1.6, 3, 6, 10};
	for (double side : {-1.0, 1.0}) {
		if (side > 0 && !river) continue;
		for (double y = -60; y < 60; y += 3) for (size_t i = 0; i + 1 < std::size(XS); i++) {
			auto at = [&](double x, double q) { return river && side > 0 ? V3{26 - x + line(q + 40), q, height(x)} : V3{x + line(q), q, height(x)}; };
			const V3 a = at(XS[i], y), b = at(XS[i + 1], y), c = at(XS[i + 1], y + 3), d = at(XS[i], y + 3);
			const Paint &p = XS[i] < (sea ? -14 : -1.6) ? grass : XS[i] < 0 ? sea ? sand : mud : sand;
			if (side > 0) body.Quad(b, a, d, c, p); else body.Quad(a, b, c, d, p);
		}
		BankArt b; b.length = 110; b.water = sea ? Water::Sea : river ? Water::River : Water::Lake; b.houses = river ? .05 : which == 0 ? .8 : .6; b.lush = 1; b.seed = 40 + which * 7 + (side > 0 ? 3 : 0); b.land = which == 3 ? LifeLand::Toy : LifeLand::Mild;
		b.height = [=](double, double x) { return height(x); };
		b.along = [=](double s) { const double y = side > 0 ? 55 - s : s - 55, e = .01; const double slope = river && side > 0 ? (line(y + 40 + e) - line(y + 40 - e)) / (2 * e) : (line(y + e) - line(y - e)) / (2 * e); Frame f; f.o = {river && side > 0 ? 26 + line(y + 40) : line(y), y, 0}; return f.Turned((side > 0 ? Pi : 0) - std::atan(slope)); };
		const List more = BuildBank(b); out.insert(out.end(), more.begin(), more.end());
	}
	body.Quad({-6, -60, 0}, {river ? 32.0 : 90.0, -60, 0}, {river ? 32.0 : 90.0, 60, 0}, {-6, 60, 0}, water);
	Pond p; p.middle = {river ? 13.0 : 42.0, 0, 0}; p.radius = river ? 45 : 48; p.most = river ? 3 : 6; p.water = sea ? Water::Sea : river ? Water::River : Water::Lake; p.land = which == 3 ? LifeLand::Toy : LifeLand::Mild; p.seed = 5 + which;
	p.free = [=](double x, double y) { return x > line(y) + (river ? 7 : 13) && x < (river ? 20 + line(y + 40) : 85) && std::abs(y) < 55; };
	const std::vector<Course> boats = PlanBoats(p);
	PoseBoats(boats, v, .9, out);
	Herd h; h.kind = which == 3 ? Animal::Swans : Animal::Ducks; h.middle = {8 + line(0), 0, 0}; h.radius = 3.5; h.count = 7; h.seed = 3; h.land = p.land; if (!sea) PoseAnimals(h, v, out); else { h.kind = Animal::Gulls; h.radius = 12; h.middle.z = -7; PoseAnimals(h, v, out); }
	if (sea) for (double y : {-20.0, 0.0, 20.0}) { Frame f; f.o = {line(y) + 16, y, 0}; Add(out, piece::FLOAT_MARK, f, Rgb(0xE0613A)); }
	return out;
}

} // namespace rv::art
