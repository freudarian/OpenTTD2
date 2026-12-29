// Riverfold: draws the faces of company managers. Each shape is a soft piece of clay: its distance to the edge gives its light. Runs in the game.
#include "rvart/face.h"
#include <algorithm>

namespace rv::art {

namespace {

struct P { double x, y; };
using Line = std::vector<P>;
using Colour = std::function<V3(double x, double y)>;

double Smooth(double a, double b, double x) { const double t = std::clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3 - 2 * t); }

/** A smooth curve through points. */
Line Curve(const Line &p, bool closed, int steps = 7)
{
	Line out;
	const int n = static_cast<int>(p.size()), parts = closed ? n : n - 1;
	auto at = [&](int i) { return closed ? p[(i + n) % n] : p[std::clamp(i, 0, n - 1)]; };
	for (int i = 0; i < parts; i++) for (int k = 0; k < steps; k++) {
		const P a = at(i - 1), b = at(i), c = at(i + 1), d = at(i + 2);
		const double t = static_cast<double>(k) / steps;
		auto f = [t](double p0, double p1, double p2, double p3) { return p1 + .5 * t * (p2 - p0 + t * (2 * p0 - 5 * p1 + 4 * p2 - p3 + t * (3 * (p1 - p2) + p3 - p0))); };
		out.push_back({f(a.x, b.x, c.x, d.x), f(a.y, b.y, c.y, d.y)});
	}
	if (!closed) out.push_back(p.back());
	return out;
}
/** Adds the other side of a half that goes from the middle to the middle. */
Line Mirrored(Line half)
{
	Line out = half;
	for (size_t i = half.size(); i-- > 0;) if (std::abs(half[i].x) > 1e-9) out.push_back({-half[i].x, half[i].y});
	return out;
}
double ToLine(const P &a, const P &b, double x, double y, double *along = nullptr)
{
	const double dx = b.x - a.x, dy = b.y - a.y, l = dx * dx + dy * dy, t = l > 1e-12 ? std::clamp(((x - a.x) * dx + (y - a.y) * dy) / l, 0.0, 1.0) : 0;
	if (along) *along = t;
	return std::hypot(x - a.x - dx * t, y - a.y - dy * t);
}

/** How a shape catches the light. */
struct Clay {
	double puff = .12;  ///< Width of its round edge.
	double gloss = .10;
	double shadow = .3; ///< On what lies below it,
	double drop = .03;  ///< so far down.
	double soft = .05;
	double deep = .55;  ///< How strong the light changes.
};

class Canvas {
public:
	Canvas(int w, int h) : w(w), h(h), scale(2.0 / w), px(static_cast<size_t>(w) * h) {}

	void All(const Colour &c) { for (int j = 0; j < this->h; j++) for (int i = 0; i < this->w; i++) this->px[j * this->w + i] = c(this->X(i), this->Y(j)); }

	/** `far` is the distance to the edge, negative inside. x0 to y1 hold all of it. */
	void Put(const std::function<double(double, double)> &far, double x0, double x1, double y0, double y1, const Colour &colour, const Clay &c, double alpha = 1)
	{
		const double room = c.soft + c.drop + 3 * this->scale;
		const int i0 = std::max(0, this->I(x0 - room)), i1 = std::min(this->w - 1, this->I(x1 + room) + 1), j0 = std::max(0, this->J(y1 + room)), j1 = std::min(this->h - 1, this->J(y0 - room) + 1);
		if (i1 <= i0 || j1 <= j0) return;
		const int nx = i1 - i0 + 1, ny = j1 - j0 + 1;
		std::vector<double> d(static_cast<size_t>(nx) * ny);
		for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) d[j * nx + i] = far(this->X(i0 + i), this->Y(j0 + j));
		auto at = [&](int i, int j) { return d[std::clamp(j, 0, ny - 1) * nx + std::clamp(i, 0, nx - 1)]; };
		if (c.shadow > 0) {
			const double down = c.drop / this->scale;
			for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) {
				const double u = i - down * .4, v = j - down, f = v - std::floor(v);
				const double q = at(static_cast<int>(std::floor(u)), static_cast<int>(std::floor(v))) * (1 - f) + at(static_cast<int>(std::floor(u)), static_cast<int>(std::floor(v)) + 1) * f;
				const double s = c.shadow * alpha * (1 - Smooth(-c.soft, c.soft, q));
				V3 &p = this->px[(j0 + j) * this->w + i0 + i];
				p = {p.x * (1 - s * .85), p.y * (1 - s), p.z * (1 - s)};
			}
		}
		for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) {
			const double q = at(i, j), cover = alpha * std::clamp(.5 - q / this->scale, 0.0, 1.0);
			if (cover <= 0) continue;
			double gx = at(i + 1, j) - at(i - 1, j), gy = at(i, j - 1) - at(i, j + 1);
			const double l = std::hypot(gx, gy), t = std::clamp(-q / c.puff, 0.0, 1.0), lean = std::cos(t * Pi / 2) * .93;
			if (l > 1e-9) { gx /= l; gy /= l; }
			const V3 n{gx * lean, gy * lean, std::sqrt(1 - lean * lean)};
			constexpr V3 LIGHT{-.42, .62, .66}, HALF{-.23, .34, .91};
			const double light = 1 + c.deep * (Dot(n, LIGHT) - .66), shine = c.gloss * std::pow(std::max(0.0, Dot(n, HALF)), 26);
			const double x = this->X(i0 + i), y = this->Y(j0 + j);
			V3 k = colour(x, y);
			/* Shadows are warm. */
			k = {k.x * std::pow(std::max(.05, light), .85), k.y * std::max(.05, light), k.z * std::pow(std::max(.05, light), 1.08)};
			k = k + V3{shine, shine * .97, shine * .9};
			V3 &p = this->px[(j0 + j) * this->w + i0 + i];
			p = Mix(p, k, cover);
		}
	}

	void Blob(double x, double y, double rx, double ry, const Colour &c, const Clay &clay, double turn = 0, double alpha = 1)
	{
		const double co = std::cos(turn), si = std::sin(turn), r = std::max(rx, ry);
		this->Put([=](double u, double v) {
			const double a = (u - x) * co + (v - y) * si, b = -(u - x) * si + (v - y) * co, k0 = std::hypot(a / rx, b / ry), k1 = std::hypot(a / (rx * rx), b / (ry * ry));
			return k1 < 1e-9 ? -std::min(rx, ry) : k0 * (k0 - 1) / k1;
		}, x - r, x + r, y - r, y + r, c, clay, alpha);
	}
	void Area(const Line &p, const Colour &c, const Clay &clay, double alpha = 1)
	{
		P a{1e9, 1e9}, b{-1e9, -1e9};
		for (const P &q : p) { a = {std::min(a.x, q.x), std::min(a.y, q.y)}; b = {std::max(b.x, q.x), std::max(b.y, q.y)}; }
		this->Put([&](double x, double y) {
			double best = 1e9; bool in = false;
			for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) {
				best = std::min(best, ToLine(p[j], p[i], x, y));
				if ((p[i].y > y) != (p[j].y > y) && x < (p[j].x - p[i].x) * (y - p[i].y) / (p[j].y - p[i].y) + p[i].x) in = !in;
			}
			return in ? -best : best;
		}, a.x, b.x, a.y, b.y, c, clay, alpha);
	}
	/** Line with a width that may change along it. */
	void Stroke(const Line &p, double r0, double r1, const Colour &c, const Clay &clay, double alpha = 1, double middle = -1)
	{
		const double r = std::max({r0, r1, middle});
		P a{1e9, 1e9}, b{-1e9, -1e9};
		for (const P &q : p) { a = {std::min(a.x, q.x), std::min(a.y, q.y)}; b = {std::max(b.x, q.x), std::max(b.y, q.y)}; }
		const double n = static_cast<double>(p.size() - 1);
		this->Put([&](double x, double y) {
			double best = 1e9;
			for (size_t i = 0; i + 1 < p.size(); i++) { double t; const double d = ToLine(p[i], p[i + 1], x, y, &t), s = (i + t) / n; const double wide = middle < 0 ? r0 + (r1 - r0) * s : s < .5 ? r0 + (middle - r0) * Smooth(0, .5, s) : middle + (r1 - middle) * Smooth(.5, 1, s); best = std::min(best, d - wide); }
			return best;
		}, a.x - r, b.x + r, a.y - r, b.y + r, c, clay, alpha);
	}
	std::vector<uint8_t> Bytes() const
	{
		std::vector<uint8_t> out; out.reserve(this->px.size() * 4);
		auto one = [](double v) { v = std::clamp(v, 0.0, 1.0); v = v <= .0031308 ? v * 12.92 : 1.055 * std::pow(v, 1 / 2.4) - .055; return static_cast<uint8_t>(std::lround(v * 255)); };
		for (const V3 &p : this->px) { out.push_back(one(p.x)); out.push_back(one(p.y)); out.push_back(one(p.z)); out.push_back(255); }
		return out;
	}
	double Tall() const { return this->h * this->scale; }

