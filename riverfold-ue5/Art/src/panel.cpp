// Riverfold: draws the panels, buttons and graphs of the windows. Runs in the game.
#include "rvart/panel.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace rv::art {

namespace {

double Smooth(double a, double b, double x) { const double t = std::clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3 - 2 * t); }
uint8_t Byte(double v) { v = std::clamp(v, 0.0, 1.0); v = v <= .0031308 ? v * 12.92 : 1.055 * std::pow(v, 1 / 2.4) - .055; return static_cast<uint8_t>(std::lround(v * 255)); }
double Light(V3 c) { return .2126 * c.x + .7152 * c.y + .0722 * c.z; }

/** Colour below colour, with how much is there. */
struct Pix { V3 c; double a = 0; void Over(V3 k, double much) { const double o = much + this->a * (1 - much); if (o > 0) this->c = (k * much + this->c * (this->a * (1 - much))) * (1 / o); this->a = o; } };
void Write(std::vector<uint8_t> &out, const std::vector<Pix> &px) { out.clear(); out.reserve(px.size() * 4); for (const Pix &d : px) { out.push_back(Byte(d.c.x)); out.push_back(Byte(d.c.y)); out.push_back(Byte(d.c.z)); out.push_back(static_cast<uint8_t>(std::lround(std::clamp(d.a, 0.0, 1.0) * 255))); } }

/** Distance to a box with round corners, negative inside. The middle is the origin, y goes down. */
double Box(double x, double y, double w, double h, double top, double bottom)
{
	const double r = y < 0 ? top : bottom, a = std::abs(x) - w + r, b = std::abs(y) - h + r;
	return std::min(std::max(a, b), 0.0) + std::hypot(std::max(a, 0.0), std::max(b, 0.0)) - r;
}

/** Sizes in units. */
struct Make {
	V3 fill; double alpha = 1;
	double top = 6, bottom = 6;      ///< Radius of the corners.
	V3 line; double wide = 0;        ///< Edge.
	double lip = 0;                  ///< Thickness of the clay that is seen below a button.
	double light = 0;                ///< Brighter line below the upper edge.
	double shadow = 0, blur = 0, drop = 0;
	bool hollow = false;             ///< Its upper edge throws a shadow into it.
};

