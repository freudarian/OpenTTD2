// Riverfold: draws the faces of company managers: founders and tycoons with a character of their own, in bold clothes. The face is a relief with light from one side; hair and clothes are shapes with soft edges. Runs in the game.
#include "clay.h"
#include "rvart/face.h"

namespace rv::art {

namespace {

using namespace clay;

double Hash(double v) { const double s = std::sin(v * 127.1 + 11.7) * 43758.5453; return s - std::floor(s); }
/** Smooth chance along a line, from -1 to 1. */
double Rough(double v) { const double f = std::floor(v), t = v - f, u = t * t * (3 - 2 * t); return 2 * (Hash(f) * (1 - u) + Hash(f + 1) * u) - 1; }
double Rough(double x, double y) { const double f = std::floor(y), t = y - f, u = t * t * (3 - 2 * t); return Rough(x + f * 37.3) * (1 - u) + Rough(x + (f + 1) * 37.3) * u; }
double Bump(double x, double y, double cx, double cy, double sx, double sy) { const double a = (x - cx) / sx, b = (y - cy) / sy; return std::exp(-.5 * (a * a + b * b)); }
/** The same on both sides. */
double Pair(double x, double y, double cx, double cy, double sx, double sy) { return Bump(std::abs(x), y, cx, cy, sx, sy); }
double Bright(V3 c) { return .3 * c.x + .6 * c.y + .1 * c.z; }

/** Distance to the edge of a closed line, negative inside. */
double Edge(const Line &p, double x, double y)
{
	double best = 1e9; bool in = false;
	for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) {
		best = std::min(best, ToLine(p[j], p[i], x, y));
		if ((p[i].y > y) != (p[j].y > y) && x < (p[j].x - p[i].x) * (y - p[i].y) / (p[j].y - p[i].y) + p[i].x) in = !in;
	}
	return in ? -best : best;
}

constexpr double EYES = .335, EYE = .158, MOUTH = -.012; ///< Height of the eyes, their distance from the middle, and the height of the mouth.
constexpr double ZOOM = 1.16, UP = .095; ///< What the picture shows.
constexpr Clay FLAT{.01, 0, 0, 0, .01, 0}; ///< Paint, without light of its own.

class Portrait {
public:
	explicit Portrait(const FaceArt &a) : a(a), parts(Settled(a.parts)), w(std::max(16, a.width)), h(std::max(16, a.height)), c(w, h, ZOOM, UP) {}

	std::vector<uint8_t> Run()
	{
		static const uint32_t skins[] = {0xF3D3BC, 0xEBC2A2, 0xDDAA84, 0xC8936B, 0xAD7850, 0x8F5E3F, 0x704730, 0x573628};
		static const uint32_t hairs[] = {0x1C1716, 0x3A261C, 0x7A4A2C, 0xC2571F, 0xD9B25E, 0xD9608C, 0x1F8C93, 0x6C46A6, 0x8B8A8C, 0xE2DFDA};
		/* half width at the cheeks, at the jaw, at the chin, and the height of the chin */
		static const double heads[][4] = {{.375, .305, .135, -.225}, {.398, .362, .200, -.215}, {.348, .262, .100, -.268}, {.408, .340, .150, -.182}, {.370, .334, .185, -.258}, {.382, .255, .085, -.225}};
		this->style = this->Get(FacePart::Hair);
		const int mouth = this->Get(FacePart::Mouth);
		this->fine = this->Get(FacePart::Beard) < 2 && (mouth == 2 || mouth == 4 || (this->style >= 5 && this->style <= 9) || this->style == 12 || this->style == 14 || this->style == 17 || this->style == 18);
		this->old = this->Get(FacePart::HairColour) >= 8;
		this->skin = Rgb(skins[this->Get(FacePart::Skin)]);
		this->dark = {this->skin.x * .52, this->skin.y * .34, this->skin.z * .30};
		this->hair = Rgb(hairs[this->Get(FacePart::HairColour)]);
		/* Who dyes their hair keeps the eyebrows and the beard as they grow. */
		const int dye = this->Get(FacePart::HairColour);
		this->beard = dye >= 5 && dye <= 7 ? Rgb(this->Get(FacePart::Skin) < 3 ? 0x5A3B28 : 0x261B17) : this->hair;
		this->outfit = this->Get(FacePart::Clothes) % 8 + 8 * ((this->Get(FacePart::Clothes) / 8 + this->Get(FacePart::Head)) % 4); // With the head too, or all without glasses would wear the same.
		const auto &q = heads[this->Get(FacePart::Head)];
		this->cheek = q[0]; this->jaw = q[1] * (this->fine ? .94 : 1); this->chin = q[2] * (this->fine ? .88 : 1); this->low = q[3];
		this->face = Curve(Mirrored({{0, .858}, {.17, .826}, {.300, .71}, {this->cheek - .008, .50}, {this->cheek, .32}, {this->cheek - .022, .13}, {this->jaw, -.03}, {this->chin + .045, this->low + .055}, {this->chin * .5, this->low + .006}, {0, this->low}}), true, 6);

		this->Back();
		this->HairBehind();
		this->Neck();
		this->c.Lift(.045);
		this->Clothes(this->Get(FacePart::Clothes) % 8);
		this->c.Lift(-.045);
		this->Ears();
		this->Head();
		this->LongBeard(this->Get(FacePart::Beard));
		this->Eyes(this->Get(FacePart::Eyes));
		this->Brows(this->Get(FacePart::Brows));
		this->HairFront();
		this->Earrings();
		this->Glasses(this->Get(FacePart::Clothes) / 8);
		return this->c.Bytes();
	}

private:
	const FaceArt &a;
	std::array<uint8_t, FACE_PARTS> parts;
	int w, h;
	Canvas c;
	V3 skin, dark, hair, beard;
	Line face;
	double cheek = .38, jaw = .31, chin = .14, low = -.22;
	int style = 0, outfit = 0; ///< `outfit` also picks the colours, the patterns and the jewellery.
	bool fine = false, old = false;

	int Get(FacePart p) const { return this->parts[static_cast<size_t>(p)]; }
	/** The hair follows the width of the head. */
	Line Fit(Line p) const { for (P &q : p) q.x *= this->cheek / .375; return p; }
	/** Quiet colours of the company for cloth. */
	static V3 Muted(V3 k, double strong) { const double g = Bright(k); return Mix({g, g, g}, k, strong); }

	/** Colours for bold cloth. */
	static V3 Bold(int i)
	{
		static const uint32_t all[] = {0x1C6B4E, 0xB3315F, 0xD69B27, 0x2C50B4, 0x632E73, 0xD9652B, 0x17808A, 0x86202F, 0xA78CCB, 0xE3A4A0, 0xE8DBC0, 0x20294F, 0x9DB84A, 0x49B0A6, 0xB04A28, 0x5B86C9};
		return Rgb(all[(i % 16 + 16) % 16]);
	}
	static double Apart(V3 a, V3 b) { auto f = [](double v) { return std::pow(std::max(0.0, v), .45); }; return std::hypot(f(a.x) - f(b.x), f(a.y) - f(b.y), f(a.z) - f(b.z)); }
	/** The first bold colour from `i` on that stands out against two others. */
	static V3 Against(int i, V3 a, V3 b, double much = .34) { for (int k = 0; k < 16; k++) { const V3 c = Bold(i + k * 3); if (Apart(c, a) > much && Apart(c, b) > much) return c; } return Bold(i); }
	V3 Wall() const { return Muted(this->a.colours[0], 1.05) * .95; }

	/** Nothing here may be centred on the head: a disc or rays around it look like a halo. All of it rises from below and fades on the way up. */
	void Back()
	{
		const V3 base = this->Wall(), second = Mix(base, Muted(this->a.colours[1], 1), .36), light = Mix(base * 1.35, {.85, .80, .70}, .16);
		const int kind = (this->outfit + this->Get(FacePart::Head)) % 4;
		this->c.All([=](double x, double y) {
			const double up = Smooth(-.95, .75, y), fade = 1 - Smooth(-.55, .62, y);
			V3 k = Mix(light, base * .78, up);
			switch (kind) {
				case 0: { /* Two soft hills. */
					const double far = .02 + .13 * std::sin(x * 2.3 + .7), near = -.25 + .12 * std::sin(x * 2.9 + 3.4);
					k = Mix(k, Mix(k, second, .55), Smooth(.008, -.008, y - far)); k = Mix(k, Mix(k, second * .8, .60), Smooth(.008, -.008, y - near)); break; }
				case 1: k = Mix(k, second, .75 * fade * Smooth(-.06, .06, std::sin(std::atan2(y + 1.5, x + 1.5) * 34))); break;  // Rays from the corner below.
				case 2: k = Mix(k, second, .60 * fade * Smooth(-.05, .05, std::sin((x + y) * 11))); break;                         // Broad bands.
				default: k = Mix(k, second, .65 * fade * Smooth(-.05, .05, std::sin(std::hypot(x - 1.15, y + 1.25) * 17))); break; // Wide arcs from the other corner.
			}
			return k;
		});
	}

	/** Light on a relief `z`, from the top left, with a weaker one from the right. */
	struct Lit { double body, shine; };
	static Lit Light(double dx, double dy)
	{
		const V3 n = Norm({-dx, -dy, 1});
		constexpr V3 KEY{-.44, .45, .777}, FILL{.80, .05, .60}, HALF{-.233, .239, .943};
		const double key = std::max(0.0, (Dot(n, KEY) + .22) / 1.22), fill = std::max(0.0, Dot(n, FILL));
		return {.24 + .80 * key + .16 * fill, std::pow(std::max(0.0, Dot(n, HALF)), 22)};
	}

