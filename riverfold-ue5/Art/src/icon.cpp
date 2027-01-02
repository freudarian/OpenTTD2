// Riverfold: draws the icons. All are our own designs. Runs in the game.
#include "clay.h"
#include "rvart/icon.h"
#include <array>

namespace rv::art {

namespace {

using namespace clay;

constexpr uint32_t CREAM = 0xFFF3DA, INK = 0x3A3034, BRASS = 0xEBB341, GRASS = 0x86B84C, LEAF = 0x5C9A42, EARTH = 0x9A6A44, DEEP = 0x6E4A32, STONE = 0xD8C8AA, GREY = 0x9AA2A6, STEEL = 0xC3CCD0, WATER = 0x4BA3C7, SKY = 0x9ED3E6, RED = 0xDB4F3C, GREEN = 0x4FA863, BLUE = 0x3F7FBE, ORANGE = 0xF08B34, YELLOW = 0xF7C943, WOOD = 0xBD8350, ROAD = 0x6B6A70, PINK = 0xF0A5A0, PURPLE = 0x8A5FA8, SKIN = 0xF2C6A2, WHITE = 0xFFFDF6;

/** Draws in a square from -1 to 1, or in a smaller one inside it. */
class Pen {
public:
	Pen(Canvas &c, V3 accent, double x = 0, double y = 0, double k = 1) : c(c), accent(accent), x(x), y(y), k(k) {}
	Pen In(double u, double v, double size) const { return Pen(this->c, this->accent, this->x + u * this->k, this->y + v * this->k, this->k * size); }
	Canvas &c;
	V3 accent;
	double x, y, k;

	Clay Soft(double puff) const { return {puff * this->k, .16, .36, .035 * this->k, .045 * this->k, .62}; }
	Line To(const Line &p) const { Line out; for (const P &q : p) out.push_back({this->x + q.x * this->k, this->y + q.y * this->k}); return out; }

	void B(double u, double v, double rx, double ry, V3 col, double turn = 0) { this->c.Blob(this->x + u * this->k, this->y + v * this->k, rx * this->k, ry * this->k, Flat(col), this->Soft(std::min({rx, ry, .22})), turn); }
	void B(double u, double v, double rx, double ry, uint32_t col, double turn = 0) { this->B(u, v, rx, ry, Rgb(col), turn); }
	/** Smooth area. */
	void A(const Line &p, V3 col, double puff = .12) { this->c.Area(Curve(this->To(p), true, 6), Flat(col), this->Soft(puff)); }
	void A(const Line &p, uint32_t col, double puff = .12) { this->A(p, Rgb(col), puff); }
	/** Area with corners, made a bit larger and round. */
	void G(const Line &p, V3 col, double round = .04, double puff = .10) { this->c.Area(this->To(p), Flat(col), this->Soft(puff), 1, round * this->k); }
	void G(const Line &p, uint32_t col, double round = .04, double puff = .10) { this->G(p, Rgb(col), round, puff); }
	void R(double x0, double y0, double x1, double y1, V3 col, double round = .06) { const double r = std::min({round, (x1 - x0) / 2 - .001, (y1 - y0) / 2 - .001}); this->G({{x0 + r, y0 + r}, {x1 - r, y0 + r}, {x1 - r, y1 - r}, {x0 + r, y1 - r}}, col, r, std::min({.11, (x1 - x0) / 2, (y1 - y0) / 2})); }
	void R(double x0, double y0, double x1, double y1, uint32_t col, double round = .06) { this->R(x0, y0, x1, y1, Rgb(col), round); }
	void S(const Line &p, double w, V3 col, bool curved = false) { this->c.Stroke(curved ? Curve(this->To(p), false, 6) : this->To(p), w * this->k, w * this->k, Flat(col), this->Soft(w)); }
	void S(const Line &p, double w, uint32_t col, bool curved = false) { this->S(p, w, Rgb(col), curved); }
	void Arc(double u, double v, double r, double from, double to, double w, V3 col) { Line p; const int n = std::max(4, static_cast<int>(std::abs(to - from) * 6)); for (int i = 0; i <= n; i++) { const double t = from + (to - from) * i / n; p.push_back({u + r * std::cos(t), v + r * std::sin(t)}); } this->S(p, w, col); }
	void Arc(double u, double v, double r, double from, double to, double w, uint32_t col) { this->Arc(u, v, r, from, to, w, Rgb(col)); }
	void Ring(double u, double v, double r, double w, uint32_t col) { this->Arc(u, v, r, 0, 2 * Pi, w, col); }
	/** Head of an arrow with its point at (u, v). */
	void Head(double u, double v, double turn, double size, V3 col) { const double a = std::cos(turn), b = std::sin(turn); auto q = [&](double p, double r) { return P{u + p * a - r * b, v + p * b + r * a}; }; this->G({q(-.05, 0), q(-size, size * .78), q(-size, -size * .78)}, col, .05); }
	void Arrow(double x0, double y0, double x1, double y1, double w, V3 col) { const double t = std::atan2(y1 - y0, x1 - x0), s = w * 2.9; this->S({{x0, y0}, {x1 - s * .8 * std::cos(t), y1 - s * .8 * std::sin(t)}}, w, col); this->Head(x1, y1, t, s, col); }
	void Arrow(double x0, double y0, double x1, double y1, double w, uint32_t col) { this->Arrow(x0, y0, x1, y1, w, Rgb(col)); }
	/** An arrow around a middle, from one angle to another. */
	void Round(double u, double v, double r, double from, double to, double w, uint32_t col) { this->Arc(u, v, r, from, to, w, col); const double way = to > from ? 1 : -1; const double s = w * 3.0, t = to + way * s * .75 / r; this->Head(u + r * std::cos(t), v + r * std::sin(t), to + way * Pi / 2 + way * .25, s, Rgb(col)); }

