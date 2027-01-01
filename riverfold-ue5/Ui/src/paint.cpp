// Riverfold: the atlas with panels, icons and letters. Letters are cut out by stb_truetype by Sean Barrett: public domain or MIT, see the end of third/stb_truetype.h.
#include "rvui/paint.h"
#include "rvart/icon.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <map>
#include <unordered_map>
#if defined(_MSC_VER)
#pragma warning(push, 0)
#pragma warning(disable: 4100 4244 4245 4456 4457 4505 4701 4702 4703 6001 6011 6262 6385 6386)
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "../third/stb_truetype.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace rvui {

#include "../third/fonts/nunito_text.inl"
#include "../third/fonts/nunito_head.inl"
#include "../third/fonts/bevan.inl"

using rv::art::V3;
using K = Element::Kind;

static uint32_t Srgb(V3 c)
{
	auto one = [](double v) { v = std::clamp(v, 0.0, 1.0); return uint32_t(std::lround(255 * (v <= .0031308 ? 12.92 * v : 1.055 * std::pow(v, 1 / 2.4) - .055))); };
	return one(c.x) << 16 | one(c.y) << 8 | one(c.z);
}
/** The next letter of a text in UTF-8. Whatever is wrong there gives a question mark, and never reads too far. */
static uint32_t Next(const std::string &t, size_t &i)
{
	const uint8_t a = uint8_t(t[i++]);
	if (a < 0x80) return a;
	const int more = a >= 0xF0 && a < 0xF8 ? 3 : a >= 0xE0 && a < 0xF0 ? 2 : a >= 0xC0 && a < 0xE0 ? 1 : 0;
	if (!more) return '?';
	uint32_t code = a & (0x3F >> more);
	for (int k = 0; k < more; k++) { if (i >= t.size() || (uint8_t(t[i]) & 0xC0) != 0x80) return '?'; code = code << 6 | (uint8_t(t[i++]) & 0x3F); }
	return code;
}
static bool Silent(uint32_t c) { return c < 32 || (c >= 0x7F && c < 0xA0) || (c >= 0x200B && c <= 0x200F) || (c >= 0x202A && c <= 0x202E) || (c >= 0x2060 && c <= 0x206F) || c == 0xFEFF; } // Also signs that turn the direction of a stranger's name.

/** The colour of a company on dark panels: lighter when it would be lost there. */
static V3 Seen(int32_t paint, rv::art::Mood mood)
{
	V3 c = rv::art::PaintOf(std::max(0, paint) % 16);
	if (mood == rv::art::Mood::Evening) for (int i = 0; i < 20 && rv::art::Contrast(c, rv::art::PaletteOf(mood).card) < 3; i++) c = c * .92 + V3{.08, .08, .08};
	return c;
}

struct Atlas::Inside {
	struct Font { stbtt_fontinfo info; int ascent = 0, descent = 0; };
	struct Place { int x = 0, y = 0, w = 0, h = 0, dx = 0, dy = 0; bool there = false; }; // dx, dy: from the pen to the corner.
	struct Panel { Place at; int corner = 0, out = 0; };
	struct Key { uint64_t a, b; bool operator==(const Key &o) const { return this->a == o.a && this->b == o.b; } };
	struct Mix { size_t operator()(const Key &k) const { uint64_t h = (k.a ^ (k.a >> 29)) * 0x9E3779B97F4A7C15ull ^ (k.b + 0x632BE59BD9B4E019ull) * 0xD6E8FEB86659FD93ull; return size_t(h ^ (h >> 32)); } };

	int side;
	double scale = 4.0 / 3;
	rv::art::Mood mood = rv::art::Mood::Day;
	uint32_t turn = 1;
	bool full = false, missing = false;
	std::vector<uint8_t> pixels;
	/* Shelves: rows with things of about the same height. */
	struct Shelf { int y, high, used; };
	std::vector<Shelf> shelves;
	int below = 0;
	std::vector<Area> dirty;
	std::unordered_map<Key, Place, Mix> letters, icons;
	std::unordered_map<Key, Panel, Mix> panels;
	std::unordered_map<uint32_t, Place> swatches;
	std::vector<std::unique_ptr<Font>> fonts;                              // 0 the text, 1 the bold one, 2 that of signs, then others.
	struct Metric { float advance = 0; int glyph = 0; int8_t font = -1; };
	std::unordered_map<uint32_t, Metric> metrics[3];
	std::unordered_map<uint64_t, float> pairs[3];
	struct Kept { rv::art::GraphPicture picture; uint64_t used = 0; };
	std::map<uint64_t, Kept> graphs;
	uint64_t clock = 0;
	std::chrono::steady_clock::time_point until{};
	bool drawn = false;                                                    // Something in this frame.
	int ahead = 0;

