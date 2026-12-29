// Riverfold: where the parts of a rare event are now. Runs in the game.
#include "rvart/trouble.h"
#include <algorithm>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};
double Soft(double a, double b, double x) { const double t = std::clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3 - 2 * t); }

class Scene {
public:
	Scene(const TroubleArt &art, TroubleLook &out) : a(art), out(out) {}
	using Phase = TroubleArt::Phase;

	void Run()
	{
		switch (this->a.kind) {
			case TroubleArt::Kind::Airship: this->Airship(); break;
			case TroubleArt::Kind::Visitors: this->Visitors(); break;
			case TroubleArt::Kind::Raid: this->Raid(); break;
			case TroubleArt::Kind::CaveIn: this->CaveIn(); break;
			case TroubleArt::Kind::Submarine: this->Submarine(); break;
			default: break;
		}
	}

private:
	const TroubleArt &a;
	TroubleLook &out;

	void Add(int piece, const Frame &f, V3 tint = PLAIN, double scale = 1, V3 stretch = {1, 1, 1}) { this->out.parts.push_back({piece, f, scale, tint, stretch}); }
	void Mark_(Mark::Kind kind, V3 at, double size) { if (size > .01) this->out.marks.push_back({kind, at, size}); }
	double Land(double x, double y) const { return this->a.ground ? this->a.ground(x, y) : this->a.at.z; }
	/** Its direction. Without one, any that stays the same. */
	double Yaw() const { const V3 d = this->a.to - this->a.from; return std::hypot(d.x, d.y) > 1 ? std::atan2(d.y, d.x) : (this->a.seed % 628) / 100.0; }
	Frame Level(double yaw) const { Frame f; f.o = this->a.at; return f.Turned(yaw); }
	Frame OnLand(double x, double y, double yaw) const { Frame f; f.o = {x, y, this->Land(x, y)}; return f.Turned(yaw); }

	void Airship()
	{
		static const V3 dyes[] = {Rgb(0xC8452F), Rgb(0x2F6B8A), Rgb(0x3E7A56), Rgb(0xD98A2B)};
		const V3 dye = dyes[this->a.seed / 4 % 4];
		const double t = this->a.seconds;
		/* The direction of the flight is only known while it flies. It turns a little when it falls. */
		const double yaw = this->a.phase == Phase::Comes ? this->Yaw() : (this->a.seed % 628) / 100.0;
		if (this->a.phase == Phase::Stays) {
			/* It lies there. At the end somebody has cleared it away. */
			const double gone = 1 - Soft(.90, 1, this->a.part), fire = (1 - Soft(.55, .92, this->a.part)) * Soft(0, .03, this->a.part);
			Frame f = this->Level(yaw);
			this->Add(gone > 0 ? piece::AIRSHIP_WRECK : -1, f, dye, 1, {1, 1, std::max(.02, gone)});
			const V3 p = f.At({30, 6, 0});
			constexpr int LOADS[] = {piece::LOAD_BAND, piece::LOAD_CHEESE, piece::LOAD_PIG, piece::LOAD_PIANO};
			this->Add(gone > .5 ? LOADS[this->a.seed % 4] : -1, this->OnLand(p.x, p.y, yaw + .8), PLAIN, this->a.seed % 4 == 2 ? 1.25 : 1.1);
			for (int i = 0; i < 6; i++) { const double x = 12 - i * 7.0, y = 2.6 * std::sin(i * 2.4), z = 1.0 + 1.3 * ((i * 7) % 3); this->Mark_(Mark::Kind::Flame, f.At({x, y, z}), fire * (i % 2 ? 1.5 : 2.2)); if (i % 2 == 0) this->Mark_(Mark::Kind::Smoke, f.At({x, y, z + 2}), (.3 + .7 * fire) * 2.6 * gone); }
			return;
		}
		Frame f = this->Level(yaw).Moved({0, 0, this->a.phase == Phase::Falls ? 0 : .8 * std::sin(t * .35)});
		if (this->a.phase == Phase::Falls) {
			const double u = this->a.part;
			f = f.Tipped(.28 * std::sin(Pi * std::min(1.0, u * 1.02))).Rolled(.10 * std::sin(u * 9));
			this->Add(piece::AIRSHIP, f, dye, 1, {1, 1, 1 - .16 * u});
			this->Mark_(Mark::Kind::Smoke, f.At({-14, 2, 15}), 1.6 + u); this->Mark_(Mark::Kind::Steam, f.At({12, -3, 16}), 1.4);
			this->Mark_(Mark::Kind::Flame, f.At({-16, 1.5, 14}), 1.6 * Soft(.35, .6, u));
		} else {
			f = f.Tipped(.02 * std::sin(t * .27));
			this->Add(piece::AIRSHIP, f, dye);
		}
		for (double k : {1.0, -1.0}) this->Add(piece::PROP_TWO, f.Moved({-7.5, k * 4.3, 3.1}).Rolled(t * 22 * k + k), PLAIN, 1.35);
		this->Mark_(Mark::Kind::Lamp, f.At({6.2, 0, 1.05}), 12); this->Mark_(Mark::Kind::Lamp, f.At({0, 0, 2}), 6); this->Mark_(Mark::Kind::Lamp, f.At({-32, 0, 10.1}), 5);
	}

