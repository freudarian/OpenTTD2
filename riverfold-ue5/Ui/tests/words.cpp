// Riverfold: every text of the windows must be able to get a translation. Fails when a new one can't. See Docs/languages.md.
#include "look.h"
#include "rvui/game.h"
#include "rvui/help.h"
#include "rvui/keys.h"
#include "rvui/lessons.h"
#include "rvui/style.h"
#include "rvui/tongue.h"
#include "rvui/vehicles.h"

namespace rvui {

/** A text of a window, where it stands, and in which window. */
struct TextAt { std::string text, place; int window; };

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
	for (const Song &s : Songs()) { out.insert(std::string(s.Name())); out.insert(std::string(s.Artist())); }
	return out;
}

static int Letters(const std::string &s)
{
	int n = 0;
	for (const char c : s) n += (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
	return n;
}
/** All texts of the windows, and each window that has a new one. Part `part` of `parts`, because it takes long. */
static std::vector<TextAt> AllTexts(const World &w, int part, int parts, std::vector<std::pair<Window, Sheet>> &windows)
{
	std::vector<TextAt> out;
	std::set<std::string> seen;
	Ask ask;
	ask.count = 60;
	ask.taste = std::make_shared<Taste>(); // As in the game: without it the player's own choices are left out.
	int turn = 0;
	auto look = [&](Ask a) {
		if (turn++ % parts != part) return;
		Make(w, a);
		Sheet s = Make(w, a);
		const size_t before = out.size();
		if (!s.gone) Texts(s, [&](std::string &t, const char *place) { if (std::strcmp(place, "width") && seen.insert(t + "\t" + place).second) out.push_back({t, place, int(a.window)}); });
		if (out.size() > before) windows.emplace_back(a.window, std::move(s));
	};
	for (int n = 1; n < 330; n++) for (int tab = 0; tab < 6; tab++) for (uint32_t about : {0u, 1u, 2u}) { Ask a = ask; a.window = Window(n); a.tab = tab; a.about = about; look(a); }
	{ auto quiet = std::make_shared<Taste>(); quiet->music = false; quiet->dark = true; for (int tab = 0; tab < 8; tab++) { Ask a = ask; a.window = Window::Settings; a.tab = tab; a.taste = quiet; look(a); } }
	for (uint32_t page = 0; page < uint32_t(Topic::COUNT); page++) {
		Ask a = ask; a.window = Window::Help; a.about = page;
		look(a);
		static const Shelf EMPTY; // In the main menu no rules are chosen yet.
		Sheet menu = Make(EMPTY, a);
		if (!part) Texts(menu, [&](std::string &t, const char *place) { if (std::strcmp(place, "width") && seen.insert(t + "\t" + place).second) out.push_back({t, place, int(a.window)}); });
	}
	if (!part) for (Window n : {Window::NewGame, Window::Settings, Window::Languages, Window::AddOns, Window::Credits}) for (int tab = 0; tab < 8; tab++) { // The windows of the main menu.
		static const Shelf EMPTY;
		Ask a = ask; a.window = n; a.tab = tab;
		Sheet s = Make(EMPTY, a);
		const size_t before = out.size();
		if (!s.gone) Texts(s, [&](std::string &t, const char *place) { if (std::strcmp(place, "width") && seen.insert(t + "\t" + place).second) out.push_back({t, place, int(n)}); });
		if (out.size() > before) windows.emplace_back(n, std::move(s));
	}
	if (!part) for (int l = 1; l < int(Lesson::COUNT); l++) { const Course &c = CourseOf(Lesson(l)); for (const char *text : {c.name, c.about, c.begin, c.learned}) if (seen.insert(std::string(text) + "\ttext").second) out.push_back({text, "text", int(Window::Lessons)}); }
	for (Kind k : {Kind::Train, Kind::Road, Kind::Ship, Kind::Plane}) for (uint8_t c = 1; c < 9; c++) {
		Ask a = ask;
		a.kind = uint8_t(k); a.company = c;
		for (Window n : {Window::Shop, Window::Models, Window::Fleet}) { a.window = n; look(a); }
		const Sheet s = Make(w, a);
		for (const Part &p : s.parts) if (p.kind == Part::Kind::Table) for (size_t i = 0; i < std::min<size_t>(p.rows.size(), 6); i++) { a.about = IdOf(p.rows[i].key); for (Window n : {Window::Vehicle, Window::Orders}) { a.window = n; for (int tab = 0; tab < 5; tab++) { a.tab = tab; look(a); } } }
	}
	return out;
}
static void Show(const std::map<std::string, int> &texts, const std::string &file)
{
	if (const char *f = std::getenv("RV_UNKNOWN")) { std::ofstream out(f + file, std::ios::app); for (auto &[s, where] : texts) out << where << "\t" << s << "\n"; }
	int shown = 0;
	for (auto &[s, where] : texts) if (shown++ < 20) std::printf("     window %d: \"%s\"\n", where, s.c_str());
}

/** What people, towns and models are called, and texts that are the same everywhere. */
static std::set<std::string> Same()
{
	std::set<std::string> out;
	std::ifstream in(SAME, std::ios::binary);
	for (std::string line; std::getline(in, line);) if (line.starts_with("en ")) out.insert(line.substr(3));
	return out;
}

/**
 * Nothing in a window stays English. The same translation is read twice: once with a sign in the place of its own words.
 * So every word that is left afterwards was not translated, also in the middle of a sentence.
 */
static void TestTongue(const std::filesystem::path &file, const std::vector<TextAt> &texts, const std::set<std::string> &names)
{
	const std::string key = file.stem().string();
	std::ifstream in(file, std::ios::binary);
	std::string text, signs, line;
	while (std::getline(in, line)) {
		text += line + "\n";
		const size_t cut = line.find(' ');
		const std::string word = line.substr(0, cut);
		if (word != "to" && word != "one" && word != "few" && word != "in" && word != "form" && word != "when") { signs += line + "\n"; continue; }
		size_t at = cut + 1;
		for (int skip = word == "in" || word == "form" ? 1 : word == "when" ? 2 : 0; skip; skip--) at = line.find(' ', at) + 1;
		signs += line.substr(0, at) + "~";
		for (; at < line.size(); at++) if (line[at] == '{') { const size_t end = line.find('}', at); signs += line.substr(at, end + 1 - at) + "~"; at = end; }
		signs += "\n";
	}
	Language real, marked;
	std::vector<Language::Problem> wrong;
	real.Read(text, wrong);
	for (const auto &w : wrong) std::printf("     line %d: %s\n", w.line, w.text.c_str());
	Check(wrong.empty(), key + ": can be read", double(real.Size()));
	wrong.clear();
	marked.Read(signs, wrong);
	std::vector<std::string> longest(names.begin(), names.end());
	std::sort(longest.begin(), longest.end(), [](const std::string &a, const std::string &b) { return a.size() > b.size(); });
	static const std::regex OWN("[A-Za-z0-9.]+\\.(txt|png|dat|example)|https?://\\S+|\\b(km/h|km|m|t|kW|kN|ha|ms|GB|MB|fps|PNG|MP3|CC0|CC|BY|Ctrl|Shift|Alt|UTC|F[0-9]+|[A-Z])\\b");
	std::map<std::string, int> english;
	for (const TextAt &f : texts) {
		std::string said = marked.Say(f.text, f.place.c_str());
		if (Letters(said) < 2) continue;
		for (const std::string &n : longest) if (n.size() > 1) for (size_t at = 0; (at = said.find(n, at)) != std::string::npos; at++) if ((!at || !Letters(said.substr(at - 1, 1))) && !Letters(said.substr(at + n.size(), 1))) said.replace(at, n.size(), "~");
		if (Letters(std::regex_replace(said, OWN, "~")) > 1) english.emplace(f.text + "   ->   " + said, f.window);
	}
	Show(english, "." + key);
	Check(english.empty(), key + ": nothing in a window stays English, of " + std::to_string(texts.size()), double(english.size()));
	/* And money and numbers as they are written there. */
	const Style style = StyleOf(&real);
	Finish(real, style);
	static const std::regex USUAL("\\$ [0-9]|(^|[^0-9.,])[0-9]{1,3},[0-9]{3}([^0-9]|$)|(^|[^0-9.,])[0-9]+\\.[0-9]{1,2}( (km|m|t|ha|ton|tonnen)\\b|%)");
	std::map<std::string, int> usual;
	if (style.groups == Style::Groups::Dot) for (const TextAt &f : texts) if (const std::string said = real.Say(f.text, f.place.c_str()); std::regex_search(said, USUAL)) usual.emplace(f.text + "   ->   " + said, f.window);
	Show(usual, "." + key);
	Check(usual.empty(), key + ": money and numbers as they are written there", double(usual.size()));
	if (const char *to = std::getenv("RV_SEEN")) { std::ofstream out(to + ("." + key), std::ios::app); for (const TextAt &f : texts) {
		std::string one = f.text + "\t" + real.Say(f.text, f.place.c_str());
		for (size_t at; (at = one.find('\n')) != std::string::npos;) one.replace(at, 1, "\\n"); // One line for each.
		out << f.window << "\t" << f.place << "\t" << one << "\n";
	} }
}

#ifdef PAGES
/** Longer words still fit: no button, title or column ends with dots where the English one does not. */
static void TestFit(const std::filesystem::path &file, const std::vector<std::pair<Window, Sheet>> &windows)
{
	std::ifstream in(file, std::ios::binary);
	Language l;
	std::vector<Language::Problem> wrong;
	l.Read(std::string((std::istreambuf_iterator<char>(in)), {}), wrong);
	Finish(l, StyleOf(&l));
	static Atlas atlas;
	std::unordered_map<std::string, std::string> known;
	std::map<std::string, int> cuts;
	for (const auto &[window, sheet] : windows) {
		std::map<std::string, std::string> said;
		PageLook look;
		look.wide = WideOf(window, sheet); look.tall = 900;
		auto dots = [&] { std::vector<std::string> out; for (const Element &i : Lay(sheet, look, atlas).items) if (i.kind == Element::Kind::Text && i.text.size() > 3 && i.text.ends_with("...")) out.push_back(i.text.substr(0, i.text.size() - 3)); return out; };
		const std::vector<std::string> usual = dots();
		look.say = [&](const std::string &s) { auto is = known.find(s); if (is == known.end()) is = known.emplace(s, l.Say(s)).first; said.emplace(is->second, s); return is->second; };
		for (const std::string &cut : dots()) {
			const auto is = std::find_if(said.begin(), said.end(), [&](const auto &s) { return s.first.find(cut) != std::string::npos; }); // It may be the second line.
			const std::string &english = is == said.end() ? cut : is->second;
			if (std::none_of(usual.begin(), usual.end(), [&](const std::string &u) { return english.find(u) != std::string::npos; })) cuts.emplace(english + "   ->   " + (is == said.end() ? "?" : is->first) + "   ->   " + cut + "...", int(window));
		}
	}
	Show(cuts, ".fit." + l.key);
	Check(cuts.empty(), l.key + ": fits everywhere, in windows: " + std::to_string(windows.size()), double(cuts.size()));
}
#else
static void TestFit(const std::filesystem::path &, const std::vector<std::pair<Window, Sheet>> &) {}
#endif

static void TestAll(int part, int parts)
{
	const auto english = English();
	auto w = Busy(3);
	std::set<std::string> names = Names(*w);
	std::vector<std::pair<Window, Sheet>> windows;
	const std::vector<TextAt> texts = AllTexts(*w, part, parts, windows);
	std::map<std::string, int> unknown;
	for (const TextAt &f : texts) if (!names.contains(f.text) && Letters(f.text) > 1 && !english->Knows(f.text)) unknown.emplace(f.text, f.window);
	for (int k = 0; k < int(BuildingKind::COUNT); k++) for (const char *name : {SpecOf(BuildingKind(k)).name, GreatOf(BuildingKind(k)).name}) if (name && !english->Knows(name)) unknown.emplace(name, 0); // In news and titles that this world may not have.
	Show(unknown, "");
	Check(unknown.empty(), "every text can be translated, of " + std::to_string(texts.size()), double(unknown.size()));
	names.merge(Same());
	std::error_code e;
	for (std::filesystem::directory_iterator f(TONGUES, e), end; !e && f != end; f.increment(e)) if (f->path().extension() == ".txt") { TestTongue(f->path(), texts, names); TestFit(f->path(), windows); }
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

/** words 2 4: the second of four parts. Without numbers: everything. */
int main(int count, char **given)
{
	const int part = count > 2 ? std::atoi(given[1]) - 1 : 0, parts = count > 2 ? std::max(1, std::atoi(given[2])) : 1;
	rvui::TestAll(part, parts);
	if (!part) rvui::TestWindow();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