Make MakeOf(const SkinArt &s)
{
	const Palette &p = PaletteOf(s.mood);
	const bool day = s.mood == Mood::Day;
	const V3 button = day ? Rgb(0xF3E3C3) : Rgb(0x51484A), edge = day ? Rgb(0xC4AB82) : Rgb(0x241F21), amber = Rgb(0xF0B347), red = Rgb(0xB5432F);
	auto clay = [&](V3 k, double lip = 2.5) { Make m; m.fill = k; m.top = m.bottom = 7; m.line = Mix(k, edge, .85); m.wide = 1; m.lip = lip; m.light = day ? .5 : .10; m.shadow = .16; m.blur = 3; m.drop = 1.5; return m; };
	auto strong = [&](V3 k) { Make m = clay(k); m.line = k * .55; m.light = .16; return m; };
	Make m;
	switch (s.skin) {
		case Skin::Window: m.fill = p.paper; m.top = m.bottom = 12; m.line = day ? Rgb(0xB79F79) : Rgb(0x161314); m.wide = 1.2; m.shadow = .42; m.blur = 18; m.drop = 7; break;
		case Skin::Title: m.fill = s.accent; m.top = 11; m.bottom = 0; m.light = .14; break;
		case Skin::Card: m.fill = p.card; m.top = m.bottom = 8; m.line = p.line; m.wide = 1; break;
		case Skin::Field: m.fill = day ? Rgb(0xE9DBC0) : Rgb(0x252122); m.top = m.bottom = 6; m.line = day ? Rgb(0xC9B48F) : Rgb(0x191617); m.wide = 1; m.hollow = true; break;
		case Skin::Button: m = clay(button); break;
		case Skin::ButtonOver: m = clay(Mix(button, day ? V3{1, 1, 1} : amber, day ? .55 : .16)); break;
		case Skin::ButtonDown: m = clay(button * .90, 0); m.shadow = 0; m.light = 0; m.hollow = true; break;
		case Skin::ButtonOn: m = clay(amber, 1); m.line = Rgb(0xA8701A); m.light = .3; break;
		case Skin::ButtonOff: m.fill = Mix(p.paper, button, .35); m.top = m.bottom = 7; m.line = Mix(p.paper, edge, .30); m.wide = 1; break;
		case Skin::Main: m = strong(s.accent); break;
		case Skin::MainOver: m = strong(Mix(s.accent, {1, 1, 1}, .10)); break;
		case Skin::MainDown: m = strong(s.accent * .85); m.lip = 0; m.shadow = 0; m.light = 0; m.hollow = true; break;
		case Skin::Danger: m = strong(red); break;
		case Skin::DangerOver: m = strong(Mix(red, {1, 1, 1}, .10)); break;
		case Skin::Tab: m.fill = Mix(p.paper, day ? Rgb(0xD9C39B) : Rgb(0x161314), .45); m.top = 8; m.bottom = 0; m.line = p.line; m.wide = 1; break;
		case Skin::TabOver: m.fill = Mix(p.paper, p.card, .5); m.top = 8; m.bottom = 0; m.line = p.line; m.wide = 1; break;
		case Skin::TabOn: m.fill = p.card; m.top = 8; m.bottom = 0; m.line = p.line; m.wide = 1; break;
		case Skin::RowOver: m.fill = amber; m.alpha = day ? .20 : .14; m.top = m.bottom = 6; break;
		case Skin::RowOn: m.fill = amber; m.alpha = day ? .42 : .30; m.top = m.bottom = 6; break;
		case Skin::Track: m.fill = day ? Rgb(0xDFCDAA) : Rgb(0x201C1D); m.top = m.bottom = 5; m.hollow = true; break;
		case Skin::Fill: m.fill = s.accent; m.top = m.bottom = 5; m.light = .18; break;
		case Skin::Rail: m.fill = day ? Rgb(0xE6D7BA) : Rgb(0x252122); m.top = m.bottom = 5; break;
		case Skin::Thumb: m.fill = day ? Rgb(0xB99F75) : Rgb(0x7A6D68); m.top = m.bottom = 5; m.light = .15; break;
		case Skin::Cover: m.fill = s.accent * .62; m.top = m.bottom = 9; m.line = s.accent * .36; m.wide = 1.2; m.light = .16; m.shadow = .30; m.blur = 8; m.drop = 3; break;
		default: m.fill = Rgb(0x3A302B); m.alpha = .97; m.top = m.bottom = 6; m.shadow = .30; m.blur = 6; m.drop = 2; break;
	}
	return m;
}

constexpr int SIGNS = 8;
/** Distance to the edge of a sign with half its size 1. */
double Sign(int number, double x, double y)
{
	const double ax = std::abs(x), ay = std::abs(y);
	switch (number % SIGNS) {
		case 0: return std::hypot(x, y) - .92;
		case 1: return std::max(ax, ay) - .80;
		case 2: return (ax + ay - 1.10) * .707;
		case 3: return std::max(ax * .866 + y * .5 - .5, -y * 1.0 - .86) + .02;                       // Points down in pictures where y goes down: a triangle.
		case 4: return std::max(std::min(ax, ay) - .30, std::max(ax, ay) - .95);                    // A plus.
		case 5: return std::abs(std::hypot(x, y) - .66) - .26;                                      // A ring.
		case 6: { const double a = (x + y) * .707, b = (x - y) * .707; return std::max(std::min(std::abs(a), std::abs(b)) - .30, std::max(std::abs(a), std::abs(b)) - .98); } // A cross.
		default: return std::max(ax * .866 - y * .5 - .5, y - .86) + .02;
	}
}

/** A round number that is at least this large. */
double Nice(double v) { const double ten = std::pow(10, std::floor(std::log10(v))), f = v / ten; return (f <= 1 ? 1 : f <= 2 ? 2 : f <= 2.5 ? 2.5 : f <= 5 ? 5 : 10) * ten; }

} // namespace

