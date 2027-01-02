// Riverfold: the layout of all windows. The look is that of Art/PANELS.md.
#include "rvui/page.h"
#include "rvui/ride.h"
#include "rvui/medals.h"
#include "rvui/first.h"
#include "rvui/style.h"
#include "rvui/drag.h"
#include "rvui/wash.h"
#include "rv/safe.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace rvui {

using rv::art::Glyph;
using rv::art::Skin;
using K = Element::Kind;
using W = Hit::What;

static constexpr double PAD = 16, TITLE = 40, HIGH = 36, STEP = 6, ROW = 36, LINE = 22;
static constexpr double ICON = 48;           ///< A tool on a build bar.
static constexpr double PAGE = 42, PAGES = PAGE + 12; ///< An icon of the strip with pages, and how much wider a window is that has them.

static bool Is(const char *a) { return a && *a; }
static void DrawMedal(Pen &pen, const char *icon, int level, double middle, double top, int32_t accent);

/* ---------------------------------------------------------------- The pen */

Element &Pen::Add(K kind, double x, double y, double w, double h)
{
	static Element none;
	if (this->quiet) { none = {}; return none; }
	Element i;
	i.kind = kind; i.layer = this->layer; i.body = this->body; i.x = x; i.y = y; i.w = w; i.h = h;
	this->page.items.push_back(std::move(i));
	return this->page.items.back();
}
void Pen::Skin(rv::art::Skin skin, double x, double y, double w, double h, int32_t paint) { Element &i = this->Add(K::Skin, x, y, w, h); i.skin = skin; i.paint = paint; if (skin == rv::art::Skin::RowOver) i.alpha = .6f; }
void Pen::Rule(double x, double y, double w, double h, Ink ink, int32_t paint) { Element &i = this->Add(K::Rule, x, y, w, h); i.ink = ink; i.paint = paint; }
double Pen::Text(const std::string &text, double x, double middle, double size, Ink ink, int head, char side, int32_t paint)
{
	const double wide = this->Wide(text, size, head);
	if (text.empty()) return 0;
	Element &i = this->Add(K::Text, side == 'r' ? x - wide : side == 'm' ? x - wide / 2 : x, middle, wide, size);
	i.text = text; i.ink = ink; i.head = uint8_t(head); i.paint = paint;
	return wide;
}
void Pen::Icon(const char *name, double x, double y, double size, const char *badge, double alpha, int32_t paint)
{
	if (!Is(name)) return;
	Element &i = this->Add(K::Icon, x, y, size, size);
	i.name = name; i.badge = badge ? badge : ""; i.alpha = float(alpha); i.paint = paint;
}
void Pen::Glyph(rv::art::Glyph glyph, double x, double y, double size, Ink ink) { Element &i = this->Add(K::Glyph, x, y, size, size); i.glyph = glyph; i.ink = ink; }

/** A text that does not fit ends with dots. Never in the middle of a letter. */
std::string Pen::Cut(const std::string &text, double wide, double size, int head)
{
	if (this->Wide(text, size, head) <= wide) return text;
	/* The longest beginning that fits. */
	std::vector<size_t> ends;
	for (size_t i = 0; i < text.size(); i++) if ((uint8_t(text[i]) & 0xC0) != 0x80) ends.push_back(i);
	size_t low = 0, high = ends.size();
	while (low < high) { const size_t mid = (low + high) / 2; if (this->Wide(text.substr(0, ends[mid]) + "...", size, head) <= wide) low = mid + 1; else high = mid; }
	std::string out = low ? text.substr(0, ends[low - 1]) : "";
	while (!out.empty() && (out.back() == ' ' || out.back() == ',' || out.back() == '.')) out.pop_back();
	return out.empty() ? "" : out + "...";
}
std::vector<std::string> Pen::Wrap(const std::string &text, double wide, double size, int head)
{
	std::vector<std::string> out;
	std::string line;
	for (size_t i = 0; i <= text.size();) {
		size_t end = text.find_first_of(" \n", i);
		if (end == std::string::npos) end = text.size();
		const std::string word = rv::Cut(text, i, end - i);
		if (!word.empty()) {
			const std::string longer = line.empty() ? word : line + " " + word;
			if (!line.empty() && this->Wide(longer, size, head) > wide) { out.push_back(line); line = word; } else line = longer;
		}
		if (end < text.size() && text[end] == '\n') { out.push_back(line); line.clear(); }
		i = end + 1;
	}
	if (!line.empty() || out.empty()) out.push_back(line);
	for (std::string &l : out) l = this->Cut(l, wide, size, head); // One word that is wider than all there is.
	return out;
}
Hit &Pen::Listen(W what, double x, double y, double w, double h)
{
	Hit hit;
	hit.what = what; hit.x = x; hit.y = y; hit.w = w; hit.h = h; hit.body = this->body; hit.layer = this->layer;
	this->page.hits.push_back(std::move(hit));
	return this->page.hits.back();
}
static Skin Felt(Skin skin, bool hover, bool down)
{
	if (!hover) return skin;
	switch (skin) {
		case Skin::Button: return down ? Skin::ButtonDown : Skin::ButtonOver;
		case Skin::Main: return down ? Skin::MainDown : Skin::MainOver;
		case Skin::Danger: return Skin::DangerOver;
		case Skin::Tab: return Skin::TabOver;
		default: return skin;
	}
}
static Ink InkOf(Skin skin)
{
	switch (skin) {
		case Skin::Main: case Skin::MainOver: case Skin::MainDown: case Skin::Title: return Ink::OnPaint;
		case Skin::Danger: case Skin::DangerOver: return Ink::OnDanger;
		case Skin::ButtonOn: return Ink::OnAmber;
		case Skin::ButtonOff: case Skin::Tab: return Ink::Soft;
		default: return Ink::Ink;
	}
}
double Pen::Press(const std::string &text, double x, double y, const char *icon, rv::art::Skin skin, bool enabled, double high, double wide)
{
	const double side = high - 10, start = Is(icon) ? high + 2 : 12;
	if (wide <= 0) wide = std::max(high, start + (text.empty() ? -2 : this->Wide(text, 16, true) + 12));
	const bool hover = !this->quiet && this->Hovers() && enabled;
	const rv::art::Skin felt = enabled ? Felt(skin, hover, this->look.down) : rv::art::Skin::ButtonOff;
	this->Skin(felt, x, y, wide, high);
	const double sunk = felt == rv::art::Skin::ButtonDown || felt == rv::art::Skin::MainDown ? 1.5 : 0;
	if (Is(icon)) this->Icon(icon, x + (text.empty() ? (wide - side) / 2 : 6), y + 4 + sunk, side, "", enabled ? 1 : .35);
	if (!text.empty()) this->Text(text, Is(icon) ? x + start : x + wide / 2, y + high / 2 - 1 + sunk, 16, InkOf(felt), true, Is(icon) ? 'l' : 'm');
	return wide;
}

/* ---------------------------------------------------------------- One window */

namespace {

class Writer {
public:
	Writer(const Sheet &sheet, const PageLook &look, Kit &kit, Page &page) : sheet(sheet), look(look), pen(page, look, kit), page(page) {}
	void Work();
private:
	const Sheet &sheet;
	const PageLook &look;
	Pen pen;
	Page &page;
	int32_t accent = -1;

	std::string Say(const std::string &t) const { return this->pen.Say(t); }
	std::string Say(const Cell &c) const { return c.exact ? c.text : this->Say(c.text); }
	bool chosen = false;                                                      ///< On the ground of a chosen row: only the darkest text can be read there.
	Ink ToneOf(const Cell &c) const
	{
		if (this->chosen) return Ink::Ink;
		switch (c.tone) {
			case Tone::Dim: return Ink::Soft;
			case Tone::Good: return Ink::Good;
			case Tone::Bad: return Ink::Bad;
			case Tone::Warning: return Ink::Gold;
			default: return Ink::Ink;
		}
	}
	/** A spot of colour before a text. Returns how much room it took. */
	double Spot(const Cell &c, double x, double middle)
	{
		auto rule = [&](double at, double down, double side, int32_t rgb) { Element &i = this->pen.Add(K::Rule, at, down, side, side); i.ink = Ink::Exact; i.rgb = rgb; };
		if (c.rgb >= 0) {
			const auto of = [&](int i, int j) { return this->look.clear ? int32_t(ClearAt(uint32_t(c.rgb), i, j)) : c.rgb; };
			const int32_t ground = of(4, 1);    // Between the lines of every pattern.
			rule(x, middle - 7, 14, ground);
			if (this->look.clear) for (int j = 0; j < 7; j++) for (int i = 0; i < 7; i++) if (of(i, j) != ground) rule(x + i * 2, middle - 7 + j * 2, 2, of(i, j));
			return 22;
		}
		const int32_t paint = c.colour >= 0 ? c.colour % 16 : c.tone == Tone::Company && c.company ? this->pen.PaintOf(c.company) : -1;
		if (paint < 0) return 0;
		this->pen.Skin(Skin::Fill, x, middle - 7, 14, 14, paint);
		return 22;
	}
	static bool HasSpot(const Cell &c) { return c.rgb >= 0 || c.colour >= 0 || (c.tone == Tone::Company && c.company); }
	void Bar(double x, double y, double w, double part, double h, int32_t paint = -1)
	{
		this->pen.Skin(Skin::Track, x, y, w, h);
		if (part > 0) this->pen.Skin(Skin::Fill, x, y, std::max(h, w * std::min(1.0, part)), h, paint >= 0 ? paint : this->accent);
	}
	/** Colour alone never tells: a bar is only coloured as its text is. */
	static std::string TipOf(const Button &b) { return b.enabled || b.why.empty() ? b.tip : b.tip.empty() ? b.why : b.tip + "\n" + b.why; }

	std::string LabelOf(const Button &b) const
	{
		if (b.shape == Shape::Field) return b.input.text.empty() ? b.text.empty() ? "Search" : b.text : b.input.text;
		return b.text;
	}
	Skin SkinOf(const Button &b) const { return !b.enabled ? Skin::ButtonOff : b.pressed ? Skin::ButtonOn : b.shape == Shape::Main ? Skin::Main : b.shape == Shape::Danger ? Skin::Danger : Skin::Button; }