private:
	int w, h;
	double scale; ///< Of a pixel. The picture is 2 wide, with its middle at the origin and y up.
	std::vector<V3> px;
	double X(int i) const { return (i + .5 - this->w / 2.0) * this->scale; }
	double Y(int j) const { return (this->h / 2.0 - j - .5) * this->scale; }
	int I(double x) const { return static_cast<int>(std::floor(x / this->scale + this->w / 2.0)); }
	int J(double y) const { return static_cast<int>(std::floor(this->h / 2.0 - y / this->scale)); }
};

Colour Flat(V3 c) { return [c](double, double) { return c; }; }

class Portrait {
public:
	explicit Portrait(const FaceArt &a) : a(a), parts(Settled(a.parts)), c(std::max(16, a.width), std::max(16, a.height)) {}

	std::vector<uint8_t> Run()
	{
		static const uint32_t skins[] = {0xF8D9C0, 0xF2C6A2, 0xE8B088, 0xD69A6C, 0xBE7F52, 0x9C6240, 0x7A4A31, 0x5C3728};
		static const uint32_t hairs[] = {0x2A201D, 0x4A3024, 0x74492B, 0xA8703A, 0xDDB062, 0xF0D491, 0xB8512A, 0x8C3A2A, 0xA7A29B, 0xEDE8DE};
		/* cheek, jaw, chin, chin height, top */
		static const double heads[][5] = {{.56, .47, .23, -.68, .64}, {.58, .53, .32, -.66, .62}, {.53, .42, .17, -.73, .66}, {.60, .50, .27, -.62, .60}, {.55, .51, .36, -.70, .64}, {.54, .40, .20, -.66, .66}};
		this->skin = Rgb(skins[this->Get(FacePart::Skin)]);
		this->dark = Mix(this->skin, {this->skin.x * .55, this->skin.y * .33, this->skin.z * .28}, .8);
		this->hair = Rgb(hairs[this->Get(FacePart::HairColour)]);
		const auto &h = heads[this->Get(FacePart::Head)];
		this->cheek = h[0]; this->jaw = h[1]; this->chin = h[2]; this->low = h[3]; this->top = h[4];
		this->style = this->Get(FacePart::Hair);

		this->Back();
		this->HairBehind();
		this->Neck();
		this->Clothes(this->Get(FacePart::Clothes) % 8);
		this->Head();
		this->Beard(this->Get(FacePart::Beard), false);
		this->Mouth(this->Get(FacePart::Mouth));
		this->Beard(this->Get(FacePart::Beard), true);
		this->Eyes(this->Get(FacePart::Eyes));
		this->Nose(this->Get(FacePart::Nose));
		this->Brows(this->Get(FacePart::Brows));
		this->HairFront();
		this->Glasses(this->Get(FacePart::Clothes) / 8);
		return this->c.Bytes();
	}

private:
	const FaceArt &a;
	std::array<uint8_t, FACE_PARTS> parts;
	Canvas c;
	V3 skin, dark, hair;
	double cheek = .56, jaw = .47, chin = .23, low = -.68, top = .64;
	int style = 0;
	static constexpr double UP = .10; ///< Middle of the head.

	int Get(FacePart p) const { return this->parts[static_cast<size_t>(p)]; }
	P At(double x, double y) const { return {x, y + UP}; }
	Line Move(Line p) const { for (P &q : p) q.y += UP; return p; }
	/** The hair follows the width of the head. */
	Line Fit(Line p) const { const double k = this->cheek / .56; for (P &q : p) { q.x *= k; q.y = q.y > 0 ? q.y * this->top / .64 : q.y; q.y += UP; } return p; }
	Colour Strands(double fx, double fy, double depth = .13) const { const V3 h = this->hair; return [h, fx, fy, depth](double x, double y) { const double s = std::sin(x * fx + y * fy + 1.7 * std::sin(y * 5 + x * 3)); return h * (1 + depth * s) + V3{.004, .003, .002}; }; }

	void Back()
	{
		const V3 base = this->a.colours[0], light = Mix(base, {1, .95, .85}, .45);
		const double tall = this->c.Tall() / 2;
		this->c.All([=](double x, double y) {
			const double d = std::hypot(x * .9, y - .25), ray = std::sin(std::atan2(y + .9, x) * 26);
			V3 p = Mix(light, base, Smooth(.1, 1.35, d));
			p = p * (1 + .035 * Smooth(-.25, .25, ray));
			return p * (1 - .22 * Smooth(.5, 1.0, std::abs(x)) * Smooth(0, tall, std::abs(y)));
		});
	}

	void Neck()
	{
		const V3 s = this->skin * .86;
		this->c.Area(Curve(Move({{-.21, -.40}, {.21, -.40}, {.225, -.75}, {.34, -1.0}, {.30, -1.25}, {-.30, -1.25}, {-.34, -1.0}, {-.225, -.75}}), true), Flat(s), {.2, .03, .25, .02, .06, .5});
	}

	Line Shoulders(double wide, double high) const { return Curve(Move({{0, -.98 + high * .3}, {.25, -.90 + high}, {.52, -.97 + high}, {.80 * wide, -1.08 + high}, {.97 * wide, -1.32}, {1.02 * wide, -1.7}, {-1.02 * wide, -1.7}, {-.97 * wide, -1.32}, {-.80 * wide, -1.08 + high}, {-.52, -.97 + high}, {-.25, -.90 + high}}), true); }

