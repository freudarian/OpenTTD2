// Riverfold: finished English texts in the units, the money and the dates that the player likes.
#include "rvui/style.h"
#include "rvui/likes.h"
#include "rvui/tools.h"
#include "rv/safe.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>

namespace rvui {

namespace {

constexpr double FOOT = 3.280839895, MILE = 0.6213711922, MOST = 1e15;

bool Digit(char c) { return c >= '0' && c <= '9'; }
/** Belongs to a word or to a letter outside A to Z. */
bool Letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || uint8_t(c) >= 128 || c == '_'; }

struct Figure { size_t end = 0; double value = 0; std::string whole, part; bool grouped = false, plain = false; }; ///< Plain: leave it, such as 192.168.1.2.
Figure FigureAt(const std::string &t, size_t at)
{
	Figure f;
	size_t i = at;
	while (i < t.size() && Digit(t[i])) f.whole += t[i++];
	auto three = [&](size_t p) { return p + 3 < t.size() && Digit(t[p + 1]) && Digit(t[p + 2]) && Digit(t[p + 3]) && (p + 4 >= t.size() || !Digit(t[p + 4])); };
	if (f.whole.size() <= 3) while (i < t.size() && t[i] == ',' && three(i)) { f.whole += rv::Cut(t, i + 1, 3); i += 4; f.grouped = true; }
	if (i + 1 < t.size() && t[i] == '.' && Digit(t[i + 1])) {
		size_t k = i + 1;
		while (k < t.size() && Digit(t[k])) f.part += t[k++];
		/* More dots: an address or a version. Three digits: written in the style of the player already. */
		if ((k + 1 < t.size() && t[k] == '.' && Digit(t[k + 1])) || f.part.size() == 3) { while (k < t.size() && (Digit(t[k]) || (t[k] == '.' && k + 1 < t.size() && Digit(t[k + 1])))) k++; f.plain = true; }
		i = k;
	}
	f.end = i;
	if (f.whole.size() > 15) f.plain = true;
	else for (char c : f.whole) f.value = f.value * 10 + (c - '0');
	double ten = 0.1;
	if (f.part.size() < 10) for (char c : f.part) { f.value += (c - '0') * ten; ten /= 10; }
	return f;
}

/** A unit of the rules and the windows, and what it becomes. */
struct Unit { const char *text; const char *other; double much; double round; int one; const char *not_before; }; ///< One: below ten with one digit behind the dot. 2: only when the number had one.
constexpr Unit UNITS[] = {
	{" km/h", " mph", MILE, 1, 2, ""}, {" km", " mi", MILE, 0, 1, ""}, {" m²", " sq ft", FOOT * FOOT, 1, 0, ""}, {" m", " ft", FOOT, 1, 2, ""}, {" kW", " hp", 1.341022, 1, 0, ""}, {" kN", " lbf", 224.8089, 100, 0, ""},
	{" hectares", " acres", 2.471054, 0, 1, ""}, {" hectare", " acres", 2.471054, 0, 1, ""}, {" ha", " acres", 2.471054, 0, 1, ""}, {" t", " tons", 1.102311, 0, 1, ""}, {" tonnes", " tons", 1.102311, 0, 1, " of"}, {" metres", " feet", FOOT, 1, 0, ""}, {" kilometres", " miles", MILE, 0, 1, ""},
};
bool Starts(const std::string &t, size_t at, std::string_view what) { return !what.empty() && t.compare(at, what.size(), what) == 0; }
constexpr const char *MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
constexpr const char *BETWEEN[] = {" to ", " by ", " or ", " and ", " x ", "-", ", "};

/** What the units, the months and the words between two numbers are called in the language of the text. */
struct Terms {
	std::array<std::string, std::size(UNITS)> units, others;
	std::array<std::string, 12> months;
	std::array<std::string, std::size(BETWEEN)> between;
	Terms() : Terms([](const std::string &s) { return s; }) {}
	template <class Say> explicit Terms(Say &&say)
	{
		/* Asked as "5 km/h", because alone they are no sentence. */
		auto behind = [&](const char *unit) { const std::string s = say(std::string("5") + unit); return s.starts_with("5 ") ? rv::Cut(s, 1) : std::string(unit); };
		for (size_t i = 0; i < this->units.size(); i++) { this->units[i] = behind(UNITS[i].text); this->others[i] = behind(UNITS[i].other); }
		for (size_t i = 0; i < 12; i++) { const std::string s = say("3 " + std::string(MONTHS[i]) + " 1925"); this->months[i] = s.size() > 7 && s.starts_with("3 ") && s.ends_with(" 1925") ? rv::Cut(s, 2, s.size() - 7) : MONTHS[i]; }
		for (size_t i = 0; i < this->between.size(); i++) { const std::string s = say(std::string("5") + BETWEEN[i] + "6"); this->between[i] = s.size() > 2 && s.starts_with("5") && s.ends_with("6") ? rv::Cut(s, 1, s.size() - 2) : BETWEEN[i]; }
	}
};
const Terms &English() { static const Terms ENGLISH; return ENGLISH; }

/** The place in UNITS, or -1. */
int UnitAt(const std::string &t, size_t at, const Terms &words)
{
	if (at >= t.size() || t[at] != ' ') return -1;
	for (size_t i = 0; i < words.units.size(); i++) {
		const Unit &u = UNITS[i];
		if (!Starts(t, at, words.units[i])) continue;
		const size_t end = at + words.units[i].size();
		if (end < t.size() && (Letter(t[end]) || Digit(t[end]) || t[end] == '/')) continue;
		if (*u.not_before && Starts(t, end, u.not_before)) continue;
		return int(i);
	}
	return -1;
}

std::string Grouped(const std::string &digits, const Style &s)
{
	static const char *const BETWEEN[] = {",", ".", "\u00A0"};
	std::string out;
	for (size_t i = 0; i < digits.size(); i++) { if (i && (digits.size() - i) % 3 == 0) out += BETWEEN[std::min<size_t>(size_t(s.groups), 2)]; out += digits[i]; }
	return out;
}
std::string Put(const Figure &f, const Style &s, bool number)
{
	std::string out = f.grouped ? Grouped(f.whole, s) : f.whole;
	/* A dot without a unit behind it may be a version, but not when there is nothing else, as beside a graph. */
	if (!f.part.empty()) out += (number && s.groups == Style::Groups::Dot ? "," : ".") + f.part;
	return out;
}
std::string Put(const Figure &f, const Unit &u, const Style &s)
{
	double v = std::min(MOST, f.value * u.much);
	const bool fine = f.value > 0 && v < 9.95 && (u.one == 1 || (u.one == 2 && !f.part.empty()));
	if (fine) {
		const int64_t tenths = std::llround(v * 10);
		return std::to_string(tenths / 10) + (tenths % 10 ? (s.groups == Style::Groups::Dot ? "," : ".") + std::to_string(tenths % 10) : "");
	}
	const double step = u.round > 1 && v >= u.round * 10 ? u.round : 1;
	return Grouped(std::to_string(std::llround(v / step) * std::llround(step)), s);
}

/** The amount in the money of the player. */
std::string Money(const Figure &f, const Style &s)
{
	if (s.rate == 100 || f.plain) return Put(f, s, true);
	const double v = f.value * s.rate / 100;
	/* Small amounts keep what comes after the dot, and so do "1.5 m" and "12 k" beside a graph. */
	if (v >= 1e6 || (v >= 9.995 && f.part.empty())) return Grouped(std::to_string(std::llround(v)), s);
	const int64_t cents = std::llround(v * 100);
	std::string part = rv::Cut(std::to_string(cents % 100 + 100), 1);
	if (part == "00") part.clear(); else if (f.part.size() == 1 && part[1] == '0') part.pop_back();
	return Grouped(std::to_string(cents / 100), s) + (part.empty() ? "" : (s.groups == Style::Groups::Dot ? "," : ".") + part);
}

/** "3 Mar 1925" at this place. Gives where it ends, or 0. */
size_t DateAt(const std::string &t, size_t at, const Style &s, const Terms &words, std::string &out)
{
	size_t i = at;
	int day = 0;
	while (i < t.size() && Digit(t[i]) && i < at + 3) day = day * 10 + (t[i++] - '0');
	if (i > at + 2 || i >= t.size() || t[i] != ' ' || day < 1 || day > 31) return 0;
	int month = 0;
	size_t end = 0;
	for (int m = 0; m < 12; m++) if (const size_t behind = i + 1 + words.months[size_t(m)].size(); Starts(t, i + 1, words.months[size_t(m)]) && behind + 5 <= t.size() && t[behind] == ' ') { month = m + 1; end = behind + 5; }
	if (!month) return 0;
	const std::string year = rv::Cut(t, end - 4, 4);
	for (char c : year) if (!Digit(c)) return 0;
	if (end < t.size() && (Digit(t[end]) || Letter(t[end]))) return 0;
	auto two = [](int n) { return (n < 10 ? "0" : "") + std::to_string(n); };
	switch (s.days) {
		case Style::Days::MonthDay: out += words.months[size_t(month) - 1] + " " + std::to_string(day) + ", " + year; break;
		case Style::Days::Numbers: out += two(day) + "-" + two(month) + "-" + year; break;
		case Style::Days::YearFirst: out += year + "-" + two(month) + "-" + two(day); break;
		default: out += rv::Cut(t, at, end - at);
	}
	return end;
}

/** "10 to 20 m", "60 by 44 m", "2, 4, 8 or 16 km": all of them have that unit. Gives where it ends, or 0. */
size_t RowAt(const std::string &t, size_t at, const Style &s, const Terms &words, std::string &out)
{
	Figure all[12];
	const std::string *between[12] = {};
	int n = 0;
	bool commas = false, ends = false;
	for (size_t i = at; n < 12;) {
		all[n] = FigureAt(t, i);
		if (all[n].plain) return 0;
		i = all[n++].end;
		if (const int u = UnitAt(t, i, words); u >= 0) {
			if (commas && !ends) return 0; // "Platform 3, 12 m": two different things.
			const bool other = s.units == Style::Units::Imperial;
			for (int k = 0; k < n; k++) { if (k) out += *between[k]; out += other ? Put(all[k], UNITS[u], s) : Put(all[k], s, true); }
			out += other ? words.others[size_t(u)] : words.units[size_t(u)];
			return i + words.units[size_t(u)].size();
		}
		const std::string *found = nullptr;
		size_t which = 0;
		for (size_t b = 0; b < words.between.size(); b++) if (Starts(t, i, words.between[b])) { found = &words.between[b]; which = b; }
		if (!found || n >= 12) return 0;
		const size_t next = i + found->size();
		if (next >= t.size() || !Digit(t[next])) return 0;
		if (which == 6) commas = true; else ends = which == 2 || which == 3;
		between[n] = found;
		i = next;
	}
	return 0;
}

const Style USUAL;

/** Not the texts: a translation does those when it is ready. Then only the fields change. */
struct Job { const Style *style; bool texts = true; };

void Turn(const Job &s, std::string &text) { if (s.texts && !text.empty()) text = Written(*s.style, text); }
void Turn(const Job &s, Act &act) { Turn(s, act.done); }

/** A field: the player gives the number in the own unit, and the game gets it as always. */
void Turn(const Job &s, Input &in, rv::SafeFunction<Act(const Given &)> &then)
{
	Turn(s, in.question);
	for (Option &o : in.options) { Turn(s, o.text); Turn(s, o.why); }
	if (in.need != Need::Number || in.style == *s.style) return;
	in.style = *s.style;
	double much = 1;
	if (in.measure == Measure::Money && in.unit.empty()) much = s.style->rate / 100.0;
	else if (s.style->units == Style::Units::Imperial) switch (in.measure) {
		case Measure::Speed: much = MILE; in.unit = " mph"; break;
		case Measure::Metres: much = FOOT; in.unit = " ft"; break;
		case Measure::Tonnes: much = 1.102311; in.unit = " tons"; break;
		default: break;
	}
	if (much == 1) return;
	struct Three { int64_t now, least, most, step; } was{in.number, in.least, in.most, std::max<int64_t>(1, in.step)};
	auto to = [much](int64_t v) { return int64_t(std::llround(double(v) * much)); };
	in.number = to(was.now); in.least = to(was.least); in.most = to(was.most); in.step = std::max<int64_t>(1, to(in.step));
	if (then) then = [old = std::move(then), was, now = in.number, least = in.least, most = in.most, much](const Given &g) {
		Given back = g;
		/* What the player left alone stays exactly what it was. */
		back.number = g.number == now ? was.now : g.number <= least ? was.least : g.number >= most ? was.most : std::clamp<int64_t>(std::llround(double(g.number) / much), was.least, was.most);
		return old(back);
	};
}

void Turn(const Job &s, Cell &c) { Turn(s, c.text); Turn(s, c.tip); if (c.act) Turn(s, *c.act); }
void Turn(const Job &s, Row &r);
void Turn(const Job &s, Button &b)
{
	Turn(s, b.text); Turn(s, b.tip); Turn(s, b.why); Turn(s, b.act);
	Turn(s, b.input, b.then);
	if (s.texts && b.then) b.then = [old = std::move(b.then), style = *s.style](const Given &g) { Act a = old(g); Turn(Job{&style}, a); return a; };
}
void Turn(const Job &s, Row &r)
{
	for (Cell &c : r.cells) Turn(s, c);
	for (Button &b : r.buttons) Turn(s, b);
	if (r.act) Turn(s, *r.act);
}

} // namespace