	void Visitors()
	{
		const double t = this->a.seconds;
		const bool stays = this->a.phase == Phase::Stays;
		const double yaw = (this->a.seed % 628) / 100.0;
		const double legs = stays ? Soft(0, 3, t) : 0, arrive = this->a.phase == Phase::Comes ? Soft(.8, 1, this->a.part) : 0;
		Frame f = this->Level(yaw);
		if (!stays) {
			/* It wobbles as a plate does, and leans to where it goes. */
			const double still = 1 - arrive;
			f = f.Moved({0, 0, .5 * std::sin(t * 1.9) * still}).Tipped(.09 * std::sin(t * 1.3) * still).Rolled(.07 * std::cos(t * 1.7) * still);
		}
		this->Add(piece::VISITOR, f);
		this->Add(piece::VISITOR_RING, f.Turned(stays ? t * .25 : t * 2.2));
		this->Add(legs > 0 ? piece::VISITOR_LEGS : -1, f.Moved({0, 0, 2.6 * (1 - legs)}), PLAIN, 1, {1, 1, std::max(.05, legs)});
		/* People who study it, when the stay has begun: tents at two sides, and a fence. */
		const bool study = stays && t > 20;
		const V3 o = this->a.at;
		for (int i = 0; i < 2; i++) { const double w = yaw + .9 + i * 2.5; this->Add(study ? piece::VISITOR_STUDY : -1, this->OnLand(o.x + 17 * std::cos(w), o.y + 17 * std::sin(w), w)); }
		for (int i = 0; i < 10; i++) { const double w = yaw + i * Pi / 5 + .1; this->Add(study ? piece::WARNING_FENCE : -1, this->OnLand(o.x + 13 * std::cos(w), o.y + 13 * std::sin(w), w)); }
		this->Add(this->a.phase == Phase::Follows ? piece::LIGHT_BEAM : -1, f.Moved({0, 0, 1.55}).Tipped(Pi / 2), PLAIN, 1, {.36, 1.9, 1.9});
		for (int i = 0; i < 3; i++) this->Mark_(Mark::Kind::Lamp, f.At({8.5 * std::cos(i * 2.094 + t), 8.5 * std::sin(i * 2.094 + t), 3.66}), 14);
		this->Mark_(Mark::Kind::Lamp, f.At({0, 0, 1.4}), stays ? 8 : 30);
		if (this->a.phase == Phase::Comes) for (int i = 0; i < 6; i++) this->Mark_(Mark::Kind::Dust, {o.x + 7 * std::cos(i * 1.047), o.y + 7 * std::sin(i * 1.047), this->a.to.z - .8}, 1.8 * arrive);
		if (this->a.phase == Phase::Leaves && t < 1.5) for (int i = 0; i < 6; i++) this->Mark_(Mark::Kind::Dust, {this->a.from.x + 7 * std::cos(i * 1.047), this->a.from.y + 7 * std::sin(i * 1.047), this->Land(this->a.from.x, this->a.from.y) + .3}, 1.6);
	}

