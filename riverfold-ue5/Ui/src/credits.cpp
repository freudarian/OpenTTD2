// Riverfold: who made the game, and what comes from others. Their licences ask that they are named in the game: title, maker, licence and source of each, and what was changed. See Docs/opening.md, "The credits".
#include "rvui/game.h"
#include "rvui/opening.h"
#include <algorithm>

namespace rvui {

namespace {
struct Work { const char *title, *maker, *license, *terms, *from, *link; bool music; }; ///< Terms: the page of the licence. From: what the page of `link` is called, when it is of more than this one.
constexpr Work WORKS[] = {
#include "credits.inl"
};

Act Web(const std::string &page) { Act a; a.web = page; return a; }
/** As its maker wrote it, in every language. */
Cell Exact(std::string text, Tone tone = Tone::Normal) { Cell c = Say(std::move(text), tone); c.exact = true; return c; }
Row Exactly(std::string text, Tone tone = Tone::Normal, const char *page = nullptr) { Row r; r.cells = {Exact(std::move(text), tone)}; if (page) r.act = Web(page); return r; }
/** The address without what every address has. Too long for a column: only the site, and a click still goes to the page. */
std::string Short(std::string page)
{
	page.erase(0, page.find("//") + 2);
	if (page.starts_with("www.")) page.erase(0, 4);
	if (page.ends_with('/')) page.pop_back();
	return page.size() > 32 ? page.substr(0, page.find('/')) : page;
}
Cell Linked(std::string text, const char *page) { Cell c = Exact(std::move(text)); c.act = Web(page); return c; }
Column Head(std::string title, bool grows = false) { Column c; c.title = std::move(title); c.grows = grows; return c; }

void OfRiverfold(Sheet &s)
{
	Part maker;
	maker.rows = {Sentence("Riverfold is made by Cooler Sheep.", Tone::Title)}; // The public name of the maker, the same in every language.
	s.parts.push_back(std::move(maker));
	/* Word for word as Epic asks in its terms for Unreal ("Proprietary Notices and Attribution"). The year: that of the version. */
	Part engine;
	engine.rows = {Exactly("Riverfold uses Unreal\u00AE Engine. Unreal\u00AE is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere."),
		Exactly("Unreal\u00AE Engine, Copyright 1998 \u2013 2027, Epic Games, Inc. All rights reserved.")};
	s.parts.push_back(std::move(engine));
	struct Piece { const char *what, *name, *maker, *license, *terms, *link; };
	static constexpr Piece PIECES[] = {
		{"Letters in windows", "Nunito", "The Nunito Project Authors", "SIL OFL 1.1", "https://openfontlicense.org/", "https://github.com/googlefonts/nunito"},
		{"Letters on signs", "Bevan", "The Bevan Project Authors", "SIL OFL 1.1", "https://openfontlicense.org/", "https://github.com/googlefonts/BevanFont"},
		{"Secret lines between players", "Monocypher", "Loup Vaillant, Michael Savage, Fabio Scotoni", "CC0 1.0", "https://creativecommons.org/publicdomain/zero/1.0/", "https://monocypher.org/"},
		{"Names of towns, a selection", "GeoNames", "geonames.org", "CC BY 4.0", "https://creativecommons.org/licenses/by/4.0/", "https://www.geonames.org/"},
	};
	Part list;
	list.kind = Part::Kind::Table; list.title = "Also in the game";
	list.columns = {Head("What"), Head("Name"), Head("By", true), Head("License"), Head("Source")};
	for (const Piece &p : PIECES) { Row r; r.key = s.parts.size() + list.rows.size(); r.cells = {Say(p.what), Exact(p.name), Exact(p.maker), Linked(p.license, p.terms), Linked(Short(p.link), p.link)}; list.rows.push_back(std::move(r)); }
	list.total = int32_t(list.rows.size());
	s.parts.push_back(std::move(list));
	/* As the university asks. */
	Part walks;
	walks.title = "How people walk";
	walks.rows = {Exactly("The data used in this project was obtained from mocap.cs.cmu.edu. The database was created with funding from NSF EIA-0196217.", Tone::Dim, "http://mocap.cs.cmu.edu/")};
	s.parts.push_back(std::move(walks));
}

/** Two makers, beside each other. All songs of one have the same licence and come from the same page. */
void OfMusic(Sheet &s)
{
	Part words;
	words.rows = {Sentence("Changed for the game: made equally loud, the loudest peaks made softer, silence at the ends cut off, and saved as Ogg Vorbis.", Tone::Dim)};
	s.parts.push_back(std::move(words));
	std::vector<const Work *> makers;
	for (const Work &w : WORKS) if (w.music && std::none_of(makers.begin(), makers.end(), [&](const Work *m) { return std::string(m->maker) == w.maker && std::string(m->terms) == w.terms && std::string(m->link) == w.link; })) makers.push_back(&w);
	for (size_t i = 0; i < makers.size(); i++) {
		const Work &m = *makers[i];
		const Part::Side side = i % 2 ? Part::Side::Right : Part::Side::Left;
		Part who, songs;
		who.side = songs.side = side;
		who.rows = {Exactly(m.maker, Tone::Title), Exactly(std::string("Licensed under Creative Commons: By Attribution ") + (m.license + 6), Tone::Normal, m.terms), Exactly(m.terms, Tone::Dim, m.terms)}; // In the words that Kevin MacLeod asks for.
		songs.kind = Part::Kind::Table;
		songs.columns = {Head("", true)};
		for (const Work &w : WORKS) if (w.music && std::string(w.maker) == m.maker && std::string(w.terms) == m.terms && std::string(w.link) == m.link) { Row r; r.key = songs.rows.size() + 1; r.cells = {Exact(w.title)}; r.cells[0].icon = "Music"; songs.rows.push_back(std::move(r)); }
		songs.total = int32_t(songs.rows.size());
		s.parts.push_back(std::move(who)); s.parts.push_back(std::move(songs));
		Part from;
		from.side = side;
		from.rows = {Exactly(m.from, Tone::Normal, m.link), Exactly(m.link, Tone::Dim, m.link)};
		s.parts.push_back(std::move(from));
	}
}

void OfSounds(Sheet &s, const Ask &ask)
{
	Part words;
	words.rows = {Sentence("These recordings by others were cut, made even in loudness, turned into loops and mixed for the game.", Tone::Dim)};
	s.parts.push_back(std::move(words));
	Part list, terms;
	list.kind = Part::Kind::Table;
	list.columns = {Head("Recording"), Head("By"), Head("License", true), Head("Source")}; // So the two long ones share what there is.
	std::vector<std::string> known;
	for (const Work &w : WORKS) {
		if (w.music) continue;
		Row r;
		r.key = list.rows.size() + 1;
		r.cells = {Exact(w.title), Exact(w.maker, Tone::Dim), Linked(w.license, w.terms), Linked(Short(w.link), w.link)};
		list.rows.push_back(std::move(r));
		if (std::find(known.begin(), known.end(), w.license) == known.end()) { known.push_back(w.license); terms.rows.push_back(Exactly(std::string(w.license) + ": " + w.terms, Tone::Dim, w.terms)); }
	}
	/* Only what fits: the wheel over a list changes Ask::from. */
	list.total = int32_t(list.rows.size());
	const int32_t count = std::max(1, ask.count);
	list.from = s.from = std::clamp(ask.from, 0, std::max(0, list.total - count));
	list.rows.erase(list.rows.begin(), list.rows.begin() + list.from);
	if (int32_t(list.rows.size()) > count) list.rows.resize(size_t(count));
	s.parts.push_back(std::move(list));
	s.parts.push_back(std::move(terms));
}
} // namespace

Sheet MakeCredits(const Ask &ask)
{
	Sheet s;
	s.title = "Credits"; s.icon = "Credits";
	static constexpr struct { const char *icon, *text, *tip; } TABS[] = {{"Game", "Riverfold", "What the game is made with"}, {"Music", "Music", "Who made the songs"}, {"Sound", "Sounds", "Who recorded the sounds"}, {"Rules", "Before you play", "What you agreed to"}};
	const int tab = std::clamp(ask.tab, 0, int(std::size(TABS)) - 1);
	Part tabs;
	tabs.kind = Part::Kind::Buttons;
	for (int i = 0; i < int(std::size(TABS)); i++) {
		Ask to = ask;
		to.tab = i; to.from = 0;
		Button b = Press(1 + i, TABS[i].icon, TABS[i].text, TABS[i].tip, Go(to));
		b.shape = Shape::Tab; b.pressed = i == tab;
		tabs.buttons.push_back(std::move(b));
	}
	s.parts.push_back(std::move(tabs));
	if (tab == 0) OfRiverfold(s);
	else if (tab == 1) OfMusic(s);
	else if (tab == 2) OfSounds(s, ask);
	else { Part terms; for (const char *term : AgreedTerms()) terms.rows.push_back(Sentence(term)); s.parts.push_back(std::move(terms)); }
	if (tab < 3) { Part hint; hint.rows = {Sentence("A click on a license or a source opens its page in your browser.", Tone::Dim)}; s.parts.push_back(std::move(hint)); }
	return s;
}

} // namespace rvui