static std::string Written(const Style &s, const std::string &t, const Terms &words)
{
	if (s == USUAL) return t;
	std::string out;
	out.reserve(t.size() + 8);
	for (size_t i = 0; i < t.size();) {
		/* Money. */
		if (t[i] == '$' && i + 2 < t.size() && t[i + 1] == ' ' && Digit(t[i + 2])) {
			const Figure f = FigureAt(t, i + 2);
			if (!s.behind) out += s.sign + (s.rate == 100 ? " " : "\u00A0"); // Such a space shows that the amount is changed already, when a text comes here twice and the sign is a dollar again.
			out += Money(f, s);
			if (s.behind) out += "\u00A0" + s.sign;
			i = f.end;
			continue;
		}
		if (!Digit(t[i]) || (i && (Letter(t[i - 1]) || Digit(t[i - 1])))) { out += t[i++]; continue; }
		if (const size_t end = DateAt(t, i, s, words, out)) { i = end; continue; }
		if (const size_t end = RowAt(t, i, s, words, out)) { i = end; continue; }
		const Figure f = FigureAt(t, i);
		if (f.plain) out += rv::Cut(t, i, f.end - i); else out += Put(f, s, f.end < t.size() ? t[f.end] == '%' : !i);
		i = f.end;
	}
	return out;
}