const Palette &PaletteOf(Mood mood)
{
	static const Palette day{Rgb(0xF5ECDA), Rgb(0xFCF7EC), Rgb(0xDCCBAA), Rgb(0x3A2F28), Rgb(0x75655A), Rgb(0x2F7343), Rgb(0xB03E2A), Rgb(0x8F5F0C), Rgb(0x5A4A42)};
	static const Palette evening{Rgb(0x322D2E), Rgb(0x3D3738), Rgb(0x544B4C), Rgb(0xF3E8D6), Rgb(0xBDAF9F), Rgb(0x8FCB90), Rgb(0xF39A80), Rgb(0xF1C267), Rgb(0xFFF8E8)};
	return mood == Mood::Day ? day : evening;
}
double Contrast(V3 a, V3 b) { const double x = Light(a), y = Light(b); return (std::max(x, y) + .05) / (std::min(x, y) + .05); }
V3 InkOn(V3 ground) { const V3 light = Rgb(0xFFFAF0), dark = Rgb(0x2B221D); return Contrast(light, ground) >= Contrast(dark, ground) * .75 ? light : dark; }

namespace {
struct Named { uint32_t rgb; const char *name; };
constexpr Named COMPANY[16] = {
	{0x2F6B5E, "Pine"}, {0xB23A32, "Brick"}, {0x2F5F9A, "Harbour"}, {0xC98A16, "Honey"}, {0x6A3F75, "Plum"}, {0xC4601A, "Copper"}, {0x2E8391, "Lagoon"}, {0x748239, "Olive"},
	{0xB64A76, "Peony"}, {0x7A4B2E, "Chestnut"}, {0x4B4E9E, "Iris"}, {0x3E8F4A, "Clover"}, {0x5E6670, "Slate"}, {0x8E2743, "Cherry"}, {0x9A7AC0, "Lilac"}, {0x1F3A5C, "Midnight"}};
}
V3 PaintOf(int number) { return Rgb(COMPANY[(number % 16 + 16) % 16].rgb); }
const char *NameOfPaint(int number) { return COMPANY[(number % 16 + 16) % 16].name; }

