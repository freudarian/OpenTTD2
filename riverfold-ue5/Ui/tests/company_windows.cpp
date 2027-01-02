// Riverfold: tests of the windows for companies.
#include "look.h"
#include "rvui/tools.h"
#include "rvui/kept.h"
#include "rvui/company.h"
#include "rvui/game.h"
#ifdef FACES
#include "rvart/face.h"
#include "rvart/seat.h"
#include "rvart/train.h"
#endif

namespace rvui {

static Ask For(Window window, uint8_t company, uint32_t about = 0, int32_t tab = 0) { Ask a; a.window = window; a.company = a.player = company; a.about = about; a.tab = tab; return a; }
static const Button *Of(const Sheet &s, int32_t id) { for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.id == id) return &b; return nullptr; }
/** Does what the game does with a click. Gives the first message when something is refused. */
static std::string Click(World &w, Ask &ask, const Act &a)
{
	for (const Command &c : a.commands) if (const Result r = w.Do(c, Threads); !r.ok) return r.message.empty() ? "refused" : r.message;
	if (a.go) ask = *a.go;
	return "";
}

/** Somebody who has kept two faces. */
static Ask WithFaces(Ask ask)
{
	auto kept = std::make_shared<Album>();
	kept->faces = {{"Ida of the north", {0, 1, 2, 3, 4, 5, 6, 7, 8, 9}}, {"Old Tom", {90, 81, 72, 63, 54, 45, 36, 27, 18, 9}}};
	Taste taste;
	taste.kept = kept;
	ask.taste = std::make_shared<const Taste>(taste);
	return ask;
}

static void TestLook()
{
	/* RV_YEARS: longer, for pictures. */
	auto w = Busy(std::getenv("RV_YEARS") ? std::atoi(std::getenv("RV_YEARS")) : 3);
	const uint8_t me = w->Money()->League((const Outside &)*w).front().company;
	uint8_t other = 0;
	for (auto &[id, c] : w->Money()->companies) if (id != me) other = id;
	if (const char *f = std::getenv("RV_JSON")) { std::ofstream out(std::string(f) + "/companies.json"); out << "{"; for (auto &[id, c] : w->Money()->companies) out << (id == w->Money()->companies.begin()->first ? "" : ",") << '"' << int(id) << "\":[" << int(c.colours[0]) << ',' << int(c.colours[1]) << ']'; out << "}"; }
	struct Case { const char *name; Ask ask; };
	std::vector<Case> all = {
		{"company", For(Window::Company, me)}, {"company-rating", For(Window::Company, me, 0, 1)}, {"company-colours", For(Window::Company, me, 0, 2)}, {"company-other", For(Window::Company, me, other)}, {"company-other-rating", For(Window::Company, me, other, 2)},
		{"face", For(Window::FaceMaker, me)}, {"face-kept", WithFaces(For(Window::FaceMaker, me))}, {"books", For(Window::Books, me)}, {"books-other", For(Window::Books, me, other)}, {"subsidies", For(Window::Subsidies, me)}, {"league", For(Window::League, me)}, {"final", For(Window::Final, me)}, {"final-gone", For(Window::Final, 99)},
	};
	for (int i = 0; i < int(GraphTab::COUNT); i++) all.push_back({"graphs", For(Window::Graphs, me, 0, i)});
	for (int i = 1; i <= ROWS; i++) { Ask a = For(Window::Books, me); a.other = uint32_t(i); a.count = 6; all.push_back({"books-row", a}); }
	for (Case &c : all) {
		const std::string name = std::string(c.name) + (c.ask.tab && !std::strncmp(c.name, "graphs", 6) ? std::to_string(c.ask.tab) : "") + (c.ask.other ? std::to_string(c.ask.other) : "");
		const auto start = std::chrono::steady_clock::now();
		const Sheet s = Make(*w, c.ask);
		const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
		Show(s); Keep(s, name);
		const std::string bad = Wrong(s, c.ask);
		Check(bad.empty() && !s.gone, name + " " + bad);
		Check(Stamp(*w, c.ask) == s.stamp, name + " gives the same stamp again");
		if (ms > 1) std::printf("     %s: %.2f ms\n", name.c_str(), ms);
		/* Pages that a click opens have the right form too. */
		for (const Part &p : s.parts) for (const Row &r : p.rows) if (r.act && r.act->go && r.act->go->window >= Window::Company) { const std::string next = Wrong(Make(*w, *r.act->go), *r.act->go); Check(next.empty(), name + ", after a click: " + next); }
	}
	Check(Make(*w, For(Window::Company, me, 77)).gone, "a company that does not exist is gone");
	/* After a bankruptcy: a new company in the same world, where all is free. */
	const Ask none = For(Window::Final, 0);
	const Sheet end = Make(*w, none);
	const size_t before = w->Money()->companies.size();
	bool pressed = false;
	for (const Part &p : end.parts) for (const Button &b : p.buttons) if (b.text == "Go on in Creative" && b.enabled) { pressed = true; for (const Command &c : b.Do({}).commands) Check(w->Do(c, Threads).ok, "going on after the end"); }
	Check(pressed && w->Creative() && w->Money()->companies.size() == before + 1, "a new company in Creative");
}