	void Neck()
	{
		const double r = this->fine ? .165 : .205;
		const V3 s = this->skin;
		const Line neck = Curve({{-r, .05}, {r, .05}, {r * 1.02, -.30}, {r * 1.25, -.44}, {.42, -.60}, {.30, -1.0}, {-.30, -1.0}, {-.42, -.60}, {-r * 1.25, -.44}, {-r * 1.02, -.30}}, true);
		const double chinline = this->low;
		this->c.Area(neck, [=](double x, double y) {
			/* Round, and in the shadow of the chin. Two muscles come down to the collar bones. */
			const double u = std::clamp(x / (r * 1.15), -1.0, 1.0), side = 1 - .34 * Smooth(.15, 1, u) - .14 * Smooth(.4, 1, -u);
			const double under = 1 - .48 * Smooth(-.27, -.02, y - chinline + .02 * std::cos(x * 9) - .30 * x * x);
			const double cord = .06 * (Bump(std::abs(x) - .085 + (y + .35) * .28, 0, 0, 0, .022, 1) - Bump(std::abs(x) - .045 + (y + .35) * .28, 0, 0, 0, .022, 1)) * Smooth(-.24, -.36, y);
			const double f = side * under + cord;
			return V3{s.x * std::pow(f, .85) * .96, s.y * f * .94, s.z * f * .92};
		}, {.05, 0, .25, .02, .05, .15});
	}

	/* ---- Clothes. ---- */

	Line Shoulders(double wide, double rise = 0) const
	{
		const double k = wide * (this->fine ? .90 : 1);
		return Curve({{0, -.52 + rise}, {.17, -.41 + rise}, {.30, -.475 + rise}, {.55 * k, -.575 + rise}, {.80 * k, -.68}, {.93 * k, -.84}, {.985 * k, -1.10}, {1.0 * k, -1.6}, {-1.0 * k, -1.6}, {-.985 * k, -1.10}, {-.93 * k, -.84}, {-.80 * k, -.68}, {-.55 * k, -.575 + rise}, {-.30, -.475 + rise}, {-.17, -.41 + rise}}, true);
	}
	/** Fine cloth, and soft folds. */
	static Colour Cloth(V3 k, double grain = .035)
	{
		return [k, grain](double x, double y) {
			const double fold = .10 * Rough(std::abs(x) * 5 + y * 2.2, 3.1) * Smooth(-.6, -1.1, y), side = 1 - .22 * Smooth(.1, 1, x) + .05 * Smooth(.2, .9, -x);
			return k * (side * (1 + fold + grain * Rough(x * 95, y * 95)));
		};
	}

	/** Patterns, the same on both sides. */
	enum class Weave { Plain, Pinstripe, Window, Tartan, Dots, Flowers, Herringbone, Bands, Diamonds, Velvet };
	static Colour Woven(Weave w, V3 k, V3 b, double size = 1)
	{
		const Colour plain = Cloth({1, 1, 1}, w == Weave::Velvet ? .02 : .035);
		return [=](double x, double y) {
			const double u = std::abs(x) / size, v = (y + .05 * std::abs(x)) / size, s = .0045 / size;
			auto near = [s](double p, double step, double wide) { return Smooth(wide + s, wide - s, std::abs(std::remainder(p, step))); };
			V3 c = k;
			switch (w) {
				case Weave::Plain: break;
				case Weave::Pinstripe: c = Mix(k, b, .80 * near(u + .02, .062, .0050)); break;
				case Weave::Window: c = Mix(k, b, .75 * std::max(near(u + .03, .135, .0055), near(v, .150, .0055))); break;
				case Weave::Tartan: c = Mix(k, b, .42 * near(u + .02, .170, .036)); c = Mix(c, b, .42 * near(v, .170, .036)); c = Mix(c, Rgb(0xF0D9A0), .55 * std::max(near(u + .105, .170, .0045), near(v + .085, .170, .0045))); break;
				case Weave::Dots: { const double row = std::floor(v / .062), p = std::remainder(u + (static_cast<int>(row) & 1) * .036, .072), q = v - (row + .5) * .062; c = Mix(k, b, Smooth(.0165 + s, .0165 - s, std::hypot(p, q))); break; }
				case Weave::Flowers: {
					const double cell = .150, row = std::floor(v / cell), column = std::floor((u + (static_cast<int>(row) & 1) * .075) / cell), h = Hash(row * 7.3 + column * 3.1);
					const double p = u + (static_cast<int>(row) & 1) * .075 - (column + .5) * cell - .034 * (h - .5), q = v - (row + .5) * cell - .055 * (Hash(h * 9) - .5), d = std::hypot(p, q) / (.82 + .36 * Hash(h * 5)), t = std::atan2(q, p) + h * 6;
					const double leaf = std::hypot((p + q * .5) - .050, (q - p * .5) * 2.6 + .03);
					c = Mix(c, Mix(k, {.05, .16, .08}, .65), Smooth(.034 + s, .034 - s, leaf));
					c = Mix(c, h > .5 ? b : Bright(k) > .35 ? Mix(b, {.55, .12, .10}, .5) : Mix(b, {.9, .85, .75}, .55), Smooth(s, -s, d - .044 * (.78 + .22 * std::cos(t * 5)))); c = Mix(c, Rgb(0xF2C14E), Smooth(.012 + s, .012 - s, d)); break; }
				case Weave::Herringbone: c = Mix(k, b, .45 * Smooth(-.35, .35, std::sin((v + std::abs(std::remainder(u, .09)) * 1.1) * 150))); break;
				case Weave::Bands: c = Mix(k, b, near(v + .03, .150, .036)); c = Mix(c, Rgb(0xF1E6CF), near(v + .03 + .075, .150, .008)); break;
				case Weave::Diamonds: { const double p = std::abs(std::remainder(u, .20)) / .10, q = std::abs(std::remainder(v, .26)) / .13; c = Mix(k, b, Smooth(1.03, .97, p + q)); const double e = std::abs(std::remainder(u + v * .769 + .05, .10)), f = std::abs(std::remainder(u - v * .769 + .05, .10)); c = Mix(c, Rgb(0xF1E6CF), .6 * Smooth(.006 + s, .006 - s, std::min(e, f))); break; }
				case Weave::Velvet: c = k * (.82 + .34 * Rough(std::abs(x) * 4 + y * 1.5, y * 3) * .5 + .30 * Smooth(-.75, -.60, y - .15 * std::abs(x))); break;
			}
			const V3 l = plain(x, y); return V3{c.x * l.x, c.y * l.y, c.z * l.z};
		};
	}
	/** Round beads on a line around the neck. */
	void Beads(const Line &p, double r, V3 k, V3 other)
	{
		const Line fine_ = Curve(p, false, 24); double gone = 0; int n = 0;
		for (size_t i = 0; i < fine_.size(); i++) {
			if (i) gone += std::hypot(fine_[i].x - fine_[i - 1].x, fine_[i].y - fine_[i - 1].y);
			if (gone < n * r * 1.95) continue;
			const double big = r * (1 + .25 * Smooth(.15, 0, std::abs(fine_[i].x))); this->c.Blob(fine_[i].x, fine_[i].y, big, big, Flat(n++ % 2 ? other : k), {r * 1.1, .35, .4, .008, .014, .8});
		}
	}
	void Earrings()
	{
		if (this->style == 18 || this->style == 19) return;
		static const int all[] = {0, 1, 0, 3, 2, 0, 0, 1, 3, 0, 1, 0, 3, 2, 0, 3, 0, 2, 3, 1, 1, 3, 0, 2, 1, 0, 2, 0, 3, 1, 0, 3};
		const int kind = all[this->outfit]; const V3 gold = Rgb(0xE0B04A), k = Against(this->outfit + 5, this->Wall(), this->skin);
		if (kind == 0) return;
		for (double s : {-1.0, 1.0}) {
			if (!this->fine && s > 0) break; // One is enough with short hair.
			const double x = s * (this->cheek + (this->EarsHidden() ? .035 : .018)), y = .135;
			const Clay shiny{.012, .45, .35, .010, .015, .8};
			if (!this->fine || kind == 1) { const double r = this->fine ? .050 : .022; Line ring; for (int i = 0; i <= 24; i++) ring.push_back({x + r * .85 * std::sin(i * Pi / 12), y - r + r * std::cos(i * Pi / 12)}); this->c.Stroke(ring, .0065, .0065, Flat(gold), shiny); }
			else if (kind == 2) { this->c.Blob(x, y, .010, .010, Flat(gold), shiny); this->c.Blob(x, y - .040, .022, .026, Flat(Rgb(0xF2EBDD)), {.03, .5, .35, .010, .015, .7}); }
			else { this->c.Blob(x, y, .013, .013, Flat(gold), shiny); this->c.Area({{x - .012, y - .018}, {x + .012, y - .018}, {x + .036, y - .115}, {x, y - .140}, {x - .036, y - .115}}, Flat(k), {.02, .30, .35, .010, .015, .7}); }
		}
	}