	void Clothes(int kind)
	{
		static const uint32_t cloths[] = {0x2E3A52, 0x4A3527, 0x7D3B36, 0x6B6F58, 0x39595C, 0x5B7A94, 0x27324A, 0xB97A54};
		const V3 cloth = Rgb(cloths[kind]), accent = this->a.colours[1], white = Rgb(0xFAF4E6), brass = Rgb(0xE0A93F);
		const Clay soft{.16, .03, .35, .02, .06, .55}, small{.03, .12, .35, .012, .025, .6};
		auto weave = [](V3 c, double f) { return [c, f](double x, double y) { return c * (1 + .05 * std::sin((x + y) * f) * std::sin((x - y) * f)); }; };
		auto collar = [&](V3 col, double size) { for (double k : {-1.0, 1.0}) this->c.Area(Move({{k * .04, -.98}, {k * .22, -.77}, {k * .30, -.80}, {k * (.33 + size * .2), -.99 - size * .4}, {k * .17, -1.13 - size * .3}}), Flat(col), {.03, .04, .35, .015, .03, .5}); };
		auto open = [&](V3 under, double deep) { this->c.Area(Move({{-.30, -.80}, {.30, -.80}, {.20, -1.05}, {0, deep}, {-.20, -1.05}}), Flat(under), {.05, .02, .15, .01, .03, .35}); };
		auto lapels = [&](V3 col, double deep) { for (double k : {-1.0, 1.0}) this->c.Area(Move({{k * .27, -.78}, {k * .40, -.90}, {k * .53, -1.12}, {k * .42, -1.15}, {k * .44, -1.22}, {k * .01, deep}, {k * .15, -1.10}}), Flat(col), {.035, .04, .4, .015, .03, .5}); };
		auto button = [&](double x, double y, double r, V3 col) { const P p = this->At(x, y); this->c.Blob(p.x, p.y, r, r, Flat(col), {r, .5, .4, .008, .015, .8}); };
		switch (kind) {
			case 0: /* A suit with a tie. */
				this->c.Area(this->Shoulders(1, 0), weave(cloth, 120), soft); open(white, -1.5);
				this->c.Area(Curve(Move({{-.05, -1.03}, {.05, -1.03}, {.105, -1.36}, {0, -1.6}, {-.105, -1.36}}), true, 4), [accent](double x, double y) { return accent * (std::sin((x + y * .8) * 60) > .3 ? 1.35 : 1); }, {.05, .12, .35, .015, .03, .6});
				this->c.Area(Move({{-.075, -.94}, {.075, -.94}, {.045, -1.06}, {-.045, -1.06}}), Flat(accent), small); collar(white, 0); lapels(cloth * 1.25, -1.48);
				this->c.Area(Move({{.56, -1.22}, {.70, -1.20}, {.66, -1.10}, {.62, -1.15}, {.57, -1.09}}), Flat(accent), small);
				break;
			case 1: /* A bow tie. */
				this->c.Area(this->Shoulders(1, 0), [cloth](double x, double y) { return cloth * (std::abs(std::sin(x * 34)) > .97 || std::abs(std::sin(y * 34)) > .97 ? 1.5 : 1); }, soft); open(white, -1.5); collar(white, .1); lapels(cloth * 1.3, -1.5);
				for (double k : {-1.0, 1.0}) this->c.Area(Curve(Move({{k * .01, -1.0}, {k * .10, -.95}, {k * .21, -.90}, {k * .225, -1.0}, {k * .21, -1.12}, {k * .10, -1.06}}), true, 4), [accent, k](double x, double) { return accent * (1 + .1 * std::sin(k * x * 60)); }, {.05, .15, .4, .02, .03, .6});
				this->c.Blob(0, UP - 1.005, .045, .055, Flat(accent * 1.1), small); button(0, -1.22, .02, white * .9);
				break;
			case 2: /* A thick jumper. */
				this->c.Area(this->Shoulders(1.02, .02), [cloth](double x, double y) { return cloth * (1 + .10 * std::sin(x * 75) * (.6 + .4 * std::sin(y * 110))); }, {.2, .02, .35, .02, .06, .6});
				this->c.Area(Curve(Move({{-.27, -.72}, {0, -.79}, {.27, -.72}, {.31, -.88}, {.30, -.98}, {0, -1.06}, {-.30, -.98}, {-.31, -.88}}), true), [cloth](double x, double) { return cloth * 1.12 * (1 + .14 * std::sin(x * 80)); }, {.09, .02, .4, .02, .04, .6});
				break;
			case 3: /* A waistcoat. */
				this->c.Area(this->Shoulders(1, 0), weave(white * .92, 90), soft); collar(white, .1);
				for (double k : {-1.0, 1.0}) this->c.Area(Curve(Move({{k * .36, -.87}, {k * .60, -.96}, {k * .66, -1.3}, {k * .70, -1.7}, {k * .0, -1.7}, {k * .0, -1.42}, {k * .16, -1.15}}), true, 4), [cloth, k](double x, double y) { return cloth * (1 + .09 * std::sin((k * x + y) * 50)); }, {.05, .04, .4, .02, .03, .55});
				this->c.Area(Move({{-.06, -.96}, {.06, -.96}, {.08, -1.36}, {0, -1.44}, {-.08, -1.36}}), Flat(accent), small); button(.05, -1.42, .024, brass);
				break;
			case 4: /* A round neck, with beads. */
				this->c.Area(Curve(Move({{-.20, -.90}, {.20, -.90}, {.30, -1.02}, {.16, -1.20}, {0, -1.25}, {-.16, -1.20}, {-.30, -1.02}}), true), Flat(this->skin * .95), {.2, .02, 0, 0, .02, .3});
				for (double k : {-1.0, 1.0}) this->c.Area(Curve(Move({{k * .33, -.90}, {k * .60, -.99}, {k * .86, -1.10}, {k * 1.0, -1.35}, {k * 1.03, -1.75}, {k * -.02, -1.75}, {k * -.02, -1.27}, {k * .17, -1.21}, {k * .31, -1.05}}), true), weave(cloth, 70), {.10, .05, .35, .02, .05, .55});
				for (int i = 0; i <= 14; i++) { const double t = Pi * (i / 14.0); button(-.27 * std::cos(t), -.92 - .20 * std::sin(t), .026, i % 7 == 0 ? accent : white); }
				break;
			case 5: /* A work jacket and a scarf. */
				this->c.Area(this->Shoulders(1.02, 0), weave(cloth, 150), soft); this->c.Stroke(Move({{0, -1.1}, {0, -1.7}}), .012, .012, Flat(brass), small);
				for (double k : {-1.0, 1.0}) this->c.Stroke(Curve(Move({{k * .50, -.98}, {k * .52, -1.25}, {k * .50, -1.7}}), false), .008, .008, Flat(cloth * 1.7), {.01, 0, .2, .01, .01, .3});
				this->c.Area(Curve(Move({{-.30, -.74}, {0, -.86}, {.30, -.74}, {.37, -.90}, {.28, -1.02}, {0, -1.13}, {-.28, -1.02}, {-.37, -.90}}), true), [accent](double x, double y) { return accent * (std::sin(x * 40) * std::sin(y * 40) > .55 ? 1.9 : 1); }, {.08, .04, .4, .02, .04, .6});
				this->c.Area(Curve(Move({{-.02, -1.03}, {.10, -1.03}, {.18, -1.26}, {.05, -1.34}}), true, 4), Flat(accent), {.05, .05, .4, .02, .03, .6}); this->c.Area(Curve(Move({{-.08, -1.03}, {.03, -1.03}, {-.03, -1.30}, {-.16, -1.24}}), true, 4), Flat(accent * 1.1), {.05, .05, .4, .02, .03, .6});
				break;
			case 6: /* A uniform with buttons. */
				this->c.Area(this->Shoulders(1.02, .02), Flat(cloth), soft);
				this->c.Area(Curve(Move({{-.25, -.76}, {0, -.86}, {.25, -.76}, {.29, -.92}, {0, -1.03}, {-.29, -.92}}), true), Flat(cloth * 1.3), {.05, .05, .4, .015, .03, .55}); this->c.Stroke(Curve(Move({{-.27, -.93}, {0, -1.03}, {.27, -.93}}), false), .014, .014, Flat(brass), small);
				for (double k : {-1.0, 1.0}) { for (int i = 0; i < 3; i++) button(k * .17, -1.14 - i * .14, .032, brass); this->c.Area(Curve(Move({{k * .56, -.965}, {k * .84, -1.06}, {k * .90, -1.16}, {k * .60, -1.06}}), true, 4), Flat(accent), {.04, .1, .4, .015, .03, .6}); button(k * .80, -1.08, .02, brass); }
				break;
			default: /* A blouse with a bow. */
				this->c.Area(this->Shoulders(.97, 0), [cloth, white](double x, double y) { return std::hypot(std::remainder(x + (std::lround(y / .09) % 2 ? .055 : 0), .11), std::remainder(y, .09)) < .016 ? white : cloth; }, soft); collar(white, .35);
				for (double k : {-1.0, 1.0}) { this->c.Area(Curve(Move({{k * .02, -1.04}, {k * .07, -1.10}, {k * .16, -1.42}, {k * .06, -1.44}, {k * .01, -1.12}}), true, 4), Flat(accent * .9), {.04, .1, .35, .015, .03, .6}); this->c.Area(Curve(Move({{k * .01, -1.04}, {k * .12, -.95}, {k * .25, -.95}, {k * .27, -1.06}, {k * .16, -1.13}, {k * .05, -1.09}}), true, 4), Flat(accent), {.06, .12, .4, .02, .03, .65}); }
				button(0, -1.05, .05, accent * 1.1);
				break;
		}
	}