static void TestBooks()
{
	auto w = Busy(3);
	for (auto &[id, c] : w->Money()->companies) {
		const Sheet s = Make(*w, For(Window::Books, id));
		for (const Part &p : s.parts) if (p.kind == Part::Kind::Table) {
			std::map<uint64_t, const Row *> rows;
			for (const Row &r : p.rows) rows[r.key] = &r;
			for (size_t y = 1; y < p.columns.size(); y++) {
				double income = 0, costs = 0;
				bool in = true;
				for (const Row &r : p.rows) { if (r.key == 102) in = false; if (r.key == 103) break; if (r.key < 100) (in ? income : costs) += r.cells[y].number; }
				Check(income == rows[101]->cells[y].number && costs == rows[102]->cells[y].number && income + costs == rows[103]->cells[y].number, "the rows of the books add up");
			}
			Check(rows[104]->cells.back().number == double(c.cash), "the books end with the money of now");
		}
		/* What a row came from is the whole row. */
		for (int i = 1; i <= ROWS; i++) {
			Ask a = For(Window::Books, id);
			a.other = uint32_t(i); a.count = 500;
			const Sheet d = Make(*w, a);
			const Part &list = d.parts.front();
			double sum = 0;
			for (const Row &r : list.rows) sum += r.cells.back().number;
			if (list.total <= 500) Check(sum == double(c.years.back().rows[size_t(i - 1)]), std::string("all of the row ") + NameOf(rv::Row(i - 1)));
		}
	}
}