namespace {
/** A plate with a round bite out of each corner, a gold rim and a thin gold line, as the sign of the logo. Its thickness and its shadow lie outside. */
SkinPicture DrawSign(const SkinArt &s)
{
	constexpr double RIM = 4, BITE = 11, INNER = 5, LIP = 4, BLUR = 7, DROP = 6, CORNER = 26;
	const double k = s.scale;
	SkinPicture out;
	out.out = static_cast<int>(std::ceil((BLUR + DROP) * k)) + 1;
	out.corner = out.out + static_cast<int>(std::ceil(CORNER * k));
	out.side = 2 * out.corner + 2;
	const double half = out.side / 2.0 - out.out;
	std::vector<Pix> px(static_cast<size_t>(out.side) * out.side);
	const bool lit = s.skin == Skin::SignMain || s.skin == Skin::SignMainOver, over = s.skin == Skin::SignOver || s.skin == Skin::SignMainOver, down = s.skin == Skin::SignDown;
	auto cover = [](double d) { return std::clamp(.5 - d, 0.0, 1.0); };
	/* Colours from the top to the bottom. */
	auto blend = [](const auto &c, double t) { return t < .5 ? Mix(c[0], c[1], t * 2) : Mix(c[1], c[2], t * 2 - 1); };
	using Three = std::array<V3, 3>;
	const Three plate = lit && over ? Three{Rgb(0x43A088), Rgb(0x2E7D67), Rgb(0x205D4E)} : lit || over ? Three{Rgb(0x3A9079), Rgb(0x2A7360), Rgb(0x1D5547)} : Three{Rgb(0x2F7F69), Rgb(0x1F5A4C), Rgb(0x143F35)}, gold = {Rgb(0xFFEBA4), Rgb(0xE8AE44), Rgb(0xB0711F)};
	/* To the edge of the rim. The plate itself begins RIM further in, and there its bites are larger. */
	auto edge = [&](double x, double y) {
		const double a = std::abs(x) - (half - RIM * k), b = std::abs(y) - (half - RIM * k);
		return std::max(std::max(a, b), BITE * k - std::hypot(a, b)) - RIM * k;
	};
	for (int j = 0; j < out.side; j++) for (int i = 0; i < out.side; i++) {
		const double x = i + .5 - out.side / 2.0, y = j + .5 - out.side / 2.0, t = std::clamp(.5 + std::copysign(std::max(0.0, std::abs(y) - 2) / (half - 2) / 2, y), 0.0, 1.0); // The middle is stretched, so there it stays the same.
		Pix &d = px[static_cast<size_t>(j) * out.side + i];
		const double shade = Box(x, y - DROP * k, half, half, 6 * k, 6 * k);
		d.Over(Rgb(0x04120F), .42 * std::pow(1 - Smooth(-BLUR * k * .6, BLUR * k, shade), 1.4));
		if (!down) for (double low = LIP * k; low > 0; low -= .5) d.Over(Rgb(0x0E2A26), cover(edge(x, y - low)));
		const double far = edge(x, y);
		d.Over(blend(gold, t), cover(far));
		V3 c = blend(plate, down ? 1 - t * .6 : t);
		const double line = std::abs(far + (RIM + INNER) * k) - .7 * k;
		c = Mix(c, blend(gold, t), cover(line) * .9);
		d.Over(c, cover(far + RIM * k));
	}
	Write(out.pixels, px);
	return out;
}
/** A coin with a raised edge of small teeth. The light comes from above, at the left. */
SkinPicture DrawMedal(const SkinArt &s)
{
	const bool day = s.mood == Mood::Day;
	const V3 metal = s.skin == Skin::Gold ? Rgb(0xE3AE3B) : s.skin == Skin::Silver ? Rgb(0xC3CAD0) : s.skin == Skin::Bronze ? Rgb(0xBE7A48) : day ? Rgb(0xE4D5B8) : Rgb(0x423B3C);
	const bool won = s.skin != Skin::Coin;
	const double k = s.scale, r = MEDAL / 2 * k;
	SkinPicture out;
	out.out = static_cast<int>(std::ceil(5 * k));
	out.corner = out.out + static_cast<int>(std::floor(r));
	out.side = 2 * out.corner + 2;
	std::vector<Pix> px(static_cast<size_t>(out.side) * out.side);
	for (int j = 0; j < out.side; j++) for (int i = 0; i < out.side; i++) {
		const double x = i + .5 - out.side / 2.0, y = j + .5 - out.side / 2.0, far = std::hypot(x, y), lit = far > 0 ? -(x * .5 + y * .87) / far : 0;
		Pix &d = px[static_cast<size_t>(j) * out.side + i];
		if (won) d.Over(Rgb(0x1A120C), .35 * (1 - Smooth(r - 4 * k, r + 3 * k, std::hypot(x, y - 2 * k))));
		const double rim = r - k * (1 + (won ? .5 + .5 * std::cos(std::atan2(y, x) * 40) : 0)), cover = std::clamp(rim - far + .5, 0.0, 1.0);
		if (cover <= 0) continue;
		V3 c = metal;
		const double ring = Smooth(r - 7.5 * k, r - 6 * k, far), slope = ring * (1 - ring) * 4, edge = Smooth(r - 3 * k, r - k, far);
		c = Mix(c, {1, 1, 1}, won ? .22 * std::pow(std::max(0.0, .5 - (x * .5 + y * .87) / r * .6), 2) : 0);              // A soft glow on the upper half.
		c = lit > 0 ? Mix(c, {1, 1, 1}, (won ? .55 : .2) * lit * edge) : c * (1 + (won ? .45 : .15) * lit * edge);       // The outside of the edge.
		c = lit > 0 ? c * (1 - (won ? .40 : .14) * lit * slope) : Mix(c, {1, 1, 1}, (won ? -.55 : -.2) * lit * slope);   // Its inside looks the other way.
		d.Over(c, cover);
	}
	Write(out.pixels, px);
	return out;
}
/** A page of an open book: a soft shade where it goes down to the other one, and the edges of the pages below it. */
SkinPicture DrawLeaf(const SkinArt &s)
{
	const bool day = s.mood == Mood::Day;
	const V3 paper = day ? Rgb(0xFBF3DF) : Rgb(0x3B3536), dark = day ? Rgb(0x8A6A3E) : Rgb(0x0F0C0D), line = day ? Rgb(0xC9B48F) : Rgb(0x191617);
	const double k = s.scale, side = s.skin == Skin::LeafLeft ? -1 : 1;
	SkinPicture out;
	out.corner = static_cast<int>(std::ceil(60 * k));
	out.side = 2 * out.corner + 2;
	const double half = out.side / 2.0;
	std::vector<Pix> px(static_cast<size_t>(out.side) * out.side);
	for (int j = 0; j < out.side; j++) for (int i = 0; i < out.side; i++) {
		const double x = (i + .5 - half) * side, y = j + .5 - half, fold = (x + half) / k;       // Units from the middle of the book.
		const double in = std::clamp(.5 - Box(x + 8 * k, y, half + 8 * k, half, 5 * k, 5 * k), 0.0, 1.0);
		if (in <= 0) continue;
		V3 c = Mix(paper, dark, (day ? .34 : .55) * std::exp(-fold / 9) + .05 * std::exp(-fold / 30));
		for (const double at : {2.0, 4.0}) c = Mix(c, line, .8 * std::clamp(1 - std::abs(half - x - at * k) / (.6 * k), 0.0, 1.0));
		px[static_cast<size_t>(j) * out.side + i].Over(c, in);
	}
	Write(out.pixels, px);
	return out;
}
} // namespace