	double Size(const Button &b, double h)
	{
		if (b.shape == Shape::Slider) return 210;
		const std::string t = this->Say(this->LabelOf(b));
		double w = Is(b.icon) ? h : 0;
		if (!t.empty()) w += this->pen.Wide(t, 16, true) + (Is(b.icon) ? 14 : 24);
		if (b.shape == Shape::Field) w = std::max(w + 34, 190.0);
		if (b.input.need == Need::Pick) w += 20;
		if (!b.key.empty()) w += this->pen.Wide(b.key, 11) + 7;
		return std::max(w, h);
	}
	Hit &ListenTo(const Button &b, double x, double y, double w, double h, bool in_row)
	{
		Hit &hit = this->pen.Listen(b.shape == Shape::Slider && b.input.need == Need::Number ? W::Slide : W::Button, x, y, w, h);
		hit.button = &b; hit.enabled = b.enabled; hit.id = in_row ? 0 : b.id; hit.spot = true; hit.tip = this->Say(TipOf(b));
		return hit;
	}
	double Tabs(const std::vector<Button> &buttons, double x, double y, double w)
	{
		double at = x;
		for (const Button &b : buttons) {
			const std::string t = this->Say(b.text);
			const double wide = 44 + this->pen.Wide(t, 16, true) + 12;
			if (at > x && at + wide > x + w) { at = x; y += HIGH + 8; }
			this->ListenTo(b, at, y, wide, HIGH + 4, false);
			const Skin skin = b.pressed ? Skin::TabOn : Felt(Skin::Tab, this->pen.Hovers() && b.enabled, false);
			this->pen.Skin(skin, at, y, wide, b.pressed ? HIGH + 6 : HIGH + 4);
			this->pen.Icon(b.icon, at + 9, y + 6, 26, b.badge, b.enabled ? 1 : .35);
			this->pen.Text(t, at + 40, y + 20, 16, b.pressed ? Ink::Ink : Ink::Soft, true);
			at += wide + 4;
		}
		return y + HIGH + 6;
	}
	void One(const Button &b, double x, double y, double w, double h, bool in_row)
	{
		this->ListenTo(b, x, y, w, h, in_row);
		const bool hover = this->pen.Hovers() && b.enabled;
		const double alpha = b.enabled ? 1 : .35, side = h - 10;
		if (b.shape == Shape::Slider) {
			const Input &in = b.input;
			const double part = in.most > in.least ? double(in.number - in.least) / double(in.most - in.least) : 0;
			this->pen.Skin(b.enabled ? Skin::Button : Skin::ButtonOff, x, y, w, h);
			this->pen.Icon(b.icon, x + 6, y + 4, side, b.badge, alpha);
			const double from = x + (Is(b.icon) ? h + 2 : 12), wide = x + w - 12 - from;
			std::string value = this->Say(rvui::TextOf(in, in.number));
			if (b.text.find(value) != std::string::npos) value.clear();          // The name says it already.
			const double used = this->pen.Text(value, x + w - 12, y + 12, 14, b.enabled ? Ink::Ink : Ink::Soft, false, 'r');
			this->pen.Text(this->pen.Cut(this->Say(b.text), wide - used - 8, 14, true), from, y + 12, 14, b.enabled ? Ink::Ink : Ink::Soft, true);
			this->Bar(from, y + 22, wide, b.enabled ? part : 0, 8);
			if (b.enabled) this->pen.Skin(Skin::Thumb, from + (wide - 10) * part, y + 18, 10, 15);
			return;
		}
		if (b.shape == Shape::Field) {
			this->pen.Skin(Skin::Field, x, y, w, h);
			this->pen.Icon(Is(b.icon) ? b.icon : "Search", x + 6, y + 5, side, b.badge, alpha);
			const double from = x + h + 4;
			this->pen.Text(this->pen.Cut(this->Say(this->LabelOf(b)), w - h - 36, 16), from, y + h / 2, 16, b.input.text.empty() ? Ink::Soft : Ink::Ink);
			this->pen.Icon("Edit", x + w - 28, y + h / 2 - 11, 22, "", hover ? 1 : .55);
			return;
		}
		const Skin skin = Felt(this->SkinOf(b), hover, this->look.down);
		const double sunk = skin == Skin::ButtonDown || skin == Skin::MainDown ? 1.5 : 0;
		this->pen.Skin(skin, x, y, w, h, skin == Skin::Main || skin == Skin::MainOver || skin == Skin::MainDown ? this->accent : -1);
		const std::string t = this->Say(this->LabelOf(b));
		const double key = b.key.empty() ? 0 : this->pen.Wide(b.key, 11) + 7, room = w - (Is(b.icon) ? h + 2 : 12) - 8 - (b.input.need == Need::Pick ? 18 : 0) - key;
		if (Is(b.icon)) this->pen.Icon(b.icon, x + (t.empty() && b.input.need != Need::Pick ? (w - key - side) / 2 : 6), y + 4 + sunk, side, b.badge, alpha, this->accent);
		if (!t.empty()) this->pen.Text(this->pen.Cut(t, room + 4, 16, true), x + (Is(b.icon) ? h + 2 : 12), y + h / 2 - 1 + sunk, 16, InkOf(skin), true);
		if (!b.key.empty()) this->pen.Text(b.key, x + w - 7 - (b.input.need == Need::Pick ? 18 : 0), y + 10 + sunk, 11, skin == Skin::ButtonOn ? Ink::OnAmber : Ink::Soft, false, 'r');
		if (b.input.need == Need::Pick) this->pen.Glyph(Glyph::Down, x + w - 22, y + h / 2 - 8, 16, skin == Skin::ButtonOn ? Ink::OnAmber : Ink::Soft);
	}
	/** Buttons beside each other, on a new line when there is no room. Returns where the next thing begins. */
	double Row(const std::vector<const Button *> &buttons, double x, double y, double w, double h = HIGH, bool right = false, bool in_row = false)
	{
		if (buttons.empty()) return y;
		if (right) {
			double all = -STEP;
			for (const Button *b : buttons) all += this->Size(*b, h) + STEP;
			if (all < w) x += w - all;
		}
		double at = x;
		const double end = right ? x + w + 9999 : x + w;
		for (const Button *b : buttons) {
			const double wide = std::min(this->Size(*b, h), w);
			if (at > x && at + wide > end) { at = x; y += h + STEP; }
			this->One(*b, at, y, wide, h, in_row);
			at += wide + STEP;
		}
		return y + h;
	}
	/** Choices with a picture each. */
	double Tiles(const Part &part, int32_t number, double x, double y, double w)
	{
		const std::vector<Button> &buttons = part.buttons;
		const int n = std::max(1, std::min(buttons.size() % 5 ? 4 : 5, int((w + 8) / (buttons.size() % 5 ? 118 : 108))));
		const double wide = (w - 8 * (n - 1)) / n, high = 112;
		int i = 0;
		for (const Button &b : buttons) {
			const double a = x + (i % n) * (wide + 8), t = y + (i / n) * (high + 8);
			i++;
			this->ListenTo(b, a, t, wide, high, false);
			const Skin skin = Felt(this->SkinOf(b), this->pen.Hovers() && b.enabled, this->look.down);
			this->pen.Skin(skin, a, t, wide, high, skin == Skin::Main ? this->accent : -1);
			const double ph = 68, pw = std::min(wide - 12, ph * 4 / 3);
			if (part.image) { Element &p = this->pen.Add(K::View, a + 5, t + 5, wide - 10, ph + 1); p.part = number; p.piece = i - 1; p.pieces = int32_t(buttons.size()); p.alpha = b.enabled ? 1.f : .4f; if (Is(b.icon)) this->pen.Icon(b.icon, a + wide - 36, t + 42, 30); }
			else if (Is(b.picture)) { Element &p = this->pen.Add(K::Picture, a + (wide - pw) / 2, t + 6, pw, pw * .75); p.name = b.picture; p.text = b.icon; p.alpha = b.enabled ? 1.f : .4f; }
			else this->pen.Icon(b.icon, a + wide / 2 - 28, t + 10, 56, "", b.enabled ? 1 : .35);
			/* What comes later has its year on the picture. */
			if (static const std::string LATER = "Not before "; !b.enabled && b.why.size() == LATER.size() + 5 && !b.why.compare(0, LATER.size(), LATER)) {
				this->pen.Skin(Skin::Tip, a + wide - 46, t + 4, 42, 20, -1);
				this->pen.Text(rv::Cut(b.why, LATER.size(), 4), a + wide - 25, t + 14, 13, Ink::OnTip, true, 'm');
			}
			if (Is(b.badge)) this->pen.Icon(strcmp(b.badge, "Lock") ? b.badge : "Locked", a + 4, t + 4, 20);
			const std::vector<std::string> lines = this->pen.Wrap(this->Say(b.text), wide - 10, 13, true);
			for (size_t k = 0; k < std::min<size_t>(2, lines.size()); k++) this->pen.Text(lines[k], a + wide / 2, t + (lines.size() == 1 ? 90 : 83 + 15 * double(k)), 13, InkOf(skin), true, 'm');
			if (!b.key.empty()) this->pen.Text(b.key, a + wide - 6, t + 10, 11, skin == Skin::ButtonOn ? Ink::OnAmber : Ink::Soft, false, 'r');
		}
		return y + (i + n - 1) / n * (high + 8) - 8;
	}
	double Arrows(const Button &b, double x, double y, double w)
	{
		const std::vector<Option> &o = b.input.options;
		int now = -1;
		const int m = int(o.size());
		for (int i = 0; i < m; i++) if (o[i].now) now = i;
		const double name = std::min(170.0, w * .32);
		this->pen.Icon(b.icon, x, y + 3, 26, b.badge, b.enabled ? 1 : .35);
		this->pen.Text(this->pen.Cut(this->Say(b.text), name - (Is(b.icon) ? 36 : 4), 16), x + (Is(b.icon) ? 34 : 2), y + 17, 16, b.enabled ? Ink::Ink : Ink::Soft);
		auto arrow = [&](Glyph glyph, double at, int to) {
			/* Round and round: after the last one comes the first. */
			while (m > 0 && to >= 0 && to < m && !o[to].enabled && to != now) to += glyph == Glyph::Left ? -1 : 1;
			const bool can = b.enabled && m > 1 && to >= 0 && to < m && o[to].enabled;
			Hit &hit = this->ListenTo(b, at, y, 36, 32, false);
			hit.option = to; hit.enabled = can;
			this->pen.Skin(can ? Felt(Skin::Button, this->pen.Hovers(), this->look.down) : Skin::ButtonOff, at, y, 36, 32);
			this->pen.Glyph(glyph, at + 9, y + 6, 18, can ? Ink::Ink : Ink::Soft);
		};
		arrow(Glyph::Left, x + name, now < 0 ? 0 : now - 1);
		const std::string label = now >= 0 ? this->Say(o[now].text) : "";
		const double from = x + name + 44, wide = w - name - 88;
		if (label.empty()) this->Bar(from, y + 11, wide, m > 1 && now >= 0 ? (now + 1.0) / m : 0, 10);
		else { this->pen.Skin(Skin::Field, from, y, wide, 32); this->pen.Text(this->pen.Cut(label, wide - 12, 16, true), from + wide / 2, y + 16, 16, Ink::Ink, true, 'm'); }
		arrow(Glyph::Right, x + w - 36, now + 1);
		return y + 36;
	}
	double Buttons(const Part &p, int32_t number, double x, double y, double w)
	{
		bool tabs = false, tiles = p.image != nullptr;
		for (const Button &b : p.buttons) { tabs |= b.shape == Shape::Tab; tiles |= Is(b.picture); }
		if (tabs) return this->Tabs(p.buttons, x, y, w);
		if (tiles) return this->Tiles(p, number, x, y, w);
		std::vector<const Button *> line;
		auto flush = [&] { if (!line.empty()) { y = this->Row(line, x, y, w) + STEP; line.clear(); } };
		for (const Button &b : p.buttons) if (b.shape != Shape::Arrows || b.input.options.empty()) line.push_back(&b); else { flush(); y = this->Arrows(b, x, y, w); }
		flush();
		return y - STEP;
	}
	double Texts(const Part &p, double x, double y, double w)
	{
		if (Is(p.picture)) {
			/* A large picture beside the sentences, or above them in a narrow window. */
			const bool beside = w > 520;
			const double wide = beside ? std::min(w * .44, 320.0) : std::min(w, 320.0), high = wide * .75, top = y;
			this->pen.Skin(Skin::Field, x, y, wide, high);
			this->pen.Add(K::Picture, x + 4, y + 3, wide - 8, high - 6).name = p.picture;
			if (!beside) return this->Sentences(p, x, y + high + 10, w);
			return std::max(this->Sentences(p, x + wide + 16, y, w - wide - 16), top + high);
		}
		return this->Sentences(p, x, y, w);
	}
	double Sentences(const Part &p, double x, double y, double w)
	{
		for (const Row_ &r : p.rows) {
			if (r.cells.empty()) continue;
			const Cell &c = r.cells[0];
			if (c.picture) {
				const double high = std::min(w * 9 / 16, 380.0);
				this->pen.Skin(Skin::Field, x, y, w, high);
				Element &i = this->pen.Add(K::Story, x + 4, y + 4, w - 8, high - 8); i.key = c.key;
				y += high + 10;
				continue;
			}
			double at = x + 2;
			const double begin = y;
			at += this->Spot(c, at, y + 13);
			if (Is(c.icon)) { this->pen.Icon(c.icon, at, y, 26); at += 34; }
			const bool big = c.tone == Tone::Title;
			for (const std::string &line : this->pen.Wrap(this->Say(c), x + w - at - 4, 16, big)) { this->pen.Text(line, at, y + 13, 16, this->ToneOf(c), big); y += LINE; }
			y += 4;
			if (r.buttons.size()) { std::vector<const Button *> all; for (const Button &b : r.buttons) all.push_back(&b); y = this->Row(all, x, y, w, 30, false, true) + 6; }
			this->Act(c.act ? &*c.act : r.act ? &*r.act : nullptr, x, begin, w, y - begin - 2, c.tip, r.key, 0);
		}
		return y - 4;
	}
	/** Something that can be clicked, with a soft ground below the mouse. */
	void Act(const rvui::Act *act, double x, double y, double w, double h, const std::string &tip, uint64_t row, uint64_t cell)
	{
		if (!act && tip.empty()) return;
		Hit &hit = this->pen.Listen(act ? W::Act : W::Window, x, y, w, h);
		hit.act = act; hit.tip = this->Say(tip); hit.row = row; hit.cell = cell; hit.spot = act != nullptr;
		if (act && this->pen.Hovers()) this->pen.Skin(Skin::RowOver, x, y, w, h);
	}
	double Facts(const Part &p, double x, double y, double w)
	{
		const Face *face = nullptr;
		for (const Row_ &r : p.rows) for (const Cell &c : r.cells) if (c.face && !face) face = &*c.face;
		const Cell *ride = nullptr;
		for (const Row_ &r : p.rows) for (const Cell &c : r.cells) if (c.ride && !ride) ride = &c;
		if (ride) {
			this->pen.Skin(Skin::Field, x, y, w, 140);
			this->pen.Add(K::Ride, x + (w - 312) / 2, y + 5, 312, 312.0 * RIDE_HIGH / RIDE_WIDE).ride = ride->ride;
			y += 148;
		}
		const double top = y;
		if (face) {
			this->pen.Skin(Skin::Field, x, y, 168, 208);
			this->pen.Add(K::Face, x + 4, y + 4, 160, 200).face = *face;
			x += 184; w -= 184;
		}
		for (const Row_ &r : p.rows) {
			if (r.cells.empty()) continue;
			const Cell &a = r.cells[0], empty, &c = r.cells.size() > 1 ? r.cells[1] : empty;
			const double from = x + (Is(a.icon) ? 34 : 2), begin = y;
			if (c.act || r.act || !c.tip.empty() || !a.tip.empty()) this->Act(c.act ? &*c.act : r.act ? &*r.act : a.act ? &*a.act : nullptr, x - 4, y, w + 8, 28, c.tip.empty() ? a.tip : c.tip, r.key, c.key);
			if (r.cells.size() == 1 && HasSpot(a)) { const double wide = this->Spot(a, from, y + 14); this->pen.Text(this->pen.Cut(this->Say(a), x + w - 4 - from - wide, 16), from + wide, y + 14, 16, Ink::Ink); y += 26; continue; } // Of a legend.
			this->pen.Icon(a.icon, x, y + 1, 26);
			if (c.face) { this->pen.Text(this->pen.Cut(this->Say(c), w - 8, 21, true), from, y + 14, 21, Ink::Ink, true); y += 30; continue; }
			const std::string name = this->Say(a.text);
			const double named = this->pen.Wide(name, 16);
			double right = x + w - 4;
			if (c.act || r.act) { this->pen.Glyph(Glyph::Right, right - 13, y + 7, 14, Ink::Soft); right -= 18; }
			double least = 0;                                         // What stands before the text.
			if (c.share >= 0) least += 114;
			if (HasSpot(c)) least += 22;
			if (Is(c.icon)) least += 32;
			/* A long answer goes on below, under the name when there is hardly any room beside it. */
			const std::string text = this->Say(c);
			double room = right - from - (name.empty() ? 0 : std::min(named, w * .6) + 14) - least;
			std::vector<std::string> lines = this->pen.Wrap(text, std::max(room, 60.0), 17, true);
			double wide = 0;
			for (const std::string &l : lines) wide = std::max(wide, this->pen.Wide(l, 17, true));
			this->pen.Text(this->pen.Cut(name, std::min(w * .6, right - from - least - wide - 8), 16), from, y + 14, 16, Ink::Soft); // Beside a face the answer needs its room first.
			double before = name.empty() && lines.size() > 1 ? from : right - wide;
			if (name.empty()) before = from + least;
			if (Is(c.icon)) this->pen.Icon(c.icon, before - 32, y + 1, 26);
			if (HasSpot(c)) this->Spot(c, before - 22 - (Is(c.icon) ? 32 : 0), y + 14);
			if (c.share >= 0) this->Bar(before - least, y + 8, 100, c.share, 12);
			for (size_t i = 0; i < lines.size(); i++) { this->pen.Text(lines[i], name.empty() ? before : right, y + 14, 17, this->ToneOf(c), true, name.empty() ? 'l' : 'r'); y += i + 1 < lines.size() ? LINE : 30; }
			if (r.buttons.size()) { std::vector<const Button *> all; for (const Button &b : r.buttons) all.push_back(&b); y = this->Row(all, x, y, w, 30, true, true) + 6; }
			(void)begin;
		}
		return face ? std::max(y, top + 212) : y;
	}
	double Table(const Part &p, double x, double y, double w)
	{
		bool faces = false, rides = false, head = false;
		for (const Row_ &r : p.rows) for (const Cell &c : r.cells) { faces |= c.face.has_value(); rides |= c.ride.has_value(); }
		for (const Column &c : p.columns) head |= !c.title.empty();
		const double tall = faces ? 58 : rides ? 41 : ROW, top = head ? 32 : 4;
		double tools = 0;
		for (const Row_ &r : p.rows) { double all = 0; for (const Button &b : r.buttons) all += this->Size(b, 30) + STEP; tools = std::max(tools, all); }
		const bool part = p.total > int32_t(p.rows.size()) || p.from > 0;
		const double bar = part ? 16 : 0;
		/* Each column as wide as its longest text; one of them takes what is left. */
		const size_t n = p.columns.size();
		std::vector<double> wides(n);
		double sum = 0;
		size_t grows = n ? n - 1 : 0;
		for (size_t i = 0; i < n; i++) {
			const Column &c = p.columns[i];
			double need = std::max(this->pen.Wide(this->Say(c.title), 15, true) + (c.sorted ? 16 : 0), this->pen.Wide(c.widest));
			for (const Row_ &r : p.rows) if (i < r.cells.size()) {
				const Cell &q = r.cells[i];
				need = std::max(need, this->pen.Wide(this->Say(q), 16, q.tone == Tone::Title) + (i == 0 ? 14 * r.depth : 0) + (Is(q.icon) && !q.ride ? 32 : 0) + (HasSpot(q) ? 22 : 0) + (q.face ? 52 : 0) + (q.ride ? 90 : 0) + (q.share >= 0 ? 90 : 0));
			}
			wides[i] = need + 18; sum += wides[i];
		}
		for (size_t i = n; i-- > 0;) if (p.columns[i].grows) grows = i;
		const double room = w - 12 - tools - bar;
		if (n && sum < room) wides[grows] += room - sum;
		else if (n) {
			/* Too little room: first the one that grows gives way, then all of them. */
			double give = std::min(sum - room, std::max(0.0, wides[grows] - 150));
			wides[grows] -= give; sum -= give;
			/* Then the widest text, again and again. Numbers stay whole as long as possible: half a number is a lie. */
			for (int turn = 0; turn < 400 && sum > room + .5; turn++) {
				size_t most = n;
				for (size_t i = 0; i < n; i++) if (!p.columns[i].right && wides[i] > 84 && (most == n || wides[i] > wides[most])) most = i;
				if (most == n) break;
				give = std::min({sum - room, 12.0, wides[most] - 84});
				wides[most] -= give; sum -= give;
			}
			if (sum > room) for (double &each : wides) each *= room / sum;
		}
		const double high = top + std::max<size_t>(1, p.rows.size()) * tall + 6;
		this->pen.Skin(Skin::Card, x, y, w, high);
		if (part || p.rows.size() > 6) { this->page.table_top = y; this->page.table_bottom = y + high; }
		double at = x + 6;
		if (head) for (size_t i = 0; i < n; i++) {
			const Column &c = p.columns[i];
			const std::string t = this->pen.Cut(this->Say(c.title), wides[i] - 14 - (c.sorted ? 14 : 0), 15, true);
			if (c.act || !c.tip.empty()) this->Act(c.act ? &*c.act : nullptr, at + 2, y + 3, wides[i] - 4, 27, c.tip, NO_ROW, 0);
			const Ink ink = c.sorted ? Ink::Ink : Ink::Soft;
			double end;
			if (c.right) { const double from = at + wides[i] - 9 - (c.sorted ? 14 : 0); this->pen.Text(t, from, y + 17, 15, ink, true, 'r'); end = from; }
			else end = at + 9 + this->pen.Text(t, at + 9, y + 17, 15, ink, true);
			if (c.sorted) this->pen.Glyph(c.sorted > 0 ? Glyph::Up : Glyph::Down, end + 2, y + 10, 13, Ink::Ink);
			at += wides[i];
		}
		double yy = y + top;
		if (p.rows.empty()) { this->pen.Text(this->pen.Cut(this->Say(p.empty), w - 24), x + 15, yy + tall / 2, 16, Ink::Soft); return y + high; }
		bool first = true;
		for (const Row_ &r : p.rows) {
			Hit &hit = this->pen.Listen(r.act ? W::Act : W::Window, x + 5, yy, w - 10 - bar, tall);
			hit.act = r.act ? &*r.act : nullptr; hit.row = r.key; hit.spot = true;
			/* The row stays lit while the mouse is on something in it. */
			const int32_t self = int32_t(this->page.hits.size()) - 1;
			const size_t ground = this->page.items.size();
			if (r.picked) this->pen.Skin(Skin::RowOn, x + 5, yy, w - 10 - bar, tall);
			else if (!first) this->pen.Rule(x + 12, yy, w - 24 - bar, 1 / this->pen.kit.Scale(), Ink::Line);
			first = false;
			at = x + 6;
			this->chosen = r.picked;
			const double mid = yy + tall / 2;
			for (size_t i = 0; i < r.cells.size() && i < n; i++) {
				const Cell &c = r.cells[i];
				const double left = at + 9 + (i == 0 ? 14 * r.depth : 0), right = at + wides[i] - 9;
				if (c.act || !c.tip.empty()) {
					Hit &on = this->pen.Listen(c.act || r.act ? W::Act : W::Window, at, yy, wides[i], tall);
					on.act = c.act ? &*c.act : hit_act(r); on.row = r.key; on.cell = c.key; on.spot = true; on.tip = this->Say(c.tip);
					if (c.act && this->pen.Hovers()) this->pen.Skin(Skin::RowOver, at + 2, yy + 2, wides[i] - 4, tall - 4);
				}
				double tx = left;
				if (c.face) { this->pen.Skin(Skin::Field, tx - 2, yy + 3, 43, 52); this->pen.Add(K::Face, tx, yy + 5, 39, 48).face = *c.face; tx += 50; }
				if (c.ride) { Element &e = this->pen.Add(K::Ride, tx - 4, mid - 18, 86, 86.0 * RIDE_HIGH / RIDE_WIDE); e.ride = c.ride; e.alpha = c.tone == Tone::Dim ? .55f : 1.f; tx += 90; }
				else if (Is(c.icon)) { this->pen.Icon(c.icon, tx - 2, mid - 13, 26); tx += 32; }
				tx += this->Spot(c, tx, mid);
				const bool bold = c.tone == Tone::Title, side = p.columns[i].right;
				const std::string all = this->Say(c);
				/* A long text goes on two smaller lines, before it is cut. */
				if (!side && c.share < 0 && this->pen.Wide(all, 16, bold) > right - tx + 3 && all.find(' ') != std::string::npos) {
					std::vector<std::string> two = this->pen.Wrap(all, right - tx + 3, 13.5, bold);
					if (two.size() > 2) { std::string rest; for (size_t q = 1; q < two.size(); q++) rest += (q > 1 ? " " : "") + two[q]; two.resize(2); two[1] = this->pen.Cut(rest, right - tx + 3, 13.5, bold); }
					for (size_t q = 0; q < two.size(); q++) this->pen.Text(two[q], tx, mid + (two.size() == 1 ? 0 : q ? 8 : -8), 13.5, this->ToneOf(c), bold);
					at += wides[i];
					continue;
				}
				const std::string t = this->pen.Cut(all, right - tx + 3, 16, bold);
				if (side) {
					const double wide = this->pen.Text(t, right, mid, 16, this->ToneOf(c), bold, 'r');
					if (c.share >= 0) this->Bar(right - wide - 86, mid - 6, 76, c.share, 11);
				} else {
					const double wide = this->pen.Text(t, tx, mid, 16, this->ToneOf(c), bold);
					if (c.share >= 0) this->Bar(std::max(right - 76, tx + wide + 8), mid - 6, 76, c.share, 11);
				}
				at += wides[i];
			}
			this->chosen = false;
			if (!r.buttons.empty()) { std::vector<const Button *> all; for (const Button &b : r.buttons) all.push_back(&b); this->Row(all, x + w - 6 - bar - tools, yy + (tall - 32) / 2, tools + 1, 30, false, true); }
			if (this->look.hover >= self && this->look.hover < int32_t(this->page.hits.size()) && !r.picked && !this->pen.quiet) {
				Element over; over.kind = K::Skin; over.body = this->pen.body; over.x = x + 5; over.y = yy; over.w = w - 10 - bar; over.h = tall; over.skin = Skin::RowOver; over.alpha = .6f;
				this->page.items.insert(this->page.items.begin() + long(ground), over);
			}
			yy += tall;
		}
		if (part) {
			const double rx = x + w - 15, ry = y + top, rh = yy - ry, all = std::max(1, p.total), size = std::max(24.0, rh * double(p.rows.size()) / all);
			this->pen.Skin(Skin::Rail, rx, ry, 10, rh);
			const double most = std::max(1.0, all - double(p.rows.size()));
			this->pen.Skin(Skin::Thumb, rx, ry + (rh - size) * std::clamp(p.from / most, 0.0, 1.0), 10, size);
			this->pen.Text(std::to_string(p.from + 1) + " - " + std::to_string(p.from + int(p.rows.size())) + " / " + std::to_string(p.total), x + w - 4, y + high + 9, 13.5, Ink::Soft, false, 'r');
			return y + high + 18;
		}
		return y + high;
	}
	static const rvui::Act *hit_act(const rvui::Row &r) { return r.act ? &*r.act : nullptr; }
	double Strip(const Part &p, double x, double y, double w)
	{
		const size_t start = this->page.items.size();
		double yy = y + 4;
		if (p.rows.empty()) { this->pen.Skin(Skin::Card, x, y, w, 62); this->pen.Text(this->pen.Cut(this->Say(p.empty), w - 24), x + 15, y + 31, 16, Ink::Soft); return y + 62; }
		for (const Row_ &r : p.rows) {
			const double begin = yy;
			const size_t ground = this->page.items.size();
			Hit &hit = this->pen.Listen(r.act ? W::Act : W::Window, x + 5, yy, w - 10, 62);
			hit.act = hit_act(r); hit.row = r.key; hit.spot = true;
			const size_t self = this->page.hits.size() - 1;
			double left = x + w - 10;
			if (!r.buttons.empty()) { double all = 0; for (const Button &b : r.buttons) all += this->Size(b, 26) + STEP; left -= all; std::vector<const Button *> list; for (const Button &b : r.buttons) list.push_back(&b); this->Row(list, left, yy, all + 1, 26, false, true); }
			if (!r.cells.empty()) {
				const Cell &c = r.cells[0];
				this->Act(c.act ? &*c.act : nullptr, x + 8, yy, left - x - 12, 24, c.tip, r.key, 0);
				double tx = x + 14;
				if (Is(c.icon)) { this->pen.Icon(c.icon, tx - 2, yy + 1, 22); tx += 26; }
				this->pen.Text(this->pen.Cut(this->Say(c), left - tx - 8, 15, true), tx, yy + 13, 15, this->ToneOf(c), true);
			}
			double at = x + 14, line = yy + 25;
			for (size_t i = 1; i < r.cells.size(); i++) {
				const Cell &c = r.cells[i];
				if (c.gap) {
					const double gap = this->look.pulls ? 18 : 6;
					Hit &on = this->pen.Listen(c.act ? W::Act : W::Window, at, line, gap, 34);
					on.act = c.act ? &*c.act : nullptr; on.row = r.key; on.cell = c.key; on.spot = true; on.tip = this->Say(c.tip);
					if (this->look.pulls || (c.act && this->pen.Hovers())) this->pen.Skin(this->pen.Hovers() ? Skin::RowOn : Skin::RowOver, at, line, gap, 34);
					at += gap;
					continue;
				}
				const std::string t = this->Say(c);
				const double need = (Is(c.icon) ? 32 : 10) + this->pen.Wide(t, 14) + (t.empty() ? 0 : 6);
				const double wide = std::min(c.length ? std::max(c.length * .3, Is(c.icon) ? 30.0 : 12.0) : need, w - 28);
				if (at + wide > x + w - 12 && at > x + 14) { at = x + 14; line += 40; }
				Hit &on = this->pen.Listen(c.act ? W::Act : W::Window, at, line, wide, 34);
				on.act = c.act ? &*c.act : nullptr; on.row = r.key; on.cell = c.key; on.spot = true; on.tip = this->Say(c.tip.empty() && c.length ? c.text : c.tip);
				const Skin skin = c.picked ? Skin::ButtonOn : Felt(Skin::Button, c.act && this->pen.Hovers(), this->look.down);
				this->pen.Skin(skin, at, line, wide, 34);
				if (Is(c.icon)) this->pen.Icon(c.icon, at + (c.length ? (wide - 24) / 2 : 5), line + 4, 24, "", 1, c.colour >= 0 ? c.colour : -1);
				if (!c.length || !Is(c.icon)) this->pen.Text(this->pen.Cut(t, wide - (Is(c.icon) ? 34 : 8), 14), at + (Is(c.icon) ? 32 : 5), line + 16, 14, c.picked ? Ink::OnAmber : this->ToneOf(c));
				at += wide + 3;
			}
			yy = line + (r.cells.size() > 1 ? 40 : 4);
			this->page.hits[self].h = yy - begin;
			if (r.picked) { Element on; on.kind = K::Skin; on.body = this->pen.body; on.x = x + 5; on.y = begin; on.w = w - 10; on.h = yy - begin; on.skin = Skin::RowOn; this->page.items.insert(this->page.items.begin() + long(ground), on); }
		}
		Element card; card.kind = K::Skin; card.body = this->pen.body; card.x = x; card.y = y; card.w = w; card.h = yy + 4 - y; card.skin = Skin::Card;
		this->page.items.insert(this->page.items.begin() + long(start), card);
		return yy + 4;
	}
	static std::string Short(double v, bool money)
	{
		const double a = std::abs(v);
		char text[32];
		if (a >= 1e6) std::snprintf(text, sizeof text, "%g m", a / 1e6); else if (a >= 1e4) std::snprintf(text, sizeof text, "%g k", a / 1e3); else std::snprintf(text, sizeof text, "%g", a);
		return std::string(v < 0 ? "- " : "") + (money ? "$ " : "") + text;
	}
	double GraphPart(const Part &p, int32_t number, double x, double y, double w)
	{
		if (p.lines.empty()) { this->pen.Skin(Skin::Card, x, y, w, 60); this->pen.Text(this->pen.Cut(this->Say(p.empty), w - 24), x + 15, y + 30, 16, Ink::Soft); return y + 60; }
		/* The names of the lines, unless a list in this window gives them already. */
		bool known = p.lines.size() < 2;
		for (const Part &o : this->sheet.parts) for (const Row_ &r : o.rows) for (const Cell &c : r.cells) known |= !c.text.empty() && c.text == p.lines[0].name;
		for (const Part &o : this->sheet.parts) for (const Button &b : o.buttons) known |= !b.text.empty() && b.text == p.lines[0].name;
		double names = 0;
		if (!known) {
			double at = x + 16;
			names = 26;
			for (size_t i = 0; i < p.lines.size(); i++) {
				const std::string t = this->Say(p.lines[i].name);
				const double wide = 20 + this->pen.Wide(t, 14) + 18;
				if (at > x + 16 && at + wide > x + w - 10) { at = x + 16; names += 22; }
				Element &sign = this->pen.Add(K::Sign, at, y + names - 14, 14, 14);
				sign.part = int32_t(i); sign.ink = Ink::Paint; sign.paint = this->PaintOfLine(p.lines[i], i);
				this->pen.Text(t, at + 20, y + names - 7, 14, p.lines[i].picked ? Ink::Ink : Ink::Soft, p.lines[i].picked);
				at += wide;
			}
			names += 6;
		}
		const double h = 260, gx = x + 84, gw = w - 100;
		const size_t card = this->page.items.size();
		const rv::art::GraphPicture *made = this->pen.kit.Graph(GraphOf(p, this->look), gw, h);
		this->pen.Add(K::Graph, gx, y + names + 12, gw, h).part = number;
		if (made) {
			const double k = this->pen.kit.Scale();
			for (const auto &t : made->ticks) this->pen.Text(this->Say(p.measure == Measure::Percent ? Short(t.value * 100, false) + "%" : Short(p.measure == Measure::Money ? t.value / 100 : t.value, p.measure == Measure::Money)), gx - 8, y + names + 12 + t.y / k, 14, Ink::Soft, false, 'r');
			double last = -1e9;
			for (size_t i = 0; i < p.along.size(); i++) if (!p.along[i].empty()) {
				const double at = gx + (made->left + double(i) * made->step) / k, wide = this->pen.Wide(p.along[i], 14);
				if (at - wide / 2 < last + 8) continue;
				this->pen.Text(this->Say(p.along[i]), std::min(at, x + w - 6 - wide / 2), y + names + h + 28, 14, Ink::Soft, false, 'm');
				last = at + wide / 2;
			}
		}
		Element under; under.kind = K::Skin; under.body = this->pen.body; under.x = x; under.y = y; under.w = w; under.h = names + h + 44; under.skin = Skin::Card;
		this->page.items.insert(this->page.items.begin() + long(card), under);
		return y + names + h + 44;
	}
	int32_t PaintOfLine(const Line &l, size_t i) const { return l.colour >= 0 ? l.colour % 16 : l.company ? this->pen.PaintOf(l.company) : l.tone == Tone::Good ? 11 : l.tone == Tone::Bad ? 1 : l.tone == Tone::Warning ? 3 : int32_t(i * 2 % 16); }
	/** The picture of a View, and the names on it. */
	double Seen(const Part &p, int32_t number, double x, double y, double w)
	{
		const double high = p.image && p.image->wide > 0 ? std::floor((w - 8) * p.image->high / p.image->wide) : w * 9 / 16;
		this->pen.Skin(Skin::Field, x, y, w, high + 8);
		x += 4; y += 4; w -= 8;
		this->pen.Add(K::View, x, y, w, high).part = number;
		struct Box { double x, y, w; };
		std::vector<Box> taken;
		for (const MapLabel &m : p.marks) {
			const double wide = this->pen.Wide(m.text, 14, true), at = std::clamp(x + m.x * w, x + wide / 2 + 4, std::max(x + wide / 2 + 4, x + w - wide / 2 - 4)), down = y + m.y * high + 14;
			if (down > y + high - 8 || std::any_of(taken.begin(), taken.end(), [&](const Box &o) { return std::abs(o.x - at) < (o.w + wide) / 2 + 8 && std::abs(o.y - down) < 17; })) continue;
			taken.push_back({at, down, wide});
			this->pen.Text(m.text, at - wide / 2, down, 14, Ink::Exact, true);
			this->page.items.back().rgb = 0x3A2A1E; this->page.items.back().edge = 0xFFF8E6;
		}
		return y + high + 4;
	}
	/** One line of a book, from x to x + w. Returns how high it is. */
	double Entry(const Part &p, int32_t number, const rvui::Row &r, double x, double y, double w)
	{
		if (r.cells.empty()) return 0;
		const Cell &c = r.cells[0];
		const double middle = x + w / 2;
		if (c.picture) {
			const double wide = std::min(w, 400.0), high = std::floor(wide * 9 / 16), left = middle - wide / 2;
			this->pen.Skin(Skin::Card, left, y, wide, high);
			this->pen.Add(K::View, left + 7, y + 7, wide - 14, high - 14).part = number;
			this->pen.Text(this->pen.Cut(this->Say(c), w, 13.5), middle, y + high + 12, 13.5, Ink::Soft, false, 'm');
			if (r.act) this->Act(&*r.act, left, y, wide, high, c.tip, r.key, 0);
			return high + 30;
		}
		if (c.face) {
			this->pen.Skin(Skin::Field, middle - 72, y, 144, 178);
			this->pen.Add(K::Face, middle - 68, y + 4, 136, 170).face = *c.face;
			this->pen.Text(this->pen.Cut(this->Say(c), w, 20, SIGNS), middle, y + 196, 20, Ink::Ink, SIGNS, 'm');
			return 222;
		}
		const double from = y;
		if (r.cells.size() < 2) {
			const bool head = c.tone == Tone::Title;
			for (const std::string &line : this->pen.Wrap(this->Say(c), w, head ? 20 : 16, head ? SIGNS : 0)) { if (head) this->pen.Text(line, middle, y + 13, 20, Ink::Ink, SIGNS, 'm'); else this->pen.Text(line, x, y + 11, 16, this->ToneOf(c)); y += head ? 27 : LINE; }
			return y - from + 8;
		}
		const Cell &d = r.cells[1];
		if (d.measure != Measure::None) {
			/* A name and a number with dots between them, as in the books of an office. */
			this->pen.Icon(c.icon, x, y, 24);
			const double left = x + (Is(c.icon) ? 32 : 0) + this->pen.Text(this->Say(c), x + (Is(c.icon) ? 32 : 0), y + 13, 16, Ink::Soft), right = x + w - this->pen.Text(this->Say(d.text), x + w, y + 13, 17, this->ToneOf(d), true, 'r');
			static const double DOT = 7;
			std::string dots;
			for (double at = left + 10; at + DOT < right - 8; at += DOT) dots += " .";
			while (!dots.empty() && this->pen.Wide(dots, 14) > right - left - 14) dots.resize(dots.size() - 2);
			this->pen.Text(dots, right - 8, y + 13, 14, Ink::Line, false, 'r');
			this->Act(r.act ? &*r.act : nullptr, x - 4, y - 1, w + 8, 27, c.tip, r.key, 0);
			return 28;
		}
		const double side = d.ride ? r.picked ? 168 : 104 : 34;
		const std::vector<std::string> lines = this->pen.Wrap(this->Say(d.text), w - side - 8, 16, d.tone == Tone::Title);
		const double words = 17 + LINE * double(lines.size()), high = std::max(words, d.ride ? side * RIDE_HIGH / RIDE_WIDE : 34.0), top = y + (high - words) / 2;
		this->Act(r.act ? &*r.act : nullptr, x - 6, y - 3, w + 12, high + 6, d.tip, r.key, 0);
		if (d.ride) this->pen.Add(K::Ride, x, y + (high - side * RIDE_HIGH / RIDE_WIDE) / 2, side, side * RIDE_HIGH / RIDE_WIDE).ride = d.ride;
		else this->pen.Icon(d.icon, x, y + (high - 30) / 2, 30, "", 1, this->accent);
		this->pen.Text(this->Say(c), x + side + 8, top + 8, 13.5, Ink::Soft);
		for (size_t i = 0; i < lines.size(); i++) this->pen.Text(lines[i], x + side + 8, top + 27 + LINE * double(i), 16, this->ToneOf(d), d.tone == Tone::Title);
		return high + 11;
	}
	double Book(const Part &p, int32_t number, double x, double y, double w)
	{
		static constexpr double EDGE = 9, MARGIN = 30, HEAD = 74, FOOT = 50, LEAST = 620;
		const bool open = w >= 860;                                               // In a narrow window the pages lie below each other.
		const double leaf = open ? (w - 2 * EDGE) / 2 : w - 2 * EDGE, text = leaf - 2 * MARGIN;
		/* First measure, then turn the page where both become as high as each other. */
		std::vector<double> highs;
		this->pen.quiet = true;
		const size_t hits = this->page.hits.size();
		auto number_of = [](const Row_ &r) { return r.cells.size() > 1 && r.cells[1].measure != Measure::None; };
		for (size_t i = 0; i < p.rows.size(); i++) highs.push_back(this->Entry(p, number, p.rows[i], 0, 0, text) + (number_of(p.rows[i]) && i + 1 < p.rows.size() && !number_of(p.rows[i + 1]) ? 14 : 0)); // Some room below a list of numbers.
		this->page.hits.resize(hits);
		this->pen.quiet = false;
		double all = 0, most = 0;
		for (const double h : highs) all += h;
		size_t turn = highs.size();
		most = all;
		if (open) {
			double before = 0;
			bool forced = false;
			for (size_t i = 0; i < highs.size(); i++) {
				if (p.rows[i].depth == 1) { turn = i; most = std::max(before, all - before); forced = true; }
				else if (!forced && std::max(before, all - before) < most) { turn = i; most = std::max(before, all - before); }
				before += highs[i];
			}
			if (!forced && all + HEAD + FOOT < LEAST) turn = highs.size();        // All of it fits on the first page.
		}
		const double high = std::max(LEAST, (turn == highs.size() ? all : most) + HEAD + FOOT);
		this->pen.Skin(Skin::Cover, x, y, w, high + 2 * EDGE, this->accent);
		const double left = x + EDGE, right = open ? left + leaf : left, top = y + EDGE;
		if (open) this->pen.Skin(Skin::LeafLeft, left, top, leaf, high);
		this->pen.Skin(Skin::LeafRight, right, top, leaf, high);
		auto head = [&](const std::string &t, double at, double size, int letters, Ink ink) {
			const std::string said = this->Say(t);
			while (size > 15 && this->pen.Wide(said, size, letters) > text) size -= 1;
			this->pen.Text(this->pen.Cut(said, text, size, letters), at + leaf / 2, top + 36, size, ink, letters, 'm');
			this->pen.Rule(at + leaf / 2 - 60, top + 58, 120, 1.5, Ink::Gold);
		};
		head(p.title, left, 32, SIGNS, Ink::Ink);
		if (open && !p.empty.empty()) head(p.empty, right, 17, 0, Ink::Soft);
		double at = top + HEAD;
		for (size_t i = 0; i < highs.size(); i++) {
			if (i == turn) at = top + HEAD;
			this->Entry(p, number, p.rows[i], (i >= turn ? right : left) + MARGIN, at, text);
			at += highs[i];
		}
		for (size_t i = 0; i < p.buttons.size(); i++) {
			const double wide = this->Size(p.buttons[i], HIGH);
			this->One(p.buttons[i], i ? right + leaf - 14 - wide : left + 14, top + high - HIGH - 10, wide, HIGH, false);
		}
		return y + high + 2 * EDGE;
	}
	double Medals(const Part &p, double x, double y, double w)
	{
		const int n = std::clamp(int(w / 116), 2, 8);
		const double wide = w / n, high = 156;
		const int lines = (int(p.rows.size()) + n - 1) / n;
		this->pen.Skin(Skin::Card, x, y, w, lines * high + 6);
		for (size_t i = 0; i < p.rows.size(); i++) {
			const Row_ &r = p.rows[i];
			if (r.cells.empty()) continue;
			const Cell &c = r.cells[0];
			const double left = x + double(int(i) % n) * wide, top = y + 4 + double(int(i) / n) * high, middle = left + wide / 2;
			const int level = int(std::min<uint64_t>(c.key, 3));
			if (r.act || !c.tip.empty()) this->Act(r.act ? &*r.act : nullptr, left + 3, top + 2, wide - 6, high - 4, c.tip, r.key, 0);
			if (r.picked) this->pen.Skin(Skin::RowOn, left + 3, top + 2, wide - 6, high - 4);
			DrawMedal(this->pen, c.icon, level, middle, top + 6, this->accent);
			const std::vector<std::string> name = this->pen.Wrap(this->Say(c), wide - 8, 13.5, true);
			for (size_t k = 0; k < std::min<size_t>(2, name.size()); k++) this->pen.Text(name[k], middle, top + 97 + 15 * double(k) + (name.size() == 1 ? 7 : 0), 13.5, level ? Ink::Ink : Ink::Soft, true, 'm');
			if (c.share >= 0) this->Bar(left + 16, top + 126, wide - 32, c.share, 7);
			if (r.cells.size() > 1) this->pen.Text(this->pen.Cut(this->Say(r.cells[1].text), wide - 6, 12.5), middle, top + 143, 12.5, this->ToneOf(r.cells[1]), false, 'm');
		}
		return y + lines * high + 6;
	}
	double Parts(double x, double y, double w)
	{
		int32_t number = 0;
		const double gap = 20, half = (w - gap) / 2, top = y;
		double left = top, right = top;                                           // How far each side has come.
		for (const Part &p : this->sheet.parts) {
			const bool beside = p.side != Part::Side::Whole && w >= 860, second = beside && p.side == Part::Side::Right;
			if (!beside) left = right = std::max(left, right);
			double &at = second ? right : left;
			at = this->OnePart(p, number++, second ? x + half + gap : x, at, beside ? half : w);
			if (!beside) right = left;
		}
		return std::max(left, right);
	}
	double OnePart(const Part &p, int32_t number, double x, double y, double w)
	{
		bool tabs = false;
		for (const Button &b : p.buttons) tabs |= p.kind == Part::Kind::Buttons && b.shape == Shape::Tab;
		if (p.kind == Part::Kind::Book) return this->Book(p, number, x, y, w) + 12;
		if (!p.title.empty()) this->pen.Text(this->pen.Cut(this->Say(p.title), w, 17, true), x + 2, y + 12, 17, Ink::Ink, true);
		if (p.kind != Part::Kind::Buttons && !p.buttons.empty()) {
			std::vector<const Button *> all;
			double need = 0;
			for (const Button &b : p.buttons) { all.push_back(&b); need += this->Size(b, HIGH) + STEP; }
			const double used = p.title.empty() ? 0 : this->pen.Wide(this->Say(p.title), 17, true) + 16;
			if (used + need < w) y = this->Row(all, x + used, y - 4, w - used, HIGH, true) + 6;
			else y = this->Row(all, x, y + (p.title.empty() ? 0 : 28), w) + 6;
		} else if (!p.title.empty()) y += 28;
		switch (p.kind) {
			case Part::Kind::Text: y = this->Texts(p, x, y, w); break;
			case Part::Kind::Facts: y = this->Facts(p, x, y, w); break;
			case Part::Kind::Buttons: y = this->Buttons(p, number, x, y, w); break;
			case Part::Kind::Table: y = this->Table(p, x, y, w); break;
			case Part::Kind::Strip: y = this->Strip(p, x, y, w); break;
			case Part::Kind::Graph: y = this->GraphPart(p, number, x, y, w); break;
			case Part::Kind::Medals: y = this->Medals(p, x, y, w); break;
			case Part::Kind::View: y = this->Seen(p, number, x, y, w); break;
			default: break;
		}
		return y + (tabs ? 4 : 12);
	}
	void Pages(double pitch);
	/** All buttons of a build bar. Only a choice keeps its words: its icon would not say what is chosen. Returns where they end, and in `wide` how far they came. */
	double Icons(double x, double y, double w, double &wide, const Button *&about)
	{
		double at = x;
		wide = 0;
		for (const Part &p : this->sheet.parts) {
			if (at > x) at += 12;
			for (const Button &b : p.buttons) {
				const bool words = b.input.need == Need::Pick;
				const double bw = words ? std::min(w, this->Size(b, ICON)) : ICON;
				if (at > x && at + bw > x + w) { at = x; y += ICON + STEP; }
				if (words) this->One(b, at, y, bw, ICON, false);
				else {
					this->ListenTo(b, at, y, bw, ICON, false);
					this->pen.Skin(Felt(this->SkinOf(b), this->pen.Hovers() && b.enabled, this->look.down), at, y, bw, ICON);
					this->pen.Icon(b.icon, at + 6, y + 6, ICON - 12, b.badge, b.enabled ? 1 : .35);
					if (!b.key.empty()) this->pen.Text(b.key, at + bw - 5, y + 9, 11, b.pressed ? Ink::OnAmber : Ink::Soft, false, 'r');
				}
				if (this->pen.Hovers() || (b.pressed && !about)) about = &b;
				wide = std::max(wide, at + bw - x);
				at += bw + STEP;
			}
		}
		return y + ICON;
	}
	void Question();
	using Row_ = rvui::Row;
};

/** The pages at the left: one icon for each, and the one that is open on amber. They don't scroll with the rest. */
void Writer::Pages(double pitch)
{
	const double side = std::min(PAGE, pitch - 4);
	double y = TITLE + 10;
	for (const Button &b : this->sheet.pages) {
		const double x = 8 + (PAGE - side) / 2;
		Hit &hit = this->pen.Listen(W::Page, x, y, side, side);
		hit.button = &b; hit.id = b.id; hit.enabled = b.enabled; hit.tip = this->Say(b.tip) + (b.key.empty() ? "" : " (" + b.key + ")"); // First the words, then the key: nobody translates both.
		this->pen.Skin(b.pressed ? Skin::ButtonOn : Felt(Skin::Button, this->pen.Hovers(), this->look.down), x, y, side, side);
		this->pen.Icon(b.icon, x + side * .12, y + side * .1, side * .76);
		y += pitch;
	}
	this->pen.Rule(PAGE + 15, TITLE + 10, 1, this->page.high - TITLE - 20, Ink::Line);
}

void Writer::Work()
{
	double w = this->look.wide;
	const Button *about = nullptr;
	const int pages = this->look.rolled ? 0 : int(this->sheet.pages.size());
	const double left = pages ? PAGES : 0, pitch = pages ? std::min(PAGE + 6, (std::max(this->look.tall, 200.0) - TITLE - 14) / pages) : 0;
	this->accent = this->pen.PaintOf(this->sheet.company ? this->sheet.company : this->look.own);
	this->page.wide = w;
	this->pen.Listen(W::Window, 0, 0, w, 0);                                  // Its height comes at the end.
	this->pen.body = true;
	double end = TITLE + 3;
	if (this->sheet.row && !this->look.rolled) {
		end = this->Icons(PAD, TITLE + 12, w - 2 * PAD, w, about) + 14;
		this->page.hits[0].w = this->page.wide = w = std::max(w + 2 * PAD, 420.0);
	}
	else if (!this->look.rolled) end = std::max(this->Parts(PAD + left, TITLE + PAD, w - 2 * PAD - left) + 2, TITLE + 14 + pages * pitch);
	this->pen.body = false;
	const double top = TITLE + 2, high = this->look.rolled ? end : std::min(end, std::max(this->look.tall, 200.0));
	this->page.high = high; this->page.top = top; this->page.bottom = high - 3;
	this->page.most = std::max(0.0, end - high); this->page.scroll = std::clamp(this->look.scroll, 0.0, this->page.most);
	/* The list takes as many rows as there is room for. */
	if (!this->look.rolled) for (const Part &p : this->sheet.parts) if (p.kind == Part::Kind::Table && (p.total > int32_t(p.rows.size()) || p.from > 0 || p.rows.size() > 6)) {
		double tall = ROW;
		for (const rvui::Row &r : p.rows) for (const Cell &c : r.cells) if (c.face) tall = 58;
		this->page.rows = std::clamp(int32_t(p.rows.size()) + int32_t(std::floor((this->look.tall - end) / tall)), 5, 60);
		break;
	}
	this->page.hits[0].h = high;
	/* The frame lies below everything, and the title above what is scrolled. */
	std::vector<Element> frame;
	{ Element i; i.kind = K::Skin; i.skin = Skin::Window; i.w = w; i.h = high; frame.push_back(i); }
	this->page.items.insert(this->page.items.begin(), frame.begin(), frame.end());
	this->pen.layer = 1;
	this->pen.Skin(Skin::Title, 1, 1, w - 2, TITLE, this->accent);
	if (pages) this->Pages(pitch);
	double tx = 14;
	if (Is(this->sheet.icon)) { this->pen.Icon(this->sheet.icon, 10, 6, 30, "", 1, this->accent); tx = 48; }
	const bool back = this->sheet.back || this->look.back;
	const double help = w - 72 - (back ? 34 : 0), pin = help - (this->sheet.help ? 34 : 0), right = pin + 30 - (this->look.pins ? 34 : 0);
	tx += this->pen.Text(this->pen.Cut(this->Say(this->sheet.title), right - tx - 6, 19, true), tx, 21, 19, Ink::OnPaint, true) + 16;
	if (about) {
		const std::string name = this->Say(about->text);
		if (const double used = this->pen.Wide(name, 17, true); used < right - tx - 6) {
			this->pen.Text(name, tx, 21, 17, Ink::OnPaint, true);
			this->pen.Text(this->pen.Cut(this->Say(about->enabled || about->why.empty() ? about->tip : about->why), right - tx - used - 18, 15), tx + used + 12, 21, 15, Ink::OnPaint);
		}
	}
	Hit &head = this->pen.Listen(W::Title, 0, 0, w, TITLE);
	if (this->look.pins) head.tip = this->Say(this->look.rolled ? "Two clicks: the whole window" : "Two clicks: only its title");
	auto corner = [&](W what, const char *icon, double x, const char *tip) {
		this->pen.Listen(what, x, 6, 30, 30).tip = this->Say(tip);
		if (this->pen.Hovers()) this->pen.Skin(Skin::ButtonOver, x, 6, 30, 30);
		this->pen.Icon(icon, x + 2, 8, 26);
	};
	corner(W::Close, "Close", w - 38, "Close this window");
	if (back) corner(W::Back, "Back", w - 72, "Back to the window before");
	if (this->sheet.help) corner(W::Help, "Help", help, "Help about this");
	/* Faint until it holds. */
	if (this->look.pins) {
		this->pen.Listen(W::Pin, pin, 6, 30, 30).tip = this->Say(this->look.pinned ? "Let it go: the next window takes its place" : "Pin it: this window stays, and the next one opens beside it");
		const bool here = this->pen.Hovers();
		if (here) this->pen.Skin(Skin::ButtonOver, pin, 6, 30, 30);
		this->pen.Icon("Pinned", pin + 2, 8, 26, "", this->look.pinned || here ? 1.f : .5f);
	}
	if (this->page.most > 0) {
		const double h = this->page.bottom - top - 6, size = std::max(30.0, h * h / (h + this->page.most));
		this->pen.Listen(W::Pan, w - 13, top + 3, 12, h);
		this->pen.Skin(Skin::Rail, w - 11, top + 3, 8, h);
		this->pen.Skin(Skin::Thumb, w - 11, top + 3 + (h - size) * this->page.scroll / this->page.most, 8, size);
	}
	if (this->look.asked) this->Question();
}

/** What a button asks before it can do its work, over the window. */
void Writer::Question()
{
	const Button &b = *this->look.asked;
	const Input &in = b.input;
	const double w = this->page.wide;
	this->pen.layer = 2;
	const int count = int(in.options.size());
	const bool files = in.need == Need::File, picks = in.need == Need::Pick || (files && count > 0);
	/* As many columns as fit, and at most twelve below each other. */
	double each = 150;
	for (const Option &o : in.options) each = std::max(each, 24 + this->pen.Wide(this->Say(o.text), 16, true) + (Is(o.icon) ? 28 : 0) + (o.colour >= 0 ? 22 : 0));
	each = std::min(each, w - 72);
	const int fits = std::max(1, int((w - 72 + 6) / (each + 6))), columns = picks ? std::clamp((count + 11) / 12, 1, fits) : 1, lines = picks ? (count + columns - 1) / columns : 0;
	const double aw = picks ? std::max(320.0, columns * (each + 6) - 6 + 32) : std::min(440.0, w - 40);
	const std::vector<std::string> question = this->pen.Wrap(this->Say(in.question.empty() ? b.tip : in.question), aw - 32, 17, true);
	const double body = picks ? lines * 38.0 : in.need == Need::Text || in.need == Need::Number ? 48 : in.need == Need::Key || in.need == Need::File ? 30 : 4;
	const double ah = 16 + double(question.size()) * 23 + 8 + body + 12 + 36 + 14, ax = (w - aw) / 2, ay = std::max(TITLE + 14, std::min(110.0, this->page.high - ah - 16));
	/* A short window grows under the question. */
	if (ay + ah + 16 > this->page.high) { const double high = ay + ah + 16; for (Element &i : this->page.items) if (i.kind == K::Skin && i.skin == Skin::Window) { i.h = high; break; } this->page.high = high; this->page.hits[0].h = high; }
	Element &shade = this->pen.Add(K::Rule, 2, TITLE + 2, w - 4, this->page.high - TITLE - 5);
	shade.ink = Ink::Exact; shade.rgb = 0x1A120C; shade.alpha = .35f;
	this->pen.Listen(W::Window, 0, TITLE, w, this->page.high - TITLE);
	this->pen.layer = 3;
	this->pen.Skin(Skin::Window, ax, ay, aw, ah);
	double y = ay + 16;
	for (const std::string &line : question) { this->pen.Text(line, ax + 16, y + 11, 17, Ink::Ink, true); y += 23; }
	y += 8;
	auto give = [&](const std::string &text, const char *icon, int32_t code, double x, double at, Skin skin, bool enabled, double wide = 0, double h = 36) {
		this->pen.Listen(W::Give, x, at, 0, h);
		Hit &hit = this->page.hits.back();
		hit.give = code; hit.enabled = enabled;
		const double got = this->pen.Press(this->Say(text), x, at, icon, skin, enabled, h, wide);
		this->page.hits.back().w = got;
		return got + 8;
	};
	const double foot = ay + ah - 50;
	double bx = ax + 16;
	switch (picks ? Need::Pick : in.need) {
		case Need::Pick:
			for (int i = 0; i < count; i++) {
				const Option &o = in.options[size_t(i)];
				const double ox = ax + 16 + i / lines * (each + 6), oy = y + i % lines * 38;
				this->pen.Listen(W::Give, ox, oy, each, 34);
				Hit &hit = this->page.hits.back();
				hit.give = i; hit.enabled = o.enabled; hit.tip = this->Say(o.enabled ? "" : o.why);
				const Skin skin = !o.enabled ? Skin::ButtonOff : o.now ? Skin::ButtonOn : Felt(Skin::Button, this->pen.Hovers(), this->look.down);
				this->pen.Skin(skin, ox, oy, each, 34);
				double tx = ox + 10;
				if (o.colour >= 0) { this->pen.Skin(Skin::Fill, tx, oy + 9, 16, 16, o.colour % 16); tx += 24; }
				if (Is(o.icon)) { this->pen.Icon(o.icon, tx - 4, oy + 4, 24, "", o.enabled ? 1 : .35); tx += 26; }
				const std::string t = o.text.empty() ? std::to_string(o.value) : this->Say(o.text);
				this->pen.Text(this->pen.Cut(t, ox + each - 8 - tx, 16, true), tx, oy + 16, 16, InkOf(skin), true);
			}
			if (files) bx += give("Open the folder", "Load", Hit::READY, bx, foot, Skin::Button, true);
			give("Cancel", "", Hit::CANCEL, bx, foot, Skin::Button, true);
			break;
		case Need::Text: {
			this->pen.Skin(Skin::Field, ax + 16, y, aw - 32, 36);
			/* The end of a long text is what counts. */
			std::string t = this->look.typed;
			while (!t.empty() && this->pen.Wide(t, 17) > aw - 60) { t.erase(0, 1); while (!t.empty() && (uint8_t(t[0]) & 0xC0) == 0x80) t.erase(0, 1); }
			const double used = this->pen.Text(t, ax + 26, y + 18, 17);
			if (this->look.caret) this->pen.Rule(ax + 27 + used, y + 9, 2, 18, Ink::Ink);
			bx += give("Ready", "Check", Hit::READY, bx, foot, Skin::Main, !in.filled || !this->look.typed.empty());
			give("Cancel", "", Hit::CANCEL, bx, foot, Skin::Button, true);
			break;
		}
		case Need::Number: {
			give("", "Minus", Hit::LESS, ax + 16, y, Skin::Button, this->look.number > in.least, 40);
			give("", "Plus", Hit::MORE, ax + aw - 56, y, Skin::Button, this->look.number < in.most, 40);
			this->pen.Skin(Skin::Field, ax + 64, y, aw - 128, 36);
			this->pen.Text(this->Say(rvui::TextOf(in, this->look.number)), ax + aw / 2, y + 17, 19, Ink::Ink, true, 'm');
			bx += give("Ready", "Check", Hit::READY, bx, foot, Skin::Main, true);
			give("Cancel", "", Hit::CANCEL, bx, foot, Skin::Button, true);
			break;
		}
		case Need::Sure:
			bx += give("Yes", "Check", Hit::READY, bx, foot, b.shape == Shape::Danger ? Skin::Danger : Skin::Main, true);
			give("No", "", Hit::CANCEL, bx, foot, Skin::Button, true);
			break;
		case Need::Key:
			this->pen.Text(this->Say("Press the key, alone or with Ctrl, Shift or Alt"), ax + 16, y + 11, 16, Ink::Soft);
			give("Cancel", "", Hit::CANCEL, bx, foot, Skin::Button, true);
			break;
		case Need::File:
			this->pen.Text(this->Say("There is no such file in the folder yet"), ax + 16, y + 11, 16, Ink::Soft);
			bx += give("Open the folder", "Load", Hit::READY, bx, foot, Skin::Main, true);
			give("Cancel", "", Hit::CANCEL, bx, foot, Skin::Button, true);
			break;
		default:
			give("Cancel", "", Hit::CANCEL, bx, foot, Skin::Button, true);
			break;
	}
}

/** Layers, and in each layer: grounds first, texts last. So the game draws few pieces, and nothing lies over a text. */
void Sort(Page &page)
{
	std::stable_sort(page.items.begin(), page.items.end(), [](const Element &a, const Element &b) { return a.layer != b.layer ? a.layer < b.layer : (a.kind > K::Rule || b.kind > K::Rule) && std::max(a.kind, K::Rule) < std::max(b.kind, K::Rule); });
}

} // namespace