	bool Open(const uint8_t *file, size_t size)
	{
		auto f = std::make_unique<Font>();
		if (size < 64 || stbtt_GetFontOffsetForIndex(file, 0) < 0 || !stbtt_InitFont(&f->info, file, stbtt_GetFontOffsetForIndex(file, 0))) return false;
		int gap = 0;
		stbtt_GetFontVMetrics(&f->info, &f->ascent, &f->descent, &gap);
		this->fonts.push_back(std::move(f));
		return true;
	}
	void Clear()
	{
		std::fill(this->pixels.begin(), this->pixels.end(), uint8_t(0));
		this->shelves.clear(); this->below = 0;
		this->letters.clear(); this->icons.clear(); this->panels.clear(); this->swatches.clear();
		this->dirty.assign(1, {0, 0, this->side, this->side});
		this->turn++; this->full = false; this->ahead = 0;
	}
	/** A free place with a clear edge of one pixel around it. */
	bool Room(int w, int h, Place &out)
	{
		const int W = w + 2, H = h + 2;
		if (W > this->side || H > this->side) return false;
		Shelf *best = nullptr;
		for (Shelf &s : this->shelves) if (s.high >= H && s.high <= H + std::max(4, H / 4) && s.used + W <= this->side && (!best || s.high < best->high)) best = &s;
		if (!best) {
			const int high = std::min((H + 3) / 4 * 4, this->side);
			if (this->below + high > this->side) {
				for (Shelf &s : this->shelves) if (s.high >= H && s.used + W <= this->side && (!best || s.high < best->high)) best = &s;
				if (!best) { this->full = true; return false; }
			} else { this->shelves.push_back({this->below, high, 0}); this->below += high; best = &this->shelves.back(); }
		}
		out.x = best->used + 1; out.y = best->y + 1; out.w = w; out.h = h; out.there = true;
		best->used += W;
		return true;
	}
	void Put(const Place &p, const uint8_t *from)
	{
		for (int y = 0; y < p.h; y++) std::memcpy(&this->pixels[(size_t(p.y + y) * this->side + p.x) * 4], from + size_t(y) * p.w * 4, size_t(p.w) * 4);
		const Area a{p.x - 1, p.y - 1, p.x + p.w + 1, p.y + p.h + 1};
		/* Neighbours on a shelf go together. */
		if (!this->dirty.empty()) { Area &l = this->dirty.back(); if (a.y0 >= l.y0 && a.y1 <= l.y1 + 4 && a.x0 >= l.x0 && a.x0 <= l.x1 + 2) { l.x1 = std::max(l.x1, a.x1); l.y1 = std::max(l.y1, a.y1); return; } if (a.x0 >= l.x0 && a.x1 <= l.x1 && a.y0 >= l.y0 && a.y1 <= l.y1) return; }
		this->dirty.push_back(a);
	}
	bool Time() { if (this->drawn && std::chrono::steady_clock::now() > this->until) { this->missing = true; return false; } this->drawn = true; return true; }