std::string Written(const Style &s, const std::string &t) { return Written(s, t, English()); }

void Finish(rv::Language &l, const Style &s)
{
	l.last = nullptr;
	if (!(s == USUAL)) l.last = [s, words = std::make_shared<const Terms>([&l](const std::string &t) { return l.Say(t); })](const std::string &t) { return Written(s, t, *words); };
}
Style StyleOf(const rv::Language *l)
{
	Taste t;
	if (l) ReadLikes(t, l->likes);
	return t.style;
}

std::string TextOf(const Input &in, int64_t number)
{
	if (in.measure == Measure::Money && in.style.rate != 100) number = (number + (number < 0 ? -50 : 50)) / 100 * 100;
	const std::string text = in.unit.empty() ? Number(in.measure == Measure::Percent ? double(number) / 100 : double(number), in.measure).text : Count(number) + in.unit;
	if (in.measure != Measure::Money || in.style.rate == 100) return Written(in.style, text);
	/* This number is in the money of the player already. */
	Style s = in.style;
	s.rate = 100;
	std::string out = Written(s, text);
	if (const size_t at = s.behind ? std::string::npos : out.find(s.sign + " "); at != std::string::npos) out.replace(at + s.sign.size(), 1, "\u00A0");
	return out;
}

static void Dress(const Job &s, Button &b) { if (!(*s.style == USUAL)) Turn(s, b); }
static void Dress(const Job &s, Sheet &sheet)
{
	if (*s.style == USUAL) return;
	Turn(s, sheet.title);
	for (Button &b : sheet.pages) Turn(s, b);
	for (Part &p : sheet.parts) {
		Turn(s, p.title); Turn(s, p.empty);
		for (Column &c : p.columns) { Turn(s, c.title); Turn(s, c.tip); Turn(s, c.widest); }
		for (Row &r : p.rows) Turn(s, r);
		for (Button &b : p.buttons) Turn(s, b);
		for (Line &l : p.lines) Turn(s, l.name);
		for (std::string &a : p.along) Turn(s, a);
	}
}
static void Dress(const Job &s, Preview &p)
{
	if (s.texts) p.style = *s.style;
	if (*s.style == USUAL) return;
	Turn(s, p.what); Turn(s, p.problem); Turn(s, p.sure);
	for (Row &r : p.facts) Turn(s, r);
	for (Mark &m : p.marks) Turn(s, m.text);
	if (p.ask) Turn(s, *p.ask);
	if (p.act) Turn(s, *p.act);
}

void Dress(const Style &s, Sheet &sheet) { Dress(Job{&s}, sheet); }
void Dress(const Style &s, Preview &preview) { Dress(Job{&s}, preview); }
void Dress(const Style &s, Button &button) { Dress(Job{&s}, button); }
void Dress(const Taste &t, Sheet &sheet) { Dress(Job{&t.style, !t.tongue}, sheet); }
void Dress(const Taste &t, Preview &preview) { Dress(Job{&t.style, !t.tongue}, preview); }
void Dress(const Taste &t, Button &button) { Dress(Job{&t.style, !t.tongue}, button); }

} // namespace rvui