static void TestPress()
{
	auto w = Busy(1, 3);
	const uint8_t me = w->Money()->companies.begin()->first, other = std::next(w->Money()->companies.begin())->first;
	auto mine = [&]() -> const Company & { return w->Money()->companies.at(me); };
	Ask ask = For(Window::Company, me);
	auto press = [&](int32_t id, const Given &given = {}) -> std::string {
		const Sheet s = Make(*w, ask);
		const Button *b = Of(s, id);
		if (!b) return "no button";
		if (!b->enabled) return "not enabled: " + b->why;
		return Click(*w, ask, b->Do(given));
	};
	Given text;
	text.text = "Slow Snail Lines";
	Check(press(10, text).empty() && mine().name == text.text, "a new name for the company");
	text.text = "Ida Quill";
	Check(press(11, text).empty() && mine().manager == text.text && mine().name == "Slow Snail Lines", "a new name for the manager");
	/* Every step that is enabled is accepted, until nothing is left. */
	int steps = 0;
	std::string no;
	while (Of(Make(*w, ask), 32)->enabled && steps++ < 100 && no.empty()) no = press(32);
	Check(no.empty() && (mine().loan == 0 || mine().cash < 25000000), "pay back step by step " + no);
	Check(press(30).empty() && mine().loan == 25000000, "borrow one step");
	Check(press(31).empty() && !Of(Make(*w, ask), 30)->enabled && !Of(Make(*w, ask), 31)->enabled, "borrow all");
	/* Above the most, as after buying a company that has a loan. */
	Company &rich = const_cast<Company &>(mine());
	rich.loan += 700000000;
	Check(Of(Make(*w, ask), 30)->why.find("comes on top") != std::string::npos, "why a loan above the most can't grow: " + Of(Make(*w, ask), 30)->why);
	rich.loan -= 700000000;
	Check(mine().cash < mine().loan || press(33).empty(), "pay back all");

	/* The face. */
	Check(press(12).empty() && ask.window == Window::FaceMaker, "to the face");
	Check(!Of(Make(*w, ask), 32)->enabled, "nothing to keep yet");
	Given pick;
	pick.number = 17;
	Check(press(12, pick).empty() && ask.Filter(2) == 17, "other hair");
	const uint64_t before = w->Digest();
	std::set<std::vector<int32_t>> seen;
	for (int i = 0; i < 20; i++) { press(30); seen.insert(ask.filter); }
	Check(seen.size() == 20 && w->Digest() == before, "twenty faces by chance, and the world does not know");
	const std::vector<int32_t> chosen = ask.filter;
	Check(press(32).empty() && ask.window == Window::Company, "keep the face");
	bool same = true;
	for (size_t i = 0; i < size_t(FACE_PARTS); i++) same &= mine().face[i] == chosen[i];
	Check(same && Settled(mine().face) == mine().face, "it is this face, and it stays so");

	/* Colours. */
	ask.tab = 2;
	auto paint = [&](size_t row, int32_t button, int64_t colour) { const Sheet s = Make(*w, ask); const Button &b = s.parts[1].rows[row].buttons[size_t(button - 1)]; if (!b.enabled) return b.why; for (const Option &o : b.input.options) if (o.value == colour && !o.enabled) return o.why; Given g; g.number = colour; return Click(*w, ask, b.Do(g)); };
	const int taken = w->Money()->companies.at(other).colours[0];
	int free = 0;
	for (bool again = true; again; free += again) { again = false; for (auto &[id, c] : w->Money()->companies) again |= c.colours[0] == free; }
	Check(!paint(0, 1, taken).empty() && paint(0, 1, free).empty() && mine().colours[0] == free, "a first colour that nobody has");
	Check(paint(0, 2, taken).empty() && mine().colours[1] == taken && mine().colours[0] == free, "any second colour");
	Check(paint(6, 1, 9).empty() && mine().liveries.at(Livery::Bus)[0] == 9 && mine().liveries.at(Livery::Bus)[1] == taken, "buses in their own colour");
	Check(paint(6, 3, 0).empty() && !mine().liveries.contains(Livery::Bus) && !paint(6, 3, 0).empty(), "and back again");

	/* Another company. */
	ask = For(Window::Company, me, other);
	Check(press(40).empty() && Of(Make(*w, ask), 40)->pressed && press(40).empty() && !Of(Make(*w, ask), 40)->pressed, "share tracks, and not");
	Check(press(41).empty() && Of(Make(*w, ask), 41)->pressed && press(41).empty() && !Of(Make(*w, ask), 41)->pressed, "share stations, and not");
	Check(w->Do({other, TrainCommand{LetIn{me}}, other}, Threads).ok && Of(Make(*w, ask), 40), "the other one shares its tracks");
	const auto &news = w->Money()->news;
	Check(std::any_of(news.begin(), news.end(), [&](const News &n) { return n.kind == NewsKind::CompanyShares && n.company == me && n.actor == other; }), "and the news tells it");
	const auto says = [&] { const Sheet s = Make(*w, ask); return std::any_of(s.parts.begin(), s.parts.end(), [](const Part &p) { return p.rows.size() == 1 && p.rows[0].cells[0].text.starts_with("Your trains may use their tracks"); }); };
	Check(says(), "the window says so");
	w->Do({other, TrainCommand{LetIn{me, false}}, other}, Threads);
	Check(!says(), "until it is over");
	const Command question{me, EconomyCommand{AskToShare{other, true}}, me};
	Check(w->Do(question, Threads).ok && !w->Do(question, Threads).ok, "one question about sharing, and not again at once");
	const Sheet s = Make(*w, ask);
	if (const Button *b = Of(s, 42); b->enabled) {
		const int64_t had = w->Money()->companies.at(other).cash;
		for (int64_t much : {b->input.least, b->input.number}) { Given g; g.number = much; Check(press(42, g).empty(), "give money"); }
		Check(w->Money()->companies.at(other).cash == had + b->input.least + b->input.number, "it has arrived");
		const Sheet again = Make(*w, ask);
		Given g;
		g.number = Of(again, 42)->input.most;
		Check(!Of(again, 42)->enabled || press(42, g).empty(), "give all that may be given");
	} else Check(mine().cash - mine().loan < 1000000, "nothing to give");
	/* The headquarters: somewhere near a town there is room. */
	ask = For(Window::Company, me);
	bool built = false;
	for (const TownSpot &t : w->Here().towns) for (int i = 0; i < 40 && !built; i++) { 
		const Hand h = Take(*w, *Of(Make(*w, ask), 21)->act.go);
		const Vec2 at{t.centre.x + 300 + 60 * i, t.centre.y + 200};
		const Act a = Use(*w, h, {at, true, true}).act;
		built = !a.commands.empty() && w->Do(a.commands[0], Threads).ok;
	}
	Check(built && mine().head.built, "build the headquarters");
	Check(Of(Make(*w, ask), 20) && Of(Make(*w, ask), 20)->act.look, "and go there");

	Best a = BestOf(*w, me), b = BestOf(*w, other);
	Check(a.company == mine().name && BestOf(*w, 99).company.empty(), "the best results");
	const Part best = BestList({a, b, b}, b);
	Check(best.rows.size() == 3 && std::count_if(best.rows.begin(), best.rows.end(), [](const Row &r) { return r.picked; }) == 1, "the result of now is marked once");
	Shelf shelf;
	Ask scores;
	scores.window = Window::Scores;
	Check(Make(shelf, scores).parts[0].rows.empty(), "high scores: none yet");
	shelf.best = {b, a};
	const Sheet high = Make(shelf, scores);
	Check(!high.gone && high.parts[0].rows.size() == 2, "high scores from the shelf");
}