	void Clothes(int kind)
	{
		const int set = this->outfit / 8, n = kind * 5 + set * 7; // Four colours and patterns of each.
		const V3 wall = this->Wall(), suit = Against(n, wall, this->skin) * .80, other = Against(n + 6, suit, wall), third = Against(n + 9, suit, other), white = Rgb(0xF1EDE4), dark = Rgb(0x1D1C22);
		using W = Weave;
		const Clay body{.13, .015, .40, .02, .06, .55}, sheet{.02, .01, .45, .014, .03, .45}, small{.02, .05, .35, .008, .018, .5};
		auto both = [&](const Line &p, const Colour &k, const Clay &clay, int steps = 0) { for (double s : {1.0, -1.0}) { Line q = p; for (P &v : q) v.x *= s; this->c.Area(steps > 0 ? Curve(q, true, steps) : q, k, clay); } };
		auto line = [&](Line p, double wide, V3 k, double alpha, bool twice = true) { for (double s : {1.0, -1.0}) { Line q = p; for (P &v : q) v.x *= s; this->c.Stroke(Curve(q, false), wide, wide * .5, Flat(k), FLAT, alpha); if (!twice) break; } };
		/* What is seen between the lapels. */
		auto front = [&](const Colour &k, double deep, Line neck = {{.19, -.40}, {.05, -.52}}) { /* `neck`: the right half of its opening, from the shoulder to the middle. */
			Line p = neck;
			for (size_t i = neck.size(); i-- > 0;) if (neck[i].x > 1e-9) p.push_back({-neck[i].x, neck[i].y});
			for (P q : {P{-.30, -.62}, P{-.06, deep}, P{.06, deep}, P{.30, -.62}}) p.push_back(q);
			this->c.Area(p, k, {.02, 0, .25, .012, .025, .25});
		};
		const Line vee{{.20, -.40}, {.13, -.44}, {.004, -.70}}, round = Curve({{.215, -.38}, {.190, -.48}, {.11, -.575}, {0, -.605}}, false), low{{.21, -.38}, {.175, -.50}, {.03, -.775}, {0, -.785}};
		auto collar = [&](V3 k, bool open) {
			if (open) both({{.150, -.335}, {.205, -.385}, {.250, -.560}, {.165, -.655}, {.060, -.585}, {.130, -.475}}, Cloth(k, .02), sheet);
			else both({{.155, -.345}, {.200, -.390}, {.215, -.560}, {.105, -.640}, {.010, -.508}, {.085, -.455}}, Cloth(k, .02), sheet);
		};
		auto jacket = [&](const Colour &cloth, V3 k, const Colour &lapel, double deep, bool peak) {
			const V3 edge = k * .45;
			for (double s : {1.0, -1.0}) {
				const double n = this->fine ? .92 : 1;
				Line half = Curve({{.200, -.395}, {.32, -.47}, {.55 * n, -.572}, {.80 * n, -.68}, {.93 * n, -.84}, {.985 * n, -1.10}, {1.0 * n, -1.6}}, false);
				half.push_back({-.05, -1.6}); half.push_back({-.03, deep - .02}); half.push_back({.02, deep}); half.push_back({.19, -.86}); half.push_back({.235, -.62});
				for (P &q : half) q.x *= s;
				this->c.Area(half, cloth, {.09, .01, .45, .018, .05, .55});
			}
			line({{.63, -.625}, {.665, -.78}, {.655, -.98}, {.60, -1.25}}, .006, edge, .55);
			line({{.46, -1.10}, {.40, -1.18}, {.39, -1.3}}, .005, edge, .35);
			/* Collar and lapels. */
			both({{.165, -.345}, {.235, -.395}, {.345, -.66}, {.300, -.715}, {.235, -.60}}, lapel, sheet, 2);
			if (peak) both({{.245, -.60}, {.305, -.70}, {.455, -.645}, {.440, -.82}, {.29, -1.02}, {.020, deep}, {.150, -.86}}, lapel, sheet);
			else both({{.240, -.60}, {.300, -.715}, {.375, -.690}, {.415, -.80}, {.30, -1.0}, {.020, deep}, {.150, -.86}}, lapel, sheet);
			line({{.305, -.705}, {.27, -.655}, {.245, -.615}}, .004, edge, .8);
		};
		auto bow = [&](V3 k, V3 spots) {
			const Colour cloth = Woven(W::Dots, k, spots, .62);
			both({{.018, -.535}, {.085, -.480}, {.165, -.462}, {.178, -.545}, {.165, -.628}, {.085, -.610}, {.018, -.565}}, cloth, {.04, .03, .45, .014, .03, .6}, 3);
			this->c.Blob(0, -.550, .030, .034, cloth, {.03, .05, .45, .010, .02, .6});
		};
		auto flower = [&](V3 k) { for (int i = 0; i < 6; i++) this->c.Blob(.335 + .024 * std::cos(i * Pi / 3), -.775 + .024 * std::sin(i * Pi / 3), .019, .019, Flat(k), {.02, .03, .4, .008, .012, .6}); this->c.Blob(.335, -.775, .013, .013, Flat(Rgb(0xF2C14E)), small); };
		auto tie = [&](V3 k, bool stripes) {
			this->c.Area({{-.036, -.60}, {.036, -.60}, {.078, -1.05}, {.085, -1.4}, {-.085, -1.4}, {-.078, -1.05}}, [=](double x, double y) { return k * ((stripes && std::sin((x + y) * 52) > .25 ? 2.1 : 1) * (1 + .04 * Rough(x * 120, y * 120)) * (1 - .25 * Smooth(0, .08, x))); }, {.03, .04, .45, .015, .035, .5});
			this->c.Area(Curve({{-.052, -.505}, {.052, -.505}, {.036, -.610}, {-.036, -.610}}, true, 3), Flat(k * 1.08), small);
		};
		static const W cloths[][4] = {
			{W::Velvet, W::Pinstripe, W::Tartan, W::Window}, {W::Window, W::Velvet, W::Pinstripe, W::Herringbone}, {W::Tartan, W::Herringbone, W::Window, W::Velvet}, {W::Diamonds, W::Bands, W::Dots, W::Bands},
			{W::Plain, W::Tartan, W::Velvet, W::Pinstripe}, {W::Flowers, W::Pinstripe, W::Dots, W::Flowers}, {W::Pinstripe, W::Window, W::Herringbone, W::Tartan}, {W::Velvet, W::Window, W::Flowers, W::Plain}};
		const W w = cloths[kind][set];
		const V3 pale = Mix(white, other, .16), with = w == W::Pinstripe || w == W::Window ? Mix(white, suit, .15) : w == W::Herringbone ? suit * .45 : w == W::Tartan ? Mix(dark, other, .5) : other;
		const Colour cloth = Woven(w, suit, with), lapel = w == W::Velvet ? Cloth(dark * 1.4, .01) : w == W::Plain ? Cloth(other * .85) : Woven(w, suit * 1.14, with);
		auto wear = [&](bool peak) { jacket(cloth, suit, lapel, -1.24, peak); };
		switch (kind) {
			case 0: /* A suit with a tie or a bow tie, and a flower. */
				front(Cloth(set == 2 ? pale : white, .015), -1.28); if (set % 2 == 0) tie(third, false); collar(set == 2 ? pale : white, false); if (set % 2 == 1) bow(third, white); wear(set == 0); if (set != 2) flower(set == 0 ? white : other); break;
			case 1: { /* A suit, the bright shirt open at the neck. */
				const Colour shirt = Woven(set % 2 ? W::Dots : W::Flowers, set == 2 ? dark * 1.6 : pale, third, set % 2 ? .7 : .8);
				front(shirt, -1.28, vee); line({{0, -.70}, {0, -1.2}}, .004, suit * .4, .6, false);
				both({{.150, -.335}, {.205, -.385}, {.250, -.560}, {.165, -.655}, {.060, -.585}, {.130, -.475}}, shirt, sheet); wear(false); break; }
			case 2: { /* A bright roll neck under a jacket. */
				const V3 k = set == 1 ? dark * 1.3 : other;
				front(Cloth(k, .06), -1.35);
				this->c.Area(Curve({{-.185, -.315}, {0, -.365}, {.185, -.315}, {.215, -.42}, {.215, -.52}, {0, -.585}, {-.215, -.52}, {-.215, -.42}}, true), [k](double x, double y) { return k * (1.05 + .16 * std::sin(x * 150) - .25 * Smooth(0, .2, x) + .02 * Rough(y * 60)); }, {.05, .015, .4, .02, .04, .6});
				if (set != 0) this->Beads({{-.200, -.55}, {-.13, -.76}, {0, -.86}, {.13, -.76}, {.200, -.55}}, .013, Rgb(0xE0B04A), Rgb(0xE0B04A) * .8);
				wear(false); break; }
			case 3: { /* A jumper with a bold pattern over a shirt. */
				this->c.Area(this->Shoulders(.97, .0), Woven(w, suit, other, set == 2 ? 1.5 : 1.15), body);
				const V3 shirt = set % 2 ? third : white;
				this->c.Area({{-.205, -.40}, {0, -.53}, {.205, -.40}, {.205, -.56}, {.10, -.62}, {0, -.71}, {-.10, -.62}, {-.205, -.56}}, Cloth(shirt, .015), {.02, 0, .25, .01, .02, .2});
				collar(shirt, false); if (set == 0) bow(third, white);
				this->c.Stroke(Curve({{-.225, -.46}, {-.185, -.58}, {0, -.715}, {.185, -.58}, {.225, -.46}}, false), .022, .022, [k = other](double x, double y) { return k * (1.0 + .12 * std::sin((std::abs(x) * 1.4 - y) * 120)); }, small); break; }
			case 4: /* A jacket over a plain round neck, with large beads. */
				front(Cloth(set == 1 ? dark * 1.3 : set == 3 ? other : white, .015), -1.35, round);
				if (this->fine) this->Beads({{-.195, -.46}, {-.125, -.61}, {0, -.675}, {.125, -.61}, {.195, -.46}}, .030, third, set % 2 ? Rgb(0xE0B04A) : white);
				wear(false); break;
			case 5: { /* A printed shirt without a jacket, some with braces. */
				Line p = this->Shoulders(.95, -.01);
				std::erase_if(p, [](const P &q) { return std::abs(q.x) < .165 && q.y > -.7; });
				p.insert(p.begin(), {P{.004, -.70}, P{.13, -.44}, P{.165, -.42}}); p.push_back({-.165, -.42}); p.push_back({-.13, -.44}); p.push_back({-.004, -.70});
				const V3 k = set == 1 ? white * .92 : suit, on = set == 1 ? suit : other; const Colour print = Woven(w, k, on, 1.05);
				this->c.Area(p, print, body);
				if (set == 1 || set == 2) for (double s : {-1.0, 1.0}) this->c.Stroke(Curve({{s * .43, -.50}, {s * .40, -.80}, {s * .33, -1.5}}, false), .034, .034, Cloth(set == 1 ? third : white), {.02, .02, .35, .012, .025, .4});
				this->c.Area({{-.03, -.68}, {.035, -.68}, {.035, -1.5}, {-.03, -1.5}}, print, {.01, 0, .2, .006, .012, .3});
				for (int i = 0; i < 3; i++) this->c.Blob(.002, -.80 - i * .17, .011, .011, Flat(Rgb(0xF4F2EC)), {.008, .1, .4, .006, .01, .5});
				both({{.150, -.335}, {.205, -.385}, {.250, -.560}, {.165, -.655}, {.060, -.585}, {.130, -.475}}, print, sheet); break; }
			case 6: /* A wide lapel, a bright shirt, a striped tie and a handkerchief. */
				front(Cloth(pale, .015), -1.28); tie(third * .8, true); collar(white, false); wear(true);
				this->c.Area({{.475, -.850}, {.480, -.795}, {.515, -.765}, {.535, -.800}, {.565, -.750}, {.600, -.810}, {.605, -.855}}, Woven(W::Dots, third, white, .55), {.015, 0, .3, .006, .01, .5}); break;
			default: /* A soft blouse with a deep neck below a jacket, and a necklace that is seen. */
				front(Cloth(pale, .012), -1.35, low);
				both({{.205, -.40}, {.250, -.44}, {.235, -.62}, {.06, -.90}, {.0, -.90}, {.05, -.77}, {.165, -.55}}, Cloth(Mix(white, other, .30), .012), {.03, 0, .35, .012, .03, .4}, 2);
				if (set % 2 == 0) this->Beads({{-.185, -.455}, {-.11, -.60}, {0, -.660}, {.11, -.60}, {.185, -.455}}, .024, set ? Rgb(0xF4EEE2) : third, set ? Rgb(0xE9DFCB) : Rgb(0xE0B04A));
				else for (int i = 0; i < 3; i++) this->c.Stroke(Curve({{-.175 + i * .008, -.46}, {-.10, -.575 - i * .035}, {0, -.620 - i * .055}, {.10, -.575 - i * .035}, {.175 - i * .008, -.46}}, false), .0075, .0075, Flat(Rgb(0xE0B04A)), {.008, .35, .35, .006, .010, .7});
				wear(false); break;
		}
	}