	const Metric &Of(uint32_t c, int head)
	{
		auto [at, fresh] = this->metrics[head].try_emplace(c);
		Metric &m = at->second;
		if (!fresh) return m;
		if (Silent(c)) return m;
		if (c == 0xA0) c = ' ';
		for (size_t k = 0; k + 1 < this->fonts.size(); k++) {
			const size_t i = k == 0 ? size_t(head) : k == 1 ? size_t(std::min(head, 1)) : k + 1; // A sign takes what its font has not from the bold one.
			const int g = stbtt_FindGlyphIndex(&this->fonts[i]->info, int(c));
			if (!g) continue;
			int advance = 0, left = 0;
			stbtt_GetGlyphHMetrics(&this->fonts[i]->info, g, &advance, &left);
			m.glyph = g; m.font = int8_t(i); m.advance = float(advance * stbtt_ScaleForMappingEmToPixels(&this->fonts[i]->info, 1));
			return m;
		}
		if (c != '?') { const Metric q = this->Of('?', head); return this->metrics[head][c == ' ' ? ' ' : c] = q; }
		return m;
	}
	float Pair(uint32_t a, uint32_t b, const Metric &ma, const Metric &mb, int head)
	{
		if (ma.font != mb.font || ma.font < 0) return 0;
		auto [at, fresh] = this->pairs[head].try_emplace(uint64_t(a) << 32 | b, 0.f);
		if (fresh) { const Font &f = *this->fonts[size_t(ma.font)]; at->second = float(stbtt_GetGlyphKernAdvance(&f.info, ma.glyph, mb.glyph) * stbtt_ScaleForMappingEmToPixels(&f.info, 1)); }
		return at->second;
	}
	int Pixels(double size) const { return std::max(6, int(std::lround(size * this->scale))); }
	/** Calls each(metric, x) with x in pixels. Returns the width. */
	template <class F> double Walk(const std::string &t, int px, int head, F each)
	{
		double x = 0;
		uint32_t last = 0;
		Metric before;
		for (size_t i = 0; i < t.size();) {
			const uint32_t c = Next(t, i);
			const Metric m = this->Of(c, head);
			if (m.font < 0) continue;
			if (last) x += this->Pair(last, c, before, m, head) * px;
			each(m, x);
			x += m.advance * px;
			last = c; before = m;
		}
		return x;
	}
	uint32_t ColourOf(Ink ink, int32_t paint, int32_t rgb) const
	{
		const rv::art::Palette &p = rv::art::PaletteOf(this->mood);
		switch (ink) {
			case Ink::Ink: return Srgb(p.ink);
			case Ink::Soft: return Srgb(this->mood == rv::art::Mood::Day ? p.soft * .8 + p.ink * .2 : p.soft); // A bit darker than on paper, since it also stands in fields and on tabs.
			case Ink::Good: return Srgb(p.good);
			case Ink::Bad: return Srgb(p.bad);
			case Ink::Gold: return Srgb(p.gold);
			case Ink::Line: return Srgb(p.line);
			case Ink::OnPaint: return Srgb(rv::art::InkOn(rv::art::PaintOf(std::max(0, paint) % 16)));
			case Ink::OnAmber: return Srgb(rv::art::PaletteOf(rv::art::Mood::Day).ink);
			case Ink::OnDanger: case Ink::OnTip: return 0xFFFAF0;
			case Ink::Paint: return Srgb(Seen(paint, this->mood));
			default: return uint32_t(rgb) & 0xFFFFFF;
		}
	}
	const Place &Swatch(uint32_t rgb)
	{
		Place &p = this->swatches[rgb];
		if (!p.there && this->Room(4, 4, p)) { uint8_t q[64]; for (int i = 0; i < 16; i++) { q[i * 4] = uint8_t(rgb >> 16); q[i * 4 + 1] = uint8_t(rgb >> 8); q[i * 4 + 2] = uint8_t(rgb); q[i * 4 + 3] = 255; } this->Put(p, q); }
		return p;
	}
	const Panel &PanelOf(rv::art::Skin skin, int32_t paint)
	{
		using S = rv::art::Skin;
		const bool coloured = skin == S::Title || skin == S::Main || skin == S::MainOver || skin == S::MainDown || skin == S::Fill || skin == S::Cover;
		const int32_t p = coloured ? std::max(0, paint) % 16 : 0;
		Panel &panel = this->panels[{uint64_t(skin) | uint64_t(p) << 8 | uint64_t(this->mood) << 16, uint64_t(std::lround(this->scale * 4096))}];
		if (panel.at.there || this->full) return panel;
		rv::art::SkinArt art;
		art.skin = skin; art.scale = this->scale; art.mood = this->mood; art.accent = skin == S::Fill ? Seen(p, this->mood) : rv::art::PaintOf(p);
		rv::art::SkinPicture made;
		const bool text = skin == S::Title || skin == S::Main || skin == S::MainOver || skin == S::MainDown || skin == S::DangerOver;
		if (skin == S::DangerOver) { art.skin = S::MainOver; art.accent = rv::art::PaletteOf(rv::art::Mood::Day).bad; }
		const V3 ink = rv::art::Rgb(this->ColourOf(skin == S::DangerOver ? Ink::OnDanger : Ink::OnPaint, p, 0));
		const bool light = ink.y > .4;
		for (int turn = 0; turn < 24; turn++) {
			made = rv::art::DrawSkin(art);
			/* The colour of a company gives way until its text can be read. */
			const uint8_t *q = &made.pixels[(size_t(made.side) + 1) * size_t(made.side / 2) * 4];
			if (!text || rv::art::Contrast(ink, rv::art::Rgb(uint32_t(q[0]) << 16 | uint32_t(q[1]) << 8 | q[2])) >= 4.6) break;
			art.accent = light ? art.accent * .93 : art.accent * .95 + V3{.05, .05, .05};
		}
		if (!this->Room(made.side, made.side, panel.at)) return panel;
		panel.corner = made.corner; panel.out = made.out;
		this->Put(panel.at, made.pixels.data());
		return panel;
	}
	static int IconOf(const char *name)
	{
		static const std::map<std::string, int> all = [] { std::map<std::string, int> m; for (int i = 0; i < rv::art::ICONS; i++) m[rv::art::NameOf(rv::art::Icon(i))] = i; return m; }();
		const auto at = all.find(name);
		return at == all.end() ? -1 : at->second;
	}
	static int BadgeOf(const char *name)
	{
		static const char *all[] = {"", "Plus", "Minus", "Check", "Cross", "Arrow", "Coin", "Lock", "Star", "Gear"};
		for (int i = 1; i < 10; i++) if (!strcmp(all[i], name)) return i;
		return 0;
	}
	const Place &IconAt(int icon, int badge, int px, int32_t paint)
	{
		static const Place none;
		if (icon < 0) return none;
		Place &p = this->icons[{uint64_t(icon) | uint64_t(badge) << 16 | uint64_t(this->mood) << 24 | uint64_t(paint + 1) << 32, uint64_t(px)}];
		if (p.there) return p;
		if (this->full || !this->Time()) { this->missing = true; return p; }
		rv::art::IconArt art;
		art.icon = rv::art::Icon(icon); art.badge = rv::art::Badge(badge); art.size = px; art.edge = rv::art::PaletteOf(this->mood).edge;
		if (paint >= 0) art.accent = rv::art::PaintOf(paint % 16);
		const std::vector<uint8_t> made = rv::art::DrawIcon(art);
		if (this->Room(px, px, p)) this->Put(p, made.data());
		return p;
	}
	const Place &GlyphAt(int glyph, uint32_t rgb, int px)                 // Below 100: a glyph. From 100: the sign of a line.
	{
		Place &p = this->icons[{uint64_t(1) << 63 | uint64_t(glyph) << 32 | rgb, uint64_t(px)}];
		if (p.there || this->full) return p;
		const V3 colour = rv::art::Rgb(rgb);
		const std::vector<uint8_t> made = glyph < 100 ? rv::art::DrawGlyph(rv::art::Glyph(glyph), colour, px) : rv::art::DrawGraphSign(glyph - 100, colour, px);
		if (this->Room(px, px, p)) this->Put(p, made.data());
		return p;
	}
	/** A letter that begins at a quarter of a pixel. */
	const Place &Letter(const Metric &m, int px, int shift, uint32_t rgb)
	{
		Place &p = this->letters[{uint64_t(uint32_t(m.glyph)) | uint64_t(m.font) << 32 | uint64_t(shift) << 40 | uint64_t(px) << 44, rgb}];
		if (p.there || this->full) return p;
		const stbtt_fontinfo &f = this->fonts[size_t(m.font)]->info;
		const float s = stbtt_ScaleForMappingEmToPixels(&f, float(px));
		int x0, y0, x1, y1;
		stbtt_GetGlyphBitmapBoxSubpixel(&f, m.glyph, s, s, float(shift) / 4, 0, &x0, &y0, &x1, &y1);
		p.dx = x0; p.dy = y0;
		const int w = x1 - x0, h = y1 - y0;
		if (w <= 0 || h <= 0) { p.there = true; p.w = p.h = 0; return p; }
		std::vector<uint8_t> grey(size_t(w) * h), out(size_t(w) * h * 4);
		stbtt_MakeGlyphBitmapSubpixel(&f, grey.data(), w, h, w, s, s, float(shift) / 4, 0, m.glyph);
		for (size_t i = 0; i < grey.size(); i++) { out[i * 4] = uint8_t(rgb >> 16); out[i * 4 + 1] = uint8_t(rgb >> 8); out[i * 4 + 2] = uint8_t(rgb); out[i * 4 + 3] = grey[i]; }
		if (this->Room(w, h, p)) this->Put(p, out.data());
		return p;
	}
};