	void Head()
	{
		const Clay clay{.30, .05, .45, .05, .10, .50};
		/* Ears. */
		for (double k : {-1.0, 1.0}) {
			const double x = k * (this->cheek + .01);
			this->c.Blob(x, UP - .05, .085, .135, Flat(this->skin * .95), {.08, .05, .2, .02, .04, .5}, k * -.12);
			this->c.Blob(x + k * .012, UP - .045, .042, .080, Flat(Mix(this->skin, this->dark, .45)), {.04, 0, 0, 0, .01, .2}, k * -.12);
		}
		const V3 s = this->skin, rose = Mix(this->skin, {this->skin.x * 1.05, this->skin.y * .50, this->skin.z * .45}, .55);
		const double wide = this->cheek;
		this->c.Area(Curve(Move(Mirrored({{0, this->top}, {.33, this->top - .055}, {this->cheek - .04, .34}, {this->cheek, .0}, {this->jaw, -.36}, {this->chin, this->low + .055}, {0, this->low}})), true), [=](double x, double y) {
			/* Warm cheeks. */
			const double d = std::hypot((std::abs(x) - wide * .62) / .20, (y - UP + .22) / .13);
			return Mix(s, rose, .50 * (1 - Smooth(.1, 1.25, d)));
		}, clay);
	}

	void Eyes(int kind)
	{
		static const uint32_t irises[] = {0x5B3A20, 0x3F7DA6, 0x4F8A55, 0x8A6A2F, 0x5A6C78, 0x2E2018};
		const V3 iris = Rgb(irises[kind % 6]);
		const bool narrow = kind >= 6;
		const double rx = narrow ? .098 : .092, ry = narrow ? .068 : .098;
		for (double k : {-1.0, 1.0}) {
			const double x = k * .215, y = UP + .015;
			this->c.Blob(x, y, rx + .035, ry + .04, Flat(this->skin * .90), {.05, 0, 0, 0, .02, .25}, 0, .55);
			this->c.Blob(x, y, rx, ry, [ry, y](double, double v) { return Rgb(0xFDFAF2) * (1 - .30 * Smooth(ry * .1, ry, v - y)); }, {.05, .05, 0, 0, .01, .25});
			const double ix = x - k * .006, r = narrow ? .058 : .066, iy = y + (narrow ? .004 : .014);
			auto inside = [=](double u, double v) { const double p = (u - x) / rx, q = (v - y) / ry; return (std::hypot(p, q) - 1) * std::min(rx, ry); };
			auto disc = [&](double cx, double cy, double q, V3 col, double puff) { this->c.Put([=](double u, double v) { return std::max(std::hypot(u - cx, v - cy) - q, inside(u, v)); }, cx - q, cx + q, cy - q, cy + q, Flat(col), {puff, 0, 0, 0, .01, .0}); };
			disc(ix, iy, r, iris * .45, .05); disc(ix, iy - .004, r * .84, iris * 1.15, .05); disc(ix, iy, r * .50, Rgb(0x120D0C), .05);
			this->c.Blob(ix - .020, y + .024, .016, .017, Flat({1, 1, 1}), {.01, 0, 0, 0, .01, 0}); this->c.Blob(ix + .020, y - .020, .008, .008, Flat({.9, .9, .9}), {.01, 0, 0, 0, .01, 0}, 0, .7);
			/* The upper lid. */
			Line lid; for (int i = 0; i <= 10; i++) { const double t = Pi * (.06 + .88 * i / 10); lid.push_back({x + rx * 1.04 * std::cos(t), y + ry * 1.05 * std::sin(t) + .004}); }
			this->c.Stroke(lid, .010, .010, Flat(Mix(this->dark, Rgb(0x1C1210), .65)), {.01, 0, .25, .015, .025, .1}, 1, .015);
			if (kind % 2 == 1) for (int i = 0; i < 3; i++) { const double t = k > 0 ? .28 + i * .22 : Pi - .28 - i * .22; const P p{x + rx * 1.04 * std::cos(t), y + ry * 1.05 * std::sin(t)}; this->c.Stroke({p, {p.x + .038 * std::cos(t), p.y + .034 * std::sin(t) + .008}}, .008, .003, Flat(Rgb(0x1C1210)), {.01, 0, 0, 0, .01, 0}); }
			Line under; for (int i = 0; i <= 6; i++) { const double t = Pi * (1.22 + .56 * i / 6); under.push_back({x + (rx + .02) * std::cos(t), y + (ry + .026) * std::sin(t)}); } this->c.Stroke(under, .002, .002, Flat(this->dark), {.01, 0, 0, 0, .01, 0}, .30, .006);
		}
	}