SkinPicture DrawSkin(const SkinArt &s)
{
	if (s.skin >= Skin::Coin && s.skin <= Skin::Gold) return DrawMedal(s);
	if (s.skin == Skin::LeafLeft || s.skin == Skin::LeafRight) return DrawLeaf(s);
	if (s.skin >= Skin::Sign && s.skin <= Skin::SignMainOver) return DrawSign(s);
	const Make m = MakeOf(s);
	const double k = s.scale;
	SkinPicture out;
	out.out = m.shadow > 0 ? static_cast<int>(std::ceil((m.blur + m.drop) * k)) + 1 : 0;
	out.corner = out.out + static_cast<int>(std::ceil((std::max({m.top, m.bottom, m.lip + 2, 3.0}) + m.wide + 1) * k)) + 1;
	out.side = 2 * out.corner + 2;
	const double half = out.side / 2.0 - out.out;
	std::vector<Pix> px(static_cast<size_t>(out.side) * out.side);
	auto cover = [](double d) { return std::clamp(.5 - d, 0.0, 1.0); };
	for (int j = 0; j < out.side; j++) for (int i = 0; i < out.side; i++) {
		const double x = i + .5 - out.side / 2.0, y = j + .5 - out.side / 2.0;
		Pix &d = px[static_cast<size_t>(j) * out.side + i];
		if (m.shadow > 0) d.Over(Rgb(0x1A120C), m.shadow * std::pow(1 - Smooth(-m.blur * k * .6, m.blur * k, Box(x, y - m.drop * k, half, half, m.top * k, m.bottom * k)), 1.4));
		const double far = Box(x, y, half, half, m.top * k, m.bottom * k), in = cover(far);
		if (in <= 0) continue;
		V3 c = m.fill;
		const double lip = m.lip * k;
		if (lip > 0) c = Mix(m.fill * .72, c, cover(Box(x, y + lip / 2, half, half - lip / 2, m.top * k, m.bottom * k) + m.wide * k)); // The side of the clay.
		if (m.light > 0) c = Mix(c, {1, 1, 1}, m.light * cover(std::abs(y + half - (m.wide + 1.0) * k) - .5 * k) * cover(std::abs(x) - half + m.top * k * .8));
		if (m.hollow) c = c * (1 - .20 * (1 - Smooth(0, 4 * k, y + half - m.wide * k)));
		if (m.wide > 0) c = Mix(c, m.line, cover(-far - m.wide * k));
		d.Over(c, in * m.alpha);
	}
	Write(out.pixels, px);
	return out;
}