/* ---------------------------------------------------------------- For the game */

double WideOf(Window window)
{
	switch (window) {
		case Window::NewGame: return 1180;
		case Window::History: return 1040;
		case Window::Medals: case Window::Credits: return 980;
		case Window::Fleet: case Window::Groups: return 900;
		case Window::Subsidies: return 940;
		case Window::Shed: case Window::League: case Window::Graphs: return 860;
		case Window::Stations: case Window::Towns: case Window::Industries: case Window::NewIndustry: return 820;
		case Window::AddOrders: return 460;
		case Window::Music: return 440;
		case Window::Advice: return 480;
		case Window::Help: return 760;
		case Window::PlaceDepot: case Window::PlaceStation: case Window::PlaceStop: case Window::PlaceSignals: case Window::PlaceDock: case Window::PlaceAirport: case Window::Mould: case Window::Draw: case Window::PlaceHead: case Window::PlaceIndustry: case Window::PlaceTown: return 460;
		case Window::Beside: case Window::Airfield: return 620;
		default: return IsTool(window) ? 520 : 720;
	}
}

double WideOf(Window window, const Sheet &sheet) { return sheet.row ? 4000 : WideOf(window) + (sheet.pages.empty() ? 0 : PAGES); }

static void DrawMedal(Pen &pen, const char *icon, int level, double middle, double top, int32_t accent)
{
	const double disc = rv::art::MEDAL;
	if (level) for (const int band : {-1, 0, 1}) { Element &e = pen.Add(K::Rule, middle - 5 + band * 10, top, 10, 26); if (band) { e.ink = Ink::Paint; e.paint = accent; } else { e.ink = Ink::Exact; e.rgb = 0xF6EAD0; } }
	pen.Skin(static_cast<Skin>(int(Skin::Coin) + level), middle - disc / 2, top + 14, disc, disc);
	pen.Icon(icon, middle - 18, top + 28, 36, "", level ? 1 : .32, accent);
}
Page MedalPage(const MedalNote &note, const PageLook &look, Kit &kit)
{
	Page page;
	Pen pen(page, look, kit);
	const std::string name = pen.Say(note.name), head = pen.Say("Achievement"), step = pen.Say(note.level == 3 ? "Gold" : note.level == 2 ? "Silver" : "Bronze");
	page.wide = 112 + std::max({pen.Wide(name, 24, SIGNS), pen.Wide(head, 15), pen.Wide(step, 15, true), 150.0}) + 26; page.high = page.bottom = 96;
	pen.Skin(Skin::Window, 0, 0, page.wide, page.high);
	DrawMedal(pen, note.icon, note.level, 56, 8, pen.PaintOf(look.own));
	pen.Text(head, 112, 22, 15, Ink::Soft);
	pen.Text(name, 112, 47, 24, Ink::Ink, SIGNS);
	pen.Text(step, 112, 74, 15, Ink::Gold, true);
	return page;
}