Atlas::Atlas(int side) : in(std::make_unique<Inside>())
{
	this->in->side = side;
	this->in->pixels.assign(size_t(side) * side * 4, 0);
	this->in->dirty.push_back({0, 0, side, side});
	this->in->Open(reinterpret_cast<const uint8_t *>(NUNITO_TEXT), NUNITO_TEXT_SIZE);
	this->in->Open(reinterpret_cast<const uint8_t *>(NUNITO_HEAD), NUNITO_HEAD_SIZE);
	this->in->Open(reinterpret_cast<const uint8_t *>(BEVAN), BEVAN_SIZE);
}
Atlas::~Atlas() = default;
void Atlas::Set(double scale, rv::art::Mood mood) { this->in->scale = std::clamp(scale, .25, 8.0); this->in->mood = mood; }
bool Atlas::AddFont(const uint8_t *file, size_t size)
{
	if (this->in->fonts.size() >= 7 || !this->in->Open(file, size)) return false;
	for (int i = 0; i < 3; i++) { this->in->metrics[i].clear(); this->in->pairs[i].clear(); }
	return true;
}
void Atlas::Begin(double milliseconds)
{
	Inside &a = *this->in;
	if (a.full) a.Clear();
	a.until = std::chrono::steady_clock::now() + std::chrono::microseconds(int64_t(milliseconds * 1000));
	a.drawn = false;
	a.clock++;
	/* Graphs of windows that are closed. */
	for (auto i = a.graphs.begin(); i != a.graphs.end();) if (i->second.used + 600 < a.clock && a.graphs.size() > 4) i = a.graphs.erase(i); else ++i;
}
int Atlas::Side() const { return this->in->side; }
const uint8_t *Atlas::Pixels() const { return this->in->pixels.data(); }
std::vector<Area> Atlas::Dirty() { std::vector<Area> out; out.swap(this->in->dirty); return out; }
uint32_t Atlas::Turn() const { return this->in->turn; }
double Atlas::Full() const { return double(this->in->below) / this->in->side; }
double Atlas::Scale() const { return this->in->scale; }
rv::art::Mood Atlas::Mood() const { return this->in->mood; }
uint32_t Atlas::ColourOf(Ink ink, int32_t paint, int32_t rgb) const { return this->in->ColourOf(ink, paint, rgb); }
uint32_t Atlas::Ground(rv::art::Skin skin, int32_t paint)
{
	const Inside::Panel &p = this->in->PanelOf(skin, paint);
	const uint8_t *q = &this->in->pixels[(size_t(p.at.y + p.at.h / 2) * size_t(this->in->side) + size_t(p.at.x + p.at.w / 2)) * 4];
	return uint32_t(q[3]) << 24 | uint32_t(q[0]) << 16 | uint32_t(q[1]) << 8 | q[2];
}
bool Atlas::Has(uint32_t letter) const { for (size_t i = 0; i < this->in->fonts.size(); i++) if (stbtt_FindGlyphIndex(&this->in->fonts[i]->info, int(letter))) return true; return false; }
double Atlas::Wide(const std::string &text, double size, int head) { return this->in->Walk(text, this->in->Pixels(size), head, [](const Inside::Metric &, double) {}) / this->in->scale; }
bool Atlas::Ahead()
{
	Inside &a = *this->in;
	if (a.ahead >= rv::art::ICONS || a.full || a.drawn) return a.ahead < rv::art::ICONS;
	a.IconAt(a.ahead++, 0, a.Pixels(26), -1);
	return a.ahead < rv::art::ICONS;
}
const rv::art::GraphPicture *Atlas::Graph(const rv::art::GraphArt &wanted, double wide, double high)
{
	Inside &a = *this->in;
	rv::art::GraphArt art = wanted;
	art.width = std::max(8, int(std::lround(wide * a.scale))); art.height = std::max(8, int(std::lround(high * a.scale))); art.scale = a.scale; art.mood = a.mood;
	uint64_t h = 0x9E3779B97F4A7C15ull;
	auto mix = [&](uint64_t v) { h = (h ^ v) * 0xD6E8FEB86659FD93ull; h ^= h >> 32; };
	mix(uint64_t(art.width) << 32 | uint32_t(art.height)); mix(uint64_t(a.mood) | uint64_t(art.bars) << 8 | uint64_t(uint32_t(art.chosen)) << 16);
	for (auto &l : art.lines) { mix(uint64_t(l.colour.x)); mix(l.values.size()); for (double v : l.values) { uint64_t q; std::memcpy(&q, &v, 8); mix(q); } l.colour = Seen(int(l.colour.x), a.mood); }
	auto [at, fresh] = a.graphs.try_emplace(h);
	if (fresh) at->second.picture = rv::art::DrawGraph(art);
	at->second.used = a.clock;
	return &at->second.picture;
}
void SizeOf(const Element &p, double scale, int &width, int &height) { width = std::max(8, int(std::lround(p.w * scale))); height = std::max(8, int(std::lround(p.h * scale))); }

