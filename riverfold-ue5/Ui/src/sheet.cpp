// Riverfold: what all windows have in common.
#include "rvui/sheet.h"
#include "rv/safe.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace rvui {

std::string Cash(int64_t cents) { return rv::Dollars(cents); }
std::string Count(int64_t number)
{
	std::string s = std::to_string(number < 0 ? -number : number);
	for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(size_t(i), ",");
	return number < 0 ? "-" + s : s;
}
std::string Percent(double share) { return std::to_string(std::lround(share * 100)) + "%"; }
std::string Date(int32_t day)
{
	static const char *const MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
	const rv::Date d = rv::DateOf(day);
	return std::to_string(d.day) + " " + MONTHS[std::clamp(d.month, 1, 12) - 1] + " " + std::to_string(d.year);
}
std::string Clock(int64_t ticks)
{
	const int64_t s = std::llround(double(std::abs(ticks)) * rv::World::STEP);
	const std::string rest = std::to_string(s % 60);
	return (ticks < 0 && s ? "-" : "") + std::to_string(s / 60) + (rest.size() < 2 ? ":0" : ":") + rest;
}
/** Only the letters A to Z: the rest of UTF-8 stays as it is. */
std::string CargoText(int64_t much, rv::Cargo c) { return Count(much) + " " + (*rv::SpecOf(c).unit ? std::string(rv::SpecOf(c).unit) + " " : "") + rv::SpecOf(c).name; }
std::string Lower(const std::string &text) { std::string s = text; for (char &c : s) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a'); return s; }
bool Found(const std::string &text, const std::string &find) { return find.empty() || Lower(text).find(Lower(find)) != std::string::npos; }

const char *IconOf(rv::Cargo cargo)
{
	static const char *const NAMES[] = {"People", "Mail", "Coal", "IronOre", "Stone", "Wood", "Grain", "Animals", "Fish", "Oil", "Steel", "Planks", "Fuel", "Chemicals", "Food", "Goods", "Valuables",
		"Paper", "Gold", "Fruit", "CopperOre", "Copper", "Rubber", "Gems", "Water", "Buttons", "Yarn", "PaintCans", "Moonberries", "Kites", "Plush", "Jam"};
	static_assert(sizeof(NAMES) / sizeof(*NAMES) == size_t(rv::Cargo::COUNT));
	if (cargo == rv::NOTHING) return "";
	return size_t(cargo) < size_t(rv::Cargo::COUNT) ? NAMES[size_t(cargo)] : "Goods";
}

std::string NameOf(rv::Cargo cargo) { std::string s = cargo == rv::NOTHING ? "" : rv::SpecOf(cargo).name; if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = char(s[0] - 32); return s; }

Cell Say(std::string text, Tone tone) { Cell c; c.text = std::move(text); c.tone = tone; return c; }
Cell Number(double number, Measure measure, Tone tone)
{
	Cell c;
	c.number = number; c.measure = measure; c.tone = tone;
	const int64_t whole = std::llround(number);
	switch (measure) {
		case Measure::Money: c.text = Cash(whole); break;
		case Measure::Percent: c.text = Percent(number); break;
		case Measure::Speed: c.text = Count(whole) + " km/h"; break;
		case Measure::Metres: c.text = std::abs(number) < 9999.5 ? Count(whole) + " m" : Count(std::llround(number / 1000)) + " km"; break;
		case Measure::Tonnes: c.text = Count(whole) + " t"; break;
		case Measure::Days: c.text = Count(whole) + (whole == 1 ? " day" : " days"); break;
		case Measure::Years: c.text = Count(whole) + (whole == 1 ? " year" : " years"); break;
		case Measure::Seconds: c.text = Clock(std::llround(number / rv::World::STEP)); break;
		default: c.text = Count(whole);
	}
	return c;
}
Row Fact(std::string what, Cell much) { Row r; r.cells.push_back(Say(std::move(what), Tone::Dim)); r.cells.push_back(std::move(much)); return r; }
Row Sentence(std::string text, Tone tone) { Row r; r.cells.push_back(Say(std::move(text), tone)); return r; }

Button Press(int32_t id, const char *icon, std::string text, std::string tip, Act act)
{
	Button b;
	b.id = id; b.icon = icon; b.text = std::move(text); b.tip = std::move(tip); b.act = std::move(act);
	return b;
}
Button Press(int32_t id, const char *icon, std::string text, std::string tip, Input input, rv::SafeFunction<Act(const Given &)> then)
{
	Button b = Press(id, icon, std::move(text), std::move(tip), Act{});
	b.input = std::move(input); b.then = std::move(then);
	return b;
}
Button &Grey(Button &button, const std::string &why) { if (!why.empty() && button.enabled) { button.enabled = false; button.why = why; } return button; }
Act Send(const Ask &, std::vector<rv::Command> commands, std::string done) { Act a; a.commands = std::move(commands); a.done = std::move(done); return a; }
Act Go(Ask ask) { Act a; a.go = std::move(ask); return a; }

void Choose(std::vector<Item> &items, const Ask &ask, bool down, Part &part)
{
	const int32_t count = std::clamp(ask.count, 1, 500), total = int32_t(items.size());
	part.total = total;
	part.from = std::clamp(ask.from, 0, std::max(0, total - count));
	const size_t end = size_t(std::min(total, part.from + count));
	auto before = [&](const Item &a, const Item &b) {
		if (a.number != b.number) return down ? a.number > b.number : a.number < b.number;
		if (const int c = a.text.compare(b.text)) return down ? c > 0 : c < 0;
		return a.key < b.key;
	};
	std::partial_sort(items.begin(), items.begin() + std::ptrdiff_t(end), items.end(), before);
	items.resize(end);
	items.erase(items.begin(), items.begin() + part.from);
}
Column Title(const Ask &ask, int32_t id, std::string title, std::string widest, bool right, bool grows, std::string tip)
{
	Column c;
	c.id = id; c.title = std::move(title); c.widest = std::move(widest); c.right = right; c.grows = grows; c.tip = std::move(tip);
	if (!id) return c;
	if (ask.sort == id) c.sorted = ask.down ? -1 : 1;
	Ask then = ask;
	/* Numbers begin with the highest: that is what one wants to know. */
	then.sort = id; then.from = 0; then.down = ask.sort == id ? !ask.down : right;
	c.act = Go(then);
	return c;
}
Button Choice(int32_t id, const Ask &ask, size_t filter, const char *icon, std::string text, std::string tip, std::vector<Option> options)
{
	Input in;
	in.need = Need::Pick; in.question = tip; in.options = std::move(options);
	std::string shown = std::move(text);
	for (Option &o : in.options) { o.now = o.value == ask.Filter(filter); if (o.now && o.value) shown = o.text; }
	Button b = Press(id, icon, std::move(shown), std::move(tip), std::move(in), [ask, filter](const Given &g) { return Go(ask.With(filter, int32_t(g.number))); });
	b.pressed = ask.Filter(filter) != 0;
	return b;
}
Button Search(int32_t id, const Ask &ask, const std::string &what)
{
	Input in;
	in.need = Need::Text; in.question = "Show only names with these letters"; in.text = ask.find;
	Button b = Press(id, "Search", ask.find.empty() ? "" : ask.find, "Search for " + what, in, [ask](const Given &g) { Ask then = ask; then.find = g.text; then.from = 0; return Go(then); });
	b.pressed = !ask.find.empty(); b.shape = Shape::Field;
	return b;
}
bool Picked(const Ask &ask, uint64_t key) { return std::binary_search(ask.picked.begin(), ask.picked.end(), key); }
Ask Pick(Ask ask, uint64_t key)
{
	auto i = std::lower_bound(ask.picked.begin(), ask.picked.end(), key);
	if (i != ask.picked.end() && *i == key) ask.picked.erase(i); else ask.picked.insert(i, key);
	return ask;
}

/* ---------------------------------------------------------------- The stamp: of everything that can be seen, or that a click needs */

namespace {
struct Mix {
	uint64_t h = 1469598103934665603ull;
	void Put(uint64_t v) { this->h = (this->h ^ v) * 1099511628211ull; this->h ^= this->h >> 29; }
	void Put(double v) { uint64_t n; std::memcpy(&n, &v, 8); this->Put(n); }
	void Put(const std::string &s) { this->Put(uint64_t(s.size())); this->Bytes(s.data(), s.size()); }
	void Put(const char *s) { this->Bytes(s, std::strlen(s)); }
	void Bytes(const char *s, size_t n) { for (; n >= 8; s += 8, n -= 8) { uint64_t v; std::memcpy(&v, s, 8); this->Put(v); } uint64_t v = n; for (; n; s++, n--) v = v << 8 | uint8_t(*s); this->Put(v); }
	void Put(const Ask &a)
	{
		for (uint64_t v : {uint64_t(a.window), uint64_t(a.company), uint64_t(a.player), uint64_t(a.about), uint64_t(a.other), uint64_t(a.kind), uint64_t(a.tab), uint64_t(a.from), uint64_t(a.count), uint64_t(a.sort), uint64_t(a.down), uint64_t(a.filter.size()), uint64_t(a.picked.size()), uint64_t(!a.host)}) this->Put(v);
		this->Put(a.find);
		for (int32_t f : a.filter) this->Put(uint64_t(f));
		for (uint64_t p : a.picked) this->Put(p);
	}
	void Put(const Act &a)
	{
		this->Put(uint64_t(a.commands.size())); this->Put(uint64_t(a.about_new) | uint64_t(a.close) << 1 | uint64_t(a.go.has_value()) << 2 | uint64_t(a.look.has_value()) << 3 | uint64_t(a.keep.has_value()) << 4 | uint64_t(a.taste.has_value()) << 5 | uint64_t(a.next_song) << 6 | uint64_t(a.shoot.has_value()) << 7 | uint64_t(a.last_song) << 8 | uint64_t(a.pause_song.has_value()) << 9 | uint64_t(a.pause_song.value_or(false)) << 10);
		for (const rv::Command &c : a.commands) this->Put(uint64_t(c.what.index()));
		if (a.go) this->Put(*a.go);
		if (a.start_at) this->Put(uint64_t(*a.start_at) + 1);
		if (a.look) this->Put(uint64_t(a.look->follow)); // Not the place: that changes all the time for a vehicle, and is not to be seen.
	}
	void Put(const std::optional<Act> &a) { this->Put(uint64_t(a.has_value())); if (a) this->Put(*a); }
	void Put(const Button &b)
	{
		this->Put(uint64_t(b.id)); this->Put(b.icon); this->Put(b.badge); this->Put(b.text); this->Put(b.tip); this->Put(b.why); this->Put(b.picture); this->Put(b.key);
		this->Put(uint64_t(b.enabled) | uint64_t(b.pressed) << 1 | uint64_t(b.shape) << 2); this->Put(b.act);
		const Input &i = b.input;
		this->Put(uint64_t(i.need)); this->Put(i.question); this->Put(i.text);
		for (int64_t v : {i.number, i.least, i.most, i.step, int64_t(i.measure), int64_t(i.options.size())}) this->Put(uint64_t(v));
		for (const Option &o : i.options) { this->Put(uint64_t(o.value)); this->Put(o.icon); this->Put(o.text); this->Put(o.why); this->Put(uint64_t(o.enabled) | uint64_t(o.now) << 1); }
	}
	void Put(const Cell &c)
	{
		this->Put(c.text); this->Put(c.icon); this->Put(c.tip); this->Put(c.key);
		this->Put(uint64_t(c.tone) | uint64_t(c.company) << 8 | uint64_t(c.picked) << 16 | uint64_t(c.gap) << 17 | uint64_t(c.picture) << 18 | uint64_t(uint32_t(c.length)) << 24); this->Put(uint64_t(int64_t(c.colour)));
		if (c.face) for (uint64_t v : c.face->parts) this->Put(v);
		if (c.face) for (uint64_t v : c.face->colours) this->Put(v);
		if (c.ride) this->Put(uint64_t(c.ride->kind) | uint64_t(c.ride->toy) << 8 | uint64_t(c.ride->colours[0]) << 16 | uint64_t(c.ride->colours[1]) << 24 | uint64_t(uint32_t(c.ride->model)) << 32);
		this->Put(uint64_t(int64_t(std::floor(c.share * 100)))); this->Put(c.act);
	}
	void Put(const Row &r) { this->Put(r.key); this->Put(uint64_t(r.picked) | uint64_t(r.depth) << 1); for (const Cell &c : r.cells) this->Put(c); for (const Button &b : r.buttons) this->Put(b); this->Put(r.act); }
};
}
uint64_t DigestOf(const Sheet &s)
{
	Mix m;
	m.Put(s.title); m.Put(s.icon); m.Put(uint64_t(s.company) | uint64_t(s.gone) << 8 | uint64_t(s.row) << 9); m.Put(uint64_t(s.from));
	if (s.back) m.Put(*s.back);
	if (s.help) m.Put(*s.help);
	for (const Button &b : s.pages) m.Put(b);
	for (const Part &p : s.parts) {
		m.Put(uint64_t(p.kind)); m.Put(p.title); m.Put(p.empty); m.Put(p.picture); m.Put(uint64_t(p.from)); m.Put(uint64_t(p.total)); m.Put(uint64_t(p.measure) | uint64_t(p.bars) << 8);
		if (p.kind == Part::Kind::View || p.kind == Part::Kind::Book) { m.Put(uint64_t(p.faded)); m.Put(uint64_t(p.subject.kind) | uint64_t(p.subject.id) << 8 | uint64_t(p.way) << 40); m.Put(p.subject.p.x); m.Put(p.subject.p.y); m.Put(p.subject.far); }
		m.Put(uint64_t(p.side));
		if (p.image) m.Put(p.image->key);
		for (const MapLabel &k : p.marks) { m.Put(k.x); m.Put(k.y); m.Put(k.text); }
		for (const Column &c : p.columns) { m.Put(uint64_t(c.id)); m.Put(c.title); m.Put(uint64_t(c.sorted)); }
		for (const Row &r : p.rows) m.Put(r);
		for (const Button &b : p.buttons) m.Put(b);
		for (const Line &l : p.lines) { m.Put(l.name); m.Put(uint64_t(l.tone) | uint64_t(l.company) << 8 | uint64_t(l.picked) << 16 | uint64_t(l.colour + 1) << 17); for (double v : l.values) m.Put(v); }
		for (const std::string &a : p.along) m.Put(a);
	}
	return m.h;
}

/* ---------------------------------------------------------------- As text for tools */

namespace {
struct Text {
	std::string out;
	bool first = true;
	void Quote(const std::string &s)
	{
		static const char *const HEX = "0123456789abcdef";
		this->out += '"';
		for (char c : s) { if (c == '"' || c == '\\') (this->out += '\\') += c; else if (uint8_t(c) < 32) ((this->out += "\\u00") += HEX[c >> 4 & 15]) += HEX[c & 15]; else this->out += c; }
		this->out += '"';
	}
	void Name(const char *n) { if (!this->first) this->out += ','; this->first = false; if (n) { this->Quote(n); this->out += ':'; } }
	void Put(const char *n, const std::string &s) { if (!s.empty()) { this->Name(n); this->Quote(s); } }
	void Put(const char *n, const char *s) { this->Put(n, std::string(s)); }
	void Put(const char *n, double v) { this->Name(n); if (!std::isfinite(v)) { this->out += "null"; return; } char t[40]; std::snprintf(t, sizeof t, "%.10g", v); this->out += t; }
	void Yes(const char *n, bool v) { if (v) { this->Name(n); this->out += "true"; } }
	template <class F> void Object(const char *n, F &&f) { this->Name(n); this->out += '{'; this->first = true; f(); this->out += '}'; this->first = false; }
	template <class L, class F> void List(const char *n, const L &list, F &&f) { if (list.empty()) return; this->Name(n); this->out += '['; this->first = true; for (const auto &x : list) f(x); this->out += ']'; this->first = false; }
	void One(const Button &b)
	{
		static const char *const SHAPES[] = {"normal", "main", "danger", "tab", "slider", "arrows", "field"}, *const NEEDS[] = {"nothing", "text", "number", "pick", "sure", "place", "vehicle", "station", "area", "key", "file"};
		static_assert(std::size(NEEDS) == size_t(Need::COUNT));
		this->Object(nullptr, [&] {
			this->Put("id", b.id); this->Put("icon", b.icon); this->Put("badge", b.badge); this->Put("text", b.text); this->Put("tip", b.tip); this->Put("why", b.why); this->Put("picture", b.picture); this->Put("key", b.key); this->Yes("off", !b.enabled); this->Yes("pressed", b.pressed);
			if (b.shape != Shape::Normal) this->Put("shape", SHAPES[size_t(b.shape)]);
			if (b.input.need == Need::Nothing) return;
			this->Object("input", [&] {
				const Input &i = b.input;
				this->Put("need", NEEDS[size_t(i.need)]); this->Put("question", i.question); this->Put("text", i.text);
				if (i.need == Need::Number) { this->Put("number", double(i.number)); this->Put("least", double(i.least)); this->Put("most", double(i.most)); this->Put("step", double(i.step)); this->Put("measure", double(i.measure)); }
				this->List("options", i.options, [&](const Option &o) { this->Object(nullptr, [&] { this->Put("value", double(o.value)); this->Put("icon", o.icon); this->Put("text", o.text); this->Put("why", o.why); this->Yes("off", !o.enabled); this->Yes("now", o.now); if (o.colour >= 0) this->Put("colour", o.colour); }); });
			});
		});
	}
	void One(const Row &r)
	{
		static const char *const TONES[] = {"normal", "dim", "title", "good", "bad", "warning", "company"};
		this->Object(nullptr, [&] {
			this->Put("key", std::to_string(r.key)); this->Yes("picked", r.picked); this->Yes("click", r.act.has_value()); if (r.depth) this->Put("depth", r.depth);
			this->List("cells", r.cells, [&](const Cell &c) { this->Object(nullptr, [&] {
				this->Put("text", c.text); this->Put("icon", c.icon); this->Put("tip", c.tip);
				if (c.tone != Tone::Normal) this->Put("tone", TONES[size_t(c.tone)]);
				if (c.company) this->Put("company", c.company);
				if (c.colour >= 0) this->Put("colour", c.colour);
				if (c.measure != Measure::None) this->Put("number", c.number);
				if (c.share >= 0) this->Put("share", c.share);
				if (c.length) this->Put("length", c.length);
				this->Yes("right", c.measure != Measure::None); this->Yes("picked", c.picked); this->Yes("gap", c.gap); this->Yes("picture", c.picture); this->Yes("click", c.act.has_value()); this->Yes("pin", c.act && c.act->look);
				if (c.face) { this->List("face", c.face->parts, [&](uint8_t v) { this->Put(nullptr, double(v)); }); this->List("colours", c.face->colours, [&](uint8_t v) { this->Put(nullptr, double(v)); }); }
				if (c.ride) { this->Put("ride", double(c.ride->model)); this->Put("kind", double(c.ride->kind)); this->List("colours", c.ride->colours, [&](uint8_t v) { this->Put(nullptr, double(v)); }); }
			}); });
			this->List("buttons", r.buttons, [&](const Button &b) { this->One(b); });
		});
	}
};
}
std::string Json(const Sheet &s)
{
	static const char *const KINDS[] = {"text", "facts", "buttons", "table", "strip", "graph", "view"}, *const TONES[] = {"normal", "dim", "title", "good", "bad", "warning", "company"};
	Text t;
	t.Object(nullptr, [&] {
		t.Put("title", s.title); t.Put("icon", s.icon); t.Put("company", s.company); t.Yes("gone", s.gone); t.Yes("row", s.row); t.Yes("back", s.back.has_value());
		t.List("pages", s.pages, [&](const Button &b) { t.One(b); });
		t.List("parts", s.parts, [&](const Part &p) { t.Object(nullptr, [&] {
			t.Put("kind", KINDS[size_t(p.kind)]); t.Put("title", p.title); t.Put("empty", p.empty);
			t.List("buttons", p.buttons, [&](const Button &b) { t.One(b); });
			t.List("columns", p.columns, [&](const Column &c) { t.Object(nullptr, [&] { t.Put("title", c.title); t.Put("tip", c.tip); t.Put("widest", c.widest); t.Yes("grows", c.grows); t.Yes("right", c.right); t.Yes("click", c.act.has_value()); if (c.sorted) t.Put("sorted", c.sorted); }); });
			t.List("rows", p.rows, [&](const Row &r) { t.One(r); });
			if (p.kind == Part::Kind::Table) { t.Put("from", p.from); t.Put("total", p.total); }
			t.List("lines", p.lines, [&](const Line &l) { t.Object(nullptr, [&] { t.Put("name", l.name); t.Put("tone", TONES[size_t(l.tone)]); if (l.company) t.Put("company", l.company); t.Yes("picked", l.picked); if (l.colour >= 0) t.Put("colour", l.colour); t.List("values", l.values, [&](double v) { t.Put(nullptr, v); }); }); });
			if (p.kind == Part::Kind::Graph) { if (!p.along.empty()) { t.Name("along"); t.out += '['; t.first = true; for (const std::string &a : p.along) { t.Name(nullptr); t.Quote(a); } t.out += ']'; t.first = false; } t.Put("measure", double(p.measure)); t.Yes("bars", p.bars); }
		}); });
	});
	return t.out;
}

} // namespace rvui