rv::art::GraphArt GraphOf(const Part &p, const PageLook &look)
{
	rv::art::GraphArt g;
	g.bars = p.bars;
	for (size_t i = 0; i < p.lines.size() && i < 8; i++) {
		const Line &l = p.lines[i];
		rv::art::GraphArt::Line line;
		line.values = l.values;
		/* Only the number of the paint. paint.h makes a colour of it, since nothing here knows colours. */
		const int32_t paint = l.colour >= 0 ? l.colour % 16 : l.company ? (look.paint ? look.paint(l.company) : l.company - 1) : l.tone == Tone::Good ? 11 : l.tone == Tone::Bad ? 1 : l.tone == Tone::Warning ? 3 : int32_t(i * 2 % 16);
		line.colour = {double(paint), 0, 0};
		g.lines.push_back(std::move(line));
		if (l.picked) g.chosen = int(i);
	}
	return g;
}

Page Lay(const Sheet &sheet, const PageLook &wanted, Kit &kit)
{
	PageLook look = wanted;
	if (look.wide <= 0) look.wide = 720;
	Page page;
	Writer(sheet, look, kit, page).Work();
	Sort(page);
	return page;
}

Page TipPage(const std::string &text, const PageLook &look, Kit &kit)
{
	Page page;
	Pen pen(page, look, kit);
	double wide = 0, y = 10;
	std::vector<std::string> lines = pen.Wrap(text, 380, 15);
	for (const std::string &l : lines) wide = std::max(wide, pen.Wide(l, 15));
	page.wide = wide + 24; page.high = 14 + double(lines.size()) * 20 + 4;
	pen.Skin(Skin::Tip, 0, 0, page.wide, page.high);
	for (const std::string &l : lines) { pen.Text(l, 12, y + 8, 15, Ink::OnTip); y += 20; }
	page.top = 0; page.bottom = page.high;
	Sort(page);
	return page;
}