GraphPicture DrawGraph(const GraphArt &g)
{
	GraphPicture out;
	const int w = std::max(8, g.width), h = std::max(8, g.height);
	const Palette &p = PaletteOf(g.mood);
	const double k = g.scale;
	double low = 0, high = 0; size_t most = 0;
	for (const auto &l : g.lines) { most = std::max(most, l.values.size()); for (double v : l.values) if (std::isfinite(v)) { low = std::min(low, v); high = std::max(high, v); } }
	if (high - low <= 0) high = low + 1;
	const double step = Nice((high - low) / 4);
	low = std::floor(low / step + 1e-9) * step; high = std::ceil(high / step - 1e-9) * step;
	const double top = 9 * k, bottom = h - 5 * k, right = 12 * k;
	auto Y = [&](double v) { return bottom - (v - low) / (high - low) * (bottom - top); };
	const double n = static_cast<double>(std::max<size_t>(most, 2));
	out.step = g.bars ? (w - 4 * k) / static_cast<double>(std::max<size_t>(most, 1)) : (w - right - 5 * k) / (n - 1);
	out.left = g.bars ? 2 * k + out.step / 2 : 5 * k;
	std::vector<Pix> px(static_cast<size_t>(w) * h);
	/** Covers a box with something that has a distance. */
	auto Paint = [&](double x0, double y0, double x1, double y1, V3 c, double alpha, auto far) {
		for (int j = std::max(0, static_cast<int>(y0) - 2); j < std::min(h, static_cast<int>(y1) + 3); j++) for (int i = std::max(0, static_cast<int>(x0) - 2); i < std::min(w, static_cast<int>(x1) + 3); i++) {
			const double a = std::clamp(.5 - far(i + .5, j + .5), 0.0, 1.0);
			if (a > 0) px[static_cast<size_t>(j) * w + i].Over(c, a * alpha);
		}
	};
	for (int i = 0; low + i * step <= high + step * .01; i++) {
		const double v = low + i * step, y = Y(v); const bool zero = std::abs(v) < step * .01;
		out.ticks.push_back({zero ? 0 : v, y});
		Paint(0, y, w, y, zero ? p.soft : p.line, zero ? .9 : .8, [&](double, double b) { return std::abs(b - y) - .5 * k; });
	}
	if (g.over >= 0) { const double x = out.left + g.over * out.step; Paint(x, 0, x, h, p.soft, .6, [&](double a, double) { return std::abs(a - x) - .5 * k; }); }
	const int lines = static_cast<int>(g.lines.size());
	for (int turn = 0; turn < lines; turn++) {
		/* The chosen one lies on top. */
		int i = turn; if (g.chosen >= 0 && g.chosen < lines) i = turn == lines - 1 ? g.chosen : turn < g.chosen ? turn : turn + 1;
		const auto &l = g.lines[i];
		const double alpha = g.chosen >= 0 && g.chosen != i ? .35 : 1, thick = (g.chosen == i ? 2.0 : 1.35) * k;
		if (g.bars) {
			const double wide = std::min(out.step * .76 / lines, 26 * k);
			for (size_t q = 0; q < l.values.size(); q++) {
				if (!std::isfinite(l.values[q])) continue;
				const double x = out.left + static_cast<double>(q) * out.step + (i - (lines - 1) / 2.0) * wide, a = std::min(Y(0), Y(l.values[q])), b = std::max(Y(0), Y(l.values[q]));
				if (b - a < .5) continue;
				const double half = wide * .44, r = std::min({2.5 * k, half, (b - a) / 2});
				Paint(x - half, a, x + half, b, l.colour, alpha, [&](double u, double v) { return Box(u - x, v - (a + b) / 2, half, (b - a) / 2, r, r); });
			}
			continue;
		}
		/* One distance for the whole line, so that its joints are not darker. */
		std::vector<std::pair<double, double>> at; std::vector<size_t> first;
		for (size_t q = 0; q < l.values.size(); q++) { if (!std::isfinite(l.values[q])) continue; if (at.empty() || !std::isfinite(l.values[q - 1])) first.push_back(at.size()); at.push_back({out.left + static_cast<double>(q) * out.step, Y(l.values[q])}); }
		if (at.empty()) continue;
		std::vector<double> near(px.size(), 1e9);
		for (size_t q = 1; q < at.size(); q++) {
			if (std::find(first.begin(), first.end(), q) != first.end()) continue;
			const auto [ax, ay] = at[q - 1]; const auto [bx, by] = at[q]; const double dx = bx - ax, dy = by - ay, len = dx * dx + dy * dy;
			for (int j = std::max(0, static_cast<int>(std::min(ay, by) - thick) - 2); j < std::min(h, static_cast<int>(std::max(ay, by) + thick) + 3); j++) for (int u = std::max(0, static_cast<int>(ax - thick) - 2); u < std::min(w, static_cast<int>(bx + thick) + 3); u++) {
				const double x = u + .5, y = j + .5, t = std::clamp(((x - ax) * dx + (y - ay) * dy) / std::max(len, 1e-9), 0.0, 1.0);
				double &d = near[static_cast<size_t>(j) * w + u]; d = std::min(d, std::hypot(x - ax - dx * t, y - ay - dy * t));
			}
		}
		for (size_t q = 0; q < px.size(); q++) if (const double a = std::clamp(.5 - near[q] + thick, 0.0, 1.0); a > 0) px[q].Over(l.colour, a * alpha);
		const auto [x, y] = at.back(); const double r = (g.chosen == i ? 7 : 5.5) * k;
		Paint(x - r - 3 * k, y - r - 3 * k, x + r + 3 * k, y + r + 3 * k, p.card, alpha, [&](double u, double v) { return Sign(i, (u - x) / r, (v - y) / r) * r - 1.6 * k; });
		Paint(x - r, y - r, x + r, y + r, l.colour, alpha, [&](double u, double v) { return Sign(i, (u - x) / r, (v - y) / r) * r; });
	}
	Write(out.pixels, px);
	return out;
}