	void Raid()
	{
		const double t = this->a.seconds, yaw = this->Yaw();
		for (int i = 0; i < 2; i++) {
			const double w = t * 1.1 + i * 2;
			const Frame f = this->Level(yaw).Moved({-26.0 * i, 21.0 * i + .8 * std::sin(w), 5.0 * i + .9 * std::sin(w * .7)}).Rolled(.07 * std::cos(w)).Tipped(-.02);
			this->Add(piece::RAIDER, f);
			this->Add(piece::PROP_THREE, f.Moved({5.75, 0, 0}).Rolled(t * 26 + i), Rgb(0x4A4655), 1.75);
		}
		/* The factory burns behind them. */
		if (this->a.phase != Phase::Leaves) return;
		const V3 o = this->a.from;
		const double fire = Soft(1, 4, t) * (1 - Soft(.75, 1, this->a.part));
		for (int i = 0; i < 8; i++) { const double w = i * 2.4 + this->a.seed % 7, q = 4 + 2.2 * i, x = o.x + q * std::cos(w), y = o.y + q * std::sin(w), z = this->Land(x, y); this->Mark_(Mark::Kind::Flame, {x, y, z + .5}, fire * (1.6 + .3 * (i % 3))); if (i % 2 == 0) this->Mark_(Mark::Kind::Smoke, {x, y, z + 3}, fire * 3); }
	}

	void CaveIn()
	{
		const double t = this->a.seconds;
		const V3 o = this->a.at;
		if (this->a.phase == Phase::Comes) {
			this->out.shake = Soft(0, .4, this->a.part) * (.75 + .25 * std::sin(t * 11));
			for (int i = 0; i < 7; i++) { const double w = i * 2.4, q = 8 + 3.5 * i, x = o.x + q * std::cos(w), y = o.y + q * std::sin(w); this->Mark_(Mark::Kind::Dust, {x, y, this->Land(x, y) + .2}, (.4 + this->a.part) * (std::sin(t * 2.3 + i * 1.9) > .2 ? 1.2 : 0)); }
			return;
		}
		/* A ring of broken turf where the land bends down, and a fence further out. */
		Random r(this->a.seed + 5);
		this->out.shake = .5 * (1 - Soft(0, 3, t));
		const double up = Soft(0, .8, t) * (1 - Soft(.93, 1, this->a.part));
		constexpr int CLODS = 70, FENCES = 15;
		for (int i = 0; i < CLODS; i++) {
			const bool inner = i % 5 == 4;
			const double w = 2 * Pi * i / CLODS + r.Around(.05), q = inner ? r.In(7, 19) : 24 + 1.6 * std::sin(w * 5 + this->a.seed) + r.Around(.7), scale = r.In(.9, 1.6), turn = r.Around(.35);
			const double x = o.x + q * std::cos(w), y = o.y + q * std::sin(w);
			this->Add(up > 0 ? piece::CLOD : -1, this->OnLand(x, y, w + Pi + turn), PLAIN, scale, {1, 1, std::max(.05, up)});
		}
		for (int i = 0; i < FENCES; i++) { const double w = 2 * Pi * i / FENCES, q = 33, x = o.x + q * std::cos(w), y = o.y + q * std::sin(w); this->Add(t > 6 && up > 0 ? piece::WARNING_FENCE : -1, this->OnLand(x, y, w)); if (t > 6 && up > 0 && i % 3 == 0) this->Mark_(Mark::Kind::Lamp, {x, y, this->Land(x, y) + 1.3}, 4); }
		const double dust = 1 - Soft(.15, .8, this->a.part);
		for (int i = 0; i < 9; i++) { const double w = i * 2.4, q = 3 + 2.3 * i, x = o.x + q * std::cos(w), y = o.y + q * std::sin(w); this->Mark_(Mark::Kind::Dust, {x, y, this->Land(x, y) + .3}, 3.2 * dust); }
	}

