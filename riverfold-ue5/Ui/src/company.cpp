// Riverfold: the window of a company, and the one where players make their own face.
#include "rvui/kept.h"
#include "firm.h"
#include "rv/survey.h"
#include "rv/tuning.h"
#include <algorithm>
#include <cmath>

namespace rvui {

using namespace rv;

/** The colours of the palette, in the order of art::PaintOf. */
const char *PaintName(int number) { static const char *const PAINTS[COLOURS] = {"Pine", "Brick", "Harbour", "Honey", "Plum", "Copper", "Lagoon", "Olive", "Peony", "Chestnut", "Iris", "Clover", "Slate", "Cherry", "Lilac", "Midnight"}; return number >= 0 && number < COLOURS ? PAINTS[number] : ""; }

static Row Info(const char *icon, std::string what, Cell much, std::string tip = {})
{
	Row r = Fact(std::move(what), std::move(much));
	r.cells[0].icon = icon; r.cells[0].tip = std::move(tip);
	return r;
}
static void Tabs(const Ask &ask, bool own, Part &tabs)
{
	static const char *const ICONS[] = {"Companies", "League", "Colours"}, *const NAMES[] = {"Company", "Performance", "Colours"}, *const TIPS[] = {"Money, headquarters and manager", "How well the company does, part by part", "The colours of the company and its vehicles"};
	for (int i = 0; i < (own ? 3 : 2); i++) {
		Ask then = ask;
		then.tab = i; then.from = 0;
		Button b = Press(1 + i, ICONS[i], NAMES[i], TIPS[i], Go(then));
		b.pressed = ask.tab == i; b.shape = Shape::Tab;
		tabs.buttons.push_back(b);
	}
}

/* ---------------------------------------------------------------- The first page */

static Button Rename(const Ask &ask, int32_t id, const char *icon, const char *text, const std::string &now, std::string question, bool manager)
{
	Input in;
	in.need = Need::Text; in.question = question; in.text = now;
	return Press(id, icon, text, std::move(question), in, [ask, manager](const Given &g) {
		/* An empty name would leave everything as it is. */
		NameCompany c;
		(manager ? c.manager : c.name) = g.text;
		return Send(ask, {By(ask, EconomyCommand{c})});
	});
}
static void Own(const World &w, const Ask &ask, const Company &c, const Facts &facts, Sheet &s)
{
	const Economy &e = *w.Money();
	Part names;
	names.kind = Part::Kind::Buttons;
	names.buttons.push_back(Rename(ask, 10, "Edit", "Rename", c.name, "The name of your company", false));
	names.buttons.push_back(Rename(ask, 11, "Person", "Manager", c.manager, "Your own name", true));
	names.buttons.push_back(Press(12, "Dice", "Face", "Make your own face", Go(Open(ask, Window::FaceMaker))));
	s.parts.push_back(names);

	Part head;
	head.kind = Part::Kind::Buttons; head.title = "Headquarters";
	int64_t cost = e.Cost(tune::HEAD_COST);
	if (c.head.built && cost > 0) cost = std::max(cost, ValueOf(c, facts) * tune::HEAD_MOVE / 100);
	if (c.head.built) {
		Act look;
		look.look = Look{{c.head.x / 1000.0, c.head.y / 1000.0}, 220};
		head.buttons.push_back(Press(20, "Place", "Show", "Go to your headquarters. Its size: " + std::to_string(c.head.size + 1) + " of 5. It grows with your performance", look));
	}
	Input where;
	where.need = Need::Place; where.question = "Click where the headquarters must stand";
	Button put = Press(21, "Headquarters", c.head.built ? "Move" : "Build", (c.head.built ? "Move your headquarters to another place, for " : "Build your headquarters, for ") + Cash(cost), where, [ask](const Given &g) {
		return Send(ask, {By(ask, EconomyCommand{PlaceHead{int32_t(std::lround(g.place.x * 1000)), int32_t(std::lround(g.place.y * 1000)), 0}})});
	});
	if (!c.head.built) put.shape = Shape::Main;
	head.buttons.push_back(Grey(put, e.CannotPay(c.id, cost)));
	s.parts.push_back(head);

	Part loan;
	loan.kind = Part::Kind::Buttons; loan.title = "Loan";
	LoanButtons(w, ask, 30, loan);
	s.parts.push_back(loan);
}
static void Other(const World &w, const Ask &ask, const Company &c, Sheet &s)
{
	const Company *me = Firm(w, ask.company);
	if (!me) return;
	const Economy &e = *w.Money();
	const uint8_t id = c.id;
	Part deal;
	deal.kind = Part::Kind::Buttons; deal.title = "Work together";
	auto friendly = [&](int32_t n, const char *icon, const char *text, const std::string &on_tip, const std::string &off_tip, bool on, auto command) {
		Button b = Press(n, icon, text, on ? off_tip : on_tip, Send(ask, {By(ask, command)}));
		b.pressed = on; b.badge = on ? "Check" : "";
		deal.buttons.push_back(b);
	};
	auto habit = w.Rail()->habits.find(ask.company);
	const bool tracks = habit != w.Rail()->habits.end() && std::binary_search(habit->second.guests.begin(), habit->second.guests.end(), id);
	auto guest = w.Stops()->guests.find(ask.company);
	const bool stations = guest != w.Stops()->guests.end() && std::binary_search(guest->second.begin(), guest->second.end(), id);
	friendly(40, "Track", "Share tracks", "Let trains of " + c.name + " use your tracks", "Trains of " + c.name + " may use your tracks. Click to stop that", tracks, TrainCommand{LetIn{id, !tracks}});
	friendly(41, "Station", "Share stations", "Let vehicles of " + c.name + " stop at your stations", "Vehicles of " + c.name + " may stop at your stations. Click to stop that", stations, StationCommand{ShareStations{id, !stations}});

	/* What they give us, and what we could ask for. The computer never shares. */
	auto theirs = w.Rail()->habits.find(id);
	const bool in = theirs != w.Rail()->habits.end() && std::binary_search(theirs->second.guests.begin(), theirs->second.guests.end(), ask.company);
	auto host = w.Stops()->guests.find(id);
	const bool stop = host != w.Stops()->guests.end() && std::binary_search(host->second.begin(), host->second.end(), ask.company);
	if (in || stop) {
		Part given;
		given.rows.push_back(Sentence(in && stop ? "Your trains may use their tracks, and your vehicles may stop at their stations." : in ? "Your trains may use their tracks, but not stop at their stations." : "Your vehicles may stop at their stations. For trains you also need leave for their tracks.", Tone::Good));
		s.parts.push_back(given);
	}
	if (!c.computer) for (bool of_stations : {false, true}) if (!(of_stations ? stop : in)) deal.buttons.push_back(Press(44 + of_stations, "Chat", of_stations ? "Ask for stations" : "Ask for tracks", of_stations ? "Ask whether your vehicles may stop at the stations of " + c.name : "Ask whether your trains may use the tracks of " + c.name, Send(ask, {By(ask, EconomyCommand{AskToShare{id, of_stations}})}, c.name + " reads it in the news.")));

	/* Borrowed money cannot be given away. */
	const int64_t most = me->cash - me->loan;
	constexpr int64_t STEP = 1000000;
	Input gift;
	gift.need = Need::Number; gift.question = "How much to give to " + c.name; gift.measure = Measure::Money;
	gift.step = STEP; gift.least = STEP; gift.most = std::max(STEP, most / STEP * STEP); gift.number = std::clamp<int64_t>(most / 10 / STEP * STEP, gift.least, gift.most);
	Button give = Press(42, "Money", "Give money", "Give money to " + c.name + ", at most what is not borrowed", gift, [ask, id, name = c.name](const Given &g) { return Send(ask, {By(ask, EconomyCommand{GiveMoney{id, g.number}})}, name + " has your " + Cash(g.number) + "."); });
	give.badge = "Arrow";
	Grey(give, e.settings[Setting::Gifts] ? "" : "In this game companies cannot give each other money.");
	deal.buttons.push_back(Grey(give, most >= STEP ? "" : "You have no money of your own to give: the rest is borrowed."));

	const int64_t price = w.PriceOf(id), all = price + std::max<int64_t>(-c.cash, 0);
	Input sure;
	sure.need = Need::Sure; sure.question = "Buy " + c.name + " for " + Cash(all) + "? You get everything it owns, and its loan of " + Cash(c.loan) + ".";
	Button buy = Press(43, "Companies", "Buy", "Buy the whole company for " + Cash(all) + ", with its vehicles, stations and debts", sure, [ask, id, name = c.name](const Given &) { Act a = Send(ask, {By(ask, EconomyCommand{BuyCompany{id}})}, name + " is yours."); a.go = Open(ask, Window::Company); return a; });
	buy.badge = "Coin";
	if (c.for_sale) buy.shape = Shape::Main;
	Grey(buy, c.for_sale || e.settings[Setting::BuyHealthy] ? "" : "It is not for sale. A company in debt for a long time is.");
	deal.buttons.push_back(Grey(buy, e.CannotPay(ask.company, all)));
	s.parts.push_back(deal);
}
static void Overview(const World &w, const Ask &ask, const Company &c, bool own, Sheet &s)
{
	const Economy &e = *w.Money();
	const Facts facts = OutsideOf(w).FactsOf(c.id);
	const Rating rating = RatingOf(c, facts, e.costs_index);
	Part about;
	about.kind = Part::Kind::Facts;
	Cell manager = Say(c.manager, Tone::Title);
	manager.face = PortraitOf(c);
	about.rows.push_back(Info("Person", "Manager", manager));
	about.rows.push_back(Info("Calendar", "Since", Say(Date(c.founded + e.clock.calendar - e.clock.day)), c.computer ? "Led by the computer" : "Led by a player"));
	about.rows.push_back(Info("Companies", "Worth", Number(double(ValueOf(c, facts)), Measure::Money), "All that it owns, without the loan"));
	about.rows.push_back(Info("Money", "In the bank", Number(double(c.cash), Measure::Money, c.cash < 0 ? Tone::Bad : Tone::Normal)));
	Cell loan = Number(double(c.loan), Measure::Money);
	if (const int64_t most = e.MostLoan(); own && most > 0) { loan.share = std::clamp(double(c.loan) / double(most), 0.0, 1.0); loan.tip = c.loan > most ? "You may borrow up to " + Cash(most) + " yourself. The loan of a company that you buy comes on top" : "At most " + Cash(most); }
	about.rows.push_back(Info("Loan", "Loan", loan));
	if (!c.years.empty()) about.rows.push_back(Info("Report", "Profit this year", Number(double(c.years.back().Profit()), Measure::Money, Gain(c.years.back().Profit()))));
	about.rows.push_back(Info("Train", "Vehicles", Number(facts.vehicles, Measure::Count), facts.losing ? Count(facts.losing) + " of them lose money" : ""));
	Cell points = Number(rating.total, Measure::Count);
	points.share = rating.total / 1000.0; points.tip = TitleOf(rating.total);
	about.rows.push_back(Info("League", TitleOf(rating.total), points, "Performance, out of 1,000"));
	s.parts.push_back(about);

	if (c.for_sale || c.cash < 0) {
		Part trouble;
		trouble.rows.push_back(Sentence(c.for_sale ? (own ? "Your company is for sale. Pay the debts, or somebody buys it, or it closes." : "This company is for sale.") : own ? "Your company is in debt. Borrow, sell something, or stop vehicles that lose money." : "This company is in debt.", c.for_sale ? Tone::Bad : Tone::Warning));
		trouble.rows.back().cells[0].icon = "Warning";
		s.parts.push_back(trouble);
	}
	if (own) Own(w, ask, c, facts, s); else Other(w, ask, c, s);

	Part more;
	more.kind = Part::Kind::Buttons;
	more.buttons.push_back(Press(50, "Report", "Books", "Income and costs by year", Go(Open(ask, Window::Books, c.id))));
	more.buttons.push_back(Press(51, "Graph", "Graphs", "All companies through the years", Go(Open(ask, Window::Graphs, c.id))));
	more.buttons.push_back(Press(52, "League", "League", "Who does best", Go(Open(ask, Window::League))));
	if (!own && c.head.built) {
		Act look;
		look.look = Look{{c.head.x / 1000.0, c.head.y / 1000.0}, 220};
		more.buttons.push_back(Press(20, "Headquarters", "Show", "Go to the headquarters of " + c.name, look));
	}
	if (own) {
		Ask map = Open(ask, Window::Map);
		map.tab = int32_t(MapView::Profit);
		more.buttons.push_back(Press(54, "Map", "Profit", "A map of your lines: which earn money and which lose it", Go(map)));
	}
	more.buttons.push_back(Press(55, "Story", "History book", own ? "What your company did, year after year" : "What this company did, year after year", Go(Open(ask, Window::History, c.id))));
	if (own) more.buttons.push_back(Press(56, "Medal", "Achievements", "The medals that you have earned", Go(Open(ask, Window::Medals))));
	if (own) more.buttons.push_back(Press(53, "Subsidy", "Subsidies", "Connections that pay extra", Go(Open(ask, Window::Subsidies))));
	s.parts.push_back(more);
}

/* ---------------------------------------------------------------- Performance */

static void Performance(const World &w, const Company &c, Sheet &s)
{
	static const char *const ICONS[Rating::PARTS] = {"Train", "Station", "Sad", "Clock", "Up", "Goods", "List", "Money", "Loan"};
	static const char *const NAMES[Rating::PARTS] = {"Vehicles that earn", "Stations served", "Weakest vehicle", "Weakest quarter", "Best quarter", "Carried in a year", "Kinds of cargo", "In the bank", "Small loan"}, *const ADVICE[Rating::PARTS] = {"Vehicles that made a profit last year", "A vehicle came here in the last three months", "Of vehicles that are at least two years old", "Out of the last four quarters", "Out of the last four quarters", "Everything together, in the last four quarters", "In the last four quarters", "Keep some for bad times", "Full without a loan"};
	const Rating r = RatingOf(c, OutsideOf(w).FactsOf(c.id), w.Money()->costs_index);
	Part list;
	list.kind = Part::Kind::Table; list.title = std::string(TitleOf(r.total)) + ": " + Count(r.total) + " of 1,000";
	list.columns.resize(3);
	list.columns[0].title = "Part"; list.columns[0].grows = true;
	list.columns[1].title = "Now, and needed"; list.columns[1].widest = "$ 1,000,000 of $ 1,000,000"; list.columns[1].right = true;
	list.columns[2].title = "Points"; list.columns[2].widest = "120 of 120"; list.columns[2].right = true;
	for (int i = 0; i < Rating::PARTS; i++) {
		const auto &p = r.parts[i];
		const bool money = i == Rating::Worst || i == Rating::Steady || i == Rating::Best || i == Rating::Money;
		Row row;
		row.key = uint64_t(i) + 1;
		Cell name = Say(NAMES[i]);
		name.icon = ICONS[i]; name.tip = std::string(p.name) + ". " + ADVICE[i];
		Cell have = i == Rating::SmallLoan ? Number(double(c.loan), Measure::Money) : Number(double(p.have), money ? Measure::Money : Measure::Count);
		if (i != Rating::SmallLoan) have.text += " of " + (money ? Cash(p.need) : Count(p.need));
		have.tone = Tone::Dim;
		Cell points = Number(p.points, Measure::Count, p.points >= p.most ? Tone::Good : Tone::Normal);
		points.text += " of " + Count(p.most); points.share = p.most ? double(p.points) / p.most : 0;
		row.cells = {name, have, points};
		list.rows.push_back(row);
	}
	list.total = int32_t(list.rows.size());
	s.parts.push_back(list);
}

/* ---------------------------------------------------------------- Colours */

static Button Colour(const World &w, const Ask &ask, int32_t id, const char *text, std::array<uint8_t, 2> now, bool second, Livery kind)
{
	Input in;
	in.need = Need::Pick; in.question = text;
	for (int i = 0; i < COLOURS; i++) {
		Option o{i, "", PaintName(i)};
		o.colour = i; o.now = now[second] == i;
		/* Only the first colour of a whole company must be its own. */
		if (!second && kind == Livery::COUNT) for (auto &[n, c] : w.Money()->companies) if (n != ask.company && c.colours[0] == i) { o.enabled = false; o.why = c.name + " has this colour."; }
		in.options.push_back(o);
	}
	return Press(id, "Colours", text, second ? "Choose the second colour" : "Choose the first colour", in, [ask, now, second, kind](const Given &g) {
		Paint p;
		p.first = second ? now[0] : uint8_t(g.number); p.second = second ? uint8_t(g.number) : now[1]; p.kind = kind;
		return Send(ask, {By(ask, EconomyCommand{p})});
	});
}
static void Colours(const World &w, const Ask &ask, const Company &c, Sheet &s)
{
	static const char *const ICONS[] = {"Train", "Diesel", "Electric", "Coach", "Wagon", "Bus", "Truck", "Tram", "Ship", "Aircraft"}, *const NAMES[] = {"Steam locomotives", "Diesel locomotives", "Electric locomotives", "Coaches", "Wagons", "Buses", "Trucks", "Trams", "Ships", "Aircraft"};
	static_assert(sizeof(NAMES) / sizeof(*NAMES) == size_t(Livery::COUNT));
	Part list;
	list.kind = Part::Kind::Table;
	list.columns.resize(3);
	list.columns[0].title = "For"; list.columns[0].grows = true;
	list.columns[1].title = "First"; list.columns[1].widest = "Second";
	list.columns[2].title = "Second"; list.columns[2].widest = "Second";
	for (int i = -1; i < int(Livery::COUNT); i++) {
		const Livery kind = i < 0 ? Livery::COUNT : Livery(i);
		auto own = c.liveries.find(kind);
		const bool special = own != c.liveries.end();
		const std::array<uint8_t, 2> now = special ? own->second : c.colours;
		Row r;
		r.key = uint64_t(i + 2);
		Cell name = Say(i < 0 ? "Whole company" : NAMES[i], i < 0 ? Tone::Title : Tone::Normal);
		name.icon = i < 0 ? "Companies" : ICONS[i];
		r.cells.push_back(name);
		for (uint8_t v : now) { Cell spot = Say(""); spot.tip = PaintName(v % COLOURS); spot.colour = v % COLOURS; r.cells.push_back(spot); }
		r.buttons.push_back(Colour(w, ask, 1, "First", now, false, kind));
		r.buttons.push_back(Colour(w, ask, 2, "Second", now, true, kind));
		if (i >= 0) {
			Paint back;
			back.kind = kind; back.reset = true;
			Button b = Press(3, "Undo", "", "The colours of the company again", Send(ask, {By(ask, EconomyCommand{back})}));
			r.buttons.push_back(Grey(b, special ? "" : "These are the colours of the company."));
		}
		list.rows.push_back(r);
	}
	list.total = int32_t(list.rows.size());
	s.parts.push_back(list);
}

Sheet MakeCompany(const World &w, const Ask &given)
{
	Ask ask = given;
	Sheet s;
	const Company *c = FirmOf(w, ask);
	if (!c) { s.gone = true; return s; }
	const bool own = c->id == ask.company;
	ask.tab = std::clamp(ask.tab, 0, own ? 2 : 1);
	s.title = c->name; s.icon = own ? "Companies" : "Rivals"; s.company = c->id;
	Part tabs;
	tabs.kind = Part::Kind::Buttons;
	Tabs(ask, own, tabs);
	s.parts.push_back(tabs);
	switch (CompanyTab(ask.tab)) {
		case CompanyTab::Rating: Performance(w, *c, s); break;
		case CompanyTab::Colours: Colours(w, ask, *c, s); break;
		default: Overview(w, ask, *c, own, s);
	}
	return s;
}

/* ---------------------------------------------------------------- The face */

using Parts = std::array<uint8_t, FACE_PARTS>;

Parts Settled(const Parts &parts)
{
	enum { SKIN, HEAD, HAIR, HAIR_COLOUR, EYES, BROWS, NOSE, MOUTH, BEARD, CLOTHES };
	Parts out;
	for (size_t i = 0; i < out.size(); i++) out[i] = uint8_t(parts[i] % FACE_CHOICES[i]);
	/* The rules draw numbers up to 255. Those above the choices go well together: see art::Settled, which must stay the same. */
	const int hair = out[HAIR], skin = out[SKIN], v = parts[BEARD], w = parts[CLOTHES];
	const bool fine = (hair >= 5 && hair <= 9) || hair == 12 || hair == 14 || hair == 17 || hair == 18;
	if (parts[MOUTH] >= FACE_CHOICES[MOUTH] && !fine && (out[MOUTH] == 2 || out[MOUTH] == 4)) out[MOUTH] = out[MOUTH] == 2 ? 0 : 1;
	const bool smooth = fine || out[MOUTH] == 2 || out[MOUTH] == 4;
	if (parts[HAIR_COLOUR] >= FACE_CHOICES[HAIR_COLOUR] && skin >= 4 && (out[HAIR_COLOUR] == 2 || out[HAIR_COLOUR] == 3)) out[HAIR_COLOUR] = uint8_t(out[HAIR_COLOUR] - 2);
	if (parts[EYES] >= FACE_CHOICES[EYES] && skin >= 4) out[EYES] = uint8_t(out[EYES] / 6 * 6 + (out[EYES] % 3 == 0 ? 0 : out[EYES] % 3 == 1 ? 5 : 3));
	if (v >= FACE_CHOICES[BEARD]) out[BEARD] = uint8_t(v % 9 == 0 ? 1 : smooth || v % 3 == 0 ? 0 : 2 + v / 3 % 7);
	if (w >= FACE_CHOICES[CLOTHES]) {
		int kind = w % 8;
		if (smooth && kind == 6) kind = 7;
		if (!smooth && kind == 7) kind = 1;
		if (hair == 18 && (kind == 4 || kind == 7)) kind = 2;
		out[CLOTHES] = uint8_t(kind + 8 * (w / 8 % 15 < 8 ? 0 : w / 8 % 15 < 10 ? 1 : w / 8 % 15 < 13 ? 2 : 3));
	}
	return out;
}
static Ask Try(Ask ask, const Parts &face, int32_t thrown)
{
	ask.filter.assign(face.begin(), face.end());
	ask.filter.push_back(thrown);
	return ask;
}

Sheet MakeFaceMaker(const World &w, const Ask &given)
{
	static const char *const NAMES[FACE_PARTS] = {"Skin", "Head", "Hair", "Hair colour", "Eyes", "Eyebrows", "Nose", "Mouth", "Beard", "Clothes"};
	Sheet s;
	const Company *c = Firm(w, given.company);
	if (!c) { s.gone = true; return s; }
	const Ask &ask = given;
	const Parts now = Settled(c->face);
	Parts face = now;
	if (ask.filter.size() >= size_t(FACE_PARTS)) for (size_t i = 0; i < face.size(); i++) face[i] = uint8_t(std::clamp(ask.filter[i], 0, FACE_CHOICES[i] - 1));
	const int32_t thrown = ask.Filter(size_t(FACE_PARTS));
	s.title = "Your face"; s.icon = "Person"; s.company = c->id; s.back = Open(ask, Window::Company);

	Part picture;
	picture.kind = Part::Kind::Facts;
	Cell portrait = Say(c->manager, Tone::Title);
	portrait.face = Face{face, c->colours};
	picture.rows.push_back(Info("Person", "Manager", portrait));
	s.parts.push_back(picture);

	Part choices;
	choices.kind = Part::Kind::Buttons;
	for (int i = 0; i < FACE_PARTS; i++) {
		Input in;
		in.need = Need::Pick; in.question = NAMES[i];
		for (int v = 0; v < FACE_CHOICES[size_t(i)]; v++) { Option o{v, "", std::to_string(v + 1)}; o.now = v == face[size_t(i)]; in.options.push_back(o); }
		Button b = Press(10 + i, "", NAMES[i], std::string(NAMES[i]) + ": " + std::to_string(face[size_t(i)] + 1) + " of " + std::to_string(FACE_CHOICES[size_t(i)]), in, [ask, face, i, thrown](const Given &g) { Parts next = face; next[size_t(i)] = uint8_t(g.number); return Go(Try(ask, next, thrown)); });
		b.shape = Shape::Arrows;
		choices.buttons.push_back(b);
	}
	s.parts.push_back(choices);

	/* The next throw is known already, so this window stays the same as long as nobody clicks. */
	Parts chance;
	uint64_t n = uint64_t(uint32_t(thrown)) * 0x9E3779B97F4A7C15ull + c->id;
	for (uint8_t v : face) n = (n ^ v) * 1099511628211ull;
	for (uint8_t &v : chance) { n ^= n >> 30; n *= 0xBF58476D1CE4E5B9ull; n ^= n >> 27; n *= 0x94D049BB133111EBull; n ^= n >> 31; v = uint8_t(n >> 24); }
	Part keep;
	keep.kind = Part::Kind::Buttons;
	keep.buttons.push_back(Press(30, "Dice", "By chance", "Somebody else", Go(Try(ask, Settled(chance), thrown + 1))));
	const std::string same = face == now ? "Nothing has changed." : "";
	Ask before = ask;
	before.filter.clear();
	Button undo = Press(31, "Undo", "As before", "The face you have now", Go(before));
	keep.buttons.push_back(Grey(undo, same));
	SetFace set;
	set.face = face;
	Act done = Send(ask, {By(ask, EconomyCommand{set})});
	done.go = Open(ask, Window::Company);
	Button yes = Press(32, "Check", "Keep", "This is you from now on", done);
	yes.shape = Shape::Main;
	keep.buttons.push_back(Grey(yes, same));
	const Album *kept = ask.taste ? ask.taste->kept.get() : nullptr;
	if (kept) {
		Input name;
		name.need = Need::Text; name.question = "A name for this face"; name.text = c->manager.substr(0, 60); name.filled = true;
		keep.buttons.push_back(Press(33, "Save", "For other games", "Keep this face, so that you can take it in another game too", name, [face, go = Try(ask, face, thrown)](const Given &g) {
			Album::Portrait p{ShortText(g.text, 60), face};
			Act act = Go(go);
			act.keep = Keep{Keep::What::Face, p.name, TextOf(p)};
			act.done = "\"" + p.name + "\" is kept";
			return act;
		}));
	}
	s.parts.push_back(keep);
	if (!kept || kept->faces.empty()) return s;
	Part mine;
	mine.kind = Part::Kind::Table; mine.title = "Kept faces";
	mine.columns.resize(1);
	mine.columns[0].title = "Name"; mine.columns[0].grows = true;
	for (size_t i = 0; i < kept->faces.size(); i++) {
		const Album::Portrait &p = kept->faces[i];
		const Parts parts = Settled(p.parts);
		Cell who = Say(p.name);
		who.face = Face{parts, c->colours};
		Row r;
		r.key = i + 1; r.cells = {who}; r.picked = parts == face;
		r.act = Go(Try(ask, parts, thrown));
		Act gone;
		gone.keep = Keep{Keep::What::Face, p.name, ""}; gone.done = "\"" + p.name + "\" is gone";
		r.buttons = {Press(1, "Bin", "", "Throw this face away", gone)};
		mine.rows.push_back(std::move(r));
	}
	mine.total = int32_t(mine.rows.size());
	s.parts.push_back(std::move(mine));
	return s;
}

} // namespace rvui