Page NotePage(const Preview &preview, const PageLook &look, Kit &kit)
{
	Page page;
	if (!preview.shown) return page;
	Pen pen(page, look, kit);
	const Part panel = preview.Panel();
	const double most = 340;
	double names = 0, texts = 0;
	struct Said { std::string name; std::vector<std::string> lines; const Cell *cell; };
	std::vector<Said> all;
	for (const Row &r : panel.rows) {
		if (r.cells.size() < 2) continue;
		Said s{pen.Say(r.cells[0].text), pen.Wrap(pen.Say(r.cells[1].text), most, 16, true), &r.cells[1]};
		if (!s.name.empty()) names = std::max(names, pen.Wide(s.name) + 16);
		all.push_back(std::move(s));
	}
	for (const Said &s : all) for (const std::string &l : s.lines) texts = std::max(texts, (s.name.empty() ? 0 : names) + (*s.cell->icon ? 28 : 0) + pen.Wide(l, 16, true));
	const std::string title = pen.Say(panel.title);
	page.wide = std::max(texts, pen.Wide(title, 17, true)) + 28;
	double y = 10;
	if (!title.empty()) { pen.Text(title, 14, y + 11, 17, Ink::Ink, true); y += 27; }
	for (const Said &s : all) {
		pen.Text(s.name, 14, y + 10, 16, Ink::Soft);
		const Ink ink = s.cell->tone == Tone::Bad ? Ink::Bad : s.cell->tone == Tone::Good ? Ink::Good : s.cell->tone == Tone::Warning ? Ink::Gold : s.cell->tone == Tone::Dim ? Ink::Soft : Ink::Ink;
		if (*s.cell->icon) pen.Icon(s.cell->icon, 14 + (s.name.empty() ? 0 : names), y - 2, 24);
		for (const std::string &l : s.lines) { pen.Text(l, 14 + (s.name.empty() ? 0 : names) + (*s.cell->icon ? 28 : 0), y + 10, 16, ink, true); y += 22; }
	}
	page.high = y + 10; page.bottom = page.high;
	Element frame; frame.kind = K::Skin; frame.skin = Skin::Window; frame.w = page.wide; frame.h = page.high;
	page.items.insert(page.items.begin(), frame);
	/* Red words are not enough: a stripe at the side says from the corner of the eye that it can't be done. */
	if (!preview.problem.empty()) { Element stripe; stripe.kind = K::Rule; stripe.ink = Ink::Bad; stripe.x = 2; stripe.y = 12; stripe.w = 5; stripe.h = page.high - 24; page.items.insert(page.items.begin() + 1, stripe); }
	Sort(page);
	return page;
}