	void Submarine()
	{
		const double t = this->a.seconds, yaw = this->Yaw();
		const double lean = this->a.phase == Phase::Comes ? -.13 * (1 - Soft(.55, 1, this->a.part)) : this->a.phase == Phase::Leaves ? .11 * Soft(0, .35, this->a.part) : .008 * std::sin(t * .8);
		const Frame f = this->Level(yaw).Moved({0, 0, this->a.phase == Phase::Stays ? .06 * std::sin(t * .9) : 0}).Tipped(lean).Rolled(.02 * std::sin(t * .7));
		this->Add(piece::SUBMARINE, f);
		/* It looks around, stops, and looks again. */
		const double look = this->a.phase == Phase::Stays ? 1.6 * std::sin(t * .45) + .6 * std::sin(t * 1.1) : 0;
		this->Add(piece::PERISCOPE, f.Moved({.2, 0, 8.6}).Turned(look));
		const double z = this->a.at.z, wet = std::max(this->a.from.z, this->a.to.z);
		if (this->a.phase != Phase::Stays && z > wet - 9) for (int i = 0; i < 6; i++) { const V3 p = f.At({24 - i * 9.0, (i % 2 ? 2.4 : -2.4), 0}); this->Mark_(Mark::Kind::Steam, {p.x, p.y, wet + .1}, 1.5); }
		if (this->a.phase == Phase::Stays) { this->Mark_(Mark::Kind::Steam, f.At({26.5, 0, .1}), .7); this->Mark_(Mark::Kind::Steam, f.At({-27, 0, .1}), .8); this->Mark_(Mark::Kind::Lamp, f.At({3.9, 0, 5.5}), 6); }
	}
};

} // namespace

void PoseTrouble(const TroubleArt &art, TroubleLook &out)
{
	out.parts.clear(); out.marks.clear(); out.shake = 0;
	Scene(art, out).Run();
}

std::vector<Placement> SampleTrouble(int which, Shape &body)
{
	using K = TroubleArt::Kind;
	using P = TroubleArt::Phase;
	const struct { K kind; P phase; double part, seconds; V3 at, from, to; } all[] = {
		{K::Airship, P::Comes, .9, 60, {0, 0, 30}, {-900, 0, 60}, {100, 0, 30}}, {K::Airship, P::Falls, .5, 3.5, {0, 0, 25}, {0, 0, 60}, {40, 25, 0}}, {K::Airship, P::Stays, .3, 18, {}, {}, {}},
		{K::Visitors, P::Stays, .5, 60, {0, 0, 1.2}, {0, 0, 1.2}, {0, 0, 1.2}}, {K::Visitors, P::Follows, .5, 4, {0, 0, 28}, {0, 0, 28}, {0, 0, 28}},
		{K::Raid, P::Comes, .9, 20, {0, 0, 60}, {-900, 0, 60}, {100, 0, 60}}, {K::CaveIn, P::Stays, .4, 12, {0, 0, -7}, {0, 0, -7}, {0, 0, -7}}, {K::Submarine, P::Stays, .5, 30, {0, 0, 0}, {-30, 0, 0}, {30, 0, 0}},
	};
	const auto &q = all[std::clamp(which % 10, 0, 7)];
	TroubleArt a;
	a.kind = q.kind; a.phase = q.phase; a.part = q.part; a.seconds = q.seconds; a.at = q.at; a.from = q.from; a.to = q.to; a.seed = 0 + which / 10;
	const Paint grass = Made(Surface::Plain, 0x86AD52, .95), water = Made(Surface::Glass, 0x3E7F92, .1);
	auto ground = [&](double x, double y) { return a.kind == K::CaveIn ? -7 * (1 - Soft(6, 31, std::hypot(x, y))) : 0.0; };
	a.ground = ground;
	const double e = 2.5; const int n = 60;
	if (a.kind != K::Raid) for (int i = -n; i < n; i++) for (int k = -n; k < n; k++) { auto p = [&](int u, int v) { return V3{u * e, v * e, ground(u * e, v * e)}; }; const V3 up{0, 0, 1}; const V3 c[4] = {p(i, k), p(i + 1, k), p(i + 1, k + 1), p(i, k + 1)}; const V3 m = Norm(Cross(c[1] - c[0], c[3] - c[0])); (void)up; const V3 nn[4] = {m, m, m, m}; body.Quad(c, nn, a.kind == K::Submarine ? water : grass); }
	TroubleLook look;
	PoseTrouble(a, look);
	std::vector<Placement> out;
	for (const Placement &p : look.parts) if (p.piece >= 0 && p.piece != piece::LIGHT_BEAM) out.push_back(p);
	return out;
}

} // namespace rv::art
