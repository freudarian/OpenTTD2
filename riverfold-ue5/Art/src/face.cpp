// Riverfold: draws the faces of company managers: calm people of today in good clothes. The face is a relief with light from one side; hair and clothes are shapes with soft edges. Runs in the game.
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
constexpr double ZOOM = 1.22, UP = .075; ///< What the picture shows.
constexpr Clay FLAT{.01, 0, 0, 0, .01, 0}; ///< Paint, without light of its own.

class Portrait {
public:
	explicit Portrait(const FaceArt &a) : a(a), parts(Settled(a.parts)), w(std::max(16, a.width)), h(std::max(16, a.height)), c(w, h, ZOOM, UP) {}

	std::vector<uint8_t> Run()
	{
		static const uint32_t skins[] = {0xF3D3BC, 0xEBC2A2, 0xDDAA84, 0xC8936B, 0xAD7850, 0x8F5E3F, 0x704730, 0x573628};
		static const uint32_t hairs[] = {0x1C1716, 0x33241D, 0x523726, 0x765036, 0xA9855A, 0xC9AC7C, 0x8E4F2F, 0x5F2F24, 0x85827E, 0xCFCBC4};
		/* half width at the cheeks, at the jaw, at the chin, and the height of the chin */
		static const double heads[][4] = {{.375, .305, .135, -.225}, {.390, .335, .165, -.215}, {.360, .280, .115, -.240}, {.392, .322, .145, -.200}, {.372, .328, .175, -.235}, {.365, .272, .120, -.215}};
		this->style = this->Get(FacePart::Hair);
		const int mouth = this->Get(FacePart::Mouth);
		this->fine = this->Get(FacePart::Beard) < 2 && (mouth == 2 || mouth == 4 || (this->style >= 5 && this->style <= 9) || this->style == 12 || this->style == 14 || this->style == 17 || this->style == 18);
		this->old = this->Get(FacePart::HairColour) >= 8;
		this->skin = Rgb(skins[this->Get(FacePart::Skin)]);
		this->dark = {this->skin.x * .52, this->skin.y * .34, this->skin.z * .30};
		this->hair = Rgb(hairs[this->Get(FacePart::HairColour)]);
		const auto &q = heads[this->Get(FacePart::Head)];
		this->cheek = q[0]; this->jaw = q[1] * (this->fine ? .94 : 1); this->chin = q[2] * (this->fine ? .88 : 1); this->low = q[3];
		this->face = Curve(Mirrored({{0, .855}, {.19, .825}, {.315, .70}, {this->cheek - .008, .50}, {this->cheek, .32}, {this->cheek - .022, .13}, {this->jaw, -.03}, {this->chin + .045, this->low + .055}, {this->chin * .5, this->low + .006}, {0, this->low}}), true, 6);

		this->Back();
		this->HairBehind();
		this->Neck();
		this->c.Lift(.045);
		this->Clothes(this->Get(FacePart::Clothes) % 8);
		this->c.Lift(-.045);
		this->Ears();
		this->Head();
		this->Eyes(this->Get(FacePart::Eyes));
		this->Brows(this->Get(FacePart::Brows));
		this->HairFront();
		this->Glasses(this->Get(FacePart::Clothes) / 8);
		return this->c.Bytes();
	}

private:
	const FaceArt &a;
	std::array<uint8_t, FACE_PARTS> parts;
	int w, h;
	Canvas c;
	V3 skin, dark, hair;
	Line face;
	double cheek = .38, jaw = .31, chin = .14, low = -.22;
	int style = 0;
	bool fine = false, old = false;

	int Get(FacePart p) const { return this->parts[static_cast<size_t>(p)]; }
	/** The hair follows the width of the head. */
	Line Fit(Line p) const { for (P &q : p) q.x *= this->cheek / .375; return p; }
	/** Quiet colours of the company for cloth. */
	static V3 Muted(V3 k, double strong) { const double g = Bright(k); return Mix({g, g, g}, k, strong); }

