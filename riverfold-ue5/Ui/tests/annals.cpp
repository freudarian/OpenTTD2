// Riverfold: the history book of a company, and the achievements of the player.
#include "look.h"
#include "rvui/company.h"
#include "rvui/likes.h"
#include "rvui/medals.h"
#include "rvui/shelf.h"

namespace rvui {

static void Seen(const Sheet &s, const Ask &ask, const std::string &name)
{
	const std::string bad = Wrong(s, ask);
	if (!bad.empty()) std::printf("     %s: %s\n", name.c_str(), bad.c_str());
	if (!bad.empty() || s.gone) Check(false, name);
#ifdef PAGES
	Shown(s, name);
#endif
}
static const Button *Find(const Sheet &s, int32_t id) { for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.id == id) return &b; return nullptr; }

static void TestBook(const World &w)
{
	Ask ask;
	ask.window = Window::History;
	size_t pages = 0, rides = 0, photos = 0;
	for (auto &[id, c] : w.Money()->companies) {
		ask.about = id; ask.tab = 0;
		for (int turn = 0; turn < 300; turn++) {
			const Sheet s = Make(w, ask);
			Seen(s, ask, "book-" + std::to_string(id) + "-" + std::to_string(ask.tab));
			pages++;
			for (const Row &r : s.parts[0].rows) { for (const Cell &x : r.cells) rides += x.ride.has_value(); photos += r.cells[0].picture; }
			const Button *next = Find(s, 2);
			if (!next || !next->enabled) break;
			ask = *next->act.go;
		}
	}
	Check(pages > w.Money()->companies.size() * 3, "each company has a book with a page for each year", double(pages));
	Check(rides > 0 && photos > 0, "with pictures of the first vehicles, and photos", double(rides));
	ask.about = 99; ask.tab = 0;
	Check(Make(w, ask).gone, "a company that never was has none");
}
static void TestMedals(World &w)
{
	auto &e = const_cast<Economy &>(*w.Money());
	Taste taste;
	taste.lessons = 2 | 4;
	Ask ask;
	ask.window = Window::Medals; ask.taste = std::make_shared<Taste>(taste);
	Check(!NoMedals(w).empty() && !Earn(FeatsOf(w, 1), taste), "nothing is earned with money that has no end");
	Seen(Make(w, ask), ask, "medals-none");
	e.settings[Setting::Unlimited] = 0;
	std::vector<MedalNote> notes;
	uint8_t best = 1;
	for (auto &[id, c] : e.companies) if (c.delivered_ever > e.companies.at(best).delivered_ever) best = id;
	ask.company = best;
	Check(Earn(FeatsOf(w, best), taste, &notes) && notes.size() == taste.medals.size() && taste.medals.size() > 4, "a company that works earns some", double(taste.medals.size()));
	for (const MedalNote &n : notes) std::printf("     %s %d\n", n.name, n.level);
	Check(!Earn(FeatsOf(w, best), taste, &notes), "and each of them once");
	Taste again;
	ReadLikes(again, TextOfLikes(taste));
	Check(again.medals == taste.medals, "they are kept with what the player likes");
	ask.taste = std::make_shared<Taste>(taste);
	Seen(Make(w, ask), ask, "medals");
	static const Shelf EMPTY;
	Seen(Make(EMPTY, ask), ask, "medals-menu");
	std::set<std::string> names;
	for (const FeatSpec &f : Feats()) { names.insert(f.name); Check(f.need[0] > 0 && (!f.need[1] || f.need[1] > f.need[0]) && (!f.need[2] || f.need[2] > f.need[1]), std::string(f.name) + ": each step asks more"); }
	Check(names.size() == size_t(FEATS), "each has its own name");
	e.settings[Setting::Unlimited] = 1;
}

} // namespace rvui

int main()
{
	const char *years = std::getenv("RV_YEARS");
	auto w = rvui::Busy(years ? std::atoi(years) : 3);
	rvui::TestBook(*w);
	rvui::TestMedals(*w);
	std::printf("%d failed\n", failures);
	return failures != 0;
}
