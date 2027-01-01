// Riverfold: settings by their names, for a file and for typed lines.
#include "rvui/typed.h"
#include "knobs.h"
#include "rv/tuning.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace rvui {

using namespace rv;
using Shown = Knob::Shown;

namespace {

std::string Plain(const std::string &text)
{
	size_t from = 0, to = text.size();
	auto blank = [](char c) { return c == ' ' || c == '\t' || c == '\r'; };
	while (from < to && blank(text[from])) from++;
	while (to > from && blank(text[to - 1])) to--;
	return Lower(rv::Cut(text, from, to - from));
}

/** The first number in a text, in thousandths: "$1,250,000" and "4.25%" and "-3 m". */
bool NumberOf(const std::string &text, int64_t &thousandths)
{
	size_t i = 0;
	while (i < text.size() && (text[i] < '0' || text[i] > '9')) { if (text[i] >= 'a' && text[i] <= 'z') return false; i++; }
	if (i == text.size()) return false;
	const bool less = rv::Cut(text, 0, i).find('-') != std::string::npos;
	int64_t whole = 0, part = 0, digits = 0;
	bool behind = false;
	for (; i < text.size(); i++) {
		const char c = text[i];
		if (c >= '0' && c <= '9') {
			if (!behind) { whole = whole * 10 + (c - '0'); if (whole > 1000000000000ll) return false; }
			else if (digits < 3) { part = part * 10 + (c - '0'); digits++; }
		} else if (c == '.' && !behind) behind = true;
		else if (c != ',') break; // "1,250,000", as the windows write it.
	}
	while (digits++ < 3) part *= 10;
	thousandths = (whole * 1000 + part) * (less ? -1 : 1);
	return true;
}

bool ValueOf(const Knob &k, const std::string &given, int32_t &out)
{
	const std::string text = Plain(given);
	if (text.empty()) return false;
	if (k.shown == Shown::Switch) {
		for (const char *w : {"yes", "on", "1", "true"}) if (text == w) { out = 1; return true; }
		for (const char *w : {"no", "off", "0", "false"}) if (text == w) { out = 0; return true; }
		return false;
	}
	if (k.shown == Shown::Words) {
		int found = -1, many = 0;
		for (size_t i = 0; i < k.words.size(); i++) {
			const std::string word = Lower(k.words[i]);
			if (word == text) { out = k.least + int32_t(i); return true; }
			if (word.starts_with(text)) { found = int(i); many++; } // "North" for "North, with snow".
		}
		out = k.least + found;
		return many == 1;
	}
	if (k.shown == Shown::Year && text == "never") { out = 0; return true; }
	if (k.shown == Shown::Pace && text == Lower(TextOf(k, 0))) { out = 0; return true; }
	int64_t n = 0;
	if (!NumberOf(text, n)) return false;
	switch (k.shown) {
		case Shown::Hundredths: n = std::llround(double(n) / 10); break;
		case Shown::Thousands: n = std::llround(double(n) / 1000000); break;
		case Shown::Pace: n = std::llround(double(n) / 1000 * tune::DAY_TICKS / 15); break;
		default: if (n % 1000) return false; n /= 1000;
	}
	if (n < INT32_MIN || n > INT32_MAX) return false;
	out = int32_t(n);
	return true;
}

std::string MayOf(const Knob &k)
{
	if (k.shown == Shown::Switch) return "Yes or No";
	std::string s;
	if (k.shown == Shown::Words) { for (size_t i = 0; i < k.words.size(); i++) s += (i == 0 ? "" : i + 1 == k.words.size() ? " or " : "; ") + std::string(k.words[i]); return s; }
	return TextOf(k, k.least) + " to " + TextOf(k, k.most);
}

Typed InWords(const Knob &k) { return {k.name, k.help, TextOf(k, k.value), TextOf(k, k.normal), MayOf(k), k.why}; }

/** The rules of a new world that no page of its window shows come last. */
std::vector<Knob> AllOf(const Shelf &shelf)
{
	std::vector<Knob> all;
	std::set<int32_t> known;
	Ask ask;
	all.push_back(LandKnob(shelf)); // First: the others change what it made.
	for (ask.tab = 0; ask.tab < 4; ask.tab++) for (Knob &k : KnobsOfNew(shelf, ask)) if (known.insert(k.id).second) all.push_back(std::move(k));
	for (Knob &k : KnobsOf(nullptr, shelf.settings, shelf.towns, ask)) if (k.id != int32_t(Setting::Climate) + 1 && known.insert(k.id).second) all.push_back(std::move(k));
	return all;
}
std::vector<Knob> AllOf(const World &w)
{
	Ask ask;
	ask.company = 0; ask.player = 0;
	return w.Money() && w.Cities() ? KnobsOf(&w, w.Money()->settings, w.Cities()->rules, ask) : std::vector<Knob>();
}

/** @param before Also when it cannot change now, as long as that hangs on another setting: in a file the order may be any. */
std::string Chosen(const std::vector<Knob> &all, const std::string &name, const std::string &value, bool before, const Knob *&which, int32_t &v)
{
	const std::string want = Plain(name);
	which = nullptr;
	for (const Knob &k : all) if (Lower(k.name) == want) which = &k;
	if (!which) {
		std::string near;
		int many = 0;
		for (const Knob &k : all) if (!want.empty() && Lower(k.name).find(want) != std::string::npos && many++ < 5) near += (near.empty() ? "" : ", ") + k.name;
		return "There is no setting \"" + name + "\"." + (near.empty() ? "" : " There is: " + near + ".");
	}
	if (!before && !which->why.empty()) return which->name + ": " + which->why;
	if (!ValueOf(*which, value, v)) return which->name + " cannot be \"" + value + "\". It can be: " + MayOf(*which) + ".";
	if (v < which->least || v > which->most) return which->name + " can be " + MayOf(*which) + ".";
	return "";
}

} // namespace

std::vector<Typed> TypedOf(const Shelf &shelf) { std::vector<Typed> out; for (const Knob &k : AllOf(shelf)) out.push_back(InWords(k)); return out; }
std::vector<Typed> TypedOf(const World &world) { std::vector<Typed> out; for (const Knob &k : AllOf(world)) out.push_back(InWords(k)); return out; }

std::string SetTyped(Shelf &shelf, const std::string &name, const std::string &value)
{
	const std::vector<Knob> all = AllOf(shelf);
	const Knob *k;
	int32_t v = 0;
	if (std::string no = Chosen(all, name, value, true, k, v); !no.empty()) return no;
	const Act act = k->To(v);
	if (act.map) shelf.map = *act.map;
	for (const Command &c : act.commands) Do(shelf, c);
	/* The first year is a choice of the land too: both must say the same. */
	if (k->id == int32_t(Setting::FirstYear) + 1) shelf.map.first_year = shelf.settings[Setting::FirstYear];
	return "";
}

std::string SetTyped(const World &world, const std::string &name, const std::string &value, Command &out)
{
	const std::vector<Knob> all = AllOf(world);
	const Knob *k;
	int32_t v = 0;
	if (std::string no = Chosen(all, name, value, false, k, v); !no.empty()) return no;
	const Act act = k->To(v);
	if (act.commands.empty()) return k->name + " cannot change here.";
	out = act.commands[0];
	return "";
}

} // namespace rvui