	void Brows(int kind)
	{
		const V3 h = Mix(this->hair, this->dark, this->hair.x > .5 ? .35 : .12) * .9;
		const Clay clay{.03, .03, .25, .012, .025, .5};
		for (double k : {-1.0, 1.0}) {
			auto line = [&](Line p, double r0, double r1, double mid) { for (P &q : p) q.x *= k; this->c.Stroke(Curve(Move(p), false), r0, r1, Flat(h), clay, 1, mid); };
			switch (kind) {
				case 0: line({{.11, .185}, {.22, .215}, {.34, .175}}, .018, .010, .024); break;
				case 1: line({{.10, .165}, {.23, .205}, {.35, .150}}, .030, .018, .040); break;
				case 2: line({{.12, .195}, {.24, .245}, {.345, .185}}, .010, .005, .014); break;
				case 3: line({{.10, .195}, {.22, .200}, {.35, .195}}, .022, .016, .026); break;
				case 4: line({{.11, .150}, {.22, .195}, {.35, .220}}, .022, .010, .026); break;
				default: line({{.11, .225}, {.22, .215}, {.34, .150}}, .016, .010, .024); break;
			}
		}
	}

	void Nose(int kind)
	{
		const V3 s = Mix(this->skin, {this->skin.x * 1.02, this->skin.y * .72, this->skin.z * .66}, .30);
		/* half width and height of the tip, its place, the bridge, and the wings */
		static const double all[][5] = {{.075, .062, -.17, .034, .040}, {.098, .085, -.17, .040, .050}, {.062, .055, -.15, .028, .034}, {.085, .062, -.21, .044, .046}, {.070, .080, -.20, .036, .036}, {.112, .070, -.16, .048, .058}, {.058, .066, -.19, .040, .030}, {.080, .070, -.14, .030, .044}};
		const auto &q = all[kind];
		const double y = UP + q[2];
		this->c.Stroke({{0, UP + .06}, {0, y + .01}}, q[3] * .65, q[3] * 1.15, Flat(this->skin * 1.01), {.07, .05, .0, .0, .03, .42}, .75);
		for (double k : {-1.0, 1.0}) this->c.Blob(k * q[0] * .82, y - .012, q[4], q[4] * .80, Flat(s * .97), {.04, .03, .22, .02, .03, .5});
		this->c.Blob(0, y, q[0], q[1], Flat(s), {.08, .16, .32, .03, .045, .6});
		for (double k : {-1.0, 1.0}) this->c.Blob(k * q[0] * .48, y - q[1] * .74, .018, .010, Flat(this->dark * .7), {.01, 0, 0, 0, .01, 0}, k * .3, .75);
	}

	void Mouth(int kind)
	{
		const double y = UP - .395;
		const V3 lip = Mix(this->skin, {this->skin.x * .92, this->skin.y * .38, this->skin.z * .38}, .72), red = Rgb(0xC23B3F), line = Mix(this->dark, Rgb(0x4A1512), .6), white = Rgb(0xFFFBF2), hole = Rgb(0x5A1B1C);
		const Clay thin{.012, 0, 0, 0, .01, 0}, soft{.03, .12, .15, .012, .03, .55};
		auto smile = [&](double wide, double up, double r, V3 col) { this->c.Stroke(Curve({{-wide, y + up}, {-wide * .5, y + up * .12}, {0, y - up * .15}, {wide * .5, y + up * .12}, {wide, y + up}}, false), r * .7, r * .7, Flat(col), thin, 1, r); };
		auto lips = [&](double wide, double high, double up, V3 col) {
			this->c.Area(Curve({{-wide, y + up}, {-wide * .45, y + high * .75}, {-.03, y + high * .95}, {0, y + high * .75}, {.03, y + high * .95}, {wide * .45, y + high * .75}, {wide, y + up}, {wide * .5, y - high * .95}, {0, y - high * 1.35}, {-wide * .5, y - high * .95}}, true), Flat(col), soft);
			this->c.Stroke(Curve({{-wide * .96, y + up}, {-wide * .4, y - .002}, {0, y + .006}, {wide * .4, y - .002}, {wide * .96, y + up}}, false), .005, .005, Flat(line), thin, 1, .009);
		};
		auto grin = [&](double wide, double deep, bool tongue) {
			const Line shape = Curve({{-wide, y + .045}, {-wide * .5, y + .022}, {0, y + .014}, {wide * .5, y + .022}, {wide, y + .045}, {wide * .62, y - deep * .75}, {0, y - deep}, {-wide * .62, y - deep * .75}}, true);
			this->c.Area(shape, [=](double x, double v) { if (v > y - deep * .32 + .10 * x * x / wide) return white * (1 - .12 * Smooth(.6, 1, std::abs(x) / wide)); return tongue && std::hypot(x / (wide * .6), (v - y + deep * 1.05) / (deep * .5)) < 1 ? Rgb(0xE07A78) : hole; }, {.02, 0, 0, 0, .01, .25});
			Line edge = shape; edge.push_back(shape.front()); this->c.Stroke(edge, .009, .009, Flat(lip * .8), {.01, .05, 0, 0, .01, .2});
		};
		switch (kind) {
			case 0: smile(.17, .055, .013, line); break;
			case 1: grin(.19, .115, true); break;
			case 2: lips(.145, .042, .022, lip); break;
			case 3: smile(.12, .008, .013, line); this->c.Stroke({{-.055, y - .065}, {.055, y - .065}}, .004, .004, Flat(this->dark), thin, .45, .009); break;
			case 4: lips(.15, .050, .030, red); break;
			case 5: this->c.Stroke(Curve({{-.13, y + .0}, {-.02, y - .012}, {.09, y + .015}, {.17, y + .065}}, false), .007, .007, Flat(line), thin, 1, .013); this->c.Stroke(Curve({{.185, y + .095}, {.20, y + .06}, {.185, y + .03}}, false), .003, .003, Flat(this->dark), thin, .7, .007); break;
			case 6: grin(.14, .060, false); break;
			default: lips(.125, .052, .004, Mix(lip, this->skin, .25)); break;
		}
		if (kind == 0 || kind == 1 || kind == 6) for (double k : {-1.0, 1.0}) this->c.Stroke(Curve({{k * .225, y + .085}, {k * .245, y + .045}, {k * .23, y + .01}}, false), .002, .002, Flat(this->dark), thin, .40, .006);
	}