	void Back()
	{
		const V3 base = Muted(this->a.colours[0], .62) * .62, light = Mix(base * 1.5, {.62, .62, .60}, .34);
		this->c.All([=](double x, double y) {
			const double d = std::hypot((x + .15) * .85, (y - .25) * .8);
			return Mix(light, base * .72, Smooth(.05, 1.45, d));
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

	void Clothes(int kind)
	{
		static const uint32_t suits[] = {0x232B3D, 0x34363B, 0x3D4148, 0x4A5668, 0x2A2C31, 0x9FB4C8, 0x5A5E66, 0x2C3A44};
		const V3 suit = Rgb(suits[kind]), white = Rgb(0xEDEBE6), accent = Muted(this->a.colours[1], .72) * .72;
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
		auto jacket = [&](V3 k, double deep, bool peak) {
			const V3 edge = k * .45;
			for (double s : {1.0, -1.0}) {
				const double n = this->fine ? .92 : 1;
				Line half = Curve({{.200, -.395}, {.32, -.47}, {.55 * n, -.572}, {.80 * n, -.68}, {.93 * n, -.84}, {.985 * n, -1.10}, {1.0 * n, -1.6}}, false);
				half.push_back({-.05, -1.6}); half.push_back({-.03, deep - .02}); half.push_back({.02, deep}); half.push_back({.19, -.86}); half.push_back({.235, -.62});
				for (P &q : half) q.x *= s;
				this->c.Area(half, Cloth(k), {.09, .01, .45, .018, .05, .55});
			}
			line({{.63, -.625}, {.665, -.78}, {.655, -.98}, {.60, -1.25}}, .006, edge, .55);
			line({{.46, -1.10}, {.40, -1.18}, {.39, -1.3}}, .005, edge, .35);
			/* Collar and lapels. */
			both({{.165, -.345}, {.235, -.395}, {.345, -.66}, {.300, -.715}, {.235, -.60}}, Cloth(k * 1.12), sheet, 2);
			if (peak) both({{.245, -.60}, {.305, -.70}, {.455, -.645}, {.440, -.82}, {.29, -1.02}, {.020, deep}, {.150, -.86}}, Cloth(k * 1.17), sheet);
			else both({{.240, -.60}, {.300, -.715}, {.375, -.690}, {.415, -.80}, {.30, -1.0}, {.020, deep}, {.150, -.86}}, Cloth(k * 1.17), sheet);
			line({{.305, -.705}, {.27, -.655}, {.245, -.615}}, .004, edge, .8);
		};
		auto tie = [&](V3 k, bool stripes) {
			this->c.Area({{-.036, -.60}, {.036, -.60}, {.078, -1.05}, {.085, -1.4}, {-.085, -1.4}, {-.078, -1.05}}, [=](double x, double y) { return k * ((stripes && std::sin((x + y) * 62) > .45 ? 1.45 : 1) * (1 + .04 * Rough(x * 120, y * 120)) * (1 - .25 * Smooth(0, .08, x))); }, {.03, .04, .45, .015, .035, .5});
			this->c.Area(Curve({{-.052, -.505}, {.052, -.505}, {.036, -.610}, {-.036, -.610}}, true, 3), Flat(k * 1.08), small);
		};
		const V3 blue = Rgb(0xC3D3E4);
		switch (kind) {
			case 0: /* A dark blue suit with a tie. */ front(Cloth(white, .015), -1.28); tie(accent, false); collar(white, false); jacket(suit, -1.24, false); break;
			case 1: /* A charcoal suit, the shirt open at the neck. */
				front(Cloth(white, .015), -1.28, vee); line({{0, -.70}, {0, -1.2}}, .004, white * .6, .7, false); collar(white, true); jacket(suit, -1.24, false); break;
			case 2: { /* A roll neck under a jacket. */
				const V3 k = Rgb(0x25262A);
				this->c.Area(this->Shoulders(.7), Cloth(k, .06), body); front(Cloth(k, .06), -1.35);
				this->c.Area(Curve({{-.185, -.315}, {0, -.365}, {.185, -.315}, {.215, -.42}, {.215, -.52}, {0, -.585}, {-.215, -.52}, {-.215, -.42}}, true), [k](double x, double y) { return k * (1.25 + .16 * std::sin(x * 150) - .25 * Smooth(0, .2, x) + .02 * Rough(y * 60)); }, {.05, .015, .4, .02, .04, .6});
				jacket(suit * 1.1, -1.24, false); break; }
			case 3: { /* A fine jumper over a shirt. */
				const V3 k = Mix(Muted(this->a.colours[1], .5) * .42, suit, .5);
								this->c.Area(this->Shoulders(.97, .0), Cloth(k, .07), body);
				this->c.Area({{-.205, -.40}, {0, -.53}, {.205, -.40}, {.205, -.56}, {.10, -.62}, {0, -.71}, {-.10, -.62}, {-.205, -.56}}, Cloth(blue, .015), {.02, 0, .25, .01, .02, .2});
				collar(blue, false);
				this->c.Stroke(Curve({{-.225, -.46}, {-.185, -.58}, {0, -.715}, {.185, -.58}, {.225, -.46}}, false), .022, .022, [k](double x, double y) { return k * (1.15 + .12 * std::sin((std::abs(x) * 1.4 - y) * 120)); }, small); break; }
			case 4: /* A jacket over a plain round neck. */
				front(Cloth(Rgb(0xE9E2D8), .015), -1.35, round);
				jacket(Mix(suit, Muted(this->a.colours[1], .5) * .35, .35), -1.24, false); break;
			case 5: { /* A shirt without a jacket. */
				const V3 k = suit;
				Line p = this->Shoulders(.95, -.01);
				std::erase_if(p, [](const P &q) { return std::abs(q.x) < .165 && q.y > -.7; });
				p.insert(p.begin(), {P{.004, -.70}, P{.13, -.44}, P{.165, -.42}}); p.push_back({-.165, -.42}); p.push_back({-.13, -.44}); p.push_back({-.004, -.70});
				this->c.Area(p, Cloth(k, .03), body);
				this->c.Area({{-.03, -.68}, {.035, -.68}, {.035, -1.5}, {-.03, -1.5}}, Cloth(k * 1.04, .02), {.01, 0, .2, .006, .012, .3});
				for (int i = 0; i < 3; i++) this->c.Blob(.002, -.80 - i * .17, .011, .011, Flat(Rgb(0xF4F2EC)), {.008, .1, .4, .006, .01, .5});
				collar(k * 1.08, true); line({{.62, -.61}, {.67, -.80}, {.64, -1.0}, {.60, -1.25}}, .005, k * .45, .4); break; }
			case 6: /* A grey suit with a striped tie and a handkerchief. */
				front(Cloth(blue, .015), -1.28); tie(accent * .85, true); collar(blue, false); jacket(suit, -1.24, true);
				this->c.Area({{.480, -.835}, {.500, -.812}, {.590, -.800}, {.605, -.822}, {.600, -.842}, {.485, -.856}}, Flat(white), {.01, 0, .3, .006, .01, .3}); break;
			default: /* A soft blouse with a deep neck below a jacket, and a thin chain. */
				front(Cloth(Mix(white, accent, .10), .012), -1.35, low);
				both({{.205, -.40}, {.250, -.44}, {.235, -.62}, {.06, -.90}, {.0, -.90}, {.05, -.77}, {.165, -.55}}, Cloth(Mix(white, accent, .06), .012), {.03, 0, .35, .012, .03, .4}, 2);
				this->c.Stroke(Curve({{-.165, -.47}, {-.09, -.60}, {0, -.655}, {.09, -.60}, {.165, -.47}}, false), .0035, .0035, Flat(Rgb(0xC9A45C)), {.004, .3, .3, .006, .008, .4}); this->c.Blob(0, -.668, .012, .014, Flat(Rgb(0xD8B56C)), {.008, .4, .3, .006, .01, .6});
				jacket(suit, -1.24, false); break;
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
		static const Shape noses[] = {{.060, .026, .018, .0, .026}, {.070, .029, .021, .004, .030}, {.053, .022, .015, -.010, .022}, {.060, .030, .018, .014, .027}, {.056, .025, .016, .008, .023}, {.078, .027, .023, .0, .033}, {.055, .031, .015, .010, .025}, {.066, .024, .020, -.006, .028}};
		Shape n = noses[this->Get(FacePart::Nose)];
		if (this->fine) { n.nose *= .90; n.tip *= .88; n.bridge *= .90; }
		const double scale = 2.0 / this->w / ZOOM, nose = .105 - n.long_;
		const int x0 = static_cast<int>(this->w / 2.0 - .46 / scale), nx = static_cast<int>(.92 / scale) + 2, y0 = static_cast<int>((this->h * scale / 2 + UP - .92) / scale), ny = static_cast<int>(1.22 / scale) + 2;
		auto X = [&](int i) { return (x0 + i + .5 - this->w / 2.0) * scale; };
		auto Y = [&](int j) { return (this->h / 2.0 - (y0 + j) - .5) * scale + UP; };
		std::vector<double> z(static_cast<size_t>(nx) * ny), out(z.size());
		for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) { const double d = Edge(this->face, X(i), Y(j)); out[j * nx + i] = d; z[j * nx + i] = d < scale * 2 ? this->Relief(X(i), Y(j), std::max(0.0, -d), n) : 0; }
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
		static const double shapes[][3] = {{.114, .014, 0}, {.124, .021, 0}, {.108, .013, 0}, {.113, .006, 0}, {.112, .018, 0}, {.120, .017, .007}, {.128, .025, 0}, {.104, .009, 0}};
		const auto &m = shapes[mouth];
		const V3 dim = Mix(this->dark, Rgb(0x3A1210), .55) * .8;
		this->c.Stroke(Curve({{-m[0], MOUTH + m[1] - m[2]}, {-m[0] * .5, MOUTH + m[1] * .1}, {-.012, MOUTH + .001}, {0, MOUTH - .002}, {.012, MOUTH + .001}, {m[0] * .5, MOUTH + m[1] * .1}, {m[0], MOUTH + m[1] + m[2]}}, false), .0025, .0025, Flat(dim), FLAT, .85, .0050);
		for (double s : {-1.0, 1.0}) this->c.Blob(s * (m[0] + .006), MOUTH + m[1] + s * m[2], .011, .009, Flat(this->dark), {.01, 0, 0, 0, .01, 0}, 0, .28);
	}

	/** Colours the lips. */
	void Mouth(int kind, double x, double y, V3 &k) const
	{
		static const double full[] = {.8, .85, 1.12, .75, 1.10, .85, .9, 1.0};
		static const double wide[] = {.112, .122, .107, .111, .111, .118, .126, .103}, rise[] = {.014, .021, .013, .006, .018, .017, .025, .009};
		const double q = std::abs(x) / wide[kind];
		if (q >= 1) return;
		const double lip = MOUTH + rise[kind] * q * q, f = full[kind] * (this->fine ? 1.08 : .92);
		const double top = lip + f * .036 * (1 - std::pow(q, 1.7)) * (1 - .20 * std::exp(-std::pow(x / .012, 2))), bottom = lip - f * .047 * std::pow(1 - q * q, .75);
		const double in = std::min(top - y, y - bottom);
		if (in < -.006) return;
		V3 lips{this->skin.x * .86, this->skin.y * .56, this->skin.z * .55};
		if (kind == 2) lips = Mix(lips, Rgb(0xA84B4B), .55);
		if (kind == 4) lips = Mix(lips, Rgb(0x8E2F38), .68);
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
		const double ring = Smooth(.166, .146, ax) * Smooth(.118, .134, ax) * Smooth(MOUTH + .035, MOUTH + .01, y);
		double much = 0;
		switch (kind) {
			case 2: much = .34 * std::max(jawed * lips, moustache); break;
			case 3: much = moustache; break;
			case 4: much = .80 * std::max(moustache, soul); break;
			case 5: much = .80 * std::max(jawed * lips, moustache); break;
			case 6: much = std::max(jawed * lips, moustache); break;
			case 7: much = .95 * std::max({moustache * .9, chin, soul}); break;
			default: much = .95 * std::max({moustache, chin, ring, soul}); break;
		}
		if (much <= 0) return k;
		const double hairs = Rough(x * 150 + y * 34 * (x > 0 ? 1 : -1), y * 46), fine_ = Rough(x * 330, y * 210);
		const V3 h = this->hair * (1 + .30 * hairs + .10 * fine_) + V3{.006, .005, .004};
		return Mix(k, h, std::clamp(much * (1 + .10 * fine_), 0.0, 1.0) * (kind >= 5 ? .94 : 1) * Smooth(-.01, .012, in + .012));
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
		static const double all[][4] = {{.071, .088, .070, .0135}, {.066, .082, .062, .0180}, {.074, .096, .072, .0110}, {.072, .080, .072, .0150}, {.064, .086, .074, .0145}, {.078, .087, .060, .0130}};
		const auto &q = all[kind];
		const V3 h = Mix(this->hair, this->dark, Bright(this->hair) > .22 ? .55 : .20) * .85;
		const double r = q[3] * (this->fine ? .62 : .92);
		for (double k : {-1.0, 1.0}) {
			const Line p = Curve({{k * .078, EYES + q[0]}, {k * .125, EYES + (q[0] + q[1]) / 2 + .003}, {k * .190, EYES + q[1]}, {k * .248, EYES + q[2]}}, false);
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
			case 7: this->c.Blob(0, .16, .30, .34, this->Down(), clay); break;
			case 8: this->c.Area(Curve(this->Fit({{.20, .40}, {.40, .20}, {.44, -.15}, {.47, -.50}, {.40, -.86}, {.30, -.94}, {.26, -.60}, {.22, -.2}}), true), this->Down(.2, -.2), clay); break;
			case 9: this->c.Area(Curve(this->Fit(Mirrored({{0, .92}, {.33, .84}, {.47, .52}, {.465, .24}, {.51, .0}, {.48, -.22}, {.535, -.44}, {.44, -.62}, {.25, -.60}, {0, -.5}})), true), this->Strands([](double x, double y) { return P{x * 1.2 + .06 * std::sin(y * 15), y - .1}; }), clay); break;
			case 11: this->c.Area(Curve(this->Fit(Mirrored({{0, .985}, {.24, .955}, {.42, .80}, {.480, .55}, {.455, .33}, {.38, .20}, {0, .1}})), true, 9), this->Curls(58), {.18, 0, .3, .03, .07, .6}); break;
			case 12: this->c.Area(Curve(this->Fit(Mirrored({{0, .88}, {.30, .80}, {.42, .45}, {.43, .0}, {.47, -.40}, {.42, -.72}, {.28, -.70}, {0, -.4}})), true), this->Strands([](double x, double y) { return P{std::round(x * 20) * .9 + .15 * std::sin(y * 60 + std::round(x * 20)), y}; }, .4), clay); break;
			case 17: this->c.Area(Curve(this->Fit(Mirrored({{0, .91}, {.32, .83}, {.455, .50}, {.465, .10}, {.475, -.20}, {.44, -.46}, {.30, -.52}, {0, -.4}})), true), this->Down(), clay); break;
			case 18: this->c.Area(Curve(this->Fit(Mirrored({{0, .94}, {.27, .89}, {.42, .66}, {.455, .30}, {.43, -.12}, {.52, -.50}, {.66, -.72}, {0, -.9}})), true), Cloth(this->Scarf() * .8, .02), clay); break;
			default: break;
		}
	}
	V3 Scarf() const { return Mix(Muted(this->a.colours[1], .55) * .60, Rgb(0x4B5160), .30); }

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
		const V3 h = Mix(this->hair, this->skin, .25);
		for (double k : {-1.0, 1.0}) this->c.Area(Curve(this->Fit({{k * .300, .70}, {k * .372, .58}, {k * .386, .40}, {k * .378, to}, {k * .360, to + .01}, {k * .343, .40}, {k * .315, from}}), true), [=](double x, double y) { return h * ((1 + .20 * Rough(x * 170, y * 170)) * (x > 0 ? .80 : 1)); }, {.03, 0, 0, 0, .02, .2}, much);
	}

	void HairFront()
	{
		const Clay clay{.085, .012, .42, .020, .045, .55}, close{.07, .008, .25, .010, .025, .45};
		switch (this->style) {
			case 0: /* Short, parted at a side. */
				this->Faded(.62, .20, .92);
				this->Cap(.035, .004, .42, {{.345, .50}, {.318, .60}, {.24, .665}, {.08, .690}, {-.08, .725}, {-.185, .765}, {-.27, .690}, {-.325, .60}, {-.345, .50}}, this->From(-.22, .60, .22), clay);
				this->c.Stroke(Curve(this->Fit({{-.190, .762}, {-.175, .81}, {-.13, .862}}), false), .002, .001, Flat(this->hair * .35), FLAT, .6, .004); break;
			case 1: /* Combed back. */ this->Faded(.62, .22, .92); this->Cap(.030, .002, .44, {{.345, .52}, {.315, .645}, {.21, .715}, {.10, .705}, {0, .700}, {-.10, .705}, {-.21, .715}, {-.315, .645}, {-.345, .52}}, this->From(0, .22, .56), clay); break;
			case 2: /* Short curls. */ this->Faded(.60, .22, .95); this->Cap(.055, .008, .46, {{.345, .53}, {.31, .635}, {.20, .680}, {.09, .668}, {0, .682}, {-.10, .665}, {-.21, .682}, {-.31, .635}, {-.345, .53}}, this->Curls(44), {.09, .005, .4, .02, .04, .6}, 5); break;
			case 3: /* Only at the sides. */ this->Faded(.56, .19, .80); for (double k : {-1.0, 1.0}) this->c.Area(Curve(this->Fit({{k * .345, .600}, {k * .388, .54}, {k * .402, .40}, {k * .388, .25}, {k * .358, .27}, {k * .350, .42}}), true), this->Down(0, .5, .5), close); break;
			case 4: break; /* Shaved. */
			case 5: /* Long, parted in the middle. */ this->Cap(.040, .030, -.10, {{.350, -.12}, {.352, .16}, {.322, .42}, {.225, .610}, {.09, .735}, {0, .800}, {-.09, .735}, {-.225, .610}, {-.322, .42}, {-.352, .16}, {-.350, -.12}}, this->Strands([](double x, double y) { const double q = std::abs(x); return P{q * 1.5 + (y - .8) * .55 * Smooth(.35, .8, y), y - .60 + .6 * q * q}; }), clay); break;
			case 6: /* A bob, parted at a side. */ this->Cap(.050, .045, .02, {{.375, -.02}, {.362, .20}, {.335, .42}, {.235, .585}, {.05, .700}, {-.13, .790}, {-.235, .665}, {-.325, .44}, {-.360, .20}, {-.375, -.02}}, this->Strands([](double x, double y) { const double q = std::abs(x + .13); return P{q * 1.4 + (y - .8) * .6 * Smooth(.35, .8, y), y - .62 + .6 * x * x}; }), clay); break;
			case 7: case 8: /* Combed back, into a knot or a tail. */ this->Cap(.022, -.002, .30, {{.362, .32}, {.345, .50}, {.285, .640}, {.16, .720}, {.0, .738}, {-.16, .720}, {-.285, .640}, {-.345, .50}, {-.362, .32}}, this->From(this->style == 7 ? 0 : .10, .10, .68), clay); break;
			case 9: /* Waves on the shoulders. */ this->Cap(.055, .050, .04, {{.390, .0}, {.352, .18}, {.352, .38}, {.262, .570}, {.08, .690}, {-.09, .790}, {-.215, .640}, {-.335, .45}, {-.352, .22}, {-.390, .0}}, this->Strands([](double x, double y) { const double q = std::abs(x + .09); return P{q * 1.4 + .05 * std::sin(y * 15 + 1) + (y - .8) * .5 * Smooth(.35, .8, y), y - .62 + .6 * x * x}; }), clay); break;
			case 10: /* Longer on top, short at the sides. */ this->Faded(.62, .22, .80); this->c.Area(Curve(this->Fit({{-.325, .615}, {-.355, .735}, {-.27, .885}, {-.08, .965}, {.14, .960}, {.29, .875}, {.350, .73}, {.325, .610}, {.24, .690}, {.08, .715}, {-.10, .700}, {-.24, .670}}), true), this->Strands([](double x, double y) { return P{x * 1.1 - (y - .7) * .9, y - .86 + .5 * x * x}; }), clay); break;
			case 11: /* Natural and round. */ this->Cap(.075, .025, .30, {{.355, .34}, {.340, .50}, {.275, .625}, {.14, .680}, {0, .690}, {-.14, .680}, {-.275, .625}, {-.340, .50}, {-.355, .34}}, this->Curls(58), {.10, 0, .4, .02, .045, .55}); break;
			case 12: /* Fine braids, combed back. */ this->Cap(.022, .004, .28, {{.362, .30}, {.345, .50}, {.285, .640}, {.16, .715}, {0, .730}, {-.16, .715}, {-.285, .640}, {-.345, .50}, {-.362, .30}}, [this](double x, double y) { const double t = std::atan2(y - .15, x) * 13, q = std::abs(std::remainder(t, 1.0)) * 2, r = std::hypot(x, y - .15); return this->hair * ((1.35 - 1.05 * std::pow(q, 3)) * (1 + .22 * std::sin(r * 210 + std::round(t) * 2))) + V3{.008, .007, .006}; }, clay); break;
			case 13: /* Less at the temples. */ this->Faded(.60, .20, .92); this->Cap(.018, .002, .44, {{.348, .54}, {.318, .670}, {.235, .765}, {.13, .735}, {0, .705}, {-.13, .735}, {-.235, .765}, {-.318, .670}, {-.348, .54}}, this->From(0, .25, .52), close); break;
			case 14: /* Short and soft, over the forehead. */ this->Cap(.040, .014, .20, {{.352, .22}, {.350, .40}, {.300, .555}, {.17, .600}, {.02, .655}, {-.12, .745}, {-.23, .655}, {-.325, .50}, {-.352, .36}, {-.352, .22}}, this->From(-.16, .72, .14), clay); break;
			case 15: /* Very short. */ this->Faded(.62, .22, .86); this->Cap(.006, -.002, .48, {{.340, .56}, {.300, .665}, {.19, .705}, {0, .712}, {-.19, .705}, {-.300, .665}, {-.340, .56}}, [this](double x, double y) { return Mix(this->hair, this->skin, .10) * ((1 + .24 * Rough(x * 150, y * 150)) * (1 - .15 * Smooth(0, .4, x))); }, {.09, .008, .12, .01, .03, .45}); break;
			case 16: /* Longer, swept to a side. */ this->Cap(.050, .016, .27, {{.360, .30}, {.348, .46}, {.300, .590}, {.18, .640}, {.0, .690}, {-.16, .775}, {-.262, .690}, {-.332, .54}, {-.356, .42}, {-.360, .30}}, this->From(-.20, .66, .20), clay); break;
			case 17: /* To the shoulders, with a parted fringe. */ this->Cap(.045, .035, -.06, {{.375, -.08}, {.360, .18}, {.345, .38}, {.300, .450}, {.20, .545}, {.08, .640}, {0, .745}, {-.08, .640}, {-.20, .545}, {-.300, .450}, {-.345, .38}, {-.360, .18}, {-.375, -.08}}, this->Strands([](double x, double y) { const double q = std::abs(x); return P{q * 1.5 + (y - .8) * .7 * Smooth(.3, .8, y), y - .66 + .6 * q * q}; }), clay); break;
			case 18: { /* A headscarf. */
				const V3 k = this->Scarf();
				const Colour cloth = [k](double x, double y) { return k * ((1 - .24 * Smooth(0, .45, x)) * (1 + .07 * Rough((std::abs(x) * .8 + y * .35) * 16, 1) + .02 * Rough(x * 110, y * 110))); };
				this->Cap(.070, .055, -.10, {{.300, -.22}, {.342, .02}, {.350, .32}, {.300, .560}, {.16, .690}, {0, .722}, {-.16, .690}, {-.300, .560}, {-.350, .32}, {-.342, .02}, {-.300, -.22}}, cloth, {.075, .01, .45, .02, .05, .55});
				this->c.Area(Curve(this->Fit({{-.415, .12}, {-.345, .04}, {-.225, this->low + .055}, {0, this->low - .012}, {.225, this->low + .055}, {.345, .04}, {.415, .12}, {.44, -.25}, {.50, -.56}, {.30, -.78}, {.02, -.86}, {-.28, -.74}, {-.50, -.54}, {-.44, -.30}}), true), [k](double x, double y) { return k * ((1 - .20 * Smooth(0, .5, x)) * (1 + .13 * std::sin((y + .55 * x * x - .22 * x) * 34) + .02 * Rough(x * 110, y * 110))); }, {.07, .01, .4, .025, .05, .5}); break; }
			default: { /* A turban. */
				const V3 k = this->Scarf();
				this->Faded(.56, .22, .7);
				this->c.Area(Curve(this->Fit({{-.395, .52}, {-.455, .72}, {-.36, .945}, {-.14, 1.045}, {.14, 1.045}, {.36, .945}, {.455, .72}, {.395, .52}, {.22, .600}, {0, .690}, {-.22, .600}}), true), [k](double x, double y) { const double s = x < .06 ? y * 1.0 - x * .62 : y + x * .62 - .08; return k * ((1 - .22 * Smooth(0, .45, x)) * (1 + .15 * std::sin(s * 44) + .02 * Rough(x * 110, y * 110))); }, {.13, .012, .45, .025, .05, .6}); break; }
		}
	}

	void Glasses(int kind)
	{
		if (kind == 0) return;
		const V3 frame = kind == 1 ? Rgb(0x8C7A5C) : kind == 2 ? Rgb(0x1E1A19) : Rgb(0x3A3D42);
		const Clay wire{.006, .10, .28, .010, .014, .5};
		const double y = EYES - .006, thick = kind == 2 ? .0085 : .0048, wide = kind == 1 ? .098 : .108, high = kind == 1 ? .082 : kind == 2 ? .068 : .062;
		for (double k : {-1.0, 1.0}) {
			const double x = k * (EYE + .006), power = kind == 1 ? 2.3 : 3.6;
			Line rim, upper;
			for (int i = 0; i < 48; i++) { const double t = 2 * Pi * i / 48, co = std::cos(t), si = std::sin(t), r = std::pow(std::pow(std::abs(co), power) + std::pow(std::abs(si), power), -1 / power); rim.push_back({x + wide * r * co * (1 + .05 * si), y + high * r * si}); }
			this->c.Area(rim, Flat({.80, .90, 1}), FLAT, .055);
			this->c.Area({{x - .060, y + high * .85}, {x - .030, y + high * .92}, {x - .070, y - high * .55}, {x - .088, y - high * .25}}, Flat({1, 1, 1}), FLAT, .07);
			for (int i = -3; i <= 27; i++) upper.push_back(rim[(i + 48) % 48]);
			rim.push_back(rim.front());
			this->c.Stroke(kind == 3 ? upper : rim, thick, thick, Flat(frame), wire);
			this->c.Stroke({{x + k * wide * .97, y + high * .42}, {k * (this->cheek + .004), y + high * .42 - .004}}, thick, thick * .8, Flat(frame), wire);
		}
		this->c.Stroke(Curve({{-(EYE + .006 - wide * .97), y + high * .30}, {0, y + high * .52}, {EYE + .006 - wide * .97, y + high * .30}}, false), thick, thick, Flat(frame), wire);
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
	if (parts[colour] >= FACE_CHOICES[colour] && skin >= 4) { static constexpr uint8_t dark[] = {0, 1, 0, 1, 2, 0, 1, 0, 8, 9}; out[colour] = dark[out[colour]]; }
	if (parts[eyes] >= FACE_CHOICES[eyes] && skin >= 4) out[eyes] = static_cast<uint8_t>(out[eyes] / 6 * 6 + (out[eyes] % 3 == 0 ? 0 : out[eyes] % 3 == 1 ? 5 : 3));
	if (v >= FACE_CHOICES[beard]) out[beard] = static_cast<uint8_t>(v % 9 == 0 ? 1 : smooth || v % 3 == 0 ? 0 : 2 + v / 3 % 7);
	if (w >= FACE_CHOICES[clothes]) {
		/* A tie does not go with a headscarf or long hair by chance, and a deep neck only with those. */
		int kind = w % 8;
		if (smooth && (kind == 0 || kind == 6)) kind = kind == 0 ? 4 : 7;
		if (!smooth && (kind == 4 || kind == 7)) kind = kind == 4 ? 0 : 1;
		if (hair == 18 && (kind == 4 || kind == 7)) kind = 2;
		out[clothes] = static_cast<uint8_t>(kind + 8 * (w / 8 % 14 < 8 ? 0 : w / 8 % 14 < 11 ? 1 : w / 8 % 14 < 13 ? 2 : 3));
	}
	return out;
}

std::vector<uint8_t> DrawFace(const FaceArt &face) { return Portrait(face).Run(); }

} // namespace rv::art