Page AskPage(const Button &b, int corners, const PageLook &look, Kit &kit)
{
	Page page;
	Pen pen(page, look, kit);
	const Input &in = b.input;
	std::string question = pen.Say(in.question.empty() ? b.tip : in.question);
	if (in.need == Need::Area) question += "   (" + std::to_string(corners) + ")";
	const std::string cancel = pen.Say("Cancel");
	const int count = std::min(int(in.options.size()), 12);
	page.wide = std::max(pen.Wide(question, 18, true) + pen.Wide(cancel, 16, true) + 100, count ? 620.0 : 420.0);
	page.high = 58 + (count ? 30 + (count + 2) / 3 * 40 : 0);
	page.bottom = page.high;
	pen.Listen(W::Window, 0, 0, page.wide, page.high);
	pen.Skin(Skin::Window, 0, 0, page.wide, page.high);
	pen.Icon("Place", 12, 14, 30);
	pen.Text(question, 50, 28, 18, Ink::Ink, true);
	auto give = [&](const std::string &t, int32_t code, double x, double y, Skin skin, bool enabled, double wide) {
		Hit &hit = pen.Listen(W::Give, x, y, wide, 34);
		hit.give = code; hit.enabled = enabled;
		pen.Press(pen.Cut(t, wide - 20, 16, true), x, y, "", skin, enabled, 34, wide);
	};
	const double cw = pen.Wide(cancel, 16, true) + 28;
	give(cancel, Hit::CANCEL, page.wide - cw - 12, 12, Skin::Button, true, cw);
	if (count) pen.Text(pen.Say("Click on the map, or choose:"), 16, 68, 15, Ink::Soft);
	const double each = (page.wide - 32 - 12) / 3;
	for (int i = 0; i < count; i++) { const Option &o = in.options[size_t(i)]; give(o.text.empty() ? std::to_string(o.value) : pen.Say(o.text), i, 16 + i % 3 * (each + 6), 84 + i / 3 * 40, o.now ? Skin::ButtonOn : Skin::Button, o.enabled, each); }
	Sort(page);
	return page;
}