	/** First what lies on the skin, and after the mouth what hangs over it. */
	void Beard(int kind, bool over)
	{
		const Clay full{.09, .05, .30, .02, .05, .6}, small{.04, .08, .30, .015, .03, .6};
		const double y = UP - .395;
		auto around = [&](double high, double longer, double lip) {
			/* From ear to ear, with room for the mouth. */
			const double b = this->low - longer;
			Line p = {{this->cheek + .005, high}, {this->jaw + .035, -.36}, {this->chin + .06, b + .09}, {0, b}, {-this->chin - .06, b + .09}, {-this->jaw - .035, -.36}, {-this->cheek - .005, high}, {-this->cheek + .10, -.20}, {-.27, -.295}, {-.10, lip}, {0, lip - .012}, {.10, lip}, {.27, -.295}, {this->cheek - .10, -.20}};
			this->c.Area(Curve(Move(p), true), this->Strands(38, 14, .16), full);
			this->c.Blob(0, y - .012, .185, .078, Flat(this->skin * .93), {.05, 0, 0, 0, .02, .2});
		};
		if (!over) switch (kind) {
			case 5: around(-.02, .06, -.285); break;
			case 6: around(.0, .26, -.285); break;
			case 2: { /* Not shaved. */ const V3 h = Mix(this->skin, this->hair, .33); this->c.Area(Curve(Move({{this->cheek - .03, -.12}, {this->jaw - .02, -.36}, {this->chin, this->low + .04}, {0, this->low + .015}, {-this->chin, this->low + .04}, {-this->jaw + .02, -.36}, {-this->cheek + .03, -.12}, {-.28, -.28}, {0, -.27}, {.28, -.28}}), true), [h](double x, double v) { return h * (1 + .12 * std::sin(x * 210) * std::sin(v * 190)); }, {.3, 0, 0, 0, .02, .2}, .60); break; }
			case 7: { /* At the chin only. */ this->c.Area(Curve(Move({{-.12, -.49}, {0, -.47}, {.12, -.49}, {.135, this->low + .02}, {.05, this->low - .13}, {0, this->low - .17}, {-.05, this->low - .13}, {-.135, this->low + .02}}), true), this->Strands(45, 6, .16), full); break; }
			case 8: for (double k : {-1.0, 1.0}) this->c.Area(Curve(Move({{k * (this->cheek + .03), .10}, {k * (this->cheek + .05), -.18}, {k * (this->jaw + .06), -.40}, {k * (this->jaw - .10), -.42}, {k * (this->cheek - .15), -.24}, {k * (this->cheek - .05), -.06}}), true), this->Strands(30, 30, .16), full); break;
			case 1: { /* Freckles. */ for (int i = 0; i < 22; i++) { const double u = std::fmod(i * .618, 1.0), v = std::fmod(i * .367, 1.0), k = i % 2 ? 1 : -1; this->c.Blob(k * (.11 + .28 * u), UP - .13 - .11 * v, .010, .009, Flat(Mix(this->skin, this->dark, .55)), {.01, 0, 0, 0, .01, 0}, 0, .75); } break; }
			default: break;
		}
		if (!over) return;
		const Colour h = this->Strands(12, 60, .15);
		auto side = [&](const Line &p) { for (double k : {-1.0, 1.0}) { Line q = p; for (P &v : q) v.x *= k; this->c.Area(Curve(Move(q), true, 5), h, small); } };
		if (kind == 4 || kind == 6 || kind == 8) side({{.0, -.265}, {.10, -.262}, {.23, -.33}, {.27, -.40}, {.19, -.385}, {.08, -.352}, {.0, -.345}});
		if (kind == 5) side({{.0, -.27}, {.10, -.27}, {.21, -.32}, {.19, -.365}, {.08, -.345}, {.0, -.338}});
		if (kind == 3) side({{.0, -.285}, {.09, -.27}, {.20, -.335}, {.30, -.325}, {.355, -.245}, {.375, -.30}, {.32, -.39}, {.20, -.395}, {.08, -.352}, {.0, -.335}});
		if (kind == 7) side({{.0, -.290}, {.08, -.283}, {.17, -.325}, {.15, -.350}, {.07, -.335}, {.0, -.328}});
	}

	void HairBehind()
	{
		const Clay clay{.16, .06, .35, .04, .08, .6};
		switch (this->style) {
			case 5: this->c.Area(Curve(this->Fit(Mirrored({{0, .72}, {.42, .62}, {.68, .22}, {.71, -.35}, {.68, -.95}, {.40, -1.02}, {0, -.9}})), true), this->Strands(48, 0), clay); break;
			case 6: this->c.Area(Curve(this->Fit(Mirrored({{0, .74}, {.46, .62}, {.72, .20}, {.77, -.25}, {.70, -.60}, {.44, -.66}, {0, -.5}})), true), this->Strands(44, 6), clay); break;
			case 7: this->c.Blob(0, UP + .80 * this->top / .64, .22, .20, this->Strands(30, 30, .18), clay); break;
			case 8: this->c.Area(Curve(this->Fit({{.40, .55}, {.66, .50}, {.86, .18}, {.90, -.25}, {.80, -.70}, {.70, -.52}, {.64, -.10}, {.52, .20}}), true), this->Strands(40, 16), clay); break;
			case 9: this->c.Area(Curve(this->Fit(Mirrored({{0, .76}, {.48, .66}, {.73, .30}, {.70, .02}, {.80, -.25}, {.74, -.52}, {.84, -.80}, {.70, -1.08}, {.42, -1.0}, {0, -.9}})), true), this->Strands(34, 22, .17), clay); break;
			case 11: for (int i = 0; i < 26; i++) { const double t = -.35 + (Pi + .70) * i / 25; const P p = this->At(.60 * std::cos(t) * this->cheek / .56, .22 + .56 * std::sin(t)); this->c.Blob(p.x, p.y, .20, .19, this->Strands(70, 70, .2), {.12, .05, .2, .02, .04, .6}); } break;
			case 12: for (double k : {-1.0, 1.0}) for (int i = 0; i < 6; i++) { const P p = this->At(k * (.60 + .035 * std::sin(i * 1.0)) * this->cheek / .56, -.30 - i * .125); this->c.Blob(p.x, p.y, .105 - i * .006, .085, this->Strands(40 * k, 60, .2), {.07, .08, .35, .015, .03, .7}, k * (i % 2 ? .5 : -.5)); if (i == 5) this->c.Blob(p.x, p.y - .085, .055, .035, Flat(this->a.colours[1]), {.03, .1, .3, .01, .02, .6}); } break;
			case 18: this->c.Area(Curve(this->Fit(Mirrored({{0, .77}, {.42, .68}, {.68, .30}, {.70, -.30}, {.62, -.78}, {.80, -1.10}, {.0, -1.3}})), true), Flat(this->a.colours[1] * .85), clay); break;
			default: break;
		}
	}

	/** Hair from the left ear over the top to the right ear, and back along `line` from right to left. */
	void Cap(double high, double side, double ear, const Line &line, const Colour &col, const Clay &clay)
	{
		Line p = {{-.555 - side, ear}, {-.565 - side, .22}, {-.47 - side * .8, .50 + high * .5}, {-.25, .645 + high}, {0, .69 + high}, {.25, .645 + high}, {.47 + side * .8, .50 + high * .5}, {.565 + side, .22}, {.555 + side, ear}};
		p.insert(p.end(), line.begin(), line.end());
		this->c.Area(Curve(this->Fit(p), true), col, clay);
	}

