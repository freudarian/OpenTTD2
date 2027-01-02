// Riverfold: what the tests of windows share: a world with companies at work, a check of the form, and a window as text.
#pragma once
#include "../../Sim/tests/common.h"
#include "rv/save.h"
#include "rvui/sheet.h"
#ifdef PAGES
#include "shown.h"
#endif
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>

/* Tests stand inside rvui, so that its Ask, Row and Part come before those of the rules. */
namespace rvui {

/** A world made by other rules than those of now would hide what the new ones break. */
[[maybe_unused]] static bool OlderThanRules(const std::string &file)
{
	namespace fs = std::filesystem;
	std::error_code e;
	const auto made = fs::last_write_time(file, e);
	if (e) return true;
	const fs::path sim = fs::path(__FILE__).parent_path() / "../../Sim";
	for (const char *folder : {"src", "include/rv"}) for (fs::directory_iterator f(sim / folder, e), end; !e && f != end; f.increment(e)) { std::error_code no; if (f->last_write_time(no) > made && !no) return true; }
	return false;
}

/** A world where the computer has built lines of every kind. Its companies are the players of the tests. Nature: 0 all kinds, 5 ships, 6 aircraft. RV_WORLD: a file to keep it in, to begin at once. */
[[maybe_unused]] static std::unique_ptr<World> Busy(int years, int rivals = 7, int size = 8, int nature = 0)
{
	const char *file = std::getenv("RV_WORLD");
	const std::string name = file ? std::string(file) + "-" + std::to_string(years) + "-" + std::to_string(size) + "-" + std::to_string(rivals) + "-" + std::to_string(nature) : "";
	if (file && !OlderThanRules(name)) if (std::ifstream in(name, std::ios::binary); in) {
		std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
		std::string problem;
		if (auto w = Unpack(bytes, Threads, problem)) return w;
		std::printf("     %s: %s\n", name.c_str(), problem.c_str());
	}
	std::unique_ptr<World> w;
	const Parallel threads = Threads;
	/* The tests of a world of all kinds need at least one train. When the rules change, the next seed may be the one that has it. */
	for (const int seed : nature == 4 ? std::vector<int>{4} : nature == 5 ? std::vector<int>{14, 11, 12, 13} : nature ? std::vector<int>{11} : std::vector<int>{3, 14, 13}) {
		MapChoices c;
		c.seed = seed; c.width = c.depth = size; c.first_year = 1960; if (nature == 5) c.sea = 45;
		NewGame g;
		g.map = MapPlan::Make(c, Threads);
		g.settings[Setting::FirstYear] = 1960; g.settings[Setting::Rivals] = rivals; g.settings[Setting::RivalMonths] = 1; g.settings[Setting::RivalSkill] = 2; g.settings[Setting::RivalNature] = nature; g.settings[Setting::Unlimited] = 1;
		w = std::make_unique<World>(g, Threads);
		for (int i = 0; i < World::MONTH * 12 * years; i++) { w->Step(&threads); w->changed.clear(); }
		if (nature == 5 && w->Fleet()->ships.empty()) continue;
		if (nature || years < 3 || !w->Rail()->trains.empty()) break;
	}
	if (file) { // Other tests may read it at this moment, so it gets its name when it is complete.
		const std::string part = name + "." + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
		{ std::ofstream out(part, std::ios::binary); const auto bytes = Pack(*w->Freeze(), {}, 1, Threads); out.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size())); }
		std::rename(part.c_str(), name.c_str());
	}
	return w;
}

/** The same, but every company of the computer loves trains. For tests that need much track: in a world of all kinds there can be one train. */
[[maybe_unused]] static std::unique_ptr<World> Rails(int years) { return Busy(years, 7, 8, 4); }

