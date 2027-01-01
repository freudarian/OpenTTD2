// Riverfold: checks of the newspaper, small news and advice.
#include "rv/paper.h"
#include <cstdio>
#include <set>

using namespace rv;
static int failures = 0;
static void Check(bool ok, const std::string &what, double value = 0) { std::printf("%s  %s (%.4g)\n", ok ? "ok  " : "FAIL", what.c_str(), value); failures += !ok; }

int main()
{
	Economy e(1, Settings(), Area{});
	auto year = [&](int y) { e.clock.calendar = DayOf(y, 6, 1); };
	auto arrive = [&](const std::string &name, uint8_t actor, int weight = 2) { e.Tell(NewsKind::FirstArrival, weight, 0, {Party::Type::Town, 1}, 5000, 5000, "The first train arrives in " + name + ".", name, actor); };
	year(1925);
	arrive("Old Mill", 1);
	NewsDesk desk(1, "Oakford", 77);
	desk.Read(e);
	Check(!desk.NextPage(0) && desk.past.size() == 1, "a loaded game begins quietly, and its news is in the list");
	Check(desk.paper.find("Oakford") != std::string::npos, "the paper is called after the town: " + desk.paper);

	/* Pages. */
	arrive("Brookside", 1);
	desk.Read(e);
	std::optional<Page> p = desk.NextPage(10);
	Check(p && p->look == PageLook::Place && p->has_place && p->era == PaperEra::Engraved && p->date == "1 June 1925", "a first arrival is a page with the place");
	if (p) std::printf("      %s, %s\n      %s\n      %s\n", p->paper.c_str(), p->date.c_str(), p->headline.c_str(), p->text.c_str());
	Check(!desk.NextPage(11), "one page at a time");
	std::set<std::string> versions;
	std::string before;
	bool twice = false, named = true;
	double now = 100;
	for (int i = 0; i < 8; i++) {
		arrive("Brookside", 1);
		desk.Read(e);
		p = desk.NextPage(now += 60);
		if (!p) { named = false; break; }
		twice |= p->headline == before; before = p->headline;
		named &= p->headline.find('@') == std::string::npos && p->headline.find("Brookside") != std::string::npos;
		versions.insert(p->headline);
	}
	Check(versions.size() >= 3 && !twice && named, "the headlines change each time", double(versions.size()));
	bool all = true;
	for (int k = 0; k < int(NewsKind::COUNT); k++) for (const char *who : {"", "Name"}) {
		e.Tell(NewsKind(k), 2, 1, {}, 0, 0, "Something happens.", who, 1, 3);
		desk.Read(e);
		p = desk.NextPage(now += 60);
		if (desk.choice[size_t(GroupOf(NewsKind(k)))].mine == Show::Small) { all &= !p; continue; }
		all &= p && !p->headline.empty() && p->headline.find('@') == std::string::npos && p->headline != "News";
	}
	Check(all, "each kind of news has a headline, with and without a name");
	Check(EraOf(1950) == PaperEra::BlackAndWhite && EraOf(2020) == PaperEra::Colour, "colour comes later");

	/* Mine, others, and what is not for me. */
	while (desk.NextPage(now += 60)) {}
	while (desk.NextLine(now += 60)) {}
	arrive("Rival End", 2);
	desk.Read(e);
	std::optional<Line> l = desk.NextLine(now += 60);
	Check(!desk.NextPage(now += 60) && l && !l->mine, "the first train of a rival is a small line");
	desk.choice[size_t(NewsGroup::Arrivals)] = {Show::Off, Show::Page};
	arrive("Mine", 1); arrive("Theirs", 2);
	desk.Read(e);
	p = desk.NextPage(now += 60);
	Check(p && p->text.find("Theirs") != std::string::npos && !desk.NextPage(now += 60) && !desk.NextLine(now), "the player chooses for own news and for others");
	size_t size = desk.past.size();
	e.Tell(NewsKind::YearEnds, 1, 2, {}, 0, 0, "A secret of company 2.");
	desk.Read(e);
	Check(desk.past.size() == size, "news for one company stays there");

	/* An hour with a large network: it never piles up. */
	for (int i = 0; i < 300; i++) {
		NewsKind kind = i % 3 ? NewsKind::IndustryGrows : NewsKind::IndustryOpens;
		e.Tell(kind, i % 3 ? 1 : 2, 0, {}, 1000, i, "Works " + std::to_string(i) + " changes.", "Works " + std::to_string(i));
	}
	desk.Read(e);
	int pages = 0, lines = 0, most = 0;
	std::string joined;
	for (double t = now + 100; t < now + 400; t += 1) { pages += desk.NextPage(t).has_value(); if (auto q = desk.NextLine(t)) { lines++; if (q->count > most) { most = q->count; joined = q->text; } } }
	Check(pages <= 2 && lines <= 5 && most > 100, "300 messages become a few: " + joined, pages + lines);
	Check(desk.Find("works 17 ").size() == 1 && desk.Find("changes", NewsGroup::Industries).size() == 300 && desk.Find("changes", NewsGroup::Towns).empty(), "all of them are in the list, and can be found");

	/* A quiet day: a small story fills the page, but not an old one and not soon after another page. */
	NewsDesk calm(1, "Oakford", 77);
	calm.Read(e);
	auto grows = [&] { e.Tell(NewsKind::TownGrows, 1, 0, {Party::Type::Town, 1}, 5000, 5000, "Brookside now has more than 1000 people.", "Brookside"); calm.Read(e); };
	grows();
	Check(!calm.NextPage(0) && !calm.NextPage(470), "small news is no page at first");
	p = calm.NextPage(490);
	Check(p && p->has_place && p->text.size() > 50 && p->text.find('@') == std::string::npos && p->text.starts_with("Brookside now"), "on a quiet day it is one, with a story: " + (p ? p->text : ""));
	grows();
	Check(!calm.NextPage(900), "not soon after another page");
	e.clock.calendar += 61;
	calm.Read(e);
	Check(!calm.NextPage(2000), "and not when it is old");

	/* Advice. */
	for (uint32_t i = 1; i <= 12; i++) desk.Advise(AdviceKind::Old, i, "Truck " + std::to_string(i), Fleet::Road, true, 100);
	desk.Advise(AdviceKind::Lost, 50, "Train 50", Fleet::Trains, false, 101);
	desk.Advise(AdviceKind::Loss, 51, "Train 51", Fleet::Trains, false, 101);
	desk.Solved(AdviceKind::Loss, 51);
	auto a = desk.NextAdvice(5000);
	Check(a && a->text == "Train 50 cannot find its way." && !a->remedy.empty(), "a lost train comes first: " + (a ? a->text + " " + a->remedy : ""));
	Check(!desk.NextAdvice(5010), "then there is time to do something");
	a = desk.NextAdvice(5100);
	Check(a && a->text == "12 trucks are getting old." && a->vehicles.size() == 12, a ? a->text : "nothing");
	desk.Advise(AdviceKind::Old, 3, "Truck 3", Fleet::Road, true, 200);
	Check(!desk.NextAdvice(5200), "not again in the same year, and nothing about solved problems");
	desk.Advise(AdviceKind::Old, 3, "Truck 3", Fleet::Road, true, 500);
	a = desk.NextAdvice(5300);
	Check(a && a->text == "Truck 3 is getting old.", "but after a year it does");
	std::printf(failures ? "%d FAILED\n" : "All good.\n", failures);
	return failures != 0;
}