std::vector<uint8_t> DrawGraphSign(int number, V3 colour, int size)
{
	std::vector<Pix> px(static_cast<size_t>(size) * size);
	const double r = size * .46;
	for (int j = 0; j < size; j++) for (int i = 0; i < size; i++) px[static_cast<size_t>(j) * size + i].Over(colour, std::clamp(.5 - Sign(number, (i + .5 - size / 2.0) / r, (j + .5 - size / 2.0) / r) * r, 0.0, 1.0));
	std::vector<uint8_t> out; Write(out, px); return out;
}

std::vector<uint8_t> DrawGlyph(Glyph glyph, V3 colour, int size)
{
	std::vector<Pix> px(static_cast<size_t>(size) * size);
	const double r = size / 2.0;
	auto far = [&](double x, double y) {
		if (glyph == Glyph::Pause) return Box(std::abs(x) - .34, y, .17, .58, .08, .08);
		if (glyph == Glyph::Dots) return std::hypot(std::abs(x) < .28 ? x : std::abs(x) - .56, y) - .17;
		if (glyph == Glyph::Play) return std::max(-x - .42, std::abs(y) * .88 + x * .47 - .36) - .06;
		/* All arrows are the one to the right, turned. */
		double u = x, v = y;
		if (glyph == Glyph::Left) u = -x;
		if (glyph == Glyph::Down) { u = y; v = x; }
		if (glyph == Glyph::Up) { u = -y; v = x; }
		v = std::abs(v); u -= .30;
		const double t = std::clamp((-u + v) / 2 / .55, 0.0, 1.0); // From the point back to an end.
		return std::hypot(u + t * .55, v - t * .55) - .14;
	};
	for (int j = 0; j < size; j++) for (int i = 0; i < size; i++) px[static_cast<size_t>(j) * size + i].Over(colour, std::clamp(.5 - far((i + .5 - r) / r, (j + .5 - r) / r) * r, 0.0, 1.0));
	std::vector<uint8_t> out; Write(out, px); return out;
}

} // namespace rv::art