Page HandyPage(const Sheet &tool, const PageLook &look, Kit &kit)
{
	constexpr double TALL = 42, KEY = 18, EDGE = 8, GAP = 6;
	Page page;
	Pen pen(page, look, kit);
	struct One { const Button *button; std::string text; double wide; };
	std::vector<One> all;
	page.wide = 2 * EDGE - GAP;
	for (const Part &p : tool.parts) for (const Button &b : p.buttons) if (b.handy && b.enabled) {
		One one{&b, pen.Say(b.text), 0};
		one.wide = TALL + 2 + pen.Wide(one.text, 16, true) + 12;
		page.wide += one.wide + GAP;
		all.push_back(std::move(one));
	}
	if (all.empty()) { page.wide = 0; return page; }
	page.high = page.bottom = 2 * EDGE + TALL + KEY;
	pen.Listen(W::Window, 0, 0, page.wide, page.high);
	pen.Skin(Skin::Window, 0, 0, page.wide, page.high);
	double x = EDGE;
	for (const One &one : all) {
		const Button &b = *one.button;
		Hit &hit = pen.Listen(W::Button, x, EDGE, one.wide, TALL + KEY);
		hit.button = &b; hit.id = b.id; hit.tip = pen.Say(b.tip);
		pen.Press(one.text, x, EDGE, b.icon, b.pressed ? Skin::ButtonOn : Skin::Button, true, TALL, one.wide);
		if (!b.key.empty()) pen.Text(b.key, x + one.wide / 2, EDGE + TALL + KEY / 2 + 2, 13, Ink::Soft, false, 'm');
		x += one.wide + GAP;
	}
	Sort(page);
	return page;
}

