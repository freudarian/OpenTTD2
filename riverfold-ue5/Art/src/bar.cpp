// Riverfold: draws the buttons of the bars on the screen, each with a small landscape. Runs in the game.
#include "rvart/bar.h"
#include <algorithm>
#include <cmath>

namespace rv::art {

namespace {

double Smooth(double a, double b, double x) { const double t = std::clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3 - 2 * t); }
uint8_t Byte(double v) { v = std::clamp(v, 0.0, 1.0); v = v <= .0031308 ? v * 12.92 : 1.055 * std::pow(v, 1 / 2.4) - .055; return static_cast<uint8_t>(std::lround(v * 255)); }
/** Distance to a box with round corners: its middle, half its size and the radius. */
double Box(double x, double y, double cx, double cy, double w, double h, double r) { const double a = std::abs(x - cx) - w + r, b = std::abs(y - cy) - h + r; return std::min(std::max(a, b), 0.0) + std::hypot(std::max(a, 0.0), std::max(b, 0.0)) - r; }

constexpr V3 WHITE{1, 1, 1};

/** Draws in units, with y down, one colour over the other. */
class Sheet {
public:
	Sheet(double wide, double high, double left, double top, double k) : w(static_cast<int>(std::ceil(wide * k))), h(static_cast<int>(std::ceil(high * k))), left(left), top(top), k(k), px(static_cast<size_t>(w) * h) {}
	template <class Far, class Colour> void Put(Far far, Colour colour, double alpha = 1)
	{
		this->Each([&](double x, double y, Pixel &p) { const double in = std::clamp(.5 - far(x, y) * this->k, 0.0, 1.0) * alpha; if (in > 0) p.Over(colour(x, y), in); });
	}
	template <class Far> void Shadow(Far far, double blur, double drop, double alpha)
	{
		this->Each([&](double x, double y, Pixel &p) { const double in = alpha * std::pow(1 - Smooth(-.6 * blur, blur, far(x, y - drop)), 1.4); if (in > 0) p.Over(Rgb(0x1A120C), in); });
	}
	std::vector<uint8_t> Bytes() const { std::vector<uint8_t> out; out.reserve(this->px.size() * 4); for (const Pixel &p : this->px) for (double v : {p.c.x, p.c.y, p.c.z, -1.0}) out.push_back(v < 0 ? static_cast<uint8_t>(std::lround(std::clamp(p.a, 0.0, 1.0) * 255)) : Byte(v)); return out; }
	const int w, h;

private:
	struct Pixel { V3 c{0, 0, 0}; double a = 0; void Over(V3 n, double much) { const double all = much + this->a * (1 - much); this->c = (n * much + this->c * (this->a * (1 - much))) * (1 / all); this->a = all; } };
	template <class F> void Each(F f) { for (int j = 0; j < this->h; j++) for (int i = 0; i < this->w; i++) f((i + .5) / this->k - this->left, (j + .5) / this->k - this->top, this->px[static_cast<size_t>(j) * this->w + i]); }
	double left, top, k;
	std::vector<Pixel> px;
};

struct Look { uint32_t top, low; };
constexpr Look SKIES[] = {{0xBFE0EC, 0xEFF6EC}, {0xCFE3EE, 0xF7F1E0}, {0xF6D9B4, 0xFCF0DC}, {0xD5E6D8, 0xF7F3E2}, {0xEBDCC4, 0xF8F0E0}, {0xC4E4EA, 0xF2F6EA}, {0xA9D0EA, 0xE4F1F6}, {0xF3E4C6, 0xFBF4E2}, {0xC9C6E2, 0xF8DDC4}, {0xD9DDEC, 0xFBEBDD}};
static_assert(std::size(SKIES) == static_cast<size_t>(Scene::End));

} // namespace