	/* ---- The head. ---- */

	bool EarsHidden() const { return this->style == 5 || this->style == 6 || this->style == 9 || this->style == 17 || this->style == 18; }
	void Ears()
	{
		if (this->style == 18) return;
		for (double k : {-1.0, 1.0}) {
			const double x = k * (this->cheek + .012), y = .245;
			const V3 s = this->skin * (k > 0 ? .80 : .96), in = Mix(s, this->dark, .45);
			this->c.Area(Curve({{x - k * .04, y + .10}, {x + k * .012, y + .118}, {x + k * .042, y + .085}, {x + k * .040, y + .01}, {x + k * .018, y - .075}, {x - k * .012, y - .115}, {x - k * .04, y - .08}}, true), Flat(s), {.035, .02, .2, .01, .03, .5});
			this->c.Area(Curve({{x - k * .02, y + .072}, {x + k * .010, y + .082}, {x + k * .022, y + .05}, {x + k * .010, y - .02}, {x - k * .012, y - .05}, {x - k * .02, y}}, true), Flat(in), {.02, 0, 0, 0, .01, .2}, .75);
		}
	}

	/** Height of the face towards the viewer. */
	struct Shape { double nose, tip, wings, long_, bridge; };
	double Relief(double x, double y, double in, const Shape &n) const
	{
		constexpr double R = .30;
		const double t = std::clamp(in / R, 0.0, 1.0), ax = std::abs(x), nose = .105 - n.long_;
		double z = R * .92 * std::sqrt(std::max(0.0, 1 - (1 - t) * (1 - t)));
		z += -.034 * Pair(x, y, EYE - .01, EYES + .012, .068, .040) + .016 * Pair(x, y, EYE, EYES, .055, .030);          // Sockets, and the ball in them.
		z += (this->fine ? .007 : .015) * Pair(x, y, .13, EYES + .095, .10, .026) - .010 * Bump(x, y, 0, EYES + .035, .03, .03);
		/* The nose: a ridge that gets higher, its tip and its wings. */
		const double down = std::clamp((EYES + .03 - y) / (EYES + .03 - nose), 0.0, 1.0), stop = Smooth(nose - .035, nose + .015, y);
		z += (.022 + .050 * down) * std::exp(-.5 * std::pow(x / (n.bridge * (1 + .35 * down)), 2)) * stop * Smooth(EYES + .12, EYES + .02, y);
		z += n.tip * Bump(x, y, 0, nose + .012, n.nose * .62, .030) + n.wings * Pair(x, y, n.nose, nose - .002, .017, .019);
		z += .024 * Pair(x, y, .235, .19, .075, .055) - (this->fine ? .004 : .010) * Pair(x, y, .235, .05, .05, .07);      // Cheekbones.
		z += .018 * Bump(x, y, 0, MOUTH, .12, .075) - .006 * Bump(x, y, 0, MOUTH + .058, .010, .022);
		z += .012 * Bump(x, y, 0, MOUTH + .021, .075, .014) + .016 * Bump(x, y, 0, MOUTH - .026, .062, .016) - .014 * Bump(x, y, 0, MOUTH - .062, .062, .014);
		z += .022 * Bump(x, y, 0, this->low + .075, .070, .040);
		if (this->old) z += -.0035 * Bump(ax - .10 - (.10 - y) * .42, y, 0, .035, .010, .055) - .0016 * Bump(y - .60 - .03 * std::cos(x * 9), x, 0, 0, .006, .15) - .0016 * Bump(y - .665 - .03 * std::cos(x * 8), x, 0, 0, .006, .13);
		else z += -.0018 * Bump(ax - .10 - (.10 - y) * .42, y, 0, .04, .013, .045);
		return z;
	}