static void TestFaces()
{
	bool good = true;
	uint32_t n = 1;
	for (int i = 0; i < 100000; i++) {
		std::array<uint8_t, rv::FACE_PARTS> parts;
		for (uint8_t &p : parts) { n = n * 1664525u + 1013904223u; p = uint8_t(n >> 24); }
		const auto out = Settled(parts);
		for (size_t k = 0; k < out.size(); k++) good &= out[k] < FACE_CHOICES[k];
		good &= Settled(out) == out;
#ifdef FACES
		good &= out == art::Settled(parts);
#endif
	}
#ifdef FACES
	for (size_t k = 0; k < FACE_CHOICES.size(); k++) good &= FACE_CHOICES[k] == art::FACE_CHOICES[k];
	Check(good, "faces are the same as those of the models");
	/* Somebody has to sit in everything that pulls. */
	for (size_t i = 0; i < size_t(art::Car::End) && i < TrainModels().size(); i++) if (TrainModels()[i].power > 0) Check(art::SeatOf(art::Car(i)).cab != art::Cab::None, TrainModels()[i].name + std::string(" has a driver's place"));
#else
	Check(good, "faces stay within their choices");
#endif
}

} // namespace rvui

int main(int count, char **args)
{
	const std::string part = count > 1 ? args[1] : "";
	if (part.empty() || part == "look") rvui::TestLook();
	if (part.empty() || part == "books") rvui::TestBooks();
	if (part.empty() || part == "press") rvui::TestPress();
	if (part.empty() || part == "faces") rvui::TestFaces();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