	void HairFront()
	{
		const Clay clay{.11, .08, .40, .035, .06, .65}, felt{.10, .04, .40, .03, .06, .6}, thin{.03, .10, .35, .015, .025, .5};
		const double wide = this->cheek / .56, peak = UP + this->top;
		const V3 accent = this->a.colours[1];
		auto sides = [&](double from, double down) { for (double k : {-1.0, 1.0}) this->c.Area(Curve(this->Fit({{k * .50, from}, {k * .585, from - .02}, {k * .60, .10}, {k * .575, down}, {k * .515, down + .02}, {k * .505, .12}}), true), this->Strands(40, 10), clay); };
		switch (this->style) {
			case 0: /* Short, parted at a side. */ this->Cap(.05, .02, -.03, {{.505, -.02}, {.49, .20}, {.40, .36}, {.10, .39}, {-.17, .47}, {-.27, .52}, {-.36, .40}, {-.47, .24}, {-.505, -.02}}, this->Strands(16, 44), clay); this->c.Stroke(Curve(this->Fit({{-.26, .52}, {-.21, .62}, {-.13, .70}}), false), .003, .002, Flat(this->hair * .4), {.01, 0, 0, 0, .01, 0}, .8, .008); break;
			case 1: /* Combed back. */ this->Cap(.03, .0, .0, {{.505, .0}, {.49, .22}, {.40, .42}, {.18, .505}, {0, .49}, {-.18, .505}, {-.40, .42}, {-.49, .22}, {-.505, .0}}, [this](double x, double y) { const double t = std::atan2(y - UP, x); return this->hair * (1 + .16 * std::sin(t * 46)); }, clay); break;
			case 2: /* Curls. */ sides(.40, .0); for (int row = 0; row < 3; row++) for (int i = 0; i < 9 - row; i++) { const double t = Pi * (.04 + .92 * (i + .5) / (9 - row)), q = .58 - row * .11; const P p{q * std::cos(t) * wide, UP + .16 + (q - .02) * std::sin(t) * this->top / .64 * .93}; this->c.Blob(p.x, p.y, .105, .098, this->Strands(50, 40 + i * 9, .2), {.08, .10, .30, .02, .03, .75}); } break;
			case 3: /* Only at the sides. */ for (double k : {-1.0, 1.0}) this->c.Area(Curve(this->Fit({{k * .47, .36}, {k * .57, .30}, {k * .65, .12}, {k * .645, -.10}, {k * .555, -.12}, {k * .52, .06}, {k * .505, .20}}), true), this->Strands(36, 36), clay); break;
			case 4: break; /* None. */
			case 5: /* Long, parted in the middle. */ this->Cap(.06, .05, -.30, {{.50, -.30}, {.49, -.02}, {.42, .20}, {.24, .40}, {0, .55}, {-.24, .40}, {-.42, .20}, {-.49, -.02}, {-.50, -.30}}, this->Strands(42, 8), clay); break;
			case 6: /* A bob with a fringe. */ this->Cap(.08, .10, -.42, {{.50, -.42}, {.505, -.10}, {.47, .22}, {.25, .285}, {0, .27}, {-.25, .285}, {-.47, .22}, {-.505, -.10}, {-.50, -.42}}, this->Strands(46, 0), clay); break;
			case 7: /* A bun. */ this->Cap(.04, .01, -.02, {{.505, -.02}, {.48, .22}, {.33, .40}, {0, .49}, {-.33, .40}, {-.48, .22}, {-.505, -.02}}, [this](double x, double y) { const double t = std::atan2(y - UP - 1.1, x); return this->hair * (1 + .15 * std::sin(t * 60)); }, clay); this->c.Stroke(Curve(this->Fit({{-.13, .72}, {0, .745}, {.13, .72}}), false), .02, .02, Flat(accent), thin); break;
			case 8: /* A tail at one side. */ this->Cap(.05, .02, -.05, {{.505, -.05}, {.49, .18}, {.42, .34}, {.10, .33}, {-.22, .42}, {-.40, .32}, {-.49, .16}, {-.505, -.05}}, this->Strands(22, 40), clay); { const P p = this->Fit({{.55, .46}})[0]; this->c.Blob(p.x, p.y, .055, .075, Flat(accent), {.04, .12, .35, .015, .03, .7}, .5); } break;
			case 9: /* Waves. */ this->Cap(.09, .09, -.36, {{.47, -.38}, {.53, -.18}, {.46, .02}, {.48, .20}, {.32, .36}, {.05, .38}, {-.16, .50}, {-.34, .34}, {-.47, .18}, {-.45, .0}, {-.53, -.18}, {-.47, -.38}}, this->Strands(30, 26, .17), clay); break;
			case 10: /* A quiff. */ sides(.42, -.02); this->c.Area(Curve(this->Fit({{-.53, .30}, {-.58, .52}, {-.42, .74}, {-.10, .88}, {.26, .86}, {.50, .70}, {.56, .46}, {.52, .30}, {.40, .43}, {.12, .47}, {-.20, .43}, {-.42, .38}}), true), this->Strands(20, -34, .16), {.15, .10, .42, .035, .06, .7}); break;
			case 11: this->Cap(.06, .03, -.02, {{.49, .0}, {.47, .22}, {.32, .36}, {0, .42}, {-.32, .36}, {-.47, .22}, {-.49, .0}}, this->Strands(70, 70, .2), clay); for (int i = 0; i < 13; i++) { const double t = Pi * (.02 + .96 * i / 12); this->c.Blob(.50 * std::cos(t) * wide, UP + .13 + .42 * std::sin(t) * this->top / .64, .125, .115, this->Strands(70, 70, .2), {.10, .05, .25, .02, .04, .65}); } break;
			case 12: /* Braids. */ this->Cap(.04, .03, -.24, {{.51, -.24}, {.50, .05}, {.42, .27}, {.22, .42}, {0, .56}, {-.22, .42}, {-.42, .27}, {-.50, .05}, {-.51, -.24}}, this->Strands(26, 34), clay); break;
			case 13: /* Not much left at the front. */ this->Cap(.01, .01, -.04, {{.505, -.04}, {.50, .24}, {.38, .44}, {.30, .58}, {.12, .51}, {0, .48}, {-.12, .51}, {-.30, .58}, {-.38, .44}, {-.50, .24}, {-.505, -.04}}, this->Strands(24, 40), clay); break;
			case 14: { /* A bowler hat. */ sides(.32, -.06); const V3 f = Rgb(0x3A3230); this->c.Area(Curve(this->Fit(Mirrored({{0, 1.02}, {.30, .96}, {.47, .72}, {.50, .42}, {.25, .37}, {0, .36}})), true), Flat(f), {.2, .08, .3, .02, .05, .7}); this->c.Area(this->Fit({{-.50, .53}, {.50, .53}, {.505, .42}, {-.505, .42}}), Flat(accent), thin); this->c.Area(Curve(this->Fit({{-.76, .50}, {-.50, .40}, {0, .345}, {.50, .40}, {.76, .50}, {.70, .38}, {.42, .29}, {0, .255}, {-.42, .29}, {-.70, .38}}), true), Flat(f * 1.25), felt); break; }
			case 15: { /* The cap of a stationmaster. */ sides(.32, -.06); const V3 f = Rgb(0x2D3C5C); this->c.Area(Curve(this->Fit(Mirrored({{0, .93}, {.38, .90}, {.68, .72}, {.60, .56}, {.50, .50}, {0, .46}})), true), Flat(f), {.14, .06, .35, .025, .05, .65}); this->c.Area(Curve(this->Fit({{-.51, .55}, {0, .52}, {.51, .55}, {.515, .37}, {0, .32}, {-.515, .37}}), true, 5), Flat(accent), {.05, .06, .35, .02, .03, .5}); this->c.Area(Curve(this->Fit({{-.47, .385}, {0, .345}, {.47, .385}, {.43, .27}, {.22, .205}, {0, .19}, {-.22, .205}, {-.43, .27}}), true), Flat(Rgb(0x211E22)), {.07, .45, .5, .04, .05, .8}); this->c.Blob(0, peak + .06, .075, .075, Flat(Rgb(0xE0A93F)), {.03, .3, .35, .015, .025, .8}); this->c.Blob(0, peak + .06, .035, .035, Flat(this->a.colours[0]), {.02, .1, 0, 0, .02, .4}); break; }
			case 16: { /* A straw hat. */ sides(.32, -.10); auto straw = [](double x, double y) { return Rgb(0xEBCB82) * (1 + .09 * std::sin(x * 90) * std::sin(y * 110)); }; this->c.Area(Curve(this->Fit({{-.44, .86}, {0, .90}, {.44, .86}, {.47, .42}, {0, .36}, {-.47, .42}}), true, 6), straw, {.08, .04, .3, .02, .04, .6}); this->c.Area(this->Fit({{-.468, .60}, {-.2, .575}, {.2, .575}, {.468, .60}, {.475, .43}, {-.475, .43}}), Flat(accent), thin); this->c.Area(Curve(this->Fit({{-.84, .42}, {-.45, .45}, {0, .42}, {.45, .45}, {.84, .42}, {.72, .33}, {.38, .275}, {0, .26}, {-.38, .275}, {-.72, .33}}), true), straw, {.05, .04, .5, .05, .06, .6}); break; }
			case 17: /* A beret. */ sides(.34, -.12); this->Cap(.0, .01, .10, {{.50, .18}, {.38, .31}, {.15, .35}, {-.15, .38}, {-.40, .30}, {-.50, .16}}, this->Strands(24, 40), clay); this->c.Area(Curve(this->Fit({{-.52, .42}, {-.62, .62}, {-.36, .84}, {.05, .92}, {.48, .84}, {.80, .60}, {.76, .42}, {.50, .36}, {.10, .43}, {-.25, .47}}), true), Flat(accent), {.18, .03, .45, .03, .06, .65}); this->c.Stroke(this->Fit({{.06, .90}, {.10, .985}}), .018, .013, Flat(accent * .8), thin); break;
			case 18: { /* A headscarf. */ this->Cap(.12, .10, -.60, {{.42, -.62}, {.47, -.25}, {.46, .12}, {.32, .34}, {0, .43}, {-.32, .34}, {-.46, .12}, {-.47, -.25}, {-.42, -.62}}, Flat(accent), {.10, .05, .45, .03, .06, .6}); this->c.Area(Curve(this->Fit({{-.64, -.50}, {-.40, -.60}, {-.24, this->low + .05}, {0, this->low - .005}, {.24, this->low + .05}, {.40, -.60}, {.64, -.50}, {.70, -.78}, {.42, -1.02}, {0, -1.10}, {-.42, -1.02}, {-.70, -.78}}), true), [accent](double x, double y) { return accent * (1 + .10 * std::sin((y + x * x * .6) * 40)); }, {.10, .05, .4, .03, .06, .6}); break; }
			default: { /* A turban. */ sides(.24, -.02); const V3 f = accent; for (int i = 0; i < 6; i++) { const double k = i % 2 ? 1 : -1, z = .80 - i * .075; this->c.Stroke(Curve(this->Fit({{k * -.58, z - .22}, {k * -.38, z + .02 - i * .012}, {0, z + .09 - i * .02}, {k * .36, z - .04}, {k * .585, z - .32}}), false), .085, .085, Flat(f * (1 + .06 * k)), {.09, .06, .38, .02, .04, .7}, 1, .13); } this->c.Blob(0, UP + .50 * this->top / .64, .048, .06, Flat(Rgb(0xE0A93F)), {.03, .4, .35, .015, .025, .8}); this->c.Blob(0, UP + .50 * this->top / .64, .024, .032, Flat(this->a.colours[0]), {.02, .5, 0, 0, .02, .5}); break; }
		}
	}