static std::set<std::string> IconNames()
{
	std::ifstream in(ICONS);
	std::stringstream all;
	all << in.rdbuf();
	const std::string text = all.str();
	std::set<std::string> out;
	static const std::regex one("X\\((\\w+)\\)");
	for (std::sregex_iterator i(text.begin(), text.end(), one), end; i != end; ++i) out.insert((*i)[1]);
	return out;
}
/** What every window must be. Gives the first thing that is wrong. */
[[maybe_unused]] static std::string Wrong(const Sheet &s, const Ask &ask)
{
	static const std::set<std::string> icons = IconNames();
	static const std::set<std::string> badges = {"Plus", "Minus", "Check", "Cross", "Arrow", "Coin", "Lock", "Star", "Gear"};
	std::string bad;
	auto say = [&](const std::string &what) { if (bad.empty()) bad = what; };
	auto icon = [&](const char *name, const std::string &where) { if (*name && !icons.empty() && !icons.contains(name)) say("no icon " + std::string(name) + " (" + where + ")"); };
	auto act = [&](const Act &a, const std::string &where) {
		for (const Command &c : a.commands) if (c.company != ask.company || c.player != ask.player) say("a command for somebody else: " + where);
		if (a.go && (a.go->company != ask.company || a.go->player != ask.player)) say("goes on as somebody else: " + where);
	};
	auto button = [&](const Button &b, std::set<int32_t> &ids, const std::string &where) {
		const std::string name = where + " button " + std::to_string(b.id) + " " + b.text;
		icon(b.icon, name);
		if (*b.badge && !badges.contains(b.badge)) say("no badge: " + name);
		if (!ids.insert(b.id).second) say("a number twice: " + name);
		if (b.tip.empty()) say("no tip: " + name);
		if (!*b.icon && b.text.empty()) say("nothing to see: " + name);
		if (b.enabled != b.why.empty()) say("no reason, or one too many: " + name);
		if ((b.input.need != Need::Nothing) != bool(b.then)) say("asks for nothing, or does nothing with it: " + name);
		if (b.enabled && b.input.need == Need::Nothing && b.act.Nothing() && !b.pressed) say("does nothing: " + name);
		if (b.input.need == Need::Pick) { if (b.enabled && b.input.options.empty()) say("nothing to choose from: " + name); for (const Option &o : b.input.options) { icon(o.icon, name); if (o.text.empty()) say("an empty choice: " + name); if (o.enabled != o.why.empty()) say("a choice without a reason: " + name); } }
		if (b.input.need == Need::Number && (b.input.number < b.input.least || b.input.number > b.input.most || b.input.step < 1)) say("a number outside its limits: " + name);
		act(b.act, name);
	};
	if (s.gone) return "";
	if (s.title.empty()) say("no title");
	icon(s.icon, "title");
	std::set<int32_t> ids;
	for (const Button &b : s.pages) button(b, ids, "pages");
	for (const Part &p : s.parts) {
		const std::string where = "part " + std::to_string(&p - s.parts.data());
		for (const Button &b : p.buttons) button(b, ids, where);
		if (p.kind == Part::Kind::Table) {
			if (p.columns.empty()) say("a table without columns: " + where);
			if (p.rows.empty() && p.empty.empty()) say("an empty table without a word: " + where);
			if (p.from < 0 || p.from + int(p.rows.size()) > p.total) say("rows that don't exist: " + where);
		}
		std::set<uint64_t> keys;
		for (const Row &r : p.rows) {
			const std::string row = where + " row " + std::to_string(r.key);
			if ((p.kind == Part::Kind::Table || p.kind == Part::Kind::Strip) && !keys.insert(r.key).second) say("a key twice: " + row);
			if (p.kind == Part::Kind::Table && r.cells.size() != p.columns.size()) say("cells and columns: " + row);
			if (p.kind == Part::Kind::Facts && r.cells.size() != 2 && !(r.cells.size() == 1 && (r.cells[0].rgb >= 0 || r.cells[0].colour >= 0))) // One cell: a colour and what it means.
				 say("not two cells: " + row);
			if (p.kind == Part::Kind::Text && r.cells.size() != 1) say("not one cell: " + row);
			std::set<int32_t> own;
			for (const Button &b : r.buttons) button(b, own, row);
			for (const Cell &c : r.cells) { icon(c.icon, row); if (c.act) act(*c.act, row); if (c.share > 1.0001) say("a bar that is too long: " + row); }
			if (r.act) act(*r.act, row);
		}
		for (const Line &l : p.lines) if (l.values.size() != p.along.size()) say("a line of another length: " + where);
	}
	return bad;
}
/** The window as text, to look at. */
[[maybe_unused]] static void Show(const Sheet &s)
{
	std::printf("== [%s] %s%s\n", s.icon, s.title.c_str(), s.gone ? " (gone)" : "");
	auto button = [](const Button &b) { std::string t = b.text.empty() ? "<" + std::string(b.icon) + ">" : b.text; if (b.pressed) t = "*" + t; if (!b.enabled) t = "(" + t + ": " + b.why + ")"; return "[" + t + "]"; };
	for (const Part &p : s.parts) {
		if (!p.title.empty()) std::printf("-- %s\n", p.title.c_str());
		std::string line;
		for (const Button &b : p.buttons) line += button(b) + " ";
		if (!line.empty()) std::printf("   %s\n", line.c_str());
		if (p.kind == Part::Kind::Table) {
			line.clear();
			for (const Column &c : p.columns) line += c.title + (c.sorted > 0 ? "^" : c.sorted < 0 ? "v" : "") + " | ";
			std::printf("   %s  (%d of %d)\n", line.c_str(), int(p.rows.size()), p.total);
		}
		if (p.rows.empty() && !p.empty.empty()) std::printf("   %s\n", p.empty.c_str());
		for (const Row &r : p.rows) {
			line = std::string(size_t(r.depth) * 2, ' ');
			for (const Cell &c : r.cells) line += (c.gap ? "+" : c.picked ? "#" : "") + (c.text.empty() && *c.icon ? "<" + std::string(c.icon) + ">" : c.text) + " | ";
			for (const Button &b : r.buttons) line += button(b);
			std::printf("   %s\n", line.c_str());
		}
		for (const Line &l : p.lines) { std::printf("   %s:", l.name.c_str()); for (double v : l.values) std::printf(" %.4g", v); std::printf("\n"); }
	}
}
/** Every window of the tests: its layout is checked. RV_PNG: a folder for its picture, RV_JSON: one for its text (Art/tools/windows.py draws that). */
[[maybe_unused]] static void Keep(const Sheet &s, const std::string &name)
{
#ifdef PAGES
	Shown(s, name);
#endif
	if (const char *f = std::getenv("RV_JSON")) std::ofstream(std::string(f) + "/" + name + ".json") << Json(s);
}

} // namespace rvui