	void Head()
	{
		/* half width of the nose, how much its tip and wings stick out, how far it goes down, and the width of its ridge */
		static const Shape noses[] = {{.060, .026, .018, .0, .026}, {.076, .034, .025, .006, .034}, {.048, .024, .013, -.018, .020}, {.062, .038, .019, .022, .030}, {.052, .025, .014, .012, .021}, {.086, .028, .027, -.002, .036}, {.056, .040, .014, .018, .024}, {.070, .034, .021, -.014, .028}};
		Shape n = noses[this->Get(FacePart::Nose)];
		if (this->fine) { n.nose *= .90; n.tip *= .88; n.bridge *= .90; }
		const double scale = 2.0 / this->w / ZOOM, nose = .105 - n.long_;
		const int x0 = static_cast<int>(this->w / 2.0 - .46 / scale), nx = static_cast<int>(.92 / scale) + 2, y0 = static_cast<int>((this->h * scale / 2 + UP - .92) / scale), ny = static_cast<int>(1.22 / scale) + 2;
		auto X = [&](int i) { return (x0 + i + .5 - this->w / 2.0) * scale; };
		auto Y = [&](int j) { return (this->h / 2.0 - (y0 + j) - .5) * scale + UP; };
		std::vector<double> z(static_cast<size_t>(nx) * ny), out(z.size());
		for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) { out[j * nx + i] = Edge(this->face, X(i), Y(j)); }
		/* The distance to the edge has a crease in the middle. Blurred, the face is round there. */
		std::vector<double> deep = out, other(out.size());
		for (int pass = 0, r = std::max(1, static_cast<int>(std::lround(.030 / scale))); pass < 4; pass++) {
			const bool flat = pass % 2 == 0; const int lines = flat ? ny : nx, n1 = flat ? nx : ny, step = flat ? 1 : nx, next = flat ? nx : 1;
			for (int l = 0; l < lines; l++) {
				auto at = [&](int i) { return deep[static_cast<size_t>(l) * next + static_cast<size_t>(std::clamp(i, 0, n1 - 1)) * step]; };
				double sum = 0; for (int i = -r; i <= r; i++) sum += at(i);
				for (int i = 0; i < n1; i++) { other[static_cast<size_t>(l) * next + static_cast<size_t>(i) * step] = sum / (2 * r + 1); sum += at(i + r + 1) - at(i - r); }
			}
			deep.swap(other);
		}
		for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) if (out[j * nx + i] < scale * 2) { const double d = -out[j * nx + i]; z[j * nx + i] = this->Relief(X(i), Y(j), std::max(0.0, d + (-deep[j * nx + i] - d) * Smooth(.02, .08, d)), n); }
		const int mouth = this->Get(FacePart::Mouth), beard = this->Get(FacePart::Beard);
		std::vector<V3> look(z.size());
		for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) {
			if (out[j * nx + i] > scale * 2) continue;
			auto at = [&](int u, int v) { return z[std::clamp(v, 0, ny - 1) * nx + std::clamp(u, 0, nx - 1)]; };
			const double x = X(i), y = Y(j), ax = std::abs(x);
			const Lit lit = Light((at(i + 1, j) - at(i - 1, j)) / (2 * scale), (at(i, j - 1) - at(i, j + 1)) / (2 * scale));
			/* What stands between here and the light: the nose, and the brow. */
			double hidden = 0;
			for (int k = 1; k <= 14; k++) { const double go = k * .0095; hidden = std::max(hidden, (at(i - static_cast<int>(std::lround(go * .70 / scale)), j - static_cast<int>(std::lround(go * .71 / scale))) - at(i, j) - go * 1.10) / (.010 + go * .10)); }
			double f = lit.body * (1 - .30 * std::clamp(hidden, 0.0, 1.0));
			f *= 1 - .20 * Smooth(-.05, .0, out[j * nx + i]) * Smooth(-.1, .3, x);
			V3 k = this->skin;
			/* Blood below the skin: cheeks, nose and chin. */
			const V3 rose{k.x * 1.02, k.y * .74, k.z * .70};
			k = Mix(k, rose, std::min(.55, .42 * Pair(x, y, .215, .13, .085, .06) + .35 * Bump(x, y, 0, nose + .01, .055, .035) + .12 * Bump(x, y, 0, this->low + .06, .08, .04)));
			k = Mix(k, this->dark, .16 * Pair(x, y, EYE, EYES + .035, .07, .025) + (this->old ? .16 : .09) * Pair(x, y, EYE - .02, EYES - .055, .055, .014));
			if (this->old) k = k * (1 - .10 * Bump(ax - .235 - .01, y - EYES, 0, 0, .012, .03));
			k = k * (1 + .014 * Rough(x * 85, y * 85));
			this->Mouth(mouth, x, y, k);
			k = this->Beard(beard, x, y, -out[j * nx + i], k);
			const double cold = 1 - f;
			look[j * nx + i] = V3{k.x * std::pow(f, .88), k.y * f, k.z * std::pow(f, 1.05) * (1 + .05 * std::max(0.0, cold))} + V3{1, .97, .92} * (lit.shine * (this->fine ? .035 : .045) * (1 + 1.2 * Smooth(.30, .08, Bright(this->skin))));
		}
		this->c.Put([&](double x, double y) { return out[std::clamp(static_cast<int>(std::lround(this->h / 2.0 - (y - UP) / scale - .5)) - y0, 0, ny - 1) * nx + std::clamp(static_cast<int>(std::lround(x / scale + this->w / 2.0 - .5)) - x0, 0, nx - 1)]; }, -this->cheek, this->cheek, this->low, .86,
			[&](double x, double y) { return look[std::clamp(static_cast<int>(std::lround(this->h / 2.0 - (y - UP) / scale - .5)) - y0, 0, ny - 1) * nx + std::clamp(static_cast<int>(std::lround(x / scale + this->w / 2.0 - .5)) - x0, 0, nx - 1)]; }, {.01, 0, .30, .02, .05, 0});
		/* Nostrils, and the shade below the wings. */
		for (double s : {-1.0, 1.0}) {
			this->c.Blob(s * n.nose * .52, nose - .021, n.nose * .27, .0075, Flat(this->dark * .45), FLAT, s * .30, .75);
			this->c.Stroke(Curve({{s * n.nose * 1.22, nose + .022}, {s * n.nose * 1.36, nose - .002}, {s * n.nose * 1.10, nose - .021}}, false), .002, .002, Flat(this->dark), FLAT, .45, .0045);
		}
		/* The line of the mouth. */
		static const double shapes[][3] = {{.114, .012, 0}, {.128, .026, 0}, {.108, .014, 0}, {.112, -.007, 0}, {.114, .020, 0}, {.122, .017, .015}, {.140, .034, 0}, {.088, .004, 0}};
		const auto &m = shapes[mouth];
		const V3 dim = Mix(this->dark, Rgb(0x3A1210), .55) * .8;
		this->c.Stroke(Curve({{-m[0], MOUTH + m[1] - m[2]}, {-m[0] * .5, MOUTH + m[1] * .1}, {-.012, MOUTH + .001}, {0, MOUTH - .002}, {.012, MOUTH + .001}, {m[0] * .5, MOUTH + m[1] * .1}, {m[0], MOUTH + m[1] + m[2]}}, false), .0025, .0025, Flat(dim), FLAT, .85, .0050);
		for (double s : {-1.0, 1.0}) this->c.Blob(s * (m[0] + .006), MOUTH + m[1] + s * m[2], .011, .009, Flat(this->dark), {.01, 0, 0, 0, .01, 0}, 0, .28);
	}

	/** Colours the lips. */
	void Mouth(int kind, double x, double y, V3 &k) const
	{
		static const double full[] = {.8, .85, 1.12, .75, 1.10, .85, .9, 1.0};
		static const double wide[] = {.112, .126, .107, .110, .113, .120, .138, .087}, rise[] = {.012, .026, .014, -.007, .020, .017, .034, .004};
		const double q = std::abs(x) / wide[kind];
		if (q >= 1) return;
		const double lip = MOUTH + rise[kind] * q * q + (kind == 5 ? .015 * x / .120 * q : 0), f = full[kind] * (this->fine ? 1.08 : .92);
		const double top = lip + f * .036 * (1 - std::pow(q, 1.7)) * (1 - .20 * std::exp(-std::pow(x / .012, 2))), bottom = lip - f * .047 * std::pow(1 - q * q, .75);
		const double in = std::min(top - y, y - bottom);
		if (in < -.006) return;
		V3 lips{this->skin.x * .86, this->skin.y * .56, this->skin.z * .55};
		if (kind == 2) lips = Mix(lips, Rgb(0xC4202F), .82);
		if (kind == 4) lips = Mix(lips, Rgb(0x8A1C55), .80);
		if (y > lip) lips = lips * .82;
		k = Mix(k, lips, Smooth(-.006, .006, in) * (this->fine ? .92 : .68));
	}

	/** Hair on the skin: `in` is how far from the edge of the face. */
	V3 Beard(int kind, double x, double y, double in, V3 k) const
	{
		const double ax = std::abs(x), wave = .010 * Rough(x * 26, 2);
		if (kind == 0) return k;
		if (kind == 1) { /* Freckles. */
			const double gx = std::floor(x * 52), gy = std::floor(y * 52), r = Hash(gx * 3.1 + gy * 17.7), u = x * 52 - gx - .3 - .4 * Hash(gx + gy * 5), v = y * 52 - gy - .3 - .4 * Hash(gx * 7 + gy);
			return Mix(k, this->dark, (r > .52 ? .42 : 0) * std::exp(-(u * u + v * v) * 24) * std::min(1.0, 1.3 * Pair(x, y, .17, .15, .10, .05)));
		}
		/* From the ears along the jaw. The mouth and what lies above the cheeks stay free. */
		const double line = .175 - .255 * std::sqrt(std::max(0.0, this->cheek - ax) / this->cheek), jawed = Smooth(line + .022 + wave, line - .022 + wave, y);
		const double lips = Smooth(.95, 1.25, std::hypot(x / .128, (y - MOUTH + .004) / .040));
		const double arch = MOUTH + .062 - .30 * ax * ax / .13, moustache = Smooth(.152, .130, ax) * Smooth(arch + .012, arch - .004, y) * Smooth(MOUTH + .012 - .16 * ax, MOUTH + .028 - .16 * ax, y);
		const double soul = Bump(x, y, 0, MOUTH - .068, .022, .020), chin = Smooth(.166, .130, ax + std::max(0.0, y + .06) * .1) * Smooth(MOUTH - .045, MOUTH - .085, y);
		double much = 0;
		switch (kind) {
			case 2: much = .34 * std::max(jawed * lips, moustache); break;
			case 3: much = moustache; break;
			case 4: much = .80 * std::max(moustache, soul); break;
			case 5: much = .80 * std::max(jawed * lips, moustache); break;
			case 6: much = std::max(jawed * lips, moustache); break;
			case 7: much = .95 * std::max({moustache * .9, chin, soul}); break;
			default: much = .97 * std::max(moustache * .95, jawed * lips * Smooth(.105, .150, ax + .25 * std::max(0.0, y + .10))); break; // Whiskers, with a free chin.
		}
		if (much <= 0) return k;
		const double hairs = Rough(x * 150 + y * 34 * (x > 0 ? 1 : -1), y * 46), fine_ = Rough(x * 330, y * 210);
		const V3 h = this->beard * (1 + .30 * hairs + .10 * fine_) + V3{.006, .005, .004};
		return Mix(k, h, std::clamp(much * (1 + .10 * fine_), 0.0, 1.0) * (kind >= 5 ? .94 : 1) * Smooth(-.01, .012, in + .012));
	}

	/** What hangs or sticks out beyond the face. */
	void LongBeard(int kind)
	{
		const V3 h = this->beard;
		const Colour hairs = [h](double x, double y) { return h * ((1 + .30 * Rough(x * 90 + 6 * std::sin(y * 9), y * 7) + .12 * Rough(x * 260, y * 30)) * (1 - .22 * Smooth(0, .3, x))) + V3{.006, .005, .004}; };
		const Clay soft{.07, .01, .40, .025, .05, .5};
		const double l = this->low;
		if (kind == 6) this->c.Area(Curve(Mirrored({{0, -.092}, {.12, -.075}, {this->jaw * .66, -.045}, {this->jaw * .90, -.005}, {this->jaw + .020, -.045}, {this->jaw + .030, -.13}, {this->jaw * .95, l - .05}, {.16, l - .25}, {.05, l - .33}, {0, l - .34}}), true), hairs, soft);
		if (kind == 7) this->c.Area(Curve(Mirrored({{0, -.100}, {.07, -.105}, {.125, -.10}, {.120, l + .02}, {.07, l - .08}, {.020, l - .17}, {0, l - .18}}), true), hairs, soft);
		if (kind == 3) for (double k : {-1.0, 1.0}) this->c.Stroke(Curve({{k * .006, MOUTH + .042}, {k * .070, MOUTH + .034}, {k * .140, MOUTH + .012}, {k * .200, MOUTH + .032}, {k * .222, MOUTH + .080}, {k * .196, MOUTH + .104}, {k * .178, MOUTH + .084}}, false), .021, .0035, hairs, {.02, .01, .35, .010, .02, .5}, 1, .016);
	}

	void Eyes(int kind)
	{
		static const uint32_t irises[] = {0x4B3324, 0x5C7E98, 0x64795C, 0x7A5E38, 0x6C7A84, 0x2F221B};
		const V3 iris = Rgb(irises[kind % 6]);
		const bool narrow = kind >= 6;
		const double wide = this->fine ? .075 : .071, up = narrow ? .0250 : .0305, down = narrow ? .0165 : .0195;
		for (double k : {-1.0, 1.0}) {
			/* From the inner corner to the outer one, which is a bit higher. */
			auto at = [&](double u, double v) { return P{k * (EYE + u * wide), EYES + v + .004 * u}; };
			Line top, bottom;
			for (int i = 0; i <= 14; i++) { const double u = -1 + i / 7.0; top.push_back(at(u, up * std::pow(std::max(0.0, 1 - std::pow(std::abs(u + .10 * (1 - u * u)), 2.3)), .80))); bottom.push_back(at(u, -down * std::pow(std::max(0.0, 1 - std::pow(std::abs(u - .16 * (1 - u * u)), 2.2)), .85))); }
			Line all = top; for (size_t i = bottom.size() - 1; i-- > 1;) all.push_back(bottom[i]);
			const double x = k * (EYE - .002), y = EYES + .0045, r = .0295;
			const V3 white = Mix(Rgb(0xE9E4DC), this->skin, .10), d = this->dark;
			this->c.Area(all, [=](double u, double v) {
				const double q = std::hypot(u - x, v - y) / r;
				V3 p = white * (1 - .22 * Smooth(.3, 1, std::abs(u - x) / wide));
				if (q < 1.12) { const double a = std::atan2(v - y, u - x); V3 e = iris * ((.80 + .45 * Smooth(.2, -1, (v - y) / r)) * (1 + .16 * Rough(a * 9))); e = Mix(e, iris * .30, Smooth(.78, 1.0, q)); e = Mix(Rgb(0x0B0908), e, Smooth(.36, .48, q)); p = Mix(e, p, Smooth(.94, 1.10, q)); }
				return p * (1 - .48 * Smooth(up * .10, up * 1.0, v - EYES));  // The shade of the lid.
			}, FLAT);
			this->c.Blob(x - .0085, y + .0090, .0050, .0050, Flat({1, 1, 1}), FLAT, 0, .90);
			const V3 ink = Mix(d, Rgb(0x17100E), .72);
			this->c.Stroke(top, .0022, this->fine ? .0050 : .0032, Flat(ink), FLAT, .92, this->fine ? .0058 : .0045);
			if (this->fine) this->c.Stroke({at(.86, up * .42), at(1.10, up * .62)}, .0040, .0012, Flat(ink), FLAT, .85);
			this->c.Stroke(bottom, .0012, .0022, Flat(d), FLAT, .50, .0022);
			this->c.Blob(k * (EYE - wide * .93), EYES - .003, .0060, .0050, Flat(Mix(this->skin, Rgb(0xB56A5E), .5)), FLAT, 0, .7);
			/* The fold of the lid. */
			Line fold; for (int i = 1; i <= 13; i++) { const double u = -1 + i / 7.0; fold.push_back(at(u * 1.02, up * (narrow ? 1.18 : 1.50) * std::pow(std::max(0.0, 1 - std::pow(std::abs(u), 2.4)), .7) + .006)); }
			this->c.Stroke(fold, .0010, .0020, Flat(d), FLAT, .55, .0030);
			if (this->old) { this->c.Stroke(Curve({at(-.7, -down - .022), at(0, -down - .032), at(.8, -down - .020)}, false), .001, .001, Flat(d), FLAT, .30, .0028); for (int i = 0; i < 2; i++) this->c.Stroke({at(1.32, .012 - i * .020), at(1.72, .020 - i * .036)}, .0020, .0006, Flat(d), FLAT, .30); }
		}
	}

	void Brows(int kind)
	{
		/* Heights of the inner end, the arch and the outer end above the eyes, and the width. */
		static const double all[][4] = {{.071, .088, .070, .0145}, {.066, .084, .060, .0255}, {.078, .110, .074, .0095}, {.072, .080, .072, .0170}, {.066, .088, .072, .0150}, {.080, .088, .054, .0190}};
		const auto &q = all[kind];
		const V3 h = Mix(this->beard, this->dark, Bright(this->beard) > .22 ? .55 : .20) * .85;
		const double r = q[3] * (this->fine ? .62 : .92);
		for (double k : {-1.0, 1.0}) {
			const double raised = kind == 4 && k > 0 ? .022 : 0; // One of the two asks a question.
			const Line p = Curve({{k * .078, EYES + q[0] + raised * .4}, {k * .125, EYES + (q[0] + q[1]) / 2 + .003 + raised}, {k * .190, EYES + q[1] + raised * 1.2}, {k * .248, EYES + q[2] + raised * .8}}, false);
			this->c.Stroke(p, r * .75, r * .22, [=](double x, double y) { return h * (1 + .28 * Rough(x * 190 - k * y * 150, y * 60)); }, {.012, 0, 0, 0, .01, .1}, .88, r);
		}
	}

	/* ---- Hair. ---- */

	/** Strands: `across` counts from one to the next, and a soft band of light lies where `along` is 0. */
	Colour Strands(std::function<P(double, double)> flow, double shine = 1) const
	{
		const V3 h = this->hair;
		return [h, flow, shine](double x, double y) {
			const P q = flow(x, y);
			const double wide = Rough(q.x * 14, q.y * 1.5), thin = Rough(q.x * 52, q.y * 3), band = std::exp(-std::pow((q.y + .05 * wide) / .16, 2));
			const double f = (1 + .20 * wide + .20 * thin) * (1 - .22 * Smooth(0, .5, x));
			return h * f + Mix(h, {.60, .56, .52}, .25) * (band * shine * (.16 + .12 * thin));
		};
	}
	/** Hair that goes from a place outwards. */
	static P Round(double x, double y, double cx, double cy, double shine) { return {std::atan2(y - cy, x - cx) * 1.1, std::hypot(x - cx, y - cy) - shine}; }
	Colour From(double cx, double cy, double at, double shine = 1) const { return this->Strands([=](double x, double y) { return Round(x, y, cx, cy, at); }, shine); }
	Colour Down(double lean = 0, double band = .62, double shine = 1) const { return this->Strands([=](double x, double y) { return P{x * 1.2 + lean * y + .05 * std::sin(y * 5), y - band + .5 * x * x}; }, shine); }
	Colour Curls(double size) const { const V3 h = this->hair; return [h, size](double x, double y) { const double a = Rough(x * size, y * size), b = Rough(x * size * 2.3 + 5, y * size * 2.3); return h * (1 + .20 * a + .22 * b) * (1 - .25 * Smooth(0, .5, x) + .12 * Smooth(.6, 1, y)) + V3{.006, .005, .005} * std::max(0.0, a + b); }; }

	void HairBehind()
	{
		const Clay clay{.12, .01, .35, .03, .07, .5};
		switch (this->style) {
			case 5: this->c.Area(Curve(this->Fit(Mirrored({{0, .90}, {.30, .82}, {.435, .50}, {.450, .10}, {.455, -.30}, {.43, -.66}, {.33, -.80}, {0, -.7}})), true), this->Down(), clay); break;
			case 6: this->c.Area(Curve(this->Fit(Mirrored({{0, .91}, {.32, .82}, {.455, .50}, {.475, .15}, {.455, -.12}, {.38, -.22}, {0, -.15}})), true), this->Down(), clay); break;
			case 7: this->c.Blob(0, .985, .165, .140, this->Strands([](double x, double y) { return P{std::hypot(x, (y - .96) * 1.2) * 5, x * .6}; }), clay); break;
			case 8: this->c.Area(Curve(this->Fit({{.05, .84}, {.22, 1.02}, {.44, .96}, {.58, .66}, {.60, .20}, {.56, -.30}, {.45, -.62}, {.42, -.20}, {.40, .30}, {.30, .70}}), true), this->Down(.2, -.2), clay); break;
			case 9: this->c.Area(Curve(this->Fit(Mirrored({{0, .92}, {.33, .84}, {.47, .52}, {.465, .24}, {.51, .0}, {.48, -.22}, {.535, -.44}, {.44, -.62}, {.25, -.60}, {0, -.5}})), true), this->Strands([](double x, double y) { return P{x * 1.2 + .06 * std::sin(y * 15), y - .1}; }), clay); break;
			case 11: this->c.Area(Curve(this->Fit(Mirrored({{0, 1.09}, {.28, 1.03}, {.49, .85}, {.565, .57}, {.53, .30}, {.42, .14}, {0, .1}})), true, 9), this->Curls(58), {.18, 0, .3, .03, .07, .6}); break;
			case 12:
				for (int i = 0; i < 5; i++) for (double k : {-1.0, 1.0}) { /* Thick locks, with gold. */
				const double x = k * (.27 + i * .055), end = -.62 + i * .075; const V3 h = this->hair * (k > 0 ? .85 : 1);
				this->c.Stroke(Curve({{x * .8, .62}, {x * 1.02, .25}, {x * 1.06, -.15}, {x * 1.10, end}}, false), .034, .026, [h, x](double u, double v) { return h * (1.05 + .30 * std::sin(v * 85 + (u - x) * 55)) + V3{.008, .007, .006}; }, {.035, .02, .4, .015, .03, .6});
				if (i % 2 == 0) this->c.Stroke({{x * 1.095, end + .09}, {x * 1.09, end + .14}}, .032, .032, Flat(Rgb(0xE0B04A)), {.02, .4, .3, .008, .012, .7});
				}
				break;
			case 17:
				for (double k : {-1.0, 1.0}) this->c.Blob(k * .285, .945, .145, .130, this->Strands([k](double x, double y) { return P{std::hypot(x - k * .285, y - .93) * 5, x * .5}; }), clay);
				this->c.Area(Curve(this->Fit(Mirrored({{0, .91}, {.32, .83}, {.455, .50}, {.465, .10}, {.475, -.20}, {.44, -.46}, {.30, -.52}, {0, -.4}})), true), this->Down(), clay); break;
			case 18: this->c.Area(Curve(this->Fit(Mirrored({{0, .94}, {.27, .89}, {.42, .66}, {.455, .30}, {.43, -.12}, {.52, -.50}, {.66, -.72}, {0, -.9}})), true), Cloth(this->Scarf() * .8, .02), clay); break;
			default: break;
		}
	}
	V3 Scarf() const { return Against(this->outfit * 3 + 1, this->Wall(), this->skin) * .85; }

	/** A lock of another colour, that goes outwards from a place. */
	Colour Streak(Colour c, double cx, double cy, double angle) const
	{
		const V3 k = Bright(this->hair) > .25 ? this->hair * .22 : Rgb(0xE6E1D8);
		return [=](double x, double y) { return Mix(c(x, y), k * (1 + .18 * Rough(std::atan2(y - cy, x - cx) * 60)), .92 * Smooth(.17, .11, std::abs(std::atan2(y - cy, x - cx) - angle))); };
	}

	/** Over the head from the left ear to the right ear, then back along `line` over the forehead, from right to left. */
	void Cap(double high, double side, double ear, const Line &line, const Colour &col, const Clay &clay, int steps = 7)
	{
		Line p = {{-.374 - side, ear}, {-.384 - side, .50}, {-.325 - side, .715 + high * .4}, {-.19, .845 + high}, {0, .878 + high}, {.19, .845 + high}, {.325 + side, .715 + high * .4}, {.384 + side, .50}, {.374 + side, ear}};
		p.insert(p.end(), line.begin(), line.end());
		this->c.Area(Curve(this->Fit(p), true, steps), col, clay);
	}
	/** Hair so short that the skin shows, at the sides. */
	void Faded(double from, double to, double much)
	{
		const V3 h = Mix(this->style == 13 ? this->beard : this->hair, this->skin, .25);
		for (double k : {-1.0, 1.0}) this->c.Area(Curve(this->Fit({{k * .300, .70}, {k * .372, .58}, {k * .386, .40}, {k * .378, to}, {k * .360, to + .01}, {k * .343, .40}, {k * .315, from}}), true), [=](double x, double y) { return h * ((1 + .20 * Rough(x * 170, y * 170)) * (x > 0 ? .80 : 1)); }, {.03, 0, 0, 0, .02, .2}, much);
	}

	void HairFront()
	{
		const Clay clay{.085, .012, .42, .020, .045, .55}, lock{.055, .010, .20, .010, .045, .34};
		switch (this->style) {
			case 0: /* Short, parted at a side. */
				this->Faded(.62, .20, .92);
				this->Cap(.035, .004, .42, {{.345, .50}, {.318, .60}, {.24, .665}, {.08, .690}, {-.08, .725}, {-.185, .765}, {-.27, .690}, {-.325, .60}, {-.345, .50}}, this->From(-.22, .60, .22), clay);
				this->c.Stroke(Curve(this->Fit({{-.190, .762}, {-.175, .81}, {-.13, .862}}), false), .002, .001, Flat(this->hair * .35), FLAT, .6, .004); break;
			case 1: /* Combed back. */ this->Faded(.62, .22, .92); this->Cap(.030, .002, .44, {{.345, .52}, {.315, .645}, {.21, .715}, {.10, .705}, {0, .700}, {-.10, .705}, {-.21, .715}, {-.315, .645}, {-.345, .52}}, this->Streak(this->From(0, .22, .56), 0, .22, 1.98), clay); break;
			case 2: /* Short curls. */ this->Faded(.60, .22, .95); this->Cap(.120, .035, .44, {{.345, .53}, {.31, .635}, {.20, .680}, {.09, .668}, {0, .682}, {-.10, .665}, {-.21, .682}, {-.31, .635}, {-.345, .53}}, this->Curls(44), {.09, .005, .4, .02, .04, .6}, 5); break;
			case 3: /* Only at the sides, and as wild as it likes. */
				this->Faded(.56, .19, .80);
				for (double k : {-1.0, 1.0}) {
					Line p; for (int i = 0; i < 46; i++) { const double t = 2 * Pi * (i + .7 * (Hash(i * 2.9) - .5)) / 46, away = Smooth(-.5, .4, std::cos(t)), r = 1 + away * (i % 2 ? .02 + .24 * Hash(i * 1.3 + k) : -.04); p.push_back({k * (.418 + .108 * std::cos(t) * r), .440 + .195 * std::sin(t) * r + .03 * away}); }
					this->c.Area(Curve(this->Fit(p), true, 3), this->Strands([k](double x, double y) { const P q = Round(x, y, k * .28, .38, .16); return P{q.x * .55 + .10 * std::sin(q.y * 16), q.y}; }, .6), {.08, .01, .30, .015, .03, .5});
				} break;
			case 4: break; /* Shaved. */
			case 5: /* Long, parted in the middle. */ this->Cap(.040, .045, -.52, {{.385, -.56}, {.352, -.30}, {.345, .10}, {.322, .42}, {.225, .610}, {.09, .735}, {0, .800}, {-.09, .735}, {-.225, .610}, {-.322, .42}, {-.345, .10}, {-.352, -.30}, {-.385, -.56}}, this->Strands([](double x, double y) { const double q = std::abs(x); return P{q * 1.5 + (y - .8) * .55 * Smooth(.35, .8, y), y - .60 + .6 * q * q}; }), lock); break;
			case 6: /* A bob with a straight fringe. */ this->Cap(.050, .045, .02, {{.375, -.02}, {.362, .20}, {.345, .43}, {.290, .486}, {.15, .492}, {0, .495}, {-.15, .492}, {-.290, .486}, {-.345, .43}, {-.360, .20}, {-.375, -.02}}, this->Strands([](double x, double y) { const double q = std::abs(x); return P{q * 1.4 - (y - .8) * .8 * q, y - .70 + .6 * x * x}; }), clay); break;
			case 7: case 8: /* Combed back, into a knot or a tail. */ this->Cap(.022, -.002, .30, {{.362, .32}, {.345, .50}, {.285, .640}, {.16, .720}, {.0, .738}, {-.16, .720}, {-.285, .640}, {-.345, .50}, {-.362, .32}}, this->From(this->style == 7 ? 0 : .10, .10, .68), clay); break;
			case 9: /* Waves on the shoulders. */ this->Cap(.055, .065, -.34, {{.425, -.40}, {.372, -.20}, {.392, .0}, {.352, .18}, {.352, .38}, {.262, .570}, {.08, .690}, {-.09, .790}, {-.215, .640}, {-.335, .45}, {-.352, .20}, {-.392, .0}, {-.372, -.20}, {-.425, -.40}}, this->Strands([](double x, double y) { const double q = std::abs(x + .09); return P{q * 1.4 + .05 * std::sin(y * 15 + 1) + (y - .8) * .5 * Smooth(.35, .8, y), y - .62 + .6 * x * x}; }), lock); break;
			case 10: /* Longer on top, short at the sides. */ this->Faded(.62, .22, .80); this->c.Area(Curve(this->Fit({{-.325, .615}, {-.385, .790}, {-.32, .985}, {-.10, 1.095}, {.15, 1.085}, {.32, .970}, {.372, .76}, {.325, .610}, {.24, .690}, {.08, .715}, {-.10, .700}, {-.24, .670}}), true), this->Strands([](double x, double y) { return P{x * 1.1 - (y - .7) * .9, y - .95 + .5 * x * x}; }), clay); break;
			case 11: /* Natural and round. */ this->Cap(.170, .110, .28, {{.355, .34}, {.340, .50}, {.275, .625}, {.14, .680}, {0, .690}, {-.14, .680}, {-.275, .625}, {-.340, .50}, {-.355, .34}}, this->Curls(58), {.10, 0, .4, .02, .045, .55}); break;
			case 12: /* Fine braids, combed back. */ this->Cap(.022, .004, .28, {{.362, .30}, {.345, .50}, {.285, .640}, {.16, .715}, {0, .730}, {-.16, .715}, {-.285, .640}, {-.345, .50}, {-.362, .30}}, [this](double x, double y) { const double t = std::atan2(y - .15, x) * 13, q = std::abs(std::remainder(t, 1.0)) * 2, r = std::hypot(x, y - .15); return this->hair * ((1.35 - 1.05 * std::pow(q, 3)) * (1 + .22 * std::sin(r * 210 + std::round(t) * 2))) + V3{.008, .007, .006}; }, clay); break;
			case 13: /* A crest over the middle, very short beside it. */
				this->Faded(.62, .22, .86); this->Cap(.004, -.002, .48, {{.340, .56}, {.300, .665}, {.19, .705}, {0, .712}, {-.19, .705}, {-.300, .665}, {-.340, .56}}, [this](double x, double y) { return Mix(this->beard, this->skin, .38) * (1 + .22 * Rough(x * 170, y * 170)); }, {.09, 0, .05, .01, .02, .4});
				this->c.Area(Curve(this->Fit({{-.125, .690}, {-.165, .84}, {-.150, 1.00}, {-.04, 1.105}, {.08, 1.095}, {.165, .98}, {.160, .82}, {.115, .690}, {0, .665}}), true), this->Strands([](double x, double y) { return P{x * 1.6 + (y - .7) * .35, y - .92}; }), clay); break;
			case 14: /* Short and soft, over the forehead. */ this->Cap(.040, .014, .20, {{.352, .22}, {.350, .40}, {.300, .555}, {.17, .600}, {.02, .655}, {-.12, .745}, {-.23, .655}, {-.325, .50}, {-.352, .36}, {-.352, .22}}, this->From(-.16, .72, .14), clay); break;
			case 15: /* Cut flat on top. */ this->Faded(.62, .22, .90); this->c.Area(Curve(this->Fit({{-.340, .56}, {-.392, .72}, {-.385, .98}, {-.340, 1.035}, {-.20, 1.045}, {0, 1.048}, {.20, 1.045}, {.340, 1.035}, {.385, .98}, {.392, .72}, {.340, .56}, {.300, .665}, {.19, .700}, {0, .705}, {-.19, .700}, {-.300, .665}}), true, 5), this->Curls(70), {.08, .008, .3, .015, .035, .5}); break;
			case 16: /* Longer, swept to a side. */ this->Cap(.050, .016, .27, {{.360, .30}, {.348, .46}, {.300, .590}, {.18, .640}, {.0, .690}, {-.16, .775}, {-.262, .690}, {-.332, .54}, {-.356, .42}, {-.360, .30}}, this->Streak(this->From(-.20, .66, .20), -.20, .66, .55), clay); break;
			case 17: /* To the shoulders, with a parted fringe. */ this->Cap(.045, .050, -.36, {{.400, -.40}, {.365, -.20}, {.352, .14}, {.345, .38}, {.300, .450}, {.20, .545}, {.08, .640}, {0, .745}, {-.08, .640}, {-.20, .545}, {-.300, .450}, {-.345, .38}, {-.352, .14}, {-.365, -.20}, {-.400, -.40}}, this->Strands([](double x, double y) { const double q = std::abs(x); return P{q * 1.5 + (y - .8) * .7 * Smooth(.3, .8, y), y - .66 + .6 * q * q}; }), lock); break;
			case 18: { /* A headscarf. */
				const V3 k = this->Scarf();
				const V3 trim = Against(this->outfit + 9, k, this->Wall());
				const Colour cloth = [k, trim, this](double x, double y) { return (this->outfit % 2 ? Mix(k, trim, Smooth(.020, .013, std::hypot(std::remainder(x + (static_cast<int>(std::floor(y / .07)) & 1) * .042, .084), y - (std::floor(y / .07) + .5) * .07))) : k) * ((1 - .24 * Smooth(0, .45, x)) * (1 + .07 * Rough((std::abs(x) * .8 + y * .35) * 16, 1) + .02 * Rough(x * 110, y * 110))); };
				this->Cap(.070, .055, -.10, {{.300, -.22}, {.342, .02}, {.350, .32}, {.300, .560}, {.16, .690}, {0, .722}, {-.16, .690}, {-.300, .560}, {-.350, .32}, {-.342, .02}, {-.300, -.22}}, cloth, {.075, .01, .45, .02, .05, .55});
				this->c.Area(Curve(this->Fit({{-.415, .12}, {-.345, .04}, {-.225, this->low + .055}, {0, this->low - .012}, {.225, this->low + .055}, {.345, .04}, {.415, .12}, {.44, -.25}, {.50, -.56}, {.30, -.78}, {.02, -.86}, {-.28, -.74}, {-.50, -.54}, {-.44, -.30}}), true), [cloth](double x, double y) { return cloth(x, y) * ((1 - .06 * Smooth(0, .5, x)) * (1 + .13 * std::sin((y + .55 * x * x - .22 * x) * 34) + .02 * Rough(x * 110, y * 110))); }, {.07, .01, .4, .025, .05, .5}); break; }
			default: { /* A turban. */
				const V3 k = this->Scarf();
				this->Faded(.56, .22, .7);
				this->c.Area(Curve(this->Fit({{-.395, .52}, {-.455, .72}, {-.36, .945}, {-.14, 1.045}, {.14, 1.045}, {.36, .945}, {.455, .72}, {.395, .52}, {.22, .600}, {0, .690}, {-.22, .600}}), true), [k](double x, double y) { const double q = std::abs(x), s = (y - q * .85 + .55 * q * q) * 11, f = s - std::floor(s); return k * ((1 - .22 * Smooth(0, .45, x)) * (.80 + .34 * f * Smooth(1, .90, f) + .02 * Rough(x * 110, y * 110))); }, {.13, .012, .45, .025, .05, .6});
				this->c.Blob(0, .800, .042, .055, Flat(Rgb(0xE0B04A)), {.02, .4, .4, .01, .02, .7}); this->c.Blob(0, .800, .025, .036, Flat(Against(this->outfit + 4, k, this->Wall())), {.03, .5, .2, .004, .01, .8}); break; }
		}
	}

	/** Large round ones, bold ones with raised corners, and gold ones with coloured glass. */
	void Glasses(int kind)
	{
		if (kind == 0) return;
		const V3 frame = kind == 3 ? Rgb(0xD9A83F) : this->outfit % 3 == 0 ? Rgb(0x1E1A19) : Against(this->outfit * 5 + 2, this->skin, this->hair, .40);
		static const uint32_t tints[] = {0xE58A9B, 0xE9A33B, 0x5AA7C7, 0x8E7CC3};
		const V3 glass = kind == 3 ? Rgb(tints[this->outfit % 4]) : V3{.80, .90, 1};
		const Clay rimmed{.010, .16, .32, .012, .018, .7};
		const double y = EYES - .008, thick = kind == 1 ? .0120 : kind == 2 ? .0155 : .0058, wide = kind == 1 ? .112 : kind == 2 ? .118 : .122, high = kind == 1 ? .108 : kind == 2 ? .078 : .098, power = kind == 1 ? 2 : kind == 2 ? 3.2 : 2.7;
		for (double k : {-1.0, 1.0}) {
			const double x = k * (EYE + (kind == 1 ? .004 : .010));
			Line rim;
			for (int i = 0; i < 48; i++) {
				const double t = 2 * Pi * i / 48, co = std::cos(t), si = std::sin(t), r = std::pow(std::pow(std::abs(co), power) + std::pow(std::abs(si), power), -1 / power), out = std::max(0.0, co * k * r);
				double u = wide * r * co, v = high * r * si;
				if (kind == 2) { v += out * out * (si > 0 ? .042 : .016); u += k * out * std::max(0.0, si) * .018; } // The outer corners go up.
				if (kind == 3) u *= 1 + .13 * si;
				rim.push_back({x + u, y + v});
			}
			this->c.Area(rim, [=](double, double v) { return Mix(glass * .8, glass, Smooth(y + high, y - high, v)); }, FLAT, kind == 3 ? .46 : .055);
			this->c.Area({{x - .060, y + high * .80}, {x - .030, y + high * .86}, {x - .070, y - high * .50}, {x - .088, y - high * .20}}, Flat({1, 1, 1}), FLAT, .09);
			rim.push_back(rim.front());
			this->c.Stroke(rim, thick, thick, Flat(frame), rimmed);
			this->c.Stroke({{x + k * wide * .97, y + high * .42}, {k * (this->cheek + .004), y + high * .42 - .004}}, thick, thick * .8, Flat(frame), rimmed);
		}
		const double in = EYE + .006 - wide * .97;
		this->c.Stroke(Curve({{-in, y + high * .30}, {0, y + high * .46}, {in, y + high * .30}}, false), thick * .9, thick * .9, Flat(frame), rimmed);
		if (kind == 3) this->c.Stroke({{-in - .015, y + high * .74}, {in + .015, y + high * .74}}, thick, thick, Flat(frame), rimmed);
	}
};

} // namespace