	void Glasses(int kind)
	{
		if (kind == 0) return;
		const V3 frame = kind == 1 ? Rgb(0xD9A441) : kind == 2 ? Rgb(0x3A2622) : Rgb(0xD9A441);
		const Clay wire{.012, .35, .35, .02, .025, .7}, pane{.05, 0, 0, 0, .02, .1};
		const double y = UP + .005;
		for (double k : {-1.0, 1.0}) {
			if (kind == 3 && k < 0) continue;
			const double x = k * .22;
			Line rim;
			if (kind == 2) rim = Curve({{x - .155, y + .10}, {x, y + .115}, {x + .155, y + .10}, {x + .165, y}, {x + .125, y - .115}, {x, y - .13}, {x - .125, y - .115}, {x - .165, y}}, true, 5);
			else for (int i = 0; i < 40; i++) { const double t = 2 * Pi * i / 40; rim.push_back({x + .152 * std::cos(t), y + .152 * std::sin(t)}); }
			this->c.Area(rim, Flat({.85, .95, 1}), pane, .10);
			this->c.Area({{x - .09, y + .09}, {x - .03, y + .11}, {x - .10, y - .05}, {x - .13, y - .01}}, Flat({1, 1, 1}), pane, .20);
			rim.push_back(rim.front()); this->c.Stroke(rim, kind == 2 ? .021 : .012, kind == 2 ? .021 : .012, Flat(frame), wire);
			if (kind < 3) this->c.Stroke({{k * .375, y + .03}, {k * (this->cheek + .01), y + .055}}, .013, .011, Flat(frame), wire);
			else this->c.Stroke(Curve({{x + .15, y - .03}, {x + .20, y - .30}, {x + .10, y - .75}, {x + .16, y - 1.15}}, false), .006, .006, Flat(frame), wire);
		}
		if (kind < 3) this->c.Stroke(Curve({{-.075, y + .025}, {0, y + .055}, {.075, y + .025}}, false), kind == 2 ? .018 : .012, kind == 2 ? .018 : .012, Flat(frame), wire);
	}
};

} // namespace

const char *NameOf(FacePart part)
{
	constexpr const char *names[] = {"Skin", "Head", "Hair and hats", "Colour of the hair", "Eyes", "Eyebrows", "Nose", "Mouth", "Beard and freckles", "Clothes and glasses"};
	return part < FacePart::End ? names[static_cast<int>(part)] : "";
}

std::array<uint8_t, FACE_PARTS> Settled(const std::array<uint8_t, FACE_PARTS> &parts)
{
	std::array<uint8_t, FACE_PARTS> out;
	for (size_t i = 0; i < out.size(); i++) out[i] = static_cast<uint8_t>(parts[i] % FACE_CHOICES[i]);
	/* A large number comes from chance: then most have no beard, fewer than half have glasses, and all goes well together. */
	const size_t beard = static_cast<size_t>(FacePart::Beard), clothes = static_cast<size_t>(FacePart::Clothes), mouth = static_cast<size_t>(FacePart::Mouth);
	const int hair = out[static_cast<size_t>(FacePart::Hair)], v = parts[beard], w = parts[clothes];
	const bool smooth = hair == 5 || hair == 6 || hair == 7 || hair == 8 || hair == 9 || hair == 11 || hair == 12 || hair == 18 || out[mouth] == 2 || out[mouth] == 4;
	if (v >= FACE_CHOICES[beard]) out[beard] = static_cast<uint8_t>(v % 7 == 0 ? 1 : smooth || v % 3 == 0 ? 0 : 2 + v / 3 % 7);
	if (w >= FACE_CHOICES[clothes]) out[clothes] = static_cast<uint8_t>(w % 8 + 8 * (w / 8 % 14 < 8 ? 0 : w / 8 % 14 < 11 ? 1 : w / 8 % 14 < 13 ? 2 : w % 8 < 2 ? 3 : 1));
	return out;
}

std::vector<uint8_t> DrawFace(const FaceArt &face) { return Portrait(face).Run(); }

} // namespace rv::art