Page StripPage(const NextStep &step, const PageLook &look, Kit &kit)
{
	Page page;
	if (step.text.empty()) return page;
	Pen pen(page, look, kit);
	const std::vector<std::string> lines = pen.Wrap(pen.Say(step.text), 640, 17);
	double wide = 0;
	for (const std::string &l : lines) wide = std::max(wide, pen.Wide(l, 17));
	/* To the light on the land, which can be far away, or to the next lesson. */
	const bool more = step.at || (step.done && step.lesson != Lesson::None);
	page.wide = 56 + wide + (more ? 88 : 52); page.high = std::max(50.0, 24 + double(lines.size()) * 23); page.bottom = page.high;
	pen.Listen(W::Window, 0, 0, page.wide, page.high);
	pen.Skin(Skin::Window, 0, 0, page.wide, page.high);
	pen.Icon(step.icon, 14, page.high / 2 - 15, 30);
	double y = page.high / 2 - double(lines.size() - 1) * 11.5;
	for (const std::string &l : lines) { pen.Text(l, 56, y, 17); y += 23; }
	const double x = page.wide - 40, top = page.high / 2 - 15;
	if (more) {
		pen.Listen(W::Act, x - 36, top, 30, 30).tip = pen.Say(step.at ? "Look there" : "All lessons");
		if (pen.Hovers()) pen.Skin(Skin::ButtonOver, x - 36, top, 30, 30);
		pen.Icon(step.at ? "Place" : "Next", x - 34, top + 2, 26);
	}
	pen.Listen(W::Close, x, top, 30, 30).tip = pen.Say(step.lesson != Lesson::None ? "End this lesson. You can go on playing here" : "Without this help. Your choices has a switch that brings it back");
	if (pen.Hovers()) pen.Skin(Skin::ButtonOver, x, top, 30, 30);
	pen.Icon("Close", x + 2, top + 2, 26);
	Sort(page);
	return page;
}

int Page::At(double x, double y) const
{
	for (size_t i = this->hits.size(); i-- > 0;) {
		const Hit &h = this->hits[i];
		const double hy = h.body ? h.y - this->scroll : h.y;
		if (h.body && (y < this->top || y > this->bottom)) continue;
		if (x >= h.x && x < h.x + h.w && y >= hy && y < hy + h.h) return int(i);
	}
	return -1;
}
int64_t Page::SlideTo(const Hit &hit, double x) const
{
	if (!hit.button) return 0;
	const Input &in = hit.button->input;
	const double from = hit.x + (*hit.button->icon ? hit.h + 2 : 12), wide = hit.x + hit.w - 12 - from, part = std::clamp((x - from) / std::max(1.0, wide), 0.0, 1.0);
	const int64_t step = std::max<int64_t>(1, in.step), steps = std::llround(part * double(in.most - in.least) / double(step));
	return std::min(in.most, in.least + steps * step);
}
double Page::PanTo(const Hit &hit, double y) const { return std::clamp((y - hit.y) / std::max(1.0, hit.h), 0.0, 1.0) * this->most; }

} // namespace rvui