const char *NameOf(FacePart part)
{
	constexpr const char *names[] = {"Skin", "Head", "Hair", "Colour of the hair", "Eyes", "Eyebrows", "Nose", "Mouth", "Beard and freckles", "Clothes and glasses"};
	return part < FacePart::End ? names[static_cast<int>(part)] : "";
}

std::array<uint8_t, FACE_PARTS> Settled(const std::array<uint8_t, FACE_PARTS> &parts)
{
	std::array<uint8_t, FACE_PARTS> out;
	for (size_t i = 0; i < out.size(); i++) out[i] = static_cast<uint8_t>(parts[i] % FACE_CHOICES[i]);
	/* A large number comes from chance: then most have no beard, fewer than half have glasses, and all goes well together. */
	auto at = [](FacePart p) { return static_cast<size_t>(p); };
	const size_t beard = at(FacePart::Beard), clothes = at(FacePart::Clothes), mouth = at(FacePart::Mouth), colour = at(FacePart::HairColour), eyes = at(FacePart::Eyes);
	const int hair = out[at(FacePart::Hair)], skin = out[at(FacePart::Skin)], v = parts[beard], w = parts[clothes];
	const bool fine = (hair >= 5 && hair <= 9) || hair == 12 || hair == 14 || hair == 17 || hair == 18;
	/* Painted lips belong to long hair here, and the other way round nothing is forced. */
	if (parts[mouth] >= FACE_CHOICES[mouth] && !fine && (out[mouth] == 2 || out[mouth] == 4)) out[mouth] = static_cast<uint8_t>(out[mouth] == 2 ? 0 : 1);
	const bool smooth = fine || out[mouth] == 2 || out[mouth] == 4;
	if (parts[colour] >= FACE_CHOICES[colour] && skin >= 4) { static constexpr uint8_t dark[] = {0, 1, 0, 1, 4, 5, 6, 7, 8, 9}; out[colour] = dark[out[colour]]; }
	if (parts[eyes] >= FACE_CHOICES[eyes] && skin >= 4) out[eyes] = static_cast<uint8_t>(out[eyes] / 6 * 6 + (out[eyes] % 3 == 0 ? 0 : out[eyes] % 3 == 1 ? 5 : 3));
	if (v >= FACE_CHOICES[beard]) out[beard] = static_cast<uint8_t>(v % 9 == 0 ? 1 : smooth || v % 3 == 0 ? 0 : 2 + v / 3 % 7);
	if (w >= FACE_CHOICES[clothes]) {
		/* A deep neck only goes with long hair by chance, and never with a headscarf. */
		int kind = w % 8;
		if (smooth && kind == 6) kind = 7;
		if (!smooth && kind == 7) kind = 1;
		if (hair == 18 && (kind == 4 || kind == 7)) kind = 2;
		out[clothes] = static_cast<uint8_t>(kind + 8 * (w / 8 % 15 < 8 ? 0 : w / 8 % 15 < 10 ? 1 : w / 8 % 15 < 13 ? 2 : 3));
	}
	return out;
}

std::vector<uint8_t> DrawFace(const FaceArt &face) { return Portrait(face).Run(); }

} // namespace rv::art