	/* Things that many icons share. */
	void Hill(double y0, uint32_t col = GRASS) { this->A({{-.92, y0 - .25}, {-.75, y0}, {-.3, y0 + .07}, {.3, y0 + .07}, {.75, y0}, {.92, y0 - .25}, {.7, y0 - .42}, {0, y0 - .48}, {-.7, y0 - .42}}, col); }
	void Wheel(double u, double v, double r, uint32_t rim = INK) { this->B(u, v, r, r, rim); this->B(u, v, r * .45, r * .45, BRASS); }
	void Rails(double v) { this->S({{-.9, v}, {.9, v}}, .05, STEEL); }
	void Tree(double u, double v, double s, uint32_t col = LEAF) { Pen p = this->In(u, v, s); p.R(-.08, -.05, .08, .45, DEEP, .04); p.B(0, .75, .42, .46, col); p.B(-.13, .87, .18, .17, Rgb(col) * 1.35); }
	void Fir(double u, double v, double s, uint32_t col = LEAF) { Pen p = this->In(u, v, s); p.R(-.08, 0, .08, .3, DEEP, .04); for (int i = 0; i < 3; i++) { const double z = .22 + i * .30, w = .44 - i * .11; p.G({{-w, z}, {w, z}, {0, z + .42}}, Rgb(col) * (1 + i * .12), .05); } }
	void House(double u, double v, double s, V3 roof, uint32_t wall = CREAM) { Pen p = this->In(u, v, s); p.R(.22, .7, .38, 1.15, WOOD, .03); p.R(-.45, 0, .45, .65, wall, .03); p.G({{-.58, .62}, {.58, .62}, {0, 1.12}}, roof, .06); p.R(-.11, 0, .11, .38, DEEP, .03); p.R(-.36, .22, -.19, .42, SKY, .02); p.R(.19, .22, .36, .42, SKY, .02); }
	void Coin(double u, double v, double r) { this->B(u, v, r, r, 0xD9942B); this->B(u, v, r * .84, r * .84, YELLOW); this->Pen::S({{u, v - r * .42}, {u, v + r * .42}}, r * .11, 0xB97620); }
	void Flag(double u, double v, double s, V3 col) { Pen p = this->In(u, v, s); p.S({{0, 0}, {0, 1.15}}, .055, INK); p.A({{.03, 1.12}, {.35, 1.18}, {.75, 1.05}, {.72, .62}, {.36, .72}, {.03, .62}}, col, .09); }
	void Person(double u, double v, double s, V3 coat, uint32_t skin = SKIN, uint32_t hair = DEEP) { Pen p = this->In(u, v, s); p.A({{-.42, 0}, {-.40, .35}, {-.22, .55}, {.22, .55}, {.40, .35}, {.42, 0}, {0, -.05}}, coat); p.B(0, .80, .25, .27, hair); p.B(0, .75, .22, .22, skin); }
	void Loco(double u, double v, double s) {
		Pen p = this->In(u, v, s);
		p.R(-.80, .12, .80, .30, INK, .04); p.R(-.10, .28, .72, .72, this->accent, .16); p.R(-.78, .28, -.18, .98, this->accent * .82, .05); p.R(-.88, .92, -.08, 1.06, INK, .05); p.R(-.64, .55, -.34, .84, SKY, .04);
		p.R(.40, .66, .58, .95, INK, .03); p.R(.33, .90, .65, 1.05, BRASS, .05); p.B(.12, .74, .12, .12, BRASS); p.B(.76, .50, .09, .15, BRASS); p.G({{.70, .10}, {.95, .02}, {.70, .02}}, RED, .03);
		p.Wheel(-.52, .10, .24); p.Wheel(.04, .06, .18); p.Wheel(.48, .06, .18); p.S({{-.52, .06}, {.48, .04}}, .045, STEEL);
	}
	void Box(double u, double v, double s, uint32_t col) { Pen p = this->In(u, v, s); p.R(-.5, 0, .5, .9, col, .06); p.S({{-.38, .12}, {.38, .78}}, .06, Rgb(col) * .72); p.S({{-.42, .08}, {.42, .08}}, .055, Rgb(col) * 1.25); p.S({{-.42, .82}, {.42, .82}}, .055, Rgb(col) * 1.25); }
	void Glass(double u, double v, double r, uint32_t fill) { this->S({{u + r * .7, v - r * .7}, {u + r * 1.75, v - r * 1.75}}, r * .24, WOOD); this->B(u, v, r * 1.12, r * 1.12, INK); this->B(u, v, r * .86, r * .86, fill); this->S({{u - r * .45, v + r * .1}, {u - r * .15, v + r * .5}}, r * .09, WHITE, true); }
	void Gear(double u, double v, double r, uint32_t col) { for (int i = 0; i < 8; i++) { const double a = i * Pi / 4; this->S({{u, v}, {u + r * .88 * std::cos(a), v + r * .88 * std::sin(a)}}, r * .17, col); } this->B(u, v, r * .76, r * .76, col); this->B(u, v, r * .30, r * .30, INK); }
	void Spanner(double turn, uint32_t col) { const double a = std::cos(turn), b = std::sin(turn); auto q = [&](double p, double r) { return P{p * a - r * b, p * b + r * a}; }; this->S({q(-.55, 0), q(.42, 0)}, .12, col); this->G({q(.38, -.24), q(.62, -.26), q(.80, -.17), q(.60, -.08), q(.60, .08), q(.80, .17), q(.62, .26), q(.38, .24), q(.28, 0)}, col, .05); this->B(q(-.60, 0).x, q(-.60, 0).y, .21, .21, col); this->B(q(-.60, 0).x, q(-.60, 0).y, .09, .09, INK); }
	void CloudShape(double u, double v, double s, uint32_t col) { Pen p = this->In(u, v, s); p.G({{-.55, -.18}, {.55, -.18}, {.6, 0}, {-.6, 0}}, col, .16); p.B(-.32, .12, .32, .30, col); p.B(.12, .25, .40, .40, col); p.B(.48, .02, .26, .26, col); }
	void Drop(double u, double v, double s, uint32_t col) { Pen p = this->In(u, v, s); p.A({{0, .62}, {.20, .22}, {.36, -.12}, {.26, -.42}, {0, -.55}, {-.26, -.42}, {-.36, -.12}, {-.20, .22}}, col); p.S({{-.18, -.10}, {-.14, -.28}}, .05, WHITE, true); }
	void Pile(uint32_t a, uint32_t b) { this->A({{-.85, -.60}, {-.62, -.12}, {-.25, .35}, {.10, .48}, {.48, .10}, {.80, -.45}, {.70, -.70}, {0, -.76}, {-.70, -.72}}, Rgb(a) * .75); const double q[][3] = {{-.48, -.38, .25}, {.02, -.45, .28}, {.48, -.40, .26}, {-.24, .02, .24}, {.26, .0, .24}, {.04, .34, .20}}; int i = 0; for (const auto &z : q) { const double s = z[2]; this->G({{z[0] - s * .7, z[1] - s * .5}, {z[0] + s * .5, z[1] - s * .7}, {z[0] + s * .8, z[1] + s * .2}, {z[0] + s * .1, z[1] + s * .75}, {z[0] - s * .65, z[1] + s * .45}}, i++ % 2 ? b : a, .05, .13); } }
	void Hopper(uint32_t body) { this->G({{-.72, .30}, {.72, .30}, {.52, -.32}, {-.52, -.32}}, body, .06); this->R(-.82, .24, .82, .38, Rgb(body) * .8, .05); this->Wheel(-.40, -.52, .20); this->Wheel(.40, -.52, .20); }
	void Doc(uint32_t col = WHITE) { this->G({{-.55, -.82}, {.55, -.82}, {.55, .50}, {.22, .82}, {-.55, .82}}, col, .06); this->G({{.22, .80}, {.22, .48}, {.54, .48}}, Rgb(col) * .72, .03, .05); }
	void Bus(V3 col, bool tram) {
		this->R(-.86, -.45, .86, .55, col, .16); this->R(-.86, -.40, .86, -.10, Rgb(CREAM), .06);
		for (int i = 0; i < 4; i++) this->R(-.74 + i * .38, .05, -.44 + i * .38, .38, SKY, .05);
		if (tram) { this->S({{-.2, .55}, {.05, .74}, {-.12, .90}}, .04, INK); this->S({{-.35, .90}, {.12, .90}}, .045, STEEL); for (double u : {-.5, -.2, .2, .5}) this->Wheel(u, -.52, .13); this->Rails(-.72); }
		else { this->Wheel(-.48, -.48, .22); this->Wheel(.48, -.48, .22); this->B(.84, -.22, .05, .08, YELLOW); }
	}
	void Truck(V3 col) { this->R(-.88, -.32, .22, .52, 0xC9A06A, .05); for (double u : {-.60, -.32, -.04}) this->S({{u, -.20}, {u, .40}}, .03, DEEP); this->G({{.30, -.32}, {.86, -.32}, {.86, .02}, {.68, .34}, {.30, .34}}, col, .06); this->R(.46, .02, .72, .24, SKY, .03); this->Wheel(-.50, -.44, .22); this->Wheel(.56, -.44, .22); }
	void Plane(V3 col) { this->A({{.92, .10}, {.70, .24}, {.1, .24}, {-.62, .20}, {-.88, .22}, {-.80, .02}, {-.1, -.08}, {.65, -.06}}, Rgb(WHITE)); this->G({{-.86, .18}, {-.66, .20}, {-.72, .62}, {-.92, .62}}, col, .05); this->G({{.22, .02}, {-.08, .04}, {-.42, -.62}, {-.20, -.62}}, col, .05); this->G({{.14, .22}, {-.04, .22}, {-.20, .62}, {-.08, .62}}, col * .8, .04); this->G({{-.62, .14}, {-.74, .14}, {-.95, -.10}, {-.84, -.10}}, col * .85, .03); this->S({{-.45, .11}, {.45, .11}}, .035, BLUE); this->B(.70, .13, .09, .055, INK, -.2); }
	void Boat(V3 col) { this->R(-.38, -.02, .34, .26, WHITE, .05); this->R(-.12, .24, .12, .62, col, .04); this->R(-.14, .52, .14, .66, INK, .04); for (double u : {-.24, .0, .22}) this->B(u, .12, .055, .055, BLUE); this->G({{-.80, .0}, {.88, .0}, {.62, -.44}, {-.62, -.44}}, col, .05); this->S({{-.78, -.03}, {.86, -.03}}, .045, CREAM); this->Waves(-.52); }
	void Waves(double v, uint32_t col = WATER) { this->S({{-.88, v}, {-.62, v + .09}, {-.36, v}, {-.10, v + .09}, {.16, v}, {.42, v + .09}, {.68, v}, {.88, v + .07}}, .085, col, true); this->S({{-.60, v - .20}, {-.35, v - .12}, {-.10, v - .20}, {.16, v - .12}, {.42, v - .20}, {.62, v - .13}}, .06, Rgb(col) * 1.2, true); }
	/** A road that goes away from the viewer. */
	void RoadShape(uint32_t col, double wide = .62, bool edge = true) { if (edge) this->G({{-wide - .16, -.80}, {wide + .16, -.80}, {.26, .80}, {-.26, .80}}, CREAM, .04); this->G({{-wide, -.80}, {wide, -.80}, {.17, .80}, {-.17, .80}}, col, .04); }
	void Track3(double y0 = -.80, double y1 = .80) { for (int i = 0; i < 6; i++) { const double t = i / 5.0, z = y0 + .08 + (y1 - y0 - .16) * (1 - (1 - t) * (1 - t) * .55 - (1 - t) * .45), w = .74 - .50 * (z - y0) / (y1 - y0); this->S({{-w, z}, {w, z}}, .075 - .035 * t, WOOD); } for (double s : {-1.0, 1.0}) this->S({{s * .50, y0}, {s * .14, y1}}, .06, STEEL); }
	void Terrain(const Line &top, uint32_t grass = GRASS) { Line p = top; p.push_back({.82, -.75}); p.push_back({-.82, -.75}); this->G(p, EARTH, .05, .14); Line q = top; this->S(q, .10, grass, false); }
	void Smile(double mood, uint32_t col) { this->B(0, 0, .80, .80, col); for (double s : {-1.0, 1.0}) this->B(s * .28, .20, .10, .15, INK); this->S({{-.38, -.24 + mood * .10}, {0, -.28 - mood * .16}, {.38, -.24 + mood * .10}}, .07, INK, true); }
	void Building(double u, double v, double s, V3 col, int floors) { Pen p = this->In(u, v, s); const double h = floors * .32 + .1; p.R(-.38, 0, .38, h, col, .04); for (int i = 0; i < floors; i++) for (double w : {-.17, .17}) p.R(w - .10, .10 + i * .32, w + .10, .28 + i * .32, SKY, .02); }
	void Works() { this->R(.40, -.1, .62, .72, 0xC4694A, .04); this->R(.36, .60, .66, .74, CREAM, .04); this->G({{-.82, -.68}, {.82, -.68}, {.82, .06}, {.40, .06}, {.40, .06}, {.02, .30}, {.02, .06}, {-.38, .30}, {-.38, .06}, {-.82, .32}}, 0xD98A5C, .05); for (int i = 0; i < 3; i++) this->R(-.66 + i * .42, -.38, -.40 + i * .42, -.14, SKY, .03); this->B(.44, .86, .15, .11, WHITE); this->B(.66, .92, .12, .09, WHITE); }
	void Clock(double u, double v, double r) { this->B(u, v, r, r, BRASS); this->B(u, v, r * .82, r * .82, WHITE); for (int i = 0; i < 4; i++) { const double a = i * Pi / 2; this->B(u + r * .62 * std::cos(a), v + r * .62 * std::sin(a), r * .07, r * .07, INK); } this->S({{u, v}, {u, v + r * .52}}, r * .08, INK); this->S({{u, v}, {u + r * .36, v - r * .14}}, r * .08, INK); this->B(u, v, r * .11, r * .11, RED); }
	void Speaker() { this->G({{-.80, -.22}, {-.50, -.22}, {-.12, -.58}, {-.12, .58}, {-.50, .22}, {-.80, .22}}, CREAM, .06); }
	void Pin(double u, double v, double s, V3 col) { Pen p = this->In(u, v, s); p.A({{0, -.80}, {.18, -.40}, {.46, -.02}, {.52, .34}, {.34, .70}, {0, .82}, {-.34, .70}, {-.52, .34}, {-.46, -.02}, {-.18, -.40}}, col, .2); p.B(0, .30, .22, .22, WHITE); }
	void Star(double u, double v, double r, uint32_t col) { Line p; for (int i = 0; i < 10; i++) { const double a = Pi / 2 + i * Pi / 5, q = i % 2 ? r * .48 : r; p.push_back({u + q * std::cos(a), v + q * std::sin(a)}); } this->G(p, col, r * .10, r * .3); }
	void Platform() { this->R(-.90, -.66, .90, -.44, STONE, .04); }
	void Shelter(V3 roof) { for (double u : {-.55, .55}) this->S({{u, -.45}, {u, .35}}, .055, INK); this->G({{-.80, .34}, {.80, .34}, {.62, .62}, {-.62, .62}}, roof, .06); this->Platform(); }
};

V3 C(uint32_t v) { return Rgb(v); }

void Draw(Icon icon, Pen &p)
{
	const V3 own = p.accent;
	switch (icon) {
		/* Tools. */
		case Icon::Look: p.G({{-.42, .80}, {-.42, -.52}, {-.12, -.25}, {.08, -.72}, {.30, -.62}, {.10, -.17}, {.50, -.12}}, WHITE, .08); break;
		case Icon::Raise: p.A({{-.88, -.55}, {-.45, -.28}, {0, .10}, {.45, -.28}, {.88, -.55}, {.6, -.76}, {-.6, -.76}}, GRASS); p.Arrow(0, .02, 0, .90, .13, BRASS); break;
		case Icon::Lower: p.A({{-.90, -.05}, {-.55, -.12}, {0, -.55}, {.55, -.12}, {.90, -.05}, {.85, -.72}, {0, -.80}, {-.85, -.72}}, GRASS); p.Arrow(0, .88, 0, -.30, .13, BRASS); break;
		case Icon::Smooth: p.A({{-.90, -.35}, {-.45, -.02}, {.05, -.22}, {.50, -.42}, {.90, -.25}, {.85, -.75}, {-.85, -.75}}, GRASS); p.S({{-.80, .28}, {-.40, .55}, {.05, .32}, {.45, .12}, {.80, .30}}, .10, BRASS, true); break;
		case Icon::Flatten: p.Terrain({{-.82, -.20}, {.82, -.20}}); p.R(-.66, .06, .66, .24, WOOD, .05); p.R(-.10, .20, .10, .82, WOOD, .06); break;
		case Icon::Slope: p.Terrain({{-.82, -.55}, {.82, .45}}); p.Arrow(-.45, .10, .32, .72, .09, BRASS); break;
		case Icon::Terrace: p.Terrain({{-.82, -.48}, {-.36, -.48}, {-.36, -.02}, {.20, -.02}, {.20, .44}, {.82, .44}}); break;
		case Icon::Cliff: p.G({{-.10, -.78}, {-.02, -.2}, {-.14, .1}, {.02, .50}, {.82, .50}, {.82, -.78}}, STONE, .05, .16); p.S({{.02, .56}, {.80, .56}}, .11, GRASS); p.S({{.15, .15}, {.45, .10}}, .035, GREY); p.S({{.30, -.25}, {.62, -.30}}, .035, GREY); p.Waves(-.58); break;
		case Icon::Beach: p.A({{-.88, -.62}, {-.4, -.35}, {.2, -.30}, {.88, -.50}, {.7, -.78}, {-.7, -.78}}, 0xF1D79A); p.S({{.06, -.42}, {.20, .55}}, .05, WOOD); p.A({{-.48, .30}, {-.28, .68}, {.24, .84}, {.70, .55}, {.80, .16}, {.46, .27}, {.18, .34}, {-.14, .27}}, own); p.S({{.10, .36}, {.22, .76}}, .06, CREAM, true); break;
		case Icon::River: p.Hill(.0); p.A({{-.10, .06}, {.08, .06}, {.02, -.10}, {.32, -.26}, {.46, -.46}, {-.32, -.46}, {-.20, -.26}, {-.18, -.12}}, WATER, .06); p.Tree(-.52, .02, .55); p.Tree(.55, .02, .65); break;
		case Icon::Plant: p.A({{-.75, -.50}, {0, -.32}, {.75, -.50}, {.5, -.78}, {-.5, -.78}}, EARTH); p.S({{0, -.45}, {0, .10}}, .07, LEAF); p.A({{0, .02}, {-.18, .38}, {-.62, .48}, {-.50, .12}}, GRASS); p.A({{0, .10}, {.12, .56}, {.62, .80}, {.56, .30}}, LEAF); break;
		case Icon::Fell: p.S({{-.60, -.72}, {.34, .50}}, .10, WOOD); p.A({{.10, .62}, {.42, .30}, {.60, -.02}, {.90, .30}, {.78, .70}, {.42, .88}}, STEEL); break;
		case Icon::Rock: p.G({{-.72, -.52}, {.72, -.52}, {.60, .02}, {.18, .48}, {-.32, .36}, {-.66, -.08}}, GREY, .08, .25); p.G({{.35, -.58}, {.85, -.58}, {.72, -.20}, {.48, -.22}}, STONE, .06); break;
		case Icon::Clear: p.S({{.62, .82}, {-.05, -.02}}, .08, WOOD); p.G({{-.22, .16}, {.20, -.14}, {.05, -.72}, {-.72, -.62}, {-.62, -.20}}, YELLOW, .06); p.S({{-.26, .12}, {.18, -.18}}, .08, own); for (double u : {-.45, -.22, .0}) p.S({{u * .55 - .02, -.12}, {u, -.60}}, .025, EARTH); break;
		case Icon::Remove: p.R(-.30, -.12, .60, .22, YELLOW, .08); p.R(-.20, .16, .22, .62, YELLOW, .06); p.R(-.10, .26, .14, .52, SKY, .04); p.G({{-.78, -.62}, {-.60, -.62}, {-.52, .10}, {-.72, .16}}, STEEL, .06); p.S({{-.60, -.32}, {-.18, -.22}}, .06, INK); p.R(-.30, -.62, .70, -.16, INK, .22); for (double u : {-.08, .20, .48}) p.B(u, -.39, .10, .10, GREY); p.S({{.44, .20}, {.44, .48}}, .05, INK); break;
		case Icon::Undo: p.Round(.05, -.05, .52, -.45 * Pi, .92 * Pi, .13, BRASS); break;
		case Icon::Redo: p.Round(-.05, -.05, .52, 1.45 * Pi, .08 * Pi, .13, BRASS); break;
		case Icon::BuyLand: p.G({{-.80, -.42}, {0, -.80}, {.80, -.42}, {0, -.05}}, GRASS, .05); for (P q : {P{-.80, -.42}, P{.80, -.42}, P{0, -.80}}) p.S({{q.x, q.y - .05}, {q.x, q.y + .28}}, .055, WOOD); p.Coin(0, .38, .42); break;
		case Icon::Sign: p.S({{0, -.80}, {0, .70}}, .08, WOOD); p.G({{-.55, .30}, {.50, .30}, {.74, .48}, {.50, .66}, {-.55, .66}}, CREAM, .05); p.G({{.50, -.18}, {-.40, -.18}, {-.64, 0}, {-.40, .16}, {.50, .16}}, own, .05); break;
		case Icon::Wall: for (int j = 0; j < 4; j++) for (int i = 0; i < 3; i++) { const double u = -.82 + i * .56 - (j % 2 ? .20 : 0), z = -.66 + j * .34; p.R(std::max(-.84, u), z, std::min(.84, u + .52), z + .30, (i + j) % 4 == 1 ? C(0xC98B66) : C(STONE) * (1 - .06 * ((i + j) % 2)), .05); if (j % 2 && i == 2) p.R(.88 - .34, z, .84, z + .30, STONE, .05); } p.R(-.90, .68, .90, .84, CREAM, .05); break;
		case Icon::Steps: for (int i = 0; i < 4; i++) p.R(-.80 + i * .38, -.72, .82, -.36 + i * .34, C(STONE) * (.82 + .07 * i), .04); p.S({{-.72, .30}, {.45, 1.0 - .08}}, .045, BRASS); break;
		case Icon::Design: p.G({{-.84, -.70}, {.84, -.70}, {.84, -.38}, {-.84, -.38}}, ROAD, .04); p.S({{-.6, -.54}, {-.25, -.54}}, .03, WHITE); p.S({{.1, -.54}, {.45, -.54}}, .03, WHITE); p.R(-.86, -.32, .86, -.08, GRASS, .05); for (double u : {-.55, 0.0, .55}) p.Tree(u, -.15, .52); p.R(-.86, .50, .86, .68, STEEL, .05); break;
		/* Roads and tracks. */
		case Icon::Street: p.RoadShape(ROAD); for (double z : {-.62, -.10, .32, .62}) p.S({{0, z}, {0, z + .16 - .05 * z}}, .045 - .02 * z, WHITE); break;
		case Icon::Drive: p.Ring(0, 0, .70, .20, INK); p.S({{-.66, .06}, {.66, .06}}, .20, GREY); p.S({{0, .06}, {0, -.66}}, .20, GREY); p.B(0, .02, .25, .23, own); break;
		case Icon::Medal: p.G({{-.52, .92}, {-.16, .92}, {.16, .10}, {-.14, .10}}, own * .8, .03); p.G({{.52, .92}, {.16, .92}, {-.16, .10}, {.14, .10}}, own, .03); p.B(0, -.28, .56, .56, BRASS); p.B(0, -.28, .42, .42, YELLOW); p.S({{-.17, -.30}, {-.04, -.44}, {.19, -.12}}, .085, C(BRASS) * .72); break;
		case Icon::Lane: p.B(-.62, .34, .26, .30, WHITE); p.R(-.94, -.56, -.34, .36, CREAM, .05); p.R(.34, -.56, .94, .70, 0xE3BE8C, .05); p.G({{-.42, -.82}, {.42, -.82}, {.13, .46}, {-.13, .46}}, 0xC9A060, .04); for (const auto &[u, v, q] : std::initializer_list<std::array<double, 3>>{{-.17, -.64, .13}, {.16, -.60, .13}, {-.02, -.34, .12}, {.0, -.06, .09}, {.0, .16, .07}}) p.B(u, v, q, q * .7, 0xF0DCB2); for (double k : {-1.0, 1.0}) { p.R(k * .66 - .11, -.52, k * .66 + .11, -.14, WOOD, .10); p.R(k * .66 - .09, k < 0 ? .02 : .20, k * .66 + .09, k < 0 ? .22 : .44, SKY, .05); } break;
		case Icon::Country: p.Hill(-.25); p.A({{-.42, -.72}, {.30, -.72}, {.38, -.35}, {-.08, -.02}, {.16, .28}, {.02, .30}, {-.34, -.02}, {-.12, -.35}}, 0xC9A473, .06); p.Tree(.58, -.12, .72); break;
		case Icon::Avenue: p.RoadShape(ROAD, .72); p.G({{-.13, -.80}, {.13, -.80}, {.03, .80}, {-.03, .80}}, GRASS, .04); p.Tree(0, -.45, .55); p.Tree(0, .25, .32); break;
		case Icon::Highway: p.RoadShape(ROAD, .82, false); p.G({{-.09, -.80}, {.09, -.80}, {.03, .80}, {-.03, .80}}, CREAM, .02); for (double s : {-1.0, 1.0}) for (double z : {-.68, -.22, .20}) p.S({{s * (.44 - z * .02) * (.62 - z * .42) / .62 * .92, z}, {s * .92 * (.44) * (.62 - (z + .2) * .42) / .62, z + .2}}, .04, WHITE); p.R(-.62, .46, .62, .86, BLUE, .06); p.Arrow(-.2, .54, -.2, .80, .035, WHITE); p.Arrow(.2, .54, .2, .80, .035, WHITE); break;
		case Icon::Footpath: p.R(-.78, -.78, .78, .78, BLUE, .22); p.B(.02, .52, .14, .14, WHITE); p.S({{.0, .28}, {-.04, -.06}}, .12, WHITE); p.S({{-.04, -.08}, {-.26, -.56}}, .075, WHITE); p.S({{-.02, -.08}, {.18, -.28}, {.24, -.58}}, .075, WHITE); p.S({{.02, .28}, {.30, .06}}, .055, WHITE); p.S({{-.04, .28}, {-.28, .12}, {-.32, -.08}}, .055, WHITE); break;
		case Icon::Cycleway: p.Ring(-.46, -.30, .32, .07, INK); p.Ring(.46, -.30, .32, .07, INK); p.S({{-.46, -.30}, {-.20, .22}, {.30, .22}, {.0, -.30}, {-.46, -.30}}, .055, own); p.S({{.0, -.30}, {-.24, .34}}, .05, own); p.S({{.46, -.30}, {.26, .46}, {.44, .52}}, .05, own); p.S({{-.38, .36}, {-.12, .36}}, .07, INK); break;
		case Icon::OneWay: p.R(-.85, -.42, .85, .42, BLUE, .10); p.Arrow(-.60, 0, .66, 0, .12, WHITE); break;
		case Icon::TramRails: p.RoadShape(ROAD); for (double s : {-1.0, 1.0}) p.S({{s * .34, -.80}, {s * .09, .80}}, .05, STEEL); break;
		case Icon::Track: p.Track3(); break;
		case Icon::Wires: p.Track3(-.80, .30); p.S({{.72, -.60}, {.72, .84}}, .065, INK); p.S({{.72, .62}, {-.10, .62}}, .05, INK); p.S({{-.80, .44}, {.88, .44}}, .03, 0xC77A3C); p.G({{-.42, .86}, {-.14, .86}, {-.24, .66}, {-.08, .66}, {-.40, .34}, {-.32, .58}, {-.50, .58}}, YELLOW, .03); break;
		case Icon::Monorail: for (double u : {-.52, .52}) p.G({{u - .10, -.80}, {u + .10, -.80}, {u + .16, -.20}, {u - .16, -.20}}, STONE, .04); p.R(-.80, -.14, .80, .64, own, .20); for (int i = 0; i < 4; i++) p.R(-.66 + i * .345, .20, -.40 + i * .345, .48, SKY, .05); p.S({{-.70, .04}, {.70, .04}}, .05, CREAM); p.R(-.94, -.30, .94, -.04, C(STONE) * 1.1, .05); break;
		case Icon::Maglev: p.R(-.92, -.62, .92, -.36, STONE, .05); for (int i = 0; i < 5; i++) p.R(-.80 + i * .34, -.42, -.56 + i * .34, -.28, 0xC77A3C, .03); p.A({{-.85, -.12}, {-.85, .38}, {.10, .40}, {.62, .20}, {.90, -.08}, {.80, -.16}}, own); p.A({{.18, .30}, {.50, .18}, {.62, .06}, {.24, .08}}, INK, .05); p.S({{-.72, .16}, {.02, .16}}, .06, SKY); p.S({{-.6, -.23}, {.7, -.23}}, .025, 0x7FE3F0); break;
		case Icon::Canal: p.G({{-.88, -.80}, {.88, -.80}, {.34, .80}, {-.34, .80}}, STONE, .04); p.G({{-.60, -.80}, {.60, -.80}, {.20, .80}, {-.20, .80}}, WATER, .03); p.S({{-.25, -.45}, {0, -.38}, {.25, -.45}}, .04, SKY, true); p.S({{-.16, .10}, {0, .15}, {.16, .10}}, .03, SKY, true); break;
		case Icon::Lock: p.R(-.90, -.72, -.02, .10, WATER, .05); p.R(-.02, -.72, .90, -.30, WATER, .05); p.S({{-.75, .05}, {-.15, .05}}, .035, SKY); p.S({{.15, -.36}, {.75, -.36}}, .035, SKY); p.R(-.13, -.78, .09, .46, WOOD, .04); p.S({{-.02, .50}, {.64, .62}}, .07, WHITE); p.S({{-.10, .20}, {.06, .20}}, .04, INK); p.S({{-.10, -.35}, {.06, -.35}}, .04, INK); break;
		case Icon::Bridge: p.Waves(-.62); p.G({{-.92, .06}, {.92, .06}, {.92, .26}, {-.92, .26}}, STONE, .04); for (double u : {-.78, 0.0, .78}) p.R(u - .10, -.52, u + .10, .10, STONE, .04); p.Arc(-.39, -.14, .28, 0, Pi, .055, 0xBFA988); p.Arc(.39, -.14, .28, 0, Pi, .055, 0xBFA988); p.S({{-.90, .46}, {.90, .46}}, .045, own); for (double u : {-.8, -.4, 0.0, .4, .8}) p.S({{u, .26}, {u, .46}}, .04, own); break;
		case Icon::OpenBridge: p.Waves(-.62); p.R(-.92, -.50, -.56, .10, STONE, .05); p.R(.56, -.50, .92, .10, STONE, .05); p.S({{-.66, .12}, {-.18, .80}}, .10, own); p.S({{.66, .12}, {.18, .80}}, .10, own); p.G({{-.20, -.28}, {.20, -.28}, {.13, -.44}, {-.13, -.44}}, WHITE, .04); p.S({{0, -.25}, {0, .25}}, .03, INK); p.G({{.04, -.16}, {.24, -.16}, {.04, .22}}, WHITE, .02); break;
		case Icon::Tunnel: p.A({{-.92, -.70}, {-.70, .05}, {-.25, .62}, {.25, .62}, {.70, .05}, {.92, -.70}}, GRASS, .2); p.G({{-.50, -.72}, {-.50, .02}, {-.30, .26}, {0, .34}, {.30, .26}, {.50, .02}, {.50, -.72}}, STONE, .05); p.G({{-.32, -.74}, {-.32, -.04}, {-.18, .10}, {0, .14}, {.18, .10}, {.32, -.04}, {.32, -.74}}, INK, .03); for (double s : {-1.0, 1.0}) p.S({{s * .22, -.74}, {s * .08, -.28}}, .04, STEEL); break;
		case Icon::LevelCrossing: p.S({{-.60, -.78}, {-.60, .82}}, .07, INK); p.S({{-.88, .82}, {-.32, .44}}, .085, WHITE); p.S({{-.88, .44}, {-.32, .82}}, .085, WHITE); p.S({{-.60, -.05}, {.88, -.05}}, .095, WHITE); for (double u : {-.30, .16, .62}) p.S({{u, -.05}, {u + .18, -.05}}, .10, RED); p.B(-.44, .20, .11, .11, RED); p.Rails(-.55); p.Rails(-.75); break;
		case Icon::Roundabout: p.Ring(0, 0, .60, .24, ROAD); p.B(0, 0, .36, .36, GRASS); p.Tree(0, -.22, .45); for (int i = 0; i < 3; i++) p.Round(0, 0, .60, i * 2.094 + .2, i * 2.094 + 1.2, .05, WHITE); break;
		case Icon::TrafficLight: p.R(-.32, -.62, .32, .86, INK, .14); p.B(0, .58, .19, .19, RED); p.B(0, .12, .19, .19, YELLOW); p.B(0, -.34, .19, .19, GREEN); p.R(-.08, -.90, .08, -.60, INK, .03); break;
		case Icon::Priority: p.G({{0, -.72}, {.72, 0}, {0, .72}, {-.72, 0}}, WHITE, .08); p.G({{0, -.48}, {.48, 0}, {0, .48}, {-.48, 0}}, YELLOW, .05); break;
		case Icon::Toll: p.R(-.80, -.72, -.10, .30, CREAM, .05); p.G({{-.92, .28}, {.02, .28}, {-.14, .56}, {-.76, .56}}, own, .05); p.R(-.62, -.22, -.26, .12, SKY, .04); p.S({{-.10, -.24}, {.86, -.24}}, .075, WHITE); for (double u : {.12, .52}) p.S({{u, -.24}, {u + .16, -.24}}, .08, RED); p.Coin(.52, .40, .32); break;
		case Icon::Convert: case Icon::ConvertRoad: { Pen q = p.In(0, -.10, .62); if (icon == Icon::Convert) q.Track3(); else { q.RoadShape(ROAD); for (double z : {-.60, -.10, .36}) q.S({{0, z}, {0, z + .18}}, .06, WHITE); } } p.Round(0, 0, .74, .72 * Pi, .30 * Pi, .085, BRASS); p.Round(0, 0, .74, 1.72 * Pi, 1.30 * Pi, .085, BRASS); break;
		case Icon::Closed: p.B(0, 0, .82, .82, RED); p.R(-.55, -.15, .55, .15, WHITE, .05); break;
		/* Stations. */
		case Icon::Station: p.R(-.62, -.45, .62, .18, CREAM, .04); p.G({{-.78, .14}, {.78, .14}, {.50, .48}, {-.50, .48}}, own, .05); p.R(-.18, .10, .18, .74, CREAM, .04); p.G({{-.26, .70}, {.26, .70}, {0, .92}}, own, .05); p.Clock(0, .46, .16); p.R(-.11, -.45, .11, -.08, DEEP, .04); for (double u : {-.42, .42}) p.R(u - .11, -.26, u + .11, .0, SKY, .03); p.Platform(); p.Rails(-.82); break;
		case Icon::BusStop: p.S({{-.52, -.78}, {-.52, .55}}, .06, INK); p.B(-.52, .55, .32, .32, YELLOW); p.B(-.52, .55, .22, .22, GREEN); p.In(.26, -.28, .62).Bus(own, false); break;
		case Icon::TruckStop: p.S({{-.60, -.78}, {-.60, .55}}, .06, INK); p.R(-.88, .28, -.32, .84, BLUE, .08); p.R(-.74, .44, -.46, .68, 0xC9A06A, .03); p.R(-.36, -.40, .32, .16, 0xC9A06A, .05); p.G({{.36, -.40}, {.86, -.40}, {.86, -.14}, {.70, .10}, {.36, .10}}, own, .05); p.R(.50, -.12, .72, .04, SKY, .03); p.Wheel(-.08, -.46, .16); p.Wheel(.60, -.46, .16); break;
		case Icon::Yard: p.R(-.88, -.80, .88, .10, ROAD, .06); for (double u : {-.44, 0.0, .44}) p.S({{u, -.70}, {u, -.12}}, .03, WHITE); for (double u : {-.66, .22}) { p.R(u - .15, -.66, u + .15, -.02, own, .06); p.R(u - .11, -.62, u + .11, -.46, SKY, .03); } p.G({{-.90, .12}, {.90, .12}, {.76, .44}, {-.76, .44}}, STEEL, .05); p.S({{-.70, .24}, {.70, .24}}, .035, WHITE); break;
		case Icon::Dock: p.Waves(-.58); p.R(-.90, -.20, .10, .0, WOOD, .04); for (double u : {-.75, -.40, -.05}) p.R(u - .06, -.62, u + .06, -.18, DEEP, .03); p.S({{-.55, .0}, {-.55, .72}, {.35, .60}}, .06, YELLOW); p.S({{-.55, .40}, {-.20, .66}}, .04, YELLOW); p.S({{.30, .60}, {.30, .22}}, .025, INK); p.Box(.30, -.16, .42, 0xC9A06A); break;
		case Icon::Shipyard: p.Waves(-.66); p.S({{-.86, -.60}, {-.86, .62}, {.86, .62}, {.86, -.60}}, .065, YELLOW); p.S({{.30, .60}, {.30, .36}}, .03, INK); p.R(-.30, -.06, .16, .18, WHITE, .05); p.R(-.14, .16, .06, .42, own, .04); p.G({{-.62, -.04}, {.66, -.04}, {.46, -.42}, {-.48, -.42}}, own, .05); p.S({{-.60, -.06}, {.64, -.06}}, .04, CREAM); p.R(-.70, -.64, .70, -.48, WOOD, .04); break;
		case Icon::Airport: p.G({{-.90, -.80}, {.90, -.80}, {.50, -.20}, {-.50, -.20}}, ROAD, .04); for (double z : {-.70, -.46}) p.S({{0, z}, {0, z + .12}}, .045, WHITE); p.In(0, .30, .80).Plane(own); break;
		case Icon::Helipad: p.B(0, 0, .84, .84, 0x3E7A5C); p.Ring(0, 0, .62, .06, YELLOW); for (double u : {-.20, .20}) p.S({{u, -.32}, {u, .32}}, .08, WHITE); p.S({{-.20, 0}, {.20, 0}}, .08, WHITE); break;
		case Icon::Depot: p.G({{-.80, -.66}, {-.80, .18}, {0, .62}, {.80, .18}, {.80, -.66}}, 0xC4694A, .05); p.S({{-.88, .16}, {0, .68}, {.88, .16}}, .09, own); p.G({{-.46, -.68}, {-.46, -.02}, {-.26, .16}, {.26, .16}, {.46, -.02}, {.46, -.68}}, INK, .04); for (double s : {-1.0, 1.0}) p.S({{s * .28, -.82}, {s * .13, -.22}}, .045, STEEL); p.B(0, .36, .10, .10, YELLOW); break;
		case Icon::Signal: p.S({{-.10, -.82}, {-.10, .80}}, .08, INK); p.B(-.10, .84, .10, .10, BRASS); p.G({{-.08, .36}, {.76, .62}, {.70, .84}, {-.12, .60}}, RED, .04); p.S({{.42, .53}, {.36, .72}}, .05, WHITE); p.B(-.34, .46, .13, .13, GREEN); p.R(-.36, -.86, .16, -.70, STONE, .04); break;
		case Icon::PathSignal: p.S({{0, -.82}, {0, .1}}, .08, INK); p.R(-.30, -.10, .30, .86, INK, .16); p.B(0, .56, .18, .18, RED); p.B(0, .16, .18, .18, GREEN); p.S({{-.82, -.78}, {-.30, -.62}, {.30, -.62}, {.82, -.78}}, .05, STEEL, true); break;
		case Icon::Waypoint: p.Track3(-.84, -.05); p.Pin(0, .26, .72, own); break;
		case Icon::Buoy: p.Waves(-.55); p.G({{-.42, -.45}, {.42, -.45}, {.16, .30}, {-.16, .30}}, RED, .06); p.G({{-.33, -.16}, {.33, -.16}, {.24, .08}, {-.24, .08}}, WHITE, .04); p.S({{0, .30}, {0, .52}}, .05, INK); p.B(0, .62, .14, .14, YELLOW); break;
		case Icon::Entrance: p.G({{-.72, -.72}, {-.72, .42}, {0, .84}, {.72, .42}, {.72, -.72}}, CREAM, .05); p.G({{-.36, -.74}, {-.36, .10}, {0, .34}, {.36, .10}, {.36, -.74}}, INK, .04); p.Arrow(0, -.86, 0, .02, .10, GREEN); break;
		case Icon::Hall: p.Arc(0, -.40, .82, 0, Pi, .09, own); for (int i = 1; i < 6; i++) { const double a = i * Pi / 6; p.S({{0, -.40}, {.74 * std::cos(a), -.40 + .74 * std::sin(a)}}, .03, STEEL); } p.Arc(0, -.40, .50, 0, Pi, .045, STEEL); p.In(0, -.66, .50).Loco(0, .10, 1); p.R(-.92, -.80, .92, -.62, STONE, .04); break;
		case Icon::Catchment: p.B(0, 0, .86, .86, C(GREEN) * 1.1); p.B(0, 0, .74, .74, 0xCBE6B0); p.House(-.36, .02, .42, C(BLUE)); p.House(.36, .02, .42, C(ORANGE)); p.In(0, -.36, .62).Pin(0, .10, 1, own); break;
		/* Vehicles. */
		case Icon::Train: p.Loco(0, -.45, .96); p.Rails(-.66); p.B(.58, .76, .13, .10, WHITE); p.B(.34, .88, .10, .08, WHITE); break;
		case Icon::Diesel: p.G({{-.84, -.32}, {.86, -.32}, {.86, .05}, {.60, .42}, {-.84, .42}}, own, .07); p.G({{.40, .06}, {.70, .06}, {.52, .30}, {.40, .30}}, SKY, .03); p.S({{-.80, -.10}, {.84, -.10}}, .055, YELLOW); for (int i = 0; i < 4; i++) p.S({{-.60 + i * .22, .08}, {-.60 + i * .22, .30}}, .035, own * .5); for (double u : {-.58, -.28, .28, .58}) p.Wheel(u, -.44, .15); p.Rails(-.66); break;
		case Icon::Electric: p.G({{-.86, -.32}, {.86, -.32}, {.72, .36}, {-.72, .36}}, own, .07); p.G({{.48, .02}, {.70, .02}, {.64, .24}, {.48, .24}}, SKY, .03); p.G({{-.48, .02}, {-.70, .02}, {-.64, .24}, {-.48, .24}}, SKY, .03); p.G({{.06, .28}, {.20, .28}, {.10, .10}, {.20, .10}, {-.10, -.22}, {-.02, .02}, {-.12, .02}}, YELLOW, .03); p.S({{-.30, .40}, {.0, .60}, {-.26, .80}}, .04, INK); p.S({{-.48, .82}, {.02, .82}}, .05, STEEL); for (double u : {-.58, -.28, .28, .58}) p.Wheel(u, -.44, .15); p.Rails(-.66); break;
		case Icon::Coach: p.R(-.88, -.30, .88, .38, own, .06); p.R(-.88, -.06, .88, .24, CREAM, .03); for (int i = 0; i < 5; i++) p.R(-.76 + i * .32, -.02, -.54 + i * .32, .20, SKY, .03); p.R(-.92, .34, .92, .52, INK, .08); for (double u : {-.62, -.34, .34, .62}) p.Wheel(u, -.44, .14); p.Rails(-.66); break;
		case Icon::Wagon: p.A({{-.70, .22}, {-.40, .52}, {0, .60}, {.40, .52}, {.70, .22}}, INK); p.In(0, .08, 1).Hopper(EARTH); p.Rails(-.72); break;
		case Icon::Bus: p.Bus(own, false); break;
		case Icon::Truck: p.Truck(own); break;
		case Icon::Tram: p.Bus(own, true); break;
		case Icon::Ship: p.Boat(own); break;
		case Icon::Aircraft: p.Plane(own); break;
		case Icon::Helicopter: p.S({{-.86, .72}, {.66, .72}}, .05, STEEL); p.S({{-.12, .40}, {-.12, .72}}, .05, INK); p.S({{.0, .16}, {.86, .28}}, .085, own); p.G({{.76, .20}, {.92, .20}, {.92, .52}, {.80, .52}}, own, .04); p.B(-.18, .08, .48, .40, own); p.A({{-.62, .02}, {-.48, .32}, {-.20, .40}, {-.22, .04}}, SKY, .08); p.S({{-.60, -.52}, {.26, -.52}}, .05, INK); for (double u : {-.38, .04}) p.S({{u, -.26}, {u, -.50}}, .04, INK); break;
		case Icon::Car: p.A({{-.46, .02}, {-.30, .40}, {.0, .48}, {.28, .40}, {.50, .02}}, own * .85); p.G({{-.34, .06}, {-.24, .28}, {-.04, .32}, {-.04, .06}}, SKY, .03); p.G({{.06, .06}, {.06, .32}, {.22, .28}, {.36, .06}}, SKY, .03); p.R(-.86, -.32, .86, .08, own, .16); p.Wheel(-.48, -.34, .21); p.Wheel(.48, -.34, .21); p.B(.82, -.06, .05, .07, YELLOW); break;
		case Icon::MonorailTrain: for (double s : {-1.0, 1.0}) p.S({{s * .10, .06}, {s * .10, .06}}, .22, own * .7); p.A({{-.90, -.22}, {-.86, .16}, {-.62, .44}, {-.05, .46}, {-.05, -.24}}, own); p.A({{.90, -.22}, {.86, .16}, {.62, .44}, {.05, .46}, {.05, -.24}}, own); for (double s : {-1.0, 1.0}) { p.G({{s * .76, .10}, {s * .60, .32}, {s * .50, .32}, {s * .50, .10}}, INK, .03); p.R(s * .27 - .10, .10, s * .27 + .10, .32, SKY, .04); } p.S({{-.80, -.08}, {.80, -.08}}, .045, CREAM); p.R(-.94, -.50, .94, -.22, STONE, .05); p.R(-.14, -.80, .14, -.46, STONE, .04); break;
		case Icon::MaglevTrain: p.A({{-.90, -.30}, {-.90, .34}, {-.10, .40}, {.50, .18}, {.92, -.22}, {.80, -.34}}, WHITE); p.A({{.02, .30}, {.36, .20}, {.52, .04}, {.08, .06}}, INK, .05); p.S({{-.82, -.06}, {.66, -.16}}, .06, own); p.S({{-.78, .16}, {-.14, .16}}, .05, SKY); p.R(-.94, -.62, .94, -.46, STONE, .05); p.S({{-.8, -.41}, {.8, -.41}}, .02, 0x7FE3F0); break;
		/* What a vehicle does. */
		case Icon::Start: p.B(0, 0, .82, .82, GREEN); p.G({{-.24, -.40}, {.46, 0}, {-.24, .40}}, WHITE, .08); break;
		case Icon::Halt: p.G({{-.34, -.80}, {.34, -.80}, {.80, -.34}, {.80, .34}, {.34, .80}, {-.34, .80}, {-.80, .34}, {-.80, -.34}}, RED, .04); p.R(-.32, -.32, .32, .32, WHITE, .07); break;
		case Icon::TurnRound: p.S({{-.62, -.42}, {.34, -.42}}, .12, BRASS); p.Arc(.34, -.02, .40, -Pi / 2, Pi / 2, .12, BRASS); p.S({{.34, .38}, {-.36, .38}}, .12, BRASS); p.Head(-.80, .38, Pi, .36, C(BRASS)); break;
		case Icon::PassSignal: p.In(-.42, .06, .84).S({{0, -.95}, {0, .45}}, .09, INK); p.R(-.68, .20, -.16, .86, INK, .14); p.B(-.42, .53, .17, .17, RED); p.Arrow(-.75, -.45, .88, -.45, .12, GREEN); break;
		case Icon::ToDepot: p.In(.18, .10, .82).S({{-.80, .16}, {0, .68}, {.80, .16}}, .10, own); p.In(.18, .10, .82).G({{-.68, -.70}, {-.68, .16}, {0, .55}, {.68, .16}, {.68, -.70}}, 0xC4694A, .05); p.In(.18, .10, .82).G({{-.38, -.72}, {-.38, .06}, {.38, .06}, {.38, -.72}}, INK, .06); p.Arrow(-.90, -.22, .30, -.22, .12, GREEN); break;
		case Icon::Refit: p.In(0, -.30, .72).Hopper(EARTH); p.Round(0, .18, .42, .95 * Pi, .18 * Pi, .09, BRASS); p.Box(0, .02, .36, 0xC9A06A); break;
		case Icon::Service: p.Spanner(.85, STEEL); break;
		case Icon::Renew: p.In(0, -.18, .66).Loco(0, -.10, 1); p.Round(0, 0, .74, .88 * Pi, .15 * Pi, .085, GREEN); p.Round(0, 0, .74, 1.88 * Pi, 1.15 * Pi, .085, GREEN); break;
		case Icon::Sell: p.G({{-.80, .10}, {-.10, .80}, {.62, .72}, {.72, .10}, {-.02, -.72}}, BRASS, .07); p.B(.40, .44, .11, .11, INK); p.S({{.40, .46}, {.70, .88}}, .03, CREAM, true); p.S({{-.35, .06}, {.08, .42}}, .06, CREAM); p.S({{-.16, -.18}, {.18, .12}}, .06, CREAM); break;
		case Icon::Orders: p.Doc(); for (int i = 0; i < 3; i++) { const double z = .34 - i * .38; p.B(-.32, z, .11, .11, i == 0 ? GREEN : i == 1 ? BRASS : RED); p.S({{-.10, z}, {.36, z}}, .055, GREY); } p.S({{-.32, .24}, {-.32, .06}}, .025, INK); p.S({{-.32, -.14}, {-.32, -.32}}, .025, INK); break;
		case Icon::SkipOrder: p.G({{-.74, -.50}, {-.02, 0}, {-.74, .50}}, BRASS, .08); p.G({{-.02, -.50}, {.58, 0}, {-.02, .50}}, BRASS, .08); p.S({{.72, -.50}, {.72, .50}}, .10, BRASS); break;
		case Icon::Shared: for (double s : {-1.0, 1.0}) { Line q; for (int i = 0; i <= 24; i++) { const double t = 2 * Pi * i / 24, a = .40 * std::cos(t), b = .24 * std::sin(t); q.push_back({s * .28 + (a - b) * .72, s * .28 + (a + b) * .72}); } p.S(q, .10, s < 0 ? BRASS : STEEL); } break;
		case Icon::FullLoad: p.Box(-.32, .14, .50, 0xC9A06A); p.Box(.26, .14, .50, 0xD98A5C); p.Box(-.02, .52, .40, 0xC9A06A); p.In(0, -.22, 1).Hopper(GREEN); break;
		case Icon::Unload: p.In(-.14, -.28, .82).Hopper(0x5C7F9E); p.Round(.10, -.02, .52, .72 * Pi, .10 * Pi, .10, BRASS); p.Box(.70, -.78, .38, 0xC9A06A); break;
		case Icon::Transfer: p.Box(0, -.26, .56, 0xC9A06A); p.Arrow(-.80, .56, .82, .56, .10, GREEN); p.Arrow(.80, -.60, -.82, -.60, .10, BLUE); break;
		case Icon::Wait: p.R(-.56, .68, .56, .86, WOOD, .06); p.R(-.56, -.86, .56, -.68, WOOD, .06); p.G({{-.40, .66}, {.40, .66}, {.38, .36}, {.06, .0}, {.38, -.36}, {.40, -.66}, {-.40, -.66}, {-.38, -.36}, {-.06, 0}, {-.38, .36}}, SKY, .04); p.G({{-.27, .34}, {.27, .34}, {0, .06}}, YELLOW, .03); p.G({{-.30, -.62}, {.30, -.62}, {0, -.30}}, YELLOW, .04); break;
		case Icon::Condition: p.S({{0, -.80}, {0, -.20}}, .12, STEEL); p.S({{0, -.20}, {-.42, .30}}, .12, STEEL); p.S({{0, -.20}, {.42, .30}}, .12, STEEL); p.Head(-.72, .68, .72 * Pi, .42, C(GREEN)); p.Head(.72, .68, .28 * Pi, .42, C(BRASS)); p.B(0, -.18, .20, .20, INK); break;
		case Icon::Timetable: p.Doc(); for (int i = 0; i < 3; i++) p.S({{-.36, .42 - i * .28}, {.10, .42 - i * .28}}, .05, GREY); p.Clock(.34, -.34, .48); break;
		case Icon::Group: p.In(-.10, .26, .60).Loco(0, -.10, 1); p.In(.12, -.44, .60).Truck(own); p.S({{-.70, .78}, {-.90, .78}, {-.90, -.78}, {-.70, -.78}}, .06, BRASS); p.S({{.70, .78}, {.90, .78}, {.90, -.78}, {.70, -.78}}, .06, BRASS); break;
		case Icon::Speed: p.B(0, -.10, .84, .84, INK); p.B(0, -.10, .70, .70, WHITE); for (int i = 0; i <= 6; i++) { const double a = Pi * (1.12 - 1.24 * i / 6); p.S({{.56 * std::cos(a), -.10 + .56 * std::sin(a)}, {.46 * std::cos(a), -.10 + .46 * std::sin(a)}}, .035, i > 4 ? RED : INK); } p.S({{0, -.10}, {.32, .26}}, .055, RED); p.B(0, -.10, .10, .10, INK); break;
		case Icon::Weight: p.Ring(0, .50, .20, .085, INK); p.G({{-.42, .34}, {.42, .34}, {.72, -.66}, {-.72, -.66}}, 0x59606A, .08, .16); p.S({{-.26, -.10}, {.26, -.10}}, .07, CREAM); p.S({{-.34, -.36}, {.34, -.36}}, .07, CREAM); break;
		case Icon::Power: p.G({{.10, .84}, {-.50, -.10}, {-.08, -.10}, {-.22, -.84}, {.52, .18}, {.10, .18}, {.42, .84}}, YELLOW, .05); break;
		case Icon::Age: p.R(-.72, -.76, .72, .62, WHITE, .08); p.R(-.72, .30, .72, .70, own, .08); for (double u : {-.40, .40}) p.S({{u, .56}, {u, .86}}, .06, INK); p.Round(0, -.24, .28, .80 * Pi, .25 * Pi - 2.0, .065, BRASS); break;
		case Icon::Broken: p.In(-.10, -.10, .84).Gear(0, 0, .86, GREY); p.S({{-.30, .56}, {-.02, .16}, {-.24, -.10}, {.06, -.62}}, .055, INK); p.B(.52, .46, .20, .16, WHITE); p.B(.70, .68, .16, .13, WHITE); break;
		case Icon::Crash: { Line q; for (int i = 0; i < 20; i++) { const double a = 2 * Pi * i / 20 + .1, r = i % 2 ? .44 : .84 - .12 * (i % 3); q.push_back({r * std::cos(a), r * std::sin(a)}); } p.G(q, RED, .04); Line w; for (int i = 0; i < 16; i++) { const double a = 2 * Pi * i / 16, r = i % 2 ? .26 : .50; w.push_back({r * std::cos(a), r * std::sin(a)}); } p.G(w, YELLOW, .03); break; }
		case Icon::Lost: p.S({{0, -.80}, {0, .10}}, .08, WOOD); p.G({{-.70, .10}, {.50, .10}, {.78, .42}, {.50, .74}, {-.70, .74}}, CREAM, .05); p.S({{-.20, .50}, {-.02, .62}, {.16, .52}, {.10, .38}, {-.01, .32}}, .055, RED, true); p.B(-.01, .20, .06, .06, RED); break;
		/* Windows. */
		case Icon::Money: for (int i = 0; i < 4; i++) { p.B(-.34, -.62 + i * .22, .44, .19, 0xD9942B); p.B(-.34, -.57 + i * .22, .44, .19, YELLOW); } p.Coin(.38, -.18, .48); break;
		case Icon::Loan: p.G({{-.84, .30}, {.84, .30}, {0, .82}}, CREAM, .05); p.Coin(0, .48, .15); for (double u : {-.58, -.19, .19, .58}) p.R(u - .10, -.52, u + .10, .26, STONE, .04); p.R(-.88, -.74, .88, -.50, CREAM, .05); break;
		case Icon::Towns: p.House(-.44, -.62, .72, own); p.R(.10, -.62, .44, .34, STONE, .03); p.G({{.02, .32}, {.52, .32}, {.27, .84}}, C(BLUE), .05); p.B(.27, .12, .10, .10, WHITE); p.House(.62, -.66, .52, C(ORANGE)); break;
		case Icon::Industries: p.Works(); break;
		case Icon::News: p.R(-.74, -.72, .66, .76, WHITE, .05); p.S({{.72, -.60}, {.72, .40}}, .08, C(WHITE) * .8); p.S({{-.54, .54}, {.46, .54}}, .085, INK); p.R(-.58, -.10, -.06, .32, SKY, .03); p.A({{-.56, -.08}, {-.40, .10}, {-.24, .0}, {-.08, .14}, {-.08, -.09}}, GRASS, .04); for (int i = 0; i < 3; i++) p.S({{.10, .26 - i * .16}, {.48, .26 - i * .16}}, .035, GREY); for (int i = 0; i < 3; i++) p.S({{-.54, -.26 - i * .15}, {.48, -.26 - i * .15}}, .035, GREY); break;
		case Icon::Companies: p.Building(-.52, -.70, .80, C(BLUE), 3); p.Building(.52, -.70, .80, C(ORANGE), 2); p.Building(0, -.74, .95, own, 4); break;
		case Icon::Headquarters: p.Building(0, -.72, 1.35, C(CREAM), 3); p.R(-.70, -.74, .70, -.36, STONE, .04); p.R(-.14, -.74, .14, -.42, own, .04); p.Flag(0, .60, .32, own); break;
		case Icon::Game: p.Gear(0, 0, .88, BRASS); break;
		case Icon::Map: p.G({{-.84, -.54}, {-.30, -.72}, {-.30, .52}, {-.84, .70}}, 0xC9E0A0, .04); p.G({{-.28, -.72}, {.28, -.54}, {.28, .70}, {-.28, .52}}, 0xA9D07C, .04); p.G({{.30, -.54}, {.84, -.72}, {.84, .52}, {.30, .70}}, 0xC9E0A0, .04); p.S({{-.70, -.20}, {-.30, .0}, {.10, -.24}, {.70, .02}}, .06, WATER, true); p.In(.30, .30, .55).Pin(0, .10, 1, own); break;
		case Icon::League: p.Arc(-.46, .36, .24, .4 * Pi, 1.6 * Pi, .07, BRASS); p.Arc(.46, .36, .24, -.6 * Pi, .6 * Pi, .07, BRASS); p.A({{-.50, .80}, {.50, .80}, {.46, .25}, {.18, -.14}, {-.18, -.14}, {-.46, .25}}, YELLOW, .16); p.R(-.09, -.46, .09, -.08, BRASS, .04); p.R(-.42, -.80, .42, -.44, WOOD, .06); p.Star(0, .38, .24, WHITE); break;
		case Icon::Graph: p.R(-.60, -.70, -.32, -.14, BLUE, .05); p.R(-.16, -.70, .12, .18, ORANGE, .05); p.R(.28, -.70, .56, .52, GREEN, .05); p.S({{-.80, .72}, {-.80, -.76}, {.82, -.76}}, .06, CREAM); p.Arrow(-.56, .16, .60, .86, .05, C(RED)); break;
		case Icon::Subsidy: p.R(-.66, -.72, .66, .12, own, .05); p.R(-.76, .06, .76, .34, own * 1.15, .05); p.R(-.13, -.72, .13, .34, BRASS, .03); p.A({{0, .34}, {-.16, .62}, {-.50, .72}, {-.46, .40}}, BRASS); p.A({{0, .34}, {.16, .62}, {.50, .72}, {.46, .40}}, BRASS); p.Coin(0, -.24, .30); break;
		case Icon::Report: p.R(-.64, -.80, .64, .80, own, .08); p.R(-.52, -.74, .70, .74, WHITE, .04); p.R(-.64, -.80, -.40, .80, own, .06); p.R(-.18, .28, .48, .54, BRASS, .04); for (int i = 0; i < 4; i++) p.S({{-.16, .08 - i * .19}, {.46, .08 - i * .19}}, .035, GREY); break;
		case Icon::Goals: p.B(-.08, -.10, .72, .72, RED); p.B(-.08, -.10, .52, .52, WHITE); p.B(-.08, -.10, .33, .33, RED); p.B(-.08, -.10, .13, .13, WHITE); p.S({{-.08, -.10}, {.74, .72}}, .045, INK); for (double s : {.50, .64, .78}) { p.S({{s, s}, {s + .16, s + .02}}, .045, BRASS); p.S({{s, s}, {s + .02, s + .16}}, .045, BRASS); } break;
		case Icon::Story: p.G({{0, -.58}, {-.86, -.44}, {-.86, .56}, {0, .42}}, WHITE, .05); p.G({{0, -.58}, {.86, -.44}, {.86, .56}, {0, .42}}, C(WHITE) * .92, .05); p.S({{-.90, -.54}, {0, -.70}, {.90, -.54}}, .06, own); for (int i = 0; i < 3; i++) { p.S({{-.68, .30 - i * .24}, {-.20, .22 - i * .24}}, .035, GREY); if (i) p.S({{.68, .30 - i * .24}, {.20, .22 - i * .24}}, .035, GREY); } p.Star(.45, .24, .17, BRASS); break;
		case Icon::Settings: for (int i = 0; i < 3; i++) { const double z = .52 - i * .52, u = i == 1 ? .34 : i ? -.10 : -.36; p.S({{-.78, z}, {.78, z}}, .065, CREAM); p.B(u, z, .19, .19, i == 0 ? own : i == 1 ? C(BRASS) : C(GREEN)); } break;
		case Icon::Sound: p.Speaker(); for (int i = 0; i < 3; i++) p.Arc(-.10, 0, .30 + i * .26, -.26 * Pi, .26 * Pi, .06, BRASS); break;
		case Icon::Mute: p.Speaker(); p.S({{.22, -.30}, {.80, .30}}, .11, RED); p.S({{.22, .30}, {.80, -.30}}, .11, RED); break;
		case Icon::PreviousSong: p.R(-.80, -.58, -.56, .58, CREAM, .08); p.G({{.10, .56}, {-.50, 0}, {.10, -.56}}, CREAM, .09); p.G({{.78, .56}, {.18, 0}, {.78, -.56}}, CREAM, .09); break;
		case Icon::NextSong: p.R(.56, -.58, .80, .58, CREAM, .08); p.G({{-.10, -.56}, {.50, 0}, {-.10, .56}}, CREAM, .09); p.G({{-.78, -.56}, {-.18, 0}, {-.78, .56}}, CREAM, .09); break;
		/* What a company can ask of a town. */
		case Icon::Adverts: p.G({{-.50, -.14}, {-.34, -.70}, {-.10, -.70}, {-.16, -.14}}, WOOD, .05); p.G({{-.62, -.20}, {.46, -.58}, {.46, .72}, {-.62, .34}}, own, .06); p.R(-.80, -.22, -.52, .36, CREAM, .08); p.B(.48, .07, .15, .68, BRASS); for (int i = 0; i < 3; i++) p.S({{.74, .07 + (i - 1) * .22}, {.94, .07 + (i - 1) * .40}}, .06, YELLOW); break;
		case Icon::RoadWorks: p.G({{-.86, -.66}, {.86, -.66}, {0, .86}}, RED, .10); p.G({{-.56, -.48}, {.56, -.48}, {0, .50}}, YELLOW, .05); p.B(.07, .20, .095, .095, INK); p.S({{.05, .08}, {.13, -.16}, {.24, -.40}}, .11, INK); p.S({{.12, -.14}, {-.02, -.40}}, .10, INK); p.S({{.05, .04}, {-.12, -.14}}, .07, INK); p.S({{.02, .04}, {-.22, -.34}}, .045, INK); p.B(-.34, -.42, .13, .08, INK); break;
		case Icon::Statue: { const V3 stone = C(0x8FB09A); p.R(-.48, -.86, .48, -.66, STONE, .05); p.R(-.36, -.70, .36, -.30, STONE, .05); p.R(-.20, -.60, .20, -.40, own, .03); p.S({{-.10, -.28}, {-.05, .05}}, .13, stone); p.S({{.12, -.28}, {.05, .05}}, .13, stone); p.A({{-.26, -.04}, {-.20, .38}, {0, .46}, {.20, .38}, {.26, -.04}}, stone, .12); p.S({{.14, .32}, {.42, .36}, {.72, .52}}, .11, stone); p.S({{-.16, .32}, {-.36, .14}, {-.18, .04}}, .10, stone); p.B(0, .58, .15, .16, stone); p.R(-.24, .66, .24, .73, stone * .85, .03); p.R(-.14, .70, .14, .92, stone * .85, .03); break; }
		case Icon::NewBuildings: p.Hill(-.52); p.R(-.70, -.62, .16, -.52, STONE, .03); for (double u : {-.62, -.27, .08}) p.S({{u, -.54}, {u, .16}}, .07, WOOD); for (double v : {-.20, .16}) p.S({{-.66, v}, {.12, v}}, .07, WOOD); p.S({{-.70, .16}, {-.27, .50}, {.16, .16}}, .07, WOOD); p.S({{.56, -.60}, {.56, .84}}, .09, BRASS); p.S({{-.30, .74}, {.88, .74}}, .08, BRASS); p.S({{.56, .92}, {-.10, .76}}, .03, INK); p.R(.70, .50, .90, .72, GREY, .03); p.S({{-.16, .72}, {-.16, .58}}, .03, INK); break;
		case Icon::Exclusive: p.G({{-.70, -.44}, {.70, -.44}, {.84, .42}, {.38, .06}, {0, .70}, {-.38, .06}, {-.84, .42}}, YELLOW, .06, .16); p.R(-.72, -.66, .72, -.40, BRASS, .06); p.B(-.84, .48, .11, .11, RED); p.B(.84, .48, .11, .11, RED); p.B(0, .76, .13, .13, own); for (double u : {-.42, 0.0, .42}) p.B(u, -.53, .08, .08, u == 0 ? own : C(BLUE)); break;
		case Icon::Bribe: p.R(-.20, .0, .56, .74, GREEN, .05); p.R(-.44, -.06, .32, .62, C(GREEN) * 1.25, .05); p.B(-.06, .30, .15, .15, CREAM); p.R(-.80, -.72, .80, .22, WHITE, .06); p.S({{-.76, .18}, {0, -.34}, {.76, .18}}, .05, C(STONE) * .85); p.B(0, -.32, .16, .16, RED); break;
		/* More views, windows and settings. */
		case Icon::Heights: p.B(0, -.02, .88, .74, 0xA9D07C); p.B(.04, .02, .64, .53, 0xD9CF86); p.B(.08, .07, .42, .34, 0xCB9A5C); p.B(.11, .11, .21, .17, WHITE); break;
		case Icon::Noise: p.A({{-.10, .56}, {.24, .74}, {.52, .52}, {.54, .16}, {.30, -.14}, {.22, -.42}, {.0, -.68}, {-.22, -.52}, {-.16, -.10}, {-.26, .24}}, SKIN, .2); p.S({{.0, .38}, {.22, .50}, {.36, .30}, {.20, .06}, {.06, -.06}, {.06, -.30}}, .07, C(SKIN) * .72, true); for (int i = 0; i < 3; i++) p.Arc(-.10, .08, .38 + i * .22, .84 * Pi, 1.16 * Pi, .065, i ? C(ORANGE) : C(RED)); break;
		case Icon::SeeThrough: for (int i = 0; i < 3; i++) { const double v = -.40 + i * .38; p.G({{-.82, v}, {0, v - .36}, {.82, v}, {0, v + .36}}, i == 0 ? C(EARTH) : i == 1 ? C(GRASS) : C(SKY), .04); } break;
		case Icon::Pinned: p.S({{.0, -.16}, {.0, -.88}}, .06, STEEL); p.G({{-.52, -.20}, {.52, -.20}, {.26, .10}, {-.26, .10}}, own, .06); p.R(-.22, .04, .22, .52, own, .06); p.R(-.40, .48, .40, .76, own * 1.15, .08); break;
		case Icon::RollUp: p.R(-.78, .30, .78, .74, own, .08); p.S({{-.56, .52}, {.20, .52}}, .06, WHITE); p.R(-.66, .06, .66, .34, C(WHITE) * .9, .05); p.G({{0, -.12}, {.52, -.62}, {.30, -.80}, {0, -.50}, {-.30, -.80}, {-.52, -.62}}, BRASS, .05); break;
		case Icon::Unroll: p.R(-.78, .30, .78, .74, own, .08); p.S({{-.56, .52}, {.20, .52}}, .06, WHITE); p.R(-.66, -.34, .66, .34, WHITE, .05); p.G({{0, -.86}, {.52, -.38}, {.30, -.20}, {0, -.48}, {-.30, -.20}, {-.52, -.38}}, BRASS, .05); break;
		case Icon::FullScreen: p.R(-.88, -.62, .88, .74, INK, .10); p.R(-.76, -.50, .76, .62, SKY, .05); for (double s : {-1.0, 1.0}) { p.Arrow(s * .12, .06 + s * .10, s * .60, .06 + s * .44, .075, C(WHITE)); p.Arrow(s * .12, .06 - s * .10, s * .60, .06 - s * .44, .075, C(WHITE)); } p.R(-.30, -.86, .30, -.70, GREY, .05); break;
		case Icon::Keyboard: p.R(-.92, -.52, .92, .52, C(STONE) * .85, .12); for (int j = 0; j < 2; j++) for (int i = 0; i < 5; i++) p.R(-.80 + i * .325, .10 - j * .30, -.80 + i * .325 + .27, .38 - j * .30, i == 2 && j == 0 ? own : C(WHITE), .05); p.R(-.50, -.42, .50, -.24, WHITE, .05); break;
		case Icon::Mouse: p.S({{0, .60}, {.06, .80}, {.34, .88}}, .055, INK, true); p.A({{-.46, .10}, {-.40, .48}, {0, .66}, {.40, .48}, {.46, .10}, {.44, -.44}, {0, -.84}, {-.44, -.44}}, WHITE, .2); p.A({{-.45, .10}, {-.39, .47}, {-.03, .64}, {-.03, .08}}, own, .08); p.S({{0, .62}, {0, .06}}, .035, INK); p.S({{-.44, .07}, {.44, .07}}, .035, INK); p.B(0, .30, .075, .15, GREY); break;
		case Icon::Currency: p.Coin(-.34, .24, .50); p.B(.34, -.26, .52, .52, 0x8E989C); p.B(.34, -.26, .43, .43, STEEL); p.S({{.52, -.02}, {.30, .02}, {.18, -.16}, {.18, -.36}, {.30, -.54}, {.52, -.50}}, .075, 0x6E787C, true); p.S({{.06, -.20}, {.36, -.20}}, .055, 0x6E787C); p.S({{.06, -.34}, {.36, -.34}}, .055, 0x6E787C); break;
		case Icon::Quality: p.R(-.86, -.68, .70, .60, WOOD, .07); p.R(-.72, -.54, .56, .46, SKY, .04); p.G({{-.70, -.52}, {-.30, .12}, {.02, -.24}, {.20, -.02}, {.54, -.52}}, GRASS, .03); p.B(.30, .22, .12, .12, YELLOW); for (auto [u, v, q] : {std::array{.66, .60, .34}, {.34, .84, .14}}) p.G({{u, v + q}, {u + q * .22, v + q * .22}, {u + q, v}, {u + q * .22, v - q * .22}, {u, v - q}, {u - q * .22, v - q * .22}, {u - q, v}, {u - q * .22, v + q * .22}}, YELLOW, .02); break;
		case Icon::Feast: p.G({{-.86, -.86}, {-.42, .20}, {.16, -.38}}, own, .05, .16); p.S({{-.70, -.48}, {-.48, -.70}}, .06, WHITE); p.S({{-.57, -.16}, {-.17, -.56}}, .06, WHITE); p.B(-.13, -.09, .40, .14, own * .7, -.77); p.S({{.0, .10}, {-.10, .40}, {.10, .56}, {-.02, .84}}, .06, YELLOW, true); p.S({{.18, -.12}, {.44, -.20}, {.62, -.02}, {.88, -.10}}, .06, BLUE, true); for (auto [u, v, c] : {std::tuple{.38, .34, RED}, {.70, .30, GREEN}, {.40, .72, ORANGE}, {.78, .70, PINK}, {-.44, .62, GREEN}, {.18, .10, YELLOW}}) p.B(u, v, .085, .085, c); break;
		case Icon::Disaster: for (int i = 0; i < 6; i++) { const double v = .62 - i * .27, w = .74 - i * .125; p.B(.05 * (i % 2 ? 1 : -1) - .02 * i, v, w, .17, C(GREY) * (1.12 - i * .07)); } p.G({{.34, -.34}, {.62, -.22}, {.56, -.56}}, RED, .04); p.R(-.66, -.56, -.42, -.34, WOOD, .03); p.B(.0, .64, .44, .07, C(GREY) * .62); break;
		case Icon::Rules: p.R(-.60, -.82, .60, .74, WOOD, .08); p.R(-.48, -.72, .48, .60, WHITE, .04); p.R(-.24, .56, .24, .84, STEEL, .06); for (int i = 0; i < 3; i++) { const double v = .32 - i * .34; p.S({{-.38, v}, {-.29, v - .10}, {-.13, v + .10}}, .055, i < 2 ? C(GREEN) : C(GREY)); p.S({{.02, v}, {.36, v}}, .045, GREY); } break;
		/* The bars to build with. */
		case Icon::Scenic: p.R(-.88, -.72, .88, .74, WOOD, .08); p.R(-.74, -.58, .74, .60, SKY, .03); p.B(.44, .32, .15, .15, YELLOW); p.A({{-.72, -.10}, {-.40, .34}, {-.12, .06}, {.16, .24}, {.72, -.12}, {.72, -.26}, {-.72, -.26}}, LEAF, .06); p.R(-.73, -.42, .73, -.16, WATER, .02); p.G({{-.73, -.57}, {.73, -.57}, {.73, -.42}, {.10, -.38}, {-.73, -.30}}, GRASS, .02, .05); p.Fir(-.48, -.44, .56, 0x3F7A3C); p.G({{.22, -.22}, {.58, -.22}, {.40, .08}}, WHITE, .02); break;
		case Icon::Shops: p.R(-.72, -.76, -.62, .40, WOOD, .02); p.R(.62, -.76, .72, .40, WOOD, .02); p.R(-.80, -.76, .80, -.30, 0xC9924F, .05); for (int i = 0; i < 3; i++) { p.B(-.48 + i * .48, -.24, .22, .16, i == 0 ? RED : i == 1 ? ORANGE : GREEN); p.B(-.38 + i * .48, -.12, .13, .12, i == 0 ? RED : i == 1 ? ORANGE : GREEN); } for (int i = 0; i < 6; i++) { const double u = -.90 + i * .30; p.G({{u + .06 - u * .04, .78}, {u + .24 - u * .04, .78}, {u + .30, .30}, {u, .30}}, i % 2 ? C(WHITE) : own, .02); p.B(u + .15, .28, .14, .11, i % 2 ? C(WHITE) : own); } break;
		/* Great works of towns. */
		case Icon::Park: p.Hill(-.34); p.G({{-.16, -.80}, {.16, -.80}, {.05, -.30}, {-.05, -.30}}, 0xE8CF9A, .04); p.Tree(-.60, -.40, .95); p.Tree(.64, -.36, .80, 0x7CB04A); p.B(0, -.26, .38, .13, STONE); p.B(0, -.23, .28, .08, WATER); p.R(-.06, -.24, .06, .10, STONE, .03); p.B(0, .12, .20, .07, STONE); for (double k : {-1.0, 1.0}) p.S({{0, .18}, {k * .10, .40}, {k * .24, .28}, {k * .28, .0}}, .055, WATER, true); break;
		case Icon::MarketHall: p.R(-.86, -.72, .86, .04, 0xC4694A, .03); for (double u : {-.58, 0.0, .58}) { p.R(u - .20, -.70, u + .20, -.24, INK, .03); p.Arc(u, -.26, .16, 0, Pi, .08, CREAM); p.B(u, -.60, .16, .12, u < 0 ? RED : u > 0 ? GREEN : ORANGE); } p.G({{-.96, .02}, {.96, .02}, {.70, .36}, {-.70, .36}}, STEEL, .04); p.R(-.48, .32, .48, .54, SKY, .03); for (double u : {-.24, 0.0, .24}) p.S({{u, .34}, {u, .52}}, .03, WHITE); p.G({{-.58, .52}, {.58, .52}, {.36, .74}, {-.36, .74}}, STEEL, .04); p.In(0, .68, .28).Flag(0, 0, 1, own); break;
		case Icon::Theatre: p.R(-.94, -.82, .94, -.68, STONE, .03); p.R(-.80, -.70, .80, .10, 0xC9836B, .03); for (int i = 0; i < 4; i++) p.R(-.74 + i * .43, -.68, -.55 + i * .43, .12, CREAM, .04); p.R(-.18, -.68, .18, -.20, own * .8, .04); p.R(-.90, .08, .90, .24, STONE, .03); p.G({{-.88, .24}, {.88, .24}, {0, .74}}, CREAM, .05); p.B(-.13, .40, .13, .15, YELLOW); p.B(.14, .38, .13, .15, WHITE); for (double u : {-.17, -.09, .10, .18}) p.B(u, u < 0 ? .43 : .41, .025, .03, INK); p.S({{-.19, .34}, {-.13, .30}, {-.07, .34}}, .03, INK, true); p.S({{.08, .30}, {.14, .34}, {.20, .30}}, .03, INK, true); break;
		case Icon::Stadium: p.B(0, -.10, .94, .60, STONE); p.B(0, -.02, .82, .48, own); p.B(0, -.06, .60, .32, CREAM); p.B(0, -.08, .52, .26, GRASS); p.S({{0, -.32}, {0, .16}}, .03, WHITE); p.Ring(0, -.08, .11, .03, WHITE); for (double k : {-1.0, 1.0}) { p.S({{k * .78, .16}, {k * .78, .80}}, .05, STEEL); p.R(k * .78 - .16, .70, k * .78 + .16, .90, YELLOW, .04); } break;
		case Icon::Aqueduct: p.R(-.92, .30, .92, .62, WATER, .04); p.R(-.92, .54, .92, .68, STONE, .03); p.G({{-.92, .34}, {.92, .34}, {.92, .06}, {-.92, .06}}, STONE, .03); for (double u : {-.80, 0.0, .80}) p.R(u - .12, -.80, u + .12, .16, STONE, .03); for (double u : {-.40, .40}) p.Arc(u, -.12, .29, 0, Pi, .06, 0xBFA988); p.In(.0, .66, .42).Boat(own); break;
		case Icon::TramStop: p.S({{-.52, -.78}, {-.52, .55}}, .06, INK); p.R(-.84, .24, -.20, .86, BLUE, .10); p.B(-.52, .55, .20, .20, WHITE); p.In(.26, -.24, .62).Bus(own, true); break;
		case Icon::DepotRoad: case Icon::DepotTram: p.G({{-.88, -.66}, {-.88, .22}, {0, .72}, {.88, .22}, {.88, -.66}}, 0xC4694A, .05); p.S({{-.92, .20}, {0, .76}, {.92, .20}}, .09, own); p.R(-.66, -.70, .66, .16, INK, .05); p.In(0, -.30, .62).Bus(icon == Icon::DepotTram ? C(CREAM) * .9 : C(YELLOW), icon == Icon::DepotTram); break;
		case Icon::Hangar: p.G({{-.90, -.62}, {-.90, .10}, {-.60, .46}, {-.20, .64}, {.20, .64}, {.60, .46}, {.90, .10}, {.90, -.62}}, STEEL, .05); p.S({{-.92, .10}, {-.60, .50}, {0, .70}, {.60, .50}, {.92, .10}}, .09, own, true); p.R(-.70, -.66, .70, .20, INK, .04); p.In(0, -.26, .60).Plane(C(YELLOW)); break;
		case Icon::Rotate: p.Round(0, 0, .62, .75, .75 + 4.6, .13, BRASS); p.G({{-.26, -.24}, {.26, -.24}, {.26, .10}, {0, .32}, {-.26, .10}}, own, .05); break;
		case Icon::Mirror: for (int k = 0; k < 4; k++) p.S({{0, .78 - k * .46}, {0, .62 - k * .46}}, .055, INK); p.G({{-.18, -.55}, {-.18, .55}, {-.86, -.55}}, own, .05); p.G({{.18, -.55}, {.18, .55}, {.86, -.55}}, C(CREAM) * .85, .05); break;
		case Icon::Straight: p.S({{-.62, -.62}, {.62, .62}}, .13, ROAD); for (double k : {-.36, 0.0, .36}) p.S({{k - .07, k - .07}, {k + .07, k + .07}}, .035, WHITE); for (double k : {-1.0, 1.0}) p.B(k * .68, k * .68, .20, .20, own); break;
		case Icon::Curve: p.S({{-.68, -.60}, {-.10, -.58}, {.42, -.20}, {.60, .60}}, .13, ROAD, true); p.S({{-.10, -.56}, {.05, -.50}}, .035, WHITE); p.S({{.36, -.25}, {.44, -.10}}, .035, WHITE); p.B(-.70, -.60, .20, .20, own); p.B(.60, .66, .20, .20, own); break;
		case Icon::KeepSlope: p.G({{-.88, -.66}, {.88, -.66}, {.88, .30}}, GRASS, .05); p.S({{-.88, -.56}, {.88, .40}}, .10, ROAD); p.S({{-.52, .06}, {.52, .62}}, .075, BRASS); p.S({{-.52, .30}, {.52, .86}}, .075, BRASS); break;
		case Icon::Join: p.House(-.44, -.56, .72, own); p.House(.44, -.56, .72, C(BLUE)); p.Arc(0, .34, .44, .35, Pi - .35, .09, BRASS); p.S({{-.8, -.66}, {.8, -.66}}, .07, STONE); break;
		case Icon::Spacing: for (double k : {-1.0, 1.0}) { p.S({{k * .66, -.70}, {k * .66, .50}}, .07, INK); p.R(k * .66 - .18, .20, k * .66 + .18, .84, INK, .12); p.B(k * .66, .64, .10, .10, RED); p.B(k * .66, .40, .10, .10, GREEN); p.Arrow(k * .02, -.36, k * .50, -.36, .07, BRASS); } break;
		case Icon::Ruler: p.G({{-.88, -.40}, {-.56, -.72}, {.88, .40}, {.56, .72}}, YELLOW, .06); for (int k = 0; k < 6; k++) { const double t = .10 + k * .155, u = -.88 + 1.44 * t, v = -.40 + 1.12 * t, l = k % 2 ? .12 : .20; p.S({{u + .05, v - .05}, {u + l, v - l}}, .035, INK); } break;
		case Icon::WaypointRoad: p.G({{-.84, -.82}, {.84, -.82}, {.40, .02}, {-.40, .02}}, ROAD, .05); for (double z : {-.72, -.36}) p.S({{0, z}, {0, z + .16}}, .05, WHITE); p.Pin(0, .26, .72, own); break;
		case Icon::WaypointAir: p.CloudShape(0, -.52, .88, WHITE); p.Pin(0, .26, .72, own); break;
		case Icon::Music: p.S({{-.30, -.50}, {-.30, .62}, {.52, .80}, {.52, -.32}}, .075, INK); p.S({{-.30, .52}, {.52, .70}}, .12, INK); p.B(-.46, -.54, .25, .19, own, .3); p.B(.36, -.36, .25, .19, own, .3); break;
		case Icon::Save: p.G({{-.74, -.74}, {.74, -.74}, {.74, .46}, {.46, .74}, {-.74, .74}}, BLUE, .07); p.R(-.40, .24, .36, .78, STEEL, .04); p.R(.08, .34, .26, .68, INK, .03); p.R(-.54, -.76, .54, -.02, WHITE, .05); p.S({{-.34, -.24}, {.34, -.24}}, .04, GREY); p.S({{-.34, -.48}, {.34, -.48}}, .04, GREY); break;
		case Icon::Load: p.G({{-.80, -.60}, {.70, -.60}, {.70, .40}, {.0, .40}, {-.16, .60}, {-.80, .60}}, C(BRASS) * .75, .06); p.R(-.56, -.30, .52, .52, WHITE, .04); p.G({{-.80, -.64}, {.68, -.64}, {.88, .16}, {-.60, .16}}, BRASS, .06); break;
		case Icon::Credits: p.A({{0, -.76}, {-.56, -.26}, {-.84, .20}, {-.66, .62}, {-.28, .66}, {0, .40}, {.28, .66}, {.66, .62}, {.84, .20}, {.56, -.26}}, RED, .24); break;
		case Icon::Rivals: p.R(-.52, -.44, .52, .40, STEEL, .16); p.S({{0, .40}, {0, .68}}, .05, INK); p.B(0, .76, .12, .12, RED); for (double u : {-.22, .22}) { p.B(u, .06, .15, .15, INK); p.B(u, .06, .08, .08, 0x7FE3F0); } p.S({{-.24, -.26}, {.24, -.26}}, .055, INK); for (double u : {-.64, .64}) p.R(u - .10, -.18, u + .10, .18, GREY, .05); p.R(-.40, -.78, .40, -.50, own, .08); break;
		case Icon::Addons: p.G({{-.62, -.62}, {.46, -.62}, {.46, .46}, {-.62, .46}}, GREEN, .08); p.B(-.08, .56, .22, .22, GREEN); p.B(.60, -.08, .22, .22, GREEN); p.B(-.60, -.08, .18, .18, INK); p.B(-.08, -.62, .18, .18, INK); break;
		case Icon::Language: p.B(-.18, .22, .62, .50, WHITE); p.G({{-.56, -.10}, {-.20, -.20}, {-.62, -.50}}, WHITE, .04); p.S({{-.42, .06}, {-.18, .52}, {.06, .06}}, .055, INK); p.S({{-.32, .20}, {-.04, .20}}, .045, INK); p.B(.38, -.38, .50, .38, BLUE); p.G({{.60, -.62}, {.30, -.72}, {.72, -.86}}, BLUE, .04); p.S({{.14, -.26}, {.62, -.26}}, .045, WHITE); p.S({{.38, -.14}, {.38, -.26}, {.18, -.58}}, .045, WHITE, true); p.S({{.28, -.40}, {.60, -.60}}, .045, WHITE, true); break;
		case Icon::Players: p.Person(-.46, -.52, .86, C(BLUE), 0x9C6240, INK); p.Person(.46, -.52, .86, C(ORANGE), SKIN, 0xA8703A); p.Person(0, -.72, 1.12, own, 0xD69A6C); break;
		case Icon::Chat: p.B(-.10, .24, .74, .52, WHITE); p.G({{-.50, -.10}, {-.10, -.22}, {-.60, -.56}}, WHITE, .05); for (double u : {-.40, -.10, .20}) p.B(u, .24, .09, .09, INK); p.B(.46, -.48, .40, .28, own); p.G({{.56, -.66}, {.36, -.72}, {.74, -.88}}, own, .04); break;
		case Icon::Host: p.B(0, 0, .82, .82, WATER); p.A({{-.62, .30}, {-.30, .66}, {.05, .50}, {-.10, .20}, {-.30, -.02}, {-.52, .02}}, GRASS, .08); p.A({{.10, .10}, {.44, .24}, {.62, -.06}, {.36, -.50}, {.10, -.24}}, GRASS, .08); p.A({{-.44, -.34}, {-.18, -.38}, {-.14, -.62}, {-.34, -.56}}, GRASS, .06); break;
		case Icon::Finish: p.S({{-.62, -.86}, {-.62, .84}}, .07, WOOD); p.R(-.56, -.04, .80, .82, WHITE, .05); for (int j = 0; j < 3; j++) for (int i = 0; i < 5; i++) if ((i + j) % 2 == 0) p.R(-.53 + i * .262, .0 + j * .262, -.53 + i * .262 + .24, .24 + j * .262, INK, .02); break;
		/* On all windows. */
		case Icon::Pause: for (double u : {-.32, .32}) p.R(u - .20, -.66, u + .20, .66, CREAM, .09); break;
		case Icon::Play: p.G({{-.42, -.60}, {.58, 0}, {-.42, .60}}, GREEN, .10); break;
		case Icon::Fast: for (double u : {-.36, .36}) p.G({{u - .30, -.52}, {u + .32, 0}, {u - .30, .52}}, GREEN, .08); break;
		case Icon::Fastest: for (double u : {-.56, 0.0, .56}) p.G({{u - .22, -.46}, {u + .24, 0}, {u - .22, .46}}, GREEN, .07); break;
		case Icon::Close: p.S({{-.50, -.50}, {.50, .50}}, .17, RED); p.S({{-.50, .50}, {.50, -.50}}, .17, RED); break;
		case Icon::Back: p.Arrow(.76, 0, -.84, 0, .17, CREAM); break;
		case Icon::Next: p.Arrow(-.76, 0, .84, 0, .17, CREAM); break;
		case Icon::Up: p.Arrow(0, -.76, 0, .84, .17, CREAM); break;
		case Icon::Down: p.Arrow(0, .76, 0, -.84, .17, CREAM); break;
		case Icon::Plus: p.S({{-.62, 0}, {.62, 0}}, .18, GREEN); p.S({{0, -.62}, {0, .62}}, .18, GREEN); break;
		case Icon::Minus: p.S({{-.62, 0}, {.62, 0}}, .18, ORANGE); break;
		case Icon::Check: p.S({{-.60, -.02}, {-.18, -.46}, {.62, .50}}, .17, GREEN); break;
		case Icon::Search: p.Glass(-.18, .20, .52, SKY); break;
		case Icon::Filter: p.G({{-.76, .70}, {.76, .70}, {.18, -.06}, {.18, -.60}, {-.18, -.76}, {-.18, -.06}}, BRASS, .07); break;
		case Icon::Sort: for (int i = 0; i < 4; i++) p.S({{-.78, .60 - i * .40}, {-.42 + (3 - i) * .20, .60 - i * .40}}, .09, CREAM); p.Arrow(.58, .74, .58, -.80, .10, BRASS); break;
		case Icon::List: for (int i = 0; i < 3; i++) { p.B(-.64, .50 - i * .50, .13, .13, own); p.S({{-.30, .50 - i * .50}, {.74, .50 - i * .50}}, .10, CREAM); } break;
		case Icon::Help: p.B(0, 0, .84, .84, BLUE); p.S({{-.26, .24}, {-.16, .44}, {.06, .50}, {.27, .34}, {.20, .10}, {.0, -.04}, {.0, -.20}}, .095, WHITE, true); p.B(0, -.46, .11, .11, WHITE); break;
		case Icon::Info: p.B(0, 0, .84, .84, BLUE); p.B(0, .42, .12, .12, WHITE); p.S({{0, .10}, {0, -.46}}, .11, WHITE); break;
		case Icon::Warning: p.G({{-.74, -.60}, {.74, -.60}, {0, .72}}, YELLOW, .12, .16); p.S({{0, .30}, {0, -.12}}, .10, INK); p.B(0, -.40, .105, .105, INK); break;
		case Icon::Locked: p.Arc(0, .16, .36, 0, Pi, .10, STEEL); p.S({{-.36, .18}, {-.36, -.1}}, .10, STEEL); p.S({{.36, .18}, {.36, -.1}}, .10, STEEL); p.R(-.60, -.74, .60, .12, BRASS, .11); p.B(0, -.22, .13, .13, INK); p.S({{0, -.26}, {0, -.48}}, .06, INK); break;
		case Icon::Unlocked: p.Arc(0, .32, .36, 0, Pi, .10, STEEL); p.S({{-.36, .32}, {-.36, -.1}}, .10, STEEL); p.R(-.60, -.74, .60, .12, GREEN, .11); p.B(0, -.22, .13, .13, INK); p.S({{0, -.26}, {0, -.48}}, .06, INK); break;
		case Icon::Seen: case Icon::Hidden: p.A({{-.88, 0}, {-.46, .42}, {0, .56}, {.46, .42}, {.88, 0}, {.46, -.42}, {0, -.56}, {-.46, -.42}}, WHITE); p.B(0, 0, .34, .34, BLUE); p.B(0, 0, .17, .17, INK); p.B(-.11, .12, .07, .07, WHITE); if (icon == Icon::Hidden) p.S({{-.66, -.66}, {.66, .66}}, .11, RED); break;
		case Icon::Camera: p.R(-.32, .28, .24, .62, INK, .07); p.R(-.84, -.56, .84, .42, 0x59606A, .12); p.B(0, -.08, .40, .40, STEEL); p.B(0, -.08, .29, .29, BLUE); p.B(-.10, .02, .08, .08, WHITE); p.B(.62, .22, .09, .09, RED); break;
		case Icon::Home: p.House(0, -.72, 1.32, own); break;
		case Icon::Place: p.Pin(0, 0, 1.02, own); break;
		case Icon::Copy: p.R(-.72, -.36, .30, .80, C(WHITE) * .75, .07); p.R(-.30, -.80, .72, .36, WHITE, .07); for (int i = 0; i < 3; i++) p.S({{-.10, .10 - i * .26}, {.52, .10 - i * .26}}, .04, GREY); break;
		case Icon::Edit: p.G({{-.70, -.70}, {-.60, -.32}, {-.32, -.60}}, 0xF2C99A, .04); p.G({{-.56, -.28}, {.36, .64}, {.64, .36}, {-.28, -.56}}, YELLOW, .04); p.G({{.36, .64}, {.52, .80}, {.80, .52}, {.64, .36}}, PINK, .05); p.B(-.72, -.72, .07, .07, INK); break;
		case Icon::Colours: p.A({{-.80, .10}, {-.52, .64}, {.10, .76}, {.70, .48}, {.80, -.04}, {.44, -.26}, {.16, -.30}, {.14, -.62}, {-.20, -.74}, {-.64, -.44}}, WOOD); p.B(-.42, .26, .15, .15, RED); p.B(-.02, .46, .15, .15, YELLOW); p.B(.42, .30, .15, .15, GREEN); p.B(-.48, -.18, .15, .15, BLUE); p.B(-.10, -.42, .10, .10, INK); break;
		case Icon::Dice: p.G({{-.62, -.50}, {.40, -.70}, {.64, .32}, {-.38, .54}}, WHITE, .12, .18); for (P q : {P{-.32, -.26}, P{.01, -.08}, P{.34, .10}, P{-.18, .30}, P{.20, -.46}}) p.B(q.x, q.y, .10, .10, INK); break;
		case Icon::Bin: p.G({{-.54, .40}, {.54, .40}, {.42, -.78}, {-.42, -.78}}, GREY, .06); p.R(-.70, .38, .70, .60, 0x7E878C, .07); p.R(-.20, .58, .20, .76, 0x7E878C, .05); for (double u : {-.24, 0.0, .24}) p.S({{u, .16}, {u * .85, -.56}}, .04, 0x5C656A); break;
		/* Views of the map, and feelings. */
		case Icon::Owners: p.Hill(-.30); p.Flag(-.60, -.40, .85, C(BLUE)); p.Flag(.10, -.50, 1.05, own); break;
		case Icon::Traffic: p.In(-.34, .42, .58).R(-.86, -.32, .86, .08, C(BLUE), .16); p.In(-.34, .42, .58).A({{-.46, .02}, {-.30, .40}, {.0, .48}, {.28, .40}, {.50, .02}}, BLUE); p.In(-.34, .42, .58).Wheel(-.48, -.34, .21); p.In(-.34, .42, .58).Wheel(.48, -.34, .21); { Pen q = p.In(.26, -.34, .68); q.A({{-.46, .02}, {-.30, .40}, {.0, .48}, {.28, .40}, {.50, .02}}, own * .85); q.R(-.28, .08, .34, .30, SKY, .05); q.R(-.86, -.32, .86, .08, own, .16); q.Wheel(-.48, -.34, .21); q.Wheel(.48, -.34, .21); } p.S({{-.90, -.72}, {.90, -.72}}, .06, ROAD); break;
		case Icon::Flows: p.S({{-.76, .50}, {-.10, .46}, {.10, -.10}, {.40, -.40}}, .12, BLUE, true); p.Head(.84, -.62, -.18 * Pi, .42, C(BLUE)); p.S({{-.76, -.52}, {-.20, -.40}, {.10, .10}, {.40, .42}}, .09, ORANGE, true); p.Head(.82, .68, .18 * Pi, .36, C(ORANGE)); break;
		case Icon::Happy: p.Smile(1, GREEN); break;
		case Icon::Fair: p.Smile(-.1, YELLOW); break;
		case Icon::Sad: p.Smile(-1.6, RED); break;
		case Icon::Person: p.Person(0, -.68, 1.42, own); break;
		case Icon::House: p.House(0, -.72, 1.32, C(ORANGE)); break;
		case Icon::Trees: p.Fir(-.44, -.72, 1.12); p.Tree(.36, -.72, 1.18, GRASS); break;
		/* Weather and time. */
		case Icon::Sun: for (int i = 0; i < 8; i++) { const double a = i * Pi / 4; p.S({{.62 * std::cos(a), .62 * std::sin(a)}, {.82 * std::cos(a), .82 * std::sin(a)}}, .07, ORANGE); } p.B(0, 0, .46, .46, YELLOW); break;
		case Icon::Moon: p.A({{.12, .80}, {-.40, .62}, {-.70, .12}, {-.58, -.44}, {-.10, -.78}, {.46, -.66}, {.72, -.34}, {.30, -.36}, {-.04, -.10}, {-.10, .34}}, 0xF5E3A6, .16); p.Star(.48, .36, .22, YELLOW); break;
		case Icon::Cloud: p.CloudShape(0, -.05, 1.15, WHITE); break;
		case Icon::Rain: p.CloudShape(0, .28, 1.0, 0xC9D6DE); for (int i = 0; i < 3; i++) p.Drop(-.44 + i * .44, -.52 - (i % 2) * .16, .34, WATER); break;
		case Icon::Storm: p.CloudShape(0, .28, 1.0, 0x8794A2); p.G({{.10, .06}, {-.30, -.42}, {-.04, -.42}, {-.16, -.86}, {.36, -.26}, {.08, -.26}, {.30, .06}}, YELLOW, .04); break;
		case Icon::Snow: case Icon::Winter: { if (icon == Icon::Winter) { p.Fir(0, -.78, 1.38, 0x4F8F78); p.S({{-.30, .28}, {0, .12}, {.30, .28}}, .07, WHITE, true); p.S({{-.42, -.14}, {0, -.30}, {.42, -.14}}, .07, WHITE, true); p.S({{-.80, -.76}, {.80, -.76}}, .10, WHITE); break; } for (int i = 0; i < 6; i++) { const double a = i * Pi / 3 + Pi / 6, c = std::cos(a), s = std::sin(a); p.S({{0, 0}, {.80 * c, .80 * s}}, .065, SKY); for (double k : {-.6, .6}) p.S({{.48 * c, .48 * s}, {.48 * c + .24 * std::cos(a + k), .48 * s + .24 * std::sin(a + k)}}, .05, SKY); } p.B(0, 0, .14, .14, WHITE); break; }
		case Icon::Fog: p.CloudShape(.06, .40, .85, WHITE); for (int i = 0; i < 3; i++) p.S({{-.76 + (i % 2) * .22, -.10 - i * .28}, {.56 + (i % 2) * .22, -.10 - i * .28}}, .08, 0xC9D6DE); break;
		case Icon::Spring: p.S({{0, -.84}, {0, .0}}, .06, LEAF); p.A({{0, -.60}, {.34, -.40}, {.56, -.56}, {.26, -.76}}, LEAF, .06); for (int i = 0; i < 6; i++) { const double a = i * Pi / 3; p.B(.34 * std::cos(a), .28 + .34 * std::sin(a), .22, .22, PINK); } p.B(0, .28, .18, .18, YELLOW); break;
		case Icon::Summer: p.Tree(-.10, -.80, 1.40, LEAF); p.B(.56, .58, .28, .28, YELLOW); break;
		case Icon::Autumn: p.S({{-.10, -.86}, {.0, -.30}}, .06, DEEP); p.G({{0, .84}, {.20, .46}, {.54, .60}, {.46, .20}, {.82, .04}, {.44, -.18}, {.42, -.46}, {0, -.34}, {-.42, -.46}, {-.44, -.18}, {-.82, .04}, {-.46, .20}, {-.54, .60}, {-.20, .46}}, ORANGE, .04); p.S({{0, -.30}, {0, .52}}, .03, 0xB55A1E); p.S({{0, -.10}, {.40, .22}}, .025, 0xB55A1E); p.S({{0, -.10}, {-.40, .22}}, .025, 0xB55A1E); break;
		case Icon::Clock: p.Clock(0, 0, .84); break;
		case Icon::Calendar: p.R(-.74, -.78, .74, .64, WHITE, .08); p.R(-.74, .28, .74, .70, own, .08); for (double u : {-.40, .40}) p.S({{u, .56}, {u, .86}}, .06, INK); for (int j = 0; j < 3; j++) for (int i = 0; i < 4; i++) p.R(-.56 + i * .30, .02 - j * .27, -.36 + i * .30, .18 - j * .27, i == 2 && j == 1 ? own : C(GREY) * 1.2, .03); break;
		/* Cargo. */
		case Icon::People: p.Person(-.36, -.62, 1.08, C(BLUE), 0x9C6240, INK); p.Person(.34, -.72, 1.18, own, SKIN, 0xA8703A); break;
		case Icon::Mail: p.R(-.82, -.54, .82, .56, WHITE, .06); p.S({{-.76, .48}, {0, -.10}, {.76, .48}}, .06, GREY); p.B(0, -.06, .17, .17, RED); break;
		case Icon::Coal: p.Pile(0x3B3A42, 0x55535E); break;
		case Icon::IronOre: p.Pile(0xA9553A, 0xC97B55); break;
		case Icon::Stone: p.Pile(0xB9B2A4, 0xD6CDBB); break;
		case Icon::Wood: for (P q : {P{-.42, -.42}, P{.42, -.42}, P{0, .24}}) { p.B(q.x, q.y, .42, .42, 0x8A5A36); p.B(q.x, q.y, .32, .32, 0xE2B47C); p.Ring(q.x, q.y, .18, .025, 0xB98450); } break;
		case Icon::Grain: for (double s : {-1.0, 0.0, 1.0}) { p.S({{0, -.84}, {s * .22, -.10}, {s * .46, .40}}, .04, 0xC9962F, true); for (int i = 0; i < 4; i++) for (double k : {-1.0, 1.0}) p.B(s * (.20 + i * .10) + k * .10, -.02 + i * .22 - std::abs(s) * i * .02, .075, .15, i % 2 ? YELLOW : 0xE8AE38, -k * .45 - s * .3); } p.S({{-.20, -.36}, {.20, -.36}}, .07, own); break;
		case Icon::Animals: p.B(-.52, .42, .22, .12, 0x4A3B38, .4); p.B(.52, .42, .22, .12, 0x4A3B38, -.4); p.S({{-.30, .58}, {-.42, .84}}, .06, CREAM, true); p.S({{.30, .58}, {.42, .84}}, .06, CREAM, true); p.A({{-.38, .60}, {.38, .60}, {.40, .10}, {.30, -.40}, {-.30, -.40}, {-.40, .10}}, WHITE, .16); p.B(.22, .34, .17, .20, 0x4A3B38); p.B(0, -.44, .40, .28, PINK); for (double u : {-.16, .16}) { p.B(u, -.42, .06, .08, INK); p.B(u * 1.2, .16, .07, .09, INK); } break;
		case Icon::Fish: p.G({{-.46, 0}, {-.86, .38}, {-.86, -.38}}, 0x5FA7C4, .06); p.A({{-.55, 0}, {-.10, .40}, {.45, .32}, {.86, .0}, {.45, -.32}, {-.10, -.40}}, 0x8CCBE0); p.Arc(.18, 0, .30, -.32 * Pi, .32 * Pi, .035, 0x5FA7C4); p.B(.60, .08, .09, .09, WHITE); p.B(.61, .08, .05, .05, INK); break;
		case Icon::Oil: p.R(-.52, -.80, .52, .76, 0x3F4A57, .12); for (double z : {-.28, .28}) p.S({{-.54, z}, {.54, z}}, .055, GREY); p.B(0, .74, .50, .12, 0x59606A); p.Drop(0, .0, .46, 0x17171C); break;
		case Icon::Steel: for (P q : {P{-.42, -.48}, P{.42, -.48}, P{0, .14}}) { p.R(q.x - .36, q.y - .22, q.x + .36, q.y - .10, STEEL, .03); p.R(q.x - .08, q.y - .16, q.x + .08, q.y + .30, STEEL, .02); p.R(q.x - .36, q.y + .24, q.x + .36, q.y + .36, STEEL, .03); } break;
		case Icon::Planks: for (int i = 0; i < 4; i++) p.G({{-.78 + (i % 2) * .10, -.62 + i * .32}, {.68 + (i % 2) * .10, -.62 + i * .32}, {.68 + (i % 2) * .10, -.42 + i * .32}, {-.78 + (i % 2) * .10, -.42 + i * .32}}, i % 2 ? 0xE2B47C : 0xCF9A60, .04); for (double u : {-.36, .36}) p.S({{u, -.68}, {u, .60}}, .04, INK); break;
		case Icon::Fuel: p.G({{-.56, -.80}, {.56, -.80}, {.56, .30}, {.30, .56}, {-.56, .56}}, RED, .08); p.S({{-.38, .56}, {-.30, .78}, {.12, .78}}, .06, RED); p.R(.30, .52, .58, .74, YELLOW, .04); p.S({{-.32, -.52}, {.32, .12}}, .07, C(RED) * .65); p.S({{-.32, .12}, {.32, -.52}}, .07, C(RED) * .65); break;
		case Icon::Chemicals: p.G({{-.16, .74}, {.16, .74}, {.16, .24}, {.62, -.60}, {.50, -.76}, {-.50, -.76}, {-.62, -.60}, {-.16, .24}}, SKY, .05); p.G({{-.34, -.12}, {.34, -.12}, {.56, -.56}, {.46, -.70}, {-.46, -.70}, {-.56, -.56}}, PURPLE, .03); p.B(-.10, -.36, .09, .09, 0xC9A4DE); p.B(.18, -.54, .07, .07, 0xC9A4DE); p.R(-.24, .70, .24, .86, WOOD, .05); break;
		case Icon::Food: p.A({{-.66, .12}, {-.60, .58}, {0, .78}, {.60, .58}, {.66, .12}, {.54, -.02}, {.54, -.66}, {-.54, -.66}, {-.54, -.02}}, 0xC9853F, .14); p.A({{-.50, .16}, {-.46, .46}, {0, .60}, {.46, .46}, {.50, .16}, {.40, .02}, {.40, -.54}, {-.40, -.54}, {-.40, .02}}, 0xF7DFAE, .08); break;
		case Icon::Goods: p.Box(0, -.72, 1.56, 0xC9924F); break;
		case Icon::Valuables: p.G({{-.36, .34}, {.36, .34}, {.66, -.30}, {.50, -.72}, {-.50, -.72}, {-.66, -.30}}, 0xB99A62, .10, .2); p.S({{-.30, .40}, {.30, .40}}, .075, own); p.A({{-.30, .44}, {-.42, .74}, {0, .64}, {.42, .74}, {.30, .44}}, 0xB99A62); p.Coin(0, -.24, .30); break;
		case Icon::Paper: for (int i = 0; i < 2; i++) { const double u = -.38 + i * .76; p.R(u - .32, -.72, u + .32, .52, C(WHITE) * .93, .06); p.B(u, .52, .32, .16, WHITE); p.B(u, .52, .11, .06, WOOD); } break;
		case Icon::Gold: for (P q : {P{-.44, -.46}, P{.44, -.46}, P{0, .12}}) p.G({{q.x - .40, q.y - .22}, {q.x + .40, q.y - .22}, {q.x + .26, q.y + .24}, {q.x - .26, q.y + .24}}, YELLOW, .04); break;
		case Icon::Fruit: p.B(-.26, -.24, .46, .46, ORANGE); p.B(.38, -.36, .40, .40, RED); p.S({{.38, .0}, {.46, .34}}, .045, DEEP, true); p.A({{-.24, .20}, {-.02, .52}, {.32, .56}, {.12, .26}}, LEAF, .08); break;
		case Icon::CopperOre: p.Pile(0xC9683A, 0x4FA58E); break;
		case Icon::Copper: for (P q : {P{-.42, -.40}, P{.42, -.40}, P{0, .22}}) { p.B(q.x, q.y, .40, .40, 0xC8703E); p.B(q.x, q.y, .28, .28, 0xEBA071); p.B(q.x, q.y, .13, .13, INK); } break;
		case Icon::Rubber: p.B(0, 0, .82, .82, 0x3A3A42); for (int i = 0; i < 12; i++) { const double a = i * Pi / 6; p.S({{.70 * std::cos(a), .70 * std::sin(a)}, {.80 * std::cos(a), .80 * std::sin(a)}}, .04, GREY); } p.B(0, 0, .44, .44, STEEL); p.B(0, 0, .15, .15, INK); break;
		case Icon::Gems: p.G({{-.46, .54}, {.46, .54}, {.80, .14}, {0, -.76}, {-.80, .14}}, 0x55C7D8, .04, .06); p.G({{-.24, .12}, {.24, .12}, {0, -.66}}, 0x9BE6EE, .02, .04); p.G({{-.42, .50}, {-.10, .50}, {-.30, .18}, {-.68, .18}}, 0xBFF1F5, .02, .04); p.G({{.0, .50}, {.18, .18}, {-.18, .18}}, 0x7FDCE6, .02, .04); break;
		case Icon::Water: p.Drop(0, -.02, 1.36, WATER); break;
		case Icon::Buttons: { const uint32_t col[] = {RED, YELLOW, BLUE}; const P at[] = {{-.36, .34}, {.42, .20}, {-.06, -.40}}; for (int i = 0; i < 3; i++) { p.B(at[i].x, at[i].y, .42, .42, col[i]); p.Ring(at[i].x, at[i].y, .28, .03, INK); for (double u : {-.09, .09}) for (double v : {-.09, .09}) p.B(at[i].x + u, at[i].y + v, .05, .05, INK); } break; }
		case Icon::Yarn: p.B(-.04, .02, .72, .72, own); for (int i = 0; i < 4; i++) { p.Arc(-.60 + i * .16, -.40, .66, .05 * Pi, .42 * Pi, .03, WHITE); } p.S({{.30, -.56}, {.62, -.74}, {.88, -.60}}, .05, own, true); break;
		case Icon::PaintCans: p.Arc(0, .30, .52, .02, Pi - .02, .045, INK); p.R(-.58, -.78, .58, .34, STEEL, .06); p.B(0, .34, .58, .17, C(STEEL) * .8); p.B(0, .34, .48, .12, PURPLE); p.G({{-.40, .28}, {.06, .26}, {.04, -.10}, {-.06, -.10}, {-.10, .06}, {-.18, .06}, {-.20, -.30}, {-.32, -.30}, {-.36, .0}}, PURPLE, .04); break;
		case Icon::Moonberries: p.B(-.32, -.30, .40, .40, 0x6E7FD6); p.B(.38, -.34, .40, .40, 0x8A6FD0); p.B(.04, .16, .40, .40, 0x7C9BE8); for (P q : {P{-.32, -.18}, P{.38, -.22}, P{.04, .30}}) p.Star(q.x, q.y, .14, YELLOW); p.A({{.10, .50}, {.34, .84}, {.66, .74}, {.42, .50}}, LEAF, .07); break;
		case Icon::Kites: p.G({{.10, .84}, {.60, .24}, {-.10, -.34}, {-.44, .36}}, RED, .04); p.G({{.10, .84}, {.60, .24}, {.08, .26}}, YELLOW, .03); p.G({{-.10, -.34}, {-.44, .36}, {.08, .26}}, BLUE, .03); p.S({{-.10, -.36}, {-.36, -.52}, {-.12, -.68}, {-.40, -.86}}, .035, CREAM, true); p.G({{-.44, -.44}, {-.30, -.60}, {-.50, -.62}}, YELLOW, .03); break;
		case Icon::Plush: for (double u : {-.46, .46}) { p.B(u, .48, .24, .24, 0xB97A4A); p.B(u, .48, .12, .12, 0xF0C79A); } p.B(0, -.02, .70, .64, 0xB97A4A); p.B(0, -.24, .32, .25, 0xF0C79A); p.B(0, -.12, .11, .08, INK); for (double u : {-.28, .28}) p.B(u, .16, .08, .10, INK); p.S({{-.14, -.27}, {0, -.35}, {.14, -.27}}, .03, INK, true); break;
		case Icon::Jam: p.R(-.52, -.78, .52, .44, C(0xC22F4B), .16); p.R(-.44, -.50, .44, .06, WHITE, .05); p.B(0, -.22, .18, .18, RED); p.B(.02, -.03, .10, .05, LEAF); p.R(-.58, .40, .58, .72, YELLOW, .07); break;
		default: break;
	}
}

void DrawBadge(Badge badge, Pen &all)
{
	if (badge == Badge::None || badge >= Badge::End) return;
	Pen p = all.In(.54, -.54, .44);
	const uint32_t back = badge == Badge::Plus || badge == Badge::Check ? GREEN : badge == Badge::Minus ? ORANGE : badge == Badge::Cross ? RED : badge == Badge::Arrow ? BLUE : badge == Badge::Star ? PURPLE : INK;
	p.B(0, 0, 1.0, 1.0, WHITE); p.B(0, 0, .86, .86, back);
	switch (badge) {
		case Badge::Plus: p.S({{-.44, 0}, {.44, 0}}, .15, WHITE); p.S({{0, -.44}, {0, .44}}, .15, WHITE); break;
		case Badge::Minus: p.S({{-.44, 0}, {.44, 0}}, .15, WHITE); break;
		case Badge::Check: p.S({{-.40, .0}, {-.12, -.30}, {.42, .34}}, .14, WHITE); break;
		case Badge::Cross: p.S({{-.34, -.34}, {.34, .34}}, .14, WHITE); p.S({{-.34, .34}, {.34, -.34}}, .14, WHITE); break;
		case Badge::Arrow: p.Arrow(-.52, 0, .60, 0, .14, WHITE); break;
		case Badge::Coin: p.Coin(0, 0, .80); break;
		case Badge::Lock: p.Arc(0, .12, .26, 0, Pi, .10, STEEL); p.R(-.44, -.50, .44, .12, BRASS, .08); break;
		case Badge::Star: p.Star(0, 0, .66, YELLOW); break;
		case Badge::Gear: p.Gear(0, 0, .70, BRASS); break;
		default: break;
	}
}

} // namespace

const char *NameOf(Icon icon)
{
	constexpr const char *names[] = {
#define RV_ART_ICON(name) #name,
		RV_ART_ICONS(RV_ART_ICON)
#undef RV_ART_ICON
	};
	return icon < Icon::End ? names[static_cast<int>(icon)] : "";
}

std::vector<uint8_t> DrawIcon(const IconArt &a)
{
	const int size = std::clamp(a.size, 8, 1024);
	Canvas c(size, size);
	Pen p(c, a.accent, 0, 0, a.rim > 0 ? .93 : 1);
	Draw(a.icon, p);
	if (a.badge != Badge::None) DrawBadge(a.badge, p);
	if (a.rim > 0) c.Rim(a.rim, a.edge);
	return c.Bytes();
}

std::vector<uint8_t> DrawIcons(int size, int columns, int &width, int &height)
{
	size = std::clamp(size, 8, 256); columns = std::clamp(columns, 1, ICONS);
	width = size * columns; height = size * ((ICONS + columns - 1) / columns);
	std::vector<uint8_t> out(static_cast<size_t>(width) * height * 4, 0);
	for (int i = 0; i < ICONS; i++) {
		IconArt a; a.icon = static_cast<Icon>(i); a.size = size;
		const std::vector<uint8_t> one = DrawIcon(a);
		for (int j = 0; j < size; j++) std::copy_n(one.begin() + static_cast<ptrdiff_t>(j) * size * 4, size * 4, out.begin() + ((static_cast<ptrdiff_t>(i / columns) * size + j) * width + i % columns * size) * 4);
	}
	return out;
}

} // namespace rv::art
