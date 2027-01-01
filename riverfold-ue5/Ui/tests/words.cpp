// Riverfold: every text of the windows must be able to get a translation. Fails when a new one can't. See Docs/languages.md.
#include "look.h"
#include "rvui/game.h"
#include "rvui/help.h"
#include "rvui/keys.h"
#include "rvui/lessons.h"
#include "rvui/tongue.h"
#include "rvui/vehicles.h"

namespace rvui {

static std::shared_ptr<const Language> English()
{
	/* The list of all sentences, as if it were a language: each is its own translation. */
	std::ifstream in(WORDS, std::ios::binary);
	std::string text = "language en-GB\n", line;
	while (std::getline(in, line)) if (line.starts_with("en ")) text += line + "\nto " + line.substr(3) + "\n";
	auto l = std::make_shared<Language>();
	std::vector<Language::Problem> wrong;
	l->Read(text, wrong);
	for (const auto &w : wrong) std::printf("     line %d: %s\n", w.line, w.text.c_str());
	Check(wrong.empty() && l->Size() > 3000, "the list of all sentences can be read", double(l->Size()));
	return l;
}
/** What people, towns and companies are called stays as it is. */
static std::set<std::string> Names(const World &w)
{
	std::set<std::string> out;
	for (auto &[id, t] : w.Cities()->list) out.insert(t.name);
	for (auto &[id, i] : w.Money()->industries) out.insert(i.name);
	for (auto &[id, c] : w.Money()->companies) { out.insert(c.name); out.insert(c.manager); }
	for (auto &[id, s] : w.Stops()->all) out.insert(s.name);
	auto units = [&](const auto &all) { for (auto &[id, u] : all) { out.insert(u.name); } };
	units(w.Rail()->trains); units(w.Roads()->vehicles); units(w.Fleet()->ships); units(w.Air()->planes);
	units(w.Rail()->Plan()->depots); units(w.Roads()->Plan()->yards); units(w.Fleet()->Harbour()->yards);
	for (const auto &m : TrainModels()) out.insert(m.name);
	for (const auto &m : RoadModels()) out.insert(m.name);
	for (const auto &m : ShipModels()) out.insert(m.name);
	for (const auto &m : PlaneModels()) out.insert(m.name);
	return out;
}

static void TestAll()
{
	const auto english = English();
	std::map<std::string, std::string> unknown;
	std::set<std::string> seen;
	for (int world = 0; world < 1; world++) {
		auto w = Busy(3);
		const std::set<std::string> names = Names(*w);
		auto see = [&](int window) { return [&, window](std::string &s, const char *place) {
			if (!std::strcmp(place, "width")) return;
			if (!seen.insert(s).second || names.contains(s)) return;
			/* Only numbers and signs. */
			int letters = 0;
			for (const char c : s) letters += (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
			if (letters < 2 || english->Knows(s)) return;
			unknown.emplace(s, std::to_string(window));
		}; };
		Ask ask;
		ask.count = 60;
		auto look = [&](Ask a) { Make(*w, a); Sheet s = Make(*w, a); if (!s.gone) Texts(s, see(int(a.window))); };
		for (int n = 1; n < 330; n++) for (int tab = 0; tab < 6; tab++) for (uint32_t about : {0u, 1u, 2u}) { Ask a = ask; a.window = Window(n); a.tab = tab; a.about = about; look(a); }
		for (uint32_t page = 0; page < uint32_t(Topic::COUNT); page++) {
			Ask a = ask; a.window = Window::Help; a.about = page; look(a);
			static const Shelf EMPTY; Sheet menu = Make(EMPTY, a); Texts(menu, see(int(a.window)));
		}
		for (int l = 1; l < int(Lesson::COUNT); l++) { const Course &c = CourseOf(Lesson(l)); for (const char *text : {c.name, c.about, c.begin, c.learned}) { std::string t = text; see(int(Window::Lessons))(t, "text"); } }
		for (Kind k : {Kind::Train, Kind::Road, Kind::Ship, Kind::Plane}) for (uint8_t c = 1; c < 9; c++) {
			Ask a = ask;
			a.kind = uint8_t(k); a.company = c;
			for (Window n : {Window::Shop, Window::Models, Window::Fleet}) { a.window = n; look(a); }
			const Sheet s = Make(*w, a);
			for (const Part &p : s.parts) if (p.kind == Part::Kind::Table) for (size_t i = 0; i < std::min<size_t>(p.rows.size(), 6); i++) { a.about = IdOf(p.rows[i].key); for (Window n : {Window::Vehicle, Window::Orders}) { a.window = n; for (int tab = 0; tab < 5; tab++) { a.tab = tab; look(a); } } }
		}
	}
	if (const char *f = std::getenv("RV_UNKNOWN")) { std::ofstream out(f); for (auto &[s, where] : unknown) out << where << "\t" << s << "\n"; }
	int shown = 0;
	for (auto &[s, where] : unknown) if (shown++ < 20) std::printf("     window %s: \"%s\"\n", where.c_str(), s.c_str());
	Check(unknown.empty(), "every text can be translated, of " + std::to_string(seen.size()), double(unknown.size()));
}

/** A window in another language, with what its buttons answer later. */
static void TestWindow()
{
	auto w = Busy(3);
	Ask ask;
	ask.window = Window::Fleet; ask.kind = uint8_t(Kind::Road); ask.company = 1; ask.count = 60;
	Sheet plain = Make(*w, ask), other = plain;
	std::ifstream in(WORDS, std::ios::binary);
	std::string text = "language xx\n", line;
	while (std::getline(in, line)) if (line.starts_with("en ")) text += line + "\nto " + (line.find('{') == std::string::npos ? "Xx" + line.substr(3) : line.substr(3)) + "\n";
	auto l = std::make_shared<Language>();
	std::vector<Language::Problem> wrong;
	l->Read(text, wrong);
	const double before = Now();
	Translate(l, other);
	const double took = Now() - before;
	int changed = 0, all = 0;
	std::vector<std::string> first;
	Texts(plain, [&](std::string &s, const char *) { first.push_back(s); });
	Texts(other, [&](std::string &s, const char *) { changed += size_t(all) < first.size() && first[size_t(all)] != s; all++; });
	Check(all == int(first.size()) && changed * 3 > all, "a window in another language, texts changed", changed);
	Check(took < 60, "without taking long, in ms for " + std::to_string(all) + " texts", took);
	bool later = false;
	for (Part &p : other.parts) for (Button &b : p.buttons) if (b.enabled && b.then && b.input.need == Need::Text) { Given g; g.text = "Name"; later |= b.then(g).done.starts_with("Xx") || b.then(g).done.empty(); }
	Sheet longer = plain;
	Pretend(longer);
	size_t was = 0, is = 0;
	Texts(plain, [&](std::string &s, const char *) { was += s.size(); });
	Texts(longer, [&](std::string &s, const char *) { is += s.size(); });
	Check(longer.title.starts_with("[") && double(is) > double(was) * 1.25, "and in the pretend language, so many times longer", double(is) / double(was));
}

} // namespace rvui

int main() { rvui::TestAll(); rvui::TestWindow(); std::printf("%d failed\n", failures); return failures != 0; }