Mesh Atlas::Weave(const Page &page)
{
	Inside &a = *this->in;
	const double k = a.scale;
	a.missing = false;
	Mesh mesh;
	mesh.turn = a.turn;
	mesh.quads.reserve(page.items.size() * 6);
	auto px = [k](double v) { return int(std::lround(v * k)); };
	const float top = float(px(page.top)), bottom = float(px(page.bottom));
	auto quad = [&](float x, float y, float w, float h, float u, float v, float uw, float vh, float alpha, bool body) {
		if (w <= 0 || h <= 0) return;
		if (body) {
			/* Cut at the edge of the body. */
			if (y >= bottom || y + h <= top) return;
			if (y < top) { const float part = (top - y) / h; v += vh * part; vh *= 1 - part; h -= top - y; y = top; }
			if (y + h > bottom) { const float part = (bottom - y) / h; vh *= part; h = bottom - y; }
		}
		if (mesh.strokes.empty() || mesh.strokes.back().piece >= 0) { Stroke s; s.from = int32_t(mesh.quads.size()); mesh.strokes.push_back(s); }
		mesh.quads.push_back({x, y, w, h, u, v, uw, vh, alpha});
		mesh.strokes.back().count++;
	};
	auto whole = [&](const Inside::Place &p, int x, int y, float alpha, bool body) { if (p.there) quad(float(x), float(y), float(p.w), float(p.h), float(p.x), float(p.y), float(p.w), float(p.h), alpha, body); };
	for (size_t n = 0; n < page.items.size(); n++) {
		const Element &i = page.items[n];
		const double y = i.body ? i.y - page.scroll : i.y;
		if (i.body && (y > page.bottom + 40 || y + (i.kind == K::Text ? i.h : i.h) < page.top - 40)) continue;
		const int x0 = px(i.x), y0 = i.body ? px(i.y) - px(page.scroll) : px(i.y);
		switch (i.kind) {
			case K::Skin: {
				const Inside::Panel &p = a.PanelOf(i.skin, i.paint);
				if (!p.at.there) break;
				const int out = p.out, side = p.at.w, X = x0 - out, Y = y0 - out, W = px(i.x + i.w) - x0 + 2 * out, H = px(i.y + i.h) - px(i.y) + 2 * out;
				const int cx = std::min(p.corner, W / 2), cy = std::min(p.corner, H / 2);
				const int dx[4] = {0, cx, W - cx, W}, dy[4] = {0, cy, H - cy, H};
				const int sx[4] = {0, p.corner, side - p.corner, side}, sy[4] = {0, p.corner, side - p.corner, side};
				for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) {
					/* Corners that must be smaller show their outer part. */
					const int ux = c == 2 ? side - cx : sx[c], uw = c == 1 ? sx[2] - sx[1] : cx, vy = r == 2 ? side - cy : sy[r], vh = r == 1 ? sy[2] - sy[1] : cy;
					quad(float(X + dx[c]), float(Y + dy[r]), float(dx[c + 1] - dx[c]), float(dy[r + 1] - dy[r]), float(p.at.x + ux), float(p.at.y + vy), float(uw), float(vh), i.alpha, i.body);
				}
				break;
			}
			case K::Rule: {
				const Inside::Place &p = a.Swatch(a.ColourOf(i.ink, i.paint, i.rgb));
				if (p.there) quad(float(x0), float(y0), float(std::max(1, px(i.x + i.w) - x0)), float(std::max(1, px(i.y + i.h) - px(i.y))), float(p.x + 1), float(p.y + 1), 2, 2, i.alpha, i.body);
				break;
			}
			case K::Icon: {
				/* The names of badges and icons are the same words for the game, except this one. */
				whole(a.IconAt(Inside::IconOf(i.name), Inside::BadgeOf(i.badge), px(i.w), i.paint), x0, y0, i.alpha, i.body);
				break;
			}
			case K::Glyph: whole(a.GlyphAt(int(i.glyph), a.ColourOf(i.ink, i.paint, i.rgb), px(i.w)), x0, y0, i.alpha, i.body); break;
			case K::Sign: whole(a.GlyphAt(100 + i.part, a.ColourOf(i.ink, i.paint, i.rgb), px(i.w)), x0, y0, i.alpha, i.body); break;
			case K::Text: {
				const int size = a.Pixels(i.h);
				const Inside::Font &f = *a.fonts[i.head];
				const double s = stbtt_ScaleForMappingEmToPixels(&f.info, float(size));
				const int base = y0 + int(std::lround((f.ascent + f.descent) * s / 2));
				auto write = [&](uint32_t rgb, double dx, int dy) {
					const double from = i.x * k + dx;
					a.Walk(i.text, size, i.head, [&](const Inside::Metric &m, double x) {
						const double at = std::floor((from + x) * 4 + .5) / 4, whole_part = std::floor(at);
						const Inside::Place &p = a.Letter(m, size, int((at - whole_part) * 4 + .25), rgb);
						if (p.there && p.w) quad(float(whole_part) + float(p.dx), float(base + dy + p.dy), float(p.w), float(p.h), float(p.x), float(p.y), float(p.w), float(p.h), i.alpha, i.body);
					});
				};
				if (i.edge >= 0) for (const auto &[dx, dy] : {std::pair{-1, -1}, {1, -1}, {-1, 1}, {1, 1}, {0, -1}, {0, 1}, {-1, 0}, {1, 0}}) write(a.ColourOf(Ink::Exact, -1, i.edge), dx * 1.25, dy);
				write(a.ColourOf(i.ink, i.paint, i.rgb), 0, 0);
				break;
			}
			default: {
				Stroke s;
				s.piece = int32_t(n);
				s.u = float(i.piece) / float(i.pieces); s.uw = 1 / float(i.pieces);
				s.x = float(x0); s.y = float(y0); s.w = float(px(i.x + i.w) - x0); s.h = float(px(i.y + i.h) - px(i.y));
				if (i.body) {
					if (s.y >= bottom || s.y + s.h <= top || s.h <= 0) break;
					const float high = s.h, y1 = std::min(bottom, s.y + s.h);
					if (s.y < top) { s.v = (top - s.y) / high; s.y = top; }
					s.h = y1 - s.y; s.vh = s.h / high;
				}
				mesh.strokes.push_back(s);
				break;
			}
		}
	}
	mesh.whole = !a.missing && !a.full;
	return mesh;
}

} // namespace rvui