BarPicture DrawBarButton(const BarArt &a)
{
	const double s = a.size, W = 62 * s, H = 64 * s, LIP = 3, OUT = 11, RISE = 8;
	const bool on = a.press == Press::On, over = a.press == Press::Over, off = a.press == Press::Off, evening = a.mood == Mood::Evening;
	const double up = on ? 7 * std::min(1.0, s * 1.1) : over ? 3 * s : a.press == Press::Down ? -2 : 0;
	Sheet sheet(W + 2 * OUT, H + LIP + 2 * OUT + RISE, OUT, OUT + RISE, a.scale);
	auto body = [=](double x, double y) { return Box(x, y + up, W / 2, H / 2, W / 2, H / 2, 4 + 7 * s); };
	const double lip = a.press == Press::Down ? 1 : LIP;
	auto low = [=](double x, double y) { return Box(x, y + up, W / 2, H / 2 + lip, W / 2, H / 2, 4 + 7 * s); };
	const double edge = (on ? 3.6 : 3.0) * (.45 + .55 * s);
	auto in = [=](double x, double y) { return body(x, y) + edge; };
	auto dull = [=](V3 c) {
		if (off) { const double grey = .3 * c.x + .55 * c.y + .15 * c.z; c = Mix({grey, grey * .97, grey * .90}, Rgb(0xCFC6B4), .45); }
		return evening ? c * (on ? .86 : .62) : c;
	};
	const V3 rim = on ? a.accent : evening ? Rgb(off ? 0x3A3435 : over ? 0x7A6D68 : 0x5B5152) : Rgb(off ? 0xA89F90 : over ? 0xFFFAEE : 0xF6EAD0);

	sheet.Shadow(low, 5, a.press == Press::Down ? 1 : 3, off ? .22 : .45);
	sheet.Put(low, [=](double, double) { return rim * .62; });
	sheet.Put(body, [=](double, double y) { return rim * (y + up < 14 * s ? 1.03 : 1 - .06 * Smooth(30 * s, H, y + up)); });

	/* The picture inside is drawn as if it were 62 x 64. */
	V3 sky = Rgb(SKIES[static_cast<int>(a.scene)].top), haze = Rgb(SKIES[static_cast<int>(a.scene)].low);
	if (on) { sky = Rgb(0xF3A83E); haze = Rgb(0xFFE7AE); }
	if (over) { sky = Mix(sky, WHITE, .35); haze = Mix(haze, WHITE, .5); }
	sheet.Put(in, [=](double, double y) { return dull(Mix(sky, haze, Smooth(4, 40, (y + up) / s))); });
	auto small = [&](auto far, V3 colour, double alpha = 1) { sheet.Put([=](double x, double y) { return std::max(in(x, y), far(x / s, (y + up) / s) * s); }, [=](double, double) { return dull(colour); }, alpha); };
	auto layer = [&](auto top, V3 colour, V3 deep, double alpha = 1) {
		sheet.Put([=](double x, double y) { return std::max(in(x, y), (top(x / s) - (y + up) / s) * .9 * s); },
			[=](double x, double y) { const double t = (y + up) / s - top(x / s); V3 c = Mix(colour, deep, Smooth(0, 22, t)); if (t < 1.3) c = Mix(c, WHITE, .25); return dull(c); }, alpha);
	};
	auto cloud = [&](double cx, double cy, double z, double alpha = .85) {
		small([=](double x, double y) { return std::min({std::hypot(x - cx, y - cy) - 4 * z, std::hypot(x - cx - 5 * z, y - cy + 1.6 * z) - 5 * z, std::hypot(x - cx - 10.5 * z, y - cy) - 3.8 * z, Box(x, y, cx + 5 * z, cy + 2 * z, 8 * z, 2 * z, 2 * z)}); }, WHITE, alpha);
	};
	const int number = static_cast<int>(a.scene);
	if (on) small([](double x, double y) { return std::hypot(x - 47, y - 15) - 6; }, Rgb(0xFFF3CC), .9);
	else if (a.scene == Scene::Time) small([](double x, double y) { return std::max(std::hypot(x - 47, y - 15) - 6, 5 - std::hypot(x - 50, y - 13)); }, Rgb(0xFFF6DC), .9);
	else if (a.scene != Scene::Air && a.scene != Scene::Desk) cloud(number % 2 != 0 ? 39 : 7, a.scene == Scene::Town ? 17 : 13, .9);

	const V3 far = Rgb(on ? 0xE3C169 : 0xB5CF8E), green = Rgb(on ? 0xA9B357 : 0x8DB866), deep = Rgb(on ? 0x7E9B45 : 0x6FA04E);
	switch (a.scene) {
		case Scene::Land:
			layer([](double x) { return 40 + 7 * std::sin(x * .085 + 2.2); }, far, far * .95);
			layer([](double x) { return 49 - 4 * std::sin(x * .07 + .2); }, green, deep);
			break;
		case Scene::Ways:
			layer([](double x) { return 41 + 4 * std::sin(x * .06 + 4); }, far, far * .95);
			layer([](double x) { return 48 + 1.5 * std::sin(x * .08); }, Rgb(0xDDBE74), Rgb(0xC9A65A));
			layer([](double x) { return 53 + std::sin(x * .05 + 1); }, green, deep);
			break;
		case Scene::Town: {
			const V3 roof = Rgb(on ? 0xC98A55 : 0xE3A98A);
			layer([](double x) { const int i = static_cast<int>(std::floor((x + 104) / 13)); const double t = x + 104 - i * 13, eaves = 39 + i * 7 % 3 * 2.5; return t < 11 ? eaves - std::min(t, 11 - t) : 46.0; }, roof, roof * .96, .75);
			layer([](double x) { return 50 + std::sin(x * .07); }, green, deep);
			break;
		}
		case Scene::Rails:
			layer([](double x) { return 38 + 5 * std::sin(x * .07 + 1); }, far, far * .95);
			layer([](double x) { return 47 + 2 * std::sin(x * .05 + 3); }, green, deep);
			small([](double x, double y) { const double u = x - 5 - 7.6 * std::round((x - 5) / 7.6); return Box(u, y, 0, 57.5, 1.6, 1.3, .5); }, Rgb(0x6B5648));
			small([](double, double y) { return std::abs(y - 55.6) - .7; }, Rgb(0x8C8580));
			break;
		case Scene::Earth:
			layer([](double x) { return 44 + 2 * std::sin(x * .06 + 4); }, far, far * .95);
			layer([](double x) { return 50 + 1.4 * std::sin(x * .4) * std::sin(x * .13); }, Rgb(0xC79A66), Rgb(0xA87A4C));
			break;
		case Scene::Water:
			layer([](double x) { return 41 + 3 * std::sin(x * .06 + 5); }, far, far * .95);
			layer([](double x) { return 46 + .9 * std::sin(x * .5); }, Rgb(on ? 0x8FB7A0 : 0x8CCBD6), Rgb(on ? 0x6FA08E : 0x5FAFC2));
			layer([](double x) { return 53 + 1.1 * std::sin(x * .42 + 2); }, Rgb(on ? 0x6E9F90 : 0x62B1C4), Rgb(on ? 0x4F8478 : 0x3F93AB));
			break;
		case Scene::Air:
			for (const V3 &c : {V3{2, 50, 1.5}, V3{22, 54, 1.7}, V3{44, 49, 1.4}}) cloud(c.x, c.y, c.z, .9);
			small([](double, double y) { return 56 - y; }, WHITE, .9);
			if (!on) cloud(38, 14, .7, .6);
			break;
		case Scene::Desk:
			for (double y : {15.0, 24.0, 33.0, 42.0, 51.0}) small([y](double, double v) { return std::abs(v - y) - .35; }, Rgb(on ? 0xD9973B : 0xD9C79F), .8);
			small([](double x, double) { return std::abs(x - 11) - .4; }, Rgb(on ? 0xC4601A : 0xE0A08A), .8);
			break;
		case Scene::Streets: {
			const V3 wall[] = {Rgb(on ? 0xD9925A : 0xE8B79A), Rgb(on ? 0xE3B45E : 0xEAD29C), Rgb(on ? 0xC98A6A : 0xB9CDBE)};
			for (int k = 0; k < 3; k++) layer([k](double x) { const int i = static_cast<int>(std::floor((x + 105) / 15)); const double u = x + 105 - i * 15; return i % 3 == k ? 27 + i * 5 % 4 * 3.0 + (u < 2.5 || u > 12.5 ? 3 : 0) : 99.0; }, wall[k], wall[k] * .85);
			for (double x : {7.5, 22.5, 37.5, 52.5}) for (double y : {38.0, 45.0}) for (double k : {-2.6, 2.6}) small([=](double u, double v) { return Box(u, v, x + k, y, 1.3, 2, .4); }, Rgb(on ? 0xFFF3CC : 0x8FA9B8), .8);
			layer([](double) { return 51.5; }, Rgb(on ? 0xC9A77C : 0xCDBFA8), Rgb(on ? 0xB08D66 : 0xB3A48E));
			for (double y : {54.6, 58.4}) small([y](double, double v) { return std::abs(v - y) - .6; }, Rgb(0x857E7A));
			small([](double x, double y) { return std::abs(y - 14 - .0035 * (x - 31) * (x - 31)) - .45; }, Rgb(0x6B625E), .8);
			break;
		}
		default:
			layer([](double x) { return 45 + 4 * std::sin(x * .07 + 2); }, Rgb(on ? 0xD9B45C : 0xB9BFA8), Rgb(on ? 0xC9A24E : 0xA6AF98));
			layer([](double x) { return 53 - 2 * std::sin(x * .06); }, Rgb(on ? 0xA9B357 : 0x97AD86), Rgb(on ? 0x7E9B45 : 0x7C966F));
			break;
	}
	if (!off && !evening) sheet.Put(in, [=](double, double) { return on ? Rgb(0xFFF6DC) : WHITE; }, .10);
	sheet.Put([=](double x, double y) { return std::max(in(x, y), -(in(x, y) + 1.0)); }, [](double, double) { return Rgb(0x5A4028); }, .22);
	if (a.press == Press::Down) sheet.Put(in, [](double, double) { return Rgb(0x3A2A1C); }, .14);

	BarPicture out;
	out.width = sheet.w; out.height = sheet.h; out.pixels = sheet.Bytes();
	out.x = OUT * a.scale; out.y = (OUT + RISE) * a.scale; out.wide = W * a.scale; out.high = H * a.scale;
	out.icon = std::round((s < .8 ? 48 : 46) * s * a.scale);
	out.icon_x = std::round(out.x + (out.wide - out.icon) / 2);
	out.icon_y = std::round(out.y + (out.high - out.icon) / 2 - up * a.scale);
	out.key_x = out.x + 8.5 * s * a.scale; out.key_y = out.y + (12 * s - up) * a.scale;
	return out;
}

LedgePicture DrawBarLedge(double length, double scale, Mood mood)
{
	constexpr double OUT = 9;
	Sheet sheet(length + 2 * OUT, 12 + 2 * OUT, OUT, OUT, scale);
	auto beam = [=](double x, double y) { return Box(x, y, length / 2, 6, length / 2, 6, 5); };
	const V3 wood = mood == Mood::Evening ? Rgb(0x5B5152) : Rgb(0xF6EAD0);
	sheet.Shadow(beam, 6, 3, .4);
	sheet.Put(beam, [=](double, double y) { return wood * (y < 1.2 ? 1.05 : y > 9.5 ? .68 : .94); });
	return {sheet.w, sheet.h, static_cast<int>(std::lround(OUT * scale)), sheet.Bytes()};
}

} // namespace rv::art
