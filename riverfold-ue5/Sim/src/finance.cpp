// Riverfold: commands of companies, loans, trouble, takeovers and the end of a year.
#include "rv/addon.h"
#include "rv/economy.h"
#include "rv/airfield.h"
#include "rv/hinder.h"
#include "rv/tuning.h"
#include "rv/safe.h"

namespace rv {

/* ---------------------------------------------------------------- Money */

int64_t Economy::Cost(int64_t base, Setting which) const
{
	if (this->settings[Setting::Creative]) return 0;
	return MulDiv(MulDiv(base, this->settings[which], 100), this->costs_index, 1000000);
}

std::string Economy::CannotPay(uint8_t company, int64_t cents) const
{
	if (cents <= 0 || this->settings[Setting::Unlimited] || this->settings[Setting::Creative]) return "";
	auto c = this->companies.find(company);
	if (c == this->companies.end()) return "This company does not exist.";
	if (c->second.cash >= cents) return "";
	return "This costs " + Dollars(cents) + ", and you have " + Dollars(c->second.cash) + ".";
}

void Economy::Post(uint8_t company, Row row, int64_t cents, Reason why)
{
	if (auto c = this->companies.find(company); c != this->companies.end()) c->second.Post(row, cents, why);
}

int64_t Economy::MostLoan() const { return MulDiv(this->settings[Setting::MostLoan] * 100000ll, this->costs_index, 1000000) / tune::LOAN_STEP * tune::LOAN_STEP; }

int64_t Economy::PriceOf(uint8_t company, const Outside &outside) const
{
	auto found = this->companies.find(company);
	if (found == this->companies.end()) return 0;
	const Company &c = found->second;
	int64_t value = ValueOf(c, outside.FactsOf(company));
	if (c.for_sale) return value;
	int64_t profit = 0;
	for (size_t i = c.quarters.size() - std::min<size_t>(c.quarters.size(), 4); i < c.quarters.size(); i++) profit += c.quarters[i].income + c.quarters[i].costs;
	return MulDiv(value, tune::HEALTHY_PRICE, 100) + std::max<int64_t>(profit, 0) * tune::HEALTHY_YEARS;
}

void Economy::NewBook(Company &c, int32_t year) const
{
	Year y;
	y.year = year;
	y.start = c.cash;
	c.years.push_back(std::move(y));
	if (c.years.size() > 3) c.years[c.years.size() - 4].detail.clear();
	if (c.years.size() > 200) c.years.pop_front();
}

void Economy::Settle(uint8_t company, const std::string &town)
{
	auto found = this->companies.find(company);
	if (found == this->companies.end() || found->second.named || town.empty()) return;
	for (const char *word : {" Transport", " Lines", " Carriers", " Railway", " Haulage", " Express"}) {
		std::string name = town + word;
		bool taken = false;
		for (auto &[id, c] : this->companies) taken |= c.name == name;
		if (taken) continue;
		found->second.name = name;
		found->second.named = true;
		return;
	}
	found->second.named = true;
}

/* ---------------------------------------------------------------- Commands */

Answer Economy::Do(uint8_t company, const EconomyCommand &command, Outside &outside)
{
	if (!std::holds_alternative<StartCompany>(command) && !std::holds_alternative<ChangeSetting>(command) && !std::holds_alternative<CloseCompany>(command) && !this->companies.contains(company)) return {false, "This company does not exist."};
	return std::visit([&](const auto &c) { return this->Run(company, c, outside); }, command);
}

Answer Economy::Run(uint8_t, const StartCompany &c, Outside &)
{
	if (c.computer && std::count_if(this->companies.begin(), this->companies.end(), [](const auto &k) { return k.second.computer; }) >= this->settings[Setting::Rivals]) return {false, "There are as many computer companies as the settings allow."};
	int id = this->companies.empty() ? 1 : this->companies.rbegin()->first + 1;
	if (id > 250) for (id = 1; id <= 250 && this->companies.contains(uint8_t(id)); id++) {}
	/* Each company has a colour of its own. */
	if (id > 250 || this->companies.size() >= COLOURS - 1) return {false, "There are as many companies as possible."};
	static const char *first[] = {"Ada", "Bram", "Cleo", "Dirk", "Edda", "Finn", "Greta", "Hugo", "Iris", "Joost", "Kaya", "Lars", "Mila", "Nils", "Olga", "Piet"};
	static const char *last[] = {"Appelman", "Brook", "Castell", "Duin", "Ember", "Fairway", "Grove", "Hazel", "Iversen", "Kestrel", "Lindqvist", "Marsh", "Northam", "Overbeek", "Plume", "Wheelwright"};
	Company made;
	made.id = uint8_t(id);
	made.name = "Company " + std::to_string(id);
	uint32_t a = this->random.Below(16);
	uint32_t b = this->random.Below(16);
	made.manager = std::string(first[a]) + " " + last[b];
	uint32_t colour = this->random.Below(COLOURS);
	auto taken = [&] { for (auto &[other, o] : this->companies) if (o.colours[0] == colour) return true; return false; };
	while (taken()) colour = (colour + 5) % COLOURS;
	made.colours = {uint8_t(colour), uint8_t(colour)};
	for (uint8_t &part : made.face) part = uint8_t(this->random.Below(256));
	made.founded = this->clock.day;
	made.computer = c.computer;
	this->NewBook(made, this->MoneyDate().year);
	made.loan = std::min(MulDiv(this->settings[Setting::StartLoan] * 100000ll, this->costs_index, 1000000) / tune::LOAN_STEP * tune::LOAN_STEP, this->MostLoan());
	made.Post(Row::Loan, made.loan);
	this->history.erase(made.id); // That of a closed company with this number.
	this->Tell(NewsKind::CompanyNew, 1, 0, {Party::Type::Head, uint32_t(id)}, 0, 0, made.manager + " starts a company.", made.manager, id);
	this->companies.emplace(uint8_t(id), std::move(made));
	return {true, "", 0, uint32_t(id)};
}

Answer Economy::Run(uint8_t company, const Borrow &c, Outside &)
{
	Company &me = rv::ItemOf(this->companies, company);
	int64_t room = (this->MostLoan() - me.loan) / tune::LOAN_STEP * tune::LOAN_STEP;
	if (room <= 0) return {false, "The loan is already as high as possible: " + Dollars(me.loan) + "."};
	int64_t amount = c.cents == 0 ? room : std::min(c.cents, room);
	if (amount < 0 || amount % tune::LOAN_STEP) return {false, "Borrow in steps of " + Dollars(tune::LOAN_STEP) + "."};
	me.loan += amount;
	me.Post(Row::Loan, amount);
	return {true, "", 0, 0};
}

Answer Economy::Run(uint8_t company, const Repay &c, Outside &)
{
	Company &me = rv::ItemOf(this->companies, company);
	if (me.loan == 0) return {false, "There is no loan."};
	int64_t most = std::min(me.cash >= me.loan ? me.loan : me.cash / tune::LOAN_STEP * tune::LOAN_STEP, me.loan);
	if (most <= 0) return {false, "Paying back starts at " + Dollars(std::min(me.loan, tune::LOAN_STEP)) + ", and you have " + Dollars(me.cash) + "."};
	int64_t amount = c.cents == 0 ? most : c.cents;
	if (amount < 0 || (amount % tune::LOAN_STEP && amount != me.loan)) return {false, "Pay back in steps of " + Dollars(tune::LOAN_STEP) + "."};
	amount = std::min(amount, most);
	me.loan -= amount;
	me.Post(Row::Loan, -amount);
	if (me.loan == 0 && me.years.size() > 1) this->Reach(company, int32_t(Feat::NoLoan), 1, " has paid back all that it borrowed.");
	return {true, "", 0, 0};
}

Answer Economy::Run(uint8_t company, const NameCompany &c, Outside &)
{
	Company &me = rv::ItemOf(this->companies, company);
	for (const std::string *text : {&c.name, &c.manager}) {
		if (text->size() > 48) return {false, "This name is too long."};
		if (!IsText(*text)) return {false, "This name has a sign that cannot be used."};
		if (!text->empty() && text->find_first_not_of(' ') == std::string::npos) return {false, "A name needs at least one letter."};
	}
	for (auto &[id, o] : this->companies) if (id != company && !c.name.empty() && o.name == c.name) return {false, "Another company has this name."};
	if (!c.name.empty()) { me.name = c.name; me.named = true; }
	if (!c.manager.empty()) me.manager = c.manager;
	return {true, "", 0, 0};
}

Answer Economy::Run(uint8_t company, const Paint &c, Outside &)
{
	Company &me = rv::ItemOf(this->companies, company);
	if (c.first >= COLOURS || c.second >= COLOURS || c.kind > Livery::COUNT) return {false, "This colour does not exist."};
	if (c.kind != Livery::COUNT) { if (c.reset) me.liveries.erase(c.kind); else me.liveries[c.kind] = {c.first, c.second}; return {true, "", 0, 0}; }
	for (auto &[id, o] : this->companies) if (id != company && o.colours[0] == c.first) return {false, o.name + " already has this colour. Choose another first colour."};
	me.colours = {c.first, c.second};
	return {true, "", 0, 0};
}

Answer Economy::Run(uint8_t company, const SetFace &c, Outside &)
{
	Company &me = rv::ItemOf(this->companies, company);
	if (c.random) for (uint8_t &part : me.face) part = uint8_t(this->random.Below(256)); else me.face = c.face;
	return {true, "", 0, 0};
}

HeadPlan Economy::PlanHead(uint8_t company, int32_t x, int32_t y, const Outside &outside, int32_t turn, bool show) const
{
	HeadPlan plan;
	auto found = this->companies.find(company);
	if (found == this->companies.end()) return plan.problem = "This company does not exist.", plan;
	const Company &me = found->second;
	Place place = outside.Here();
	plan.cost = this->Cost(tune::HEAD_COST);
	if (me.head.built && plan.cost > 0) plan.cost = std::max(plan.cost, ValueOf(me, outside.FactsOf(company)) * tune::HEAD_MOVE / 100);
	Vec2 p{x / 1000.0, y / 1000.0};
	constexpr double ROUND = Headquarters::HALF * 1.42;
	if (p.x < this->area.x0 + 30 || p.y < this->area.y0 + 30 || p.x > this->area.x1 - 30 || p.y > this->area.y1 - 30) return plan.problem = "This is too close to the edge of the map.", plan;
	if (turn >= 0) plan.turn = (turn % 360000) / 180000.0 * PI;
	else if (const Hit road = place.net.Nearest(p, 120, Kind::Road); road.edge) { const Vec2 to = place.net.GetEdge(road.edge)->path.At(road.s) - p; plan.turn = Atan2(to.y, to.x); }
	const Vec2 way{Cos(plan.turn), Sin(plan.turn)};
	auto at = [&](int i, int j) { return p + way * (i * Headquarters::HALF) + way.Left() * (j * Headquarters::HALF); };
	double low = 1e9, high = -1e9, sum = 0;
	for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { double h = place.Height(at(i, j)); low = std::min(low, h); high = std::max(high, h); sum += h; }
	plan.z = sum / 9;
	plan.outline = Outline::Of(p, way, Headquarters::HALF * 2, Headquarters::HALF * 2, plan.z);
	/* To show it everything is asked, and the first reason is the one that is told. */
	Reds reds(show);
	auto no = [&](const std::string &why) { if (plan.problem.empty()) plan.problem = why; };
	auto square = [&](int i, int j) { const Vec2 q = p + way * (i * Headquarters::HALF * 2 / 3) + way.Left() * (j * Headquarters::HALF * 2 / 3); return Vec3{q.x, q.y, plan.z}; };
	for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) if (const uint8_t owner = OwnerOf(place.lands, at(i, j)); owner && owner != company) { no("This land belongs to another company."); if (!reds.Spot(square(i, j), way, Headquarters::HALF * 2 / 3, Headquarters::HALF * 2 / 3, Hindrance::Why::Foreign)) return plan; }
	if (const Landmark *l = MarkAt(place.map, place.lands, p, ROUND)) { no(std::string(WhatIs(l->kind)) + " is in the way."); if (!reds.Box({l->p.x, l->p.y, place.Height(l->p)}, {Cos(l->turn), Sin(l->turn)}, l->Round() * 2, l->Round() * 2, l->height, Hindrance::Why::Other)) return plan; }
	if (low < 1.2 || place.Wet(p)) {
		no("The headquarters needs dry ground.");
		if (!show) return plan;
		for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) if (place.Height(at(i, j)) < 1.2 || (!i && !j && place.Wet(p))) reds.Spot(square(i, j), way, Headquarters::HALF * 2 / 3, Headquarters::HALF * 2 / 3, Hindrance::Why::Water);
	}
	if (low >= 1.2 && high - low > 4) { no("The land is too steep for the headquarters."); if (!show) return plan; reds.All(plan.outline, Hindrance::Why::Steep); }
	for (const House &h : place.houses) if ((h.p.XY() - p).Length() < ROUND + 9) { no("A house is in the way."); if (!reds.House(h)) return plan; }
	if (place.buildings) for (const BuildingPtr &b : place.buildings->Near(p - Vec2{ROUND + LONGEST, ROUND + LONGEST}, p + Vec2{ROUND + LONGEST, ROUND + LONGEST})) if (b->Distance(p) < ROUND + 2) { no("A house is in the way."); if (!reds.House(*b)) return plan; }
	for (const Paved &c : PavedIn(place.layout, place.rails, place.streets, p - Vec2{60, 60}, p + Vec2{60, 60})) if ((c.p - p).Length() < ROUND + c.radius) { no("A station or depot is in the way."); if (!reds.Spot({c.p.x, c.p.y, place.Height(c.p)}, way, c.radius * 1.6, c.radius * 1.6, Hindrance::Why::Station)) return plan; }
	for (uint32_t id : place.net.Near(p.x - 40, p.y - 40, p.x + 40, p.y + 40)) {
		const Edge &e = *place.net.GetEdge(id);
		for (size_t k = 0; k < e.line.size(); k++) if ((e.line[k] - p).Length() < ROUND + 1.1 + (e.kind == Kind::Road ? RulesOf(e).side : e.kind == Kind::Canal ? 14 : 6.4)) { no(e.kind == Kind::Road ? "A road is in the way." : e.kind == Kind::Canal ? "A canal is in the way." : "A track is in the way."); if (!reds.Line(e, k)) return plan; }
	}
	if (place.layout && InTheAir(*place.layout, {p.x, p.y, plan.z}, 24)) { no("Aircraft come down and go up here, and the headquarters may grow."); if (!show) return plan; reds.All(plan.outline, Hindrance::Why::Other); }
	for (const SitePtr &s : *this->sites) if (s->Distance(p) < ROUND + 3) { no("An industry is in the way."); if (!reds.Site(*s)) return plan; }
	for (auto &[id, c] : this->companies) if (id != company && c.head.built && (Vec2{c.head.x / 1000.0, c.head.y / 1000.0} - p).Length() < 2 * ROUND + 3) {
		no("The headquarters of " + c.name + " is in the way.");
		if (!reds.Box({c.head.x / 1000.0, c.head.y / 1000.0, c.head.z}, {Cos(c.head.turn), Sin(c.head.turn)}, Headquarters::HALF * 2, Headquarters::HALF * 2, 8, Hindrance::Why::Works)) return plan;
	}
	if (!plan.problem.empty()) { plan.outline.blocked = reds.Take({p.x, p.y, plan.z}, p); return plan; }
	plan.ok = true;
	return plan;
}

Answer Economy::Run(uint8_t company, const PlaceHead &c, Outside &outside)
{
	HeadPlan plan = this->PlanHead(company, c.x, c.y, outside, c.turn);
	if (!plan.ok) return {false, plan.problem};
	if (std::string no = this->CannotPay(company, plan.cost); !no.empty()) return {false, no};
	Company &me = rv::ItemOf(this->companies, company);
	me.Post(Row::Headquarters, -plan.cost);
	me.head.built = true;
	me.head.x = c.x; me.head.y = c.y; me.head.z = plan.z;
	me.head.turn = plan.turn;
	outside.SiteChanged({Party::Type::Head, company});
	this->Reach(company, int32_t(Feat::Headquarters), 1, " builds its headquarters.", int32_t(Feat::LargestHead), {}, c.x, c.y);
	return {true, "", plan.cost, 0};
}

Answer Economy::Run(uint8_t company, const BuyCompany &c, Outside &outside)
{
	if (c.company == company) return {false, "This is your own company."};
	auto found = this->companies.find(c.company);
	if (found == this->companies.end()) return {false, "This company does not exist."};
	if (!found->second.for_sale && !this->settings[Setting::BuyHealthy]) return {false, found->second.name + " is not for sale."};
	/* The buyer must also be able to pay the debts. */
	int64_t price = this->PriceOf(c.company, outside), all = price + std::max<int64_t>(-found->second.cash, 0);
	if (std::string no = this->CannotPay(company, all); !no.empty()) return {false, no};
	Company old = found->second;
	Company &me = rv::ItemOf(this->companies, company);
	me.Post(Row::Takeovers, -price, {Reason::Type::Company, c.company});
	me.Post(Row::Takeovers, old.cash, {Reason::Type::Company, c.company});
	me.loan += old.loan;
	this->Tell(NewsKind::CompanyBought, 2, 0, {Party::Type::Head, company}, 0, 0, me.name + " buys " + old.name + " for " + Dollars(price) + ".", old.name, company);
	outside.Merged(c.company, company);
	this->companies.erase(c.company);
	for (auto &[id, s] : this->subsidies) if (s.winner == c.company) s.winner = company;
	for (auto &[id, i] : this->industries) if (auto q = i.companies.find(c.company); q != i.companies.end()) { int32_t day = q->second; i.companies.erase(q); i.companies[company] = std::max(i.companies[company], day); }
	if (old.head.built) outside.SiteChanged({Party::Type::Head, c.company});
	return {true, "", price, 0};
}

Answer Economy::Run(uint8_t company, const GiveMoney &c, Outside &)
{
	Company &me = rv::ItemOf(this->companies, company);
	auto other = this->companies.find(c.company);
	if (c.company == company || other == this->companies.end()) return {false, "Choose another company."};
	if (!this->settings[Setting::Gifts]) return {false, "In this game companies cannot give each other money."};
	/* Borrowed money stays, or a company could be started only to give its loan away. */
	int64_t own = me.cash - me.loan;
	if (c.cents <= 0) return {false, "Choose an amount."};
	if (c.cents > own) return {false, own > 0 ? "You can give at most " + Dollars(own) + ", because the rest is borrowed." : "You have no money of your own to give."};
	me.Post(Row::Gifts, -c.cents, {Reason::Type::Company, c.company});
	other->second.Post(Row::Gifts, c.cents, {Reason::Type::Company, company});
	/* One line for all gifts of a month, or small ones would push older news out. News::number holds the sum. */
	const int32_t whole = int32_t(std::min<int64_t>(c.cents / 100, 1000000000));
	auto text = [&](int32_t sum) { return me.name + " gives you " + Dollars(int64_t(sum) * 100) + "."; };
	for (News &n : this->news) if (n.kind == NewsKind::CompanyShares && n.number > 0 && n.company == c.company && n.actor == company && this->clock.calendar - n.day < 30) {
		n.number = std::min(n.number + whole, 1000000000);
		n.text = text(n.number);
		return {true, "", c.cents, 0};
	}
	if (whole > 0) this->Tell(NewsKind::CompanyShares, 1, c.company, {Party::Type::Head, company}, 0, 0, text(whole), me.name, company, whole);
	return {true, "", c.cents, 0};
}

Answer Economy::Run(uint8_t company, const AskToShare &c, Outside &)
{
	if (c.company == company || !this->companies.contains(c.company)) return {false, "Choose another company."};
	if (!this->TellOther(company, c.company, c.stations ? " asks whether its vehicles may stop at your stations." : " asks whether its trains may use your tracks.")) return {false, "You asked this a short time ago."};
	return {true, ""};
}

bool Economy::TellOther(uint8_t from, uint8_t to, const std::string &text)
{
	const auto me = this->companies.find(from);
	if (me == this->companies.end() || !this->companies.contains(to)) return false;
	const std::string whole = me->second.name + text;
	for (const News &n : this->news) if (n.kind == NewsKind::CompanyShares && n.company == to && n.actor == from && this->clock.calendar - n.day < 30 && n.text == whole) return false;
	this->Tell(NewsKind::CompanyShares, 1, to, {Party::Type::Head, from}, 0, 0, whole, me->second.name, from);
	return true;
}

bool FoundBySearch(Works kind) { const WorksSpec &s = SpecOf(kind); return s.type == WorksClass::Producer && (s.siting == Siting::Hills || s.siting == Siting::Wells || s.siting == Siting::Offshore); }

Answer Economy::Run(uint8_t company, const FoundIndustry &c, Outside &outside)
{
	const int way = this->settings[Setting::Founding];
	if (!Known(c.kind) || !LivesIn(c.kind, Climate(this->settings[Setting::Climate]))) return {false, "This industry does not exist in this climate."};
	if (!InTime(c.kind, this->Today().year)) return {false, "This industry is only built from " + std::to_string(YearsOf(c.kind).first) + (YearsOf(c.kind).second >= 9999 ? " on" : " to " + std::to_string(YearsOf(c.kind).second)) + "."};
	if (way == FOUNDING_OFF) return {false, "Companies cannot build industries in this game."};
	if (way == FOUNDING_SEARCH && FoundBySearch(c.kind)) return {false, "Mines and wells can only be found with a search."};
	SitePlan plan = this->Plan(c.kind, c.x, c.y, outside.Here(), c.turn);
	if (!plan.ok) return {false, plan.problem};
	if (std::string no = this->CannotPay(company, plan.cost); !no.empty()) return {false, no};
	uint32_t id = this->Open(plan, outside, tune::BUILD_DAYS);
	Industry &i = rv::ItemOf(this->industries, id);
	i.founder = company;
	this->Post(company, Row::Industries, -plan.cost, {Reason::Type::Industry, id});
	this->Tell(NewsKind::IndustryPlanned, 1, 0, {Party::Type::Industry, id}, i.site->x, i.site->y, rv::ItemOf(this->companies, company).name + " pays for a new industry: " + i.name + ".", i.name, company);
	return {true, "", plan.cost, id};
}

Answer Economy::Run(uint8_t company, const SearchIndustry &c, Outside &outside)
{
	const int way = this->settings[Setting::Founding];
	if (!Known(c.kind) || !LivesIn(c.kind, Climate(this->settings[Setting::Climate]))) return {false, "This industry does not exist in this climate."};
	if (!InTime(c.kind, this->Today().year)) return {false, "This industry is only built from " + std::to_string(YearsOf(c.kind).first) + (YearsOf(c.kind).second >= 9999 ? " on" : " to " + std::to_string(YearsOf(c.kind).second)) + "."};
	if (way != FOUNDING_SEARCH && way != FOUNDING_BOTH) return {false, "Searching is not possible in this game."};
	if (!FoundBySearch(c.kind)) return {false, "Only mines and wells can be found with a search."};
	int64_t cost = this->Cost(tune::FOUND_SEARCH);
	if (std::string no = this->CannotPay(company, cost); !no.empty()) return {false, no};
	uint32_t id = 0;
	if (int(this->random.Below(100)) < tune::SEARCH_CHANCE) id = this->OpenAnywhere(c.kind, outside, 300, tune::BUILD_DAYS);
	this->Post(company, Row::Industries, -cost, {Reason::Type::Industry, id});
	if (!id) return {true, "The search has found nothing.", cost, 0};
	Industry &i = rv::ItemOf(this->industries, id);
	i.founder = company;
	this->Tell(NewsKind::IndustryPlanned, 2, 0, {Party::Type::Industry, id}, i.site->x, i.site->y, rv::ItemOf(this->companies, company).name + " has searched with success: " + i.name + " is being built.", i.name, company);
	return {true, "The search was successful: " + i.name + ".", cost, id};
}

bool Economy::CanChange(Setting setting, std::string *why) const
{
	if (SpecOf(setting).later) return true;
	if (why) *why = std::string(SpecOf(setting).name) + " can only be chosen before the game starts, because the world was made with it.";
	return false;
}

Answer Economy::Run(uint8_t, const ChangeSetting &c, Outside &)
{
	std::string why;
	if (c.setting >= Setting::COUNT) return {false, "This setting does not exist."};
	if (!this->CanChange(c.setting, &why)) return {false, why};
	const SettingSpec &spec = SpecOf(c.setting);
	if (c.value < spec.least || c.value > spec.most) return {false, std::string(spec.name) + ": choose a number from " + std::to_string(spec.least) + " to " + std::to_string(spec.most) + "."};
	this->settings[c.setting] = c.value;
	return {true, "", 0, 0};
}

Answer Economy::Run(uint8_t, const CloseCompany &c, Outside &outside)
{
	if (!this->companies.contains(c.company)) return {false, "This company does not exist."};
	this->EndCompany(c.company, outside, false);
	return {true, "", 0, 0};
}

void Economy::Ruin(uint32_t industry, int days, int32_t level)
{
	auto found = this->industries.find(industry);
	if (found == this->industries.end()) return;
	Industry &i = found->second;
	const Slots &slots = SlotsOf(i.kind);
	for (size_t s = 0; s < slots.out.size(); s++) { this->lost[int(slots.out[s])] += i.out[s]; i.out[s] = 0; }
	i.in.fill(0);
	i.state = WorkState::Building;
	i.opens = this->clock.day + days;
	if (SpecOf(i.kind).type == WorksClass::Producer) { i.level = std::max(std::min(i.level, 250), int32_t(int64_t(i.level) * level / 1000)); i.change = "After the disaster."; i.change_day = this->clock.day; }
}

void Economy::Begin(int32_t year)
{
	this->settings[Setting::FirstYear] = year;
	this->clock.calendar = DayOf(year, 1, 1);
	this->clock.part = 0;
	this->book_shift = this->clock.calendar - this->clock.day;
	this->first_day = this->clock.day;
	this->finished = false;
	this->recession = 0; this->quiet_months = 0;
	this->costs_index = this->pay_index = 1000000;
	this->news.clear(); this->history.clear(); this->subsidies.clear(); this->flows.clear();
	for (auto &[id, c] : this->companies) {
		c.cash = c.loan = 0;
		c.debt_months = 0; c.for_sale = false;
		c.years.clear(); c.quarters.clear(); c.now = {};
		c.delivered_ever = 0; c.founded = this->clock.day;
		this->NewBook(c, year);
		c.loan = std::min<int64_t>(this->settings[Setting::StartLoan] * 100000ll / tune::LOAN_STEP * tune::LOAN_STEP, this->MostLoan());
		c.Post(Row::Loan, c.loan);
	}
}

/* ---------------------------------------------------------------- Each month and year */

void Economy::EndCompany(uint8_t id, Outside &outside, bool bankrupt)
{
	const Company old = rv::ItemOf(this->companies, id);
	outside.Closed(id);
	this->companies.erase(id);
	for (auto &[n, i] : this->industries) i.companies.erase(id);
	std::erase_if(this->subsidies, [&](const auto &s) { return s.second.winner == id; });
	if (old.head.built) outside.SiteChanged({Party::Type::Head, id});
	this->Tell(NewsKind::CompanyClosed, 2, 0, {Party::Type::Head, id}, 0, 0, old.name + (bankrupt ? " is bankrupt" : " has been closed") + ". Its property disappears.", old.name, id);
	bool people = false;
	for (auto &[n, c] : this->companies) people |= !c.computer;
	if (bankrupt && !people && !old.computer) this->Tell(NewsKind::GameOver, 2, 0, {Party::Type::Head, id}, 0, 0, old.manager + " built something out of nothing, and that remains worth remembering. Load an earlier game, or go on in Creative.", old.manager, id);
}

void Economy::MonthOfCompanies(Outside &outside)
{
	const bool rich = this->settings[Setting::Unlimited] || this->settings[Setting::Creative];
	const int64_t interest = this->settings[Setting::Interest];
	const bool quarter = this->MoneyDate().month % 3 == 0;
	std::vector<uint8_t> closing;
	/* Only the highest step that it has passed: a company that is bought can bring many vehicles at once. */
	auto climb = [&](uint8_t company, Feat ladder, int64_t now, std::initializer_list<int64_t> steps, const auto &text) {
		int32_t at = -1;
		int64_t passed = 0;
		for (int64_t step : steps) if (now > step) { at++; passed = step; }
		if (at >= 0) this->Reach(company, int32_t(ladder) + at, 1, text(std::to_string(passed)), int32_t(ladder) + 9);
	};
	uint8_t best = 0;
	int32_t most = 0;
	for (auto &[id, c] : this->companies) {
		Facts facts = outside.FactsOf(id);
		climb(id, Feat::Vehicles, facts.vehicles, {10, 25, 50, 100, 250, 500, 1000, 2500}, [](const std::string &n) { return " has more than " + n + " vehicles."; });
		climb(id, Feat::Carried, c.delivered_ever, {1000, 10000, 100000, 1000000, 10000000, 100000000}, [](const std::string &n) { return " has carried more than " + n + " travellers and goods."; });
		climb(id, Feat::Track, facts.track / 1000, {10, 25, 50, 100, 250, 500, 1000}, [](const std::string &n) { return " has more than " + n + " km of track."; });
		if (!rich) {
			c.Post(Row::Interest, -MulDiv(c.loan, interest, 120000));
			if (c.cash < 0) c.Post(Row::Interest, MulDiv(c.cash, interest + tune::DEBT_EXTRA, 120000));
		}
		c.Post(Row::Stations, -this->Cost(facts.stations * tune::STATION_MONTH, Setting::RunningCosts));
		if (this->settings[Setting::NetworkCosts]) c.Post(Row::Network, -this->Cost(NetworkCost(facts), Setting::RunningCosts));

		if (quarter) {
			c.now.value = ValueOf(c, facts);
			c.quarters.push_back(c.now);
			if (c.quarters.size() > 800) c.quarters.pop_front();
			c.now = {};
			int32_t rating = c.quarters.back().rating = RatingOf(c, facts, this->costs_index).total;
			/* The headquarters grows with the company, and shrinks only when things go clearly worse. */
			uint8_t size = c.head.size;
			while (size < 4 && rating >= tune::HEAD_RATING[size]) size++;
			while (size > 0 && rating < tune::HEAD_RATING[size - 1] - 80) size--;
			if (size != c.head.size) { c.head.size = size; if (c.head.built) outside.SiteChanged({Party::Type::Head, id}); }
			if (c.head.built && size == 4) this->Reach(id, int32_t(Feat::LargestHead), 1, " moves into the largest headquarters there is.", 0, {}, c.head.x, c.head.y);
			if (rating > most) { most = rating; best = id; } else if (rating == most) best = 0;
		}

		if (c.cash >= 0 || rich) { c.debt_months = 0; c.for_sale = false; continue; }
		c.debt_months++;
		const Party me{Party::Type::Head, id};
		std::string help = c.loan < this->MostLoan() ? "Borrow more" : "";
		if (facts.losing > 0) help += std::string(help.empty() ? "Stop" : ", stop") + " the " + (facts.losing == 1 ? std::string("vehicle that loses money") : std::to_string(facts.losing) + " vehicles that lose money");
		if (facts.vehicles > 0) help += std::string(help.empty() ? "Sell" : ", or sell") + " what you do not need";
		if (help.empty()) help = "Find somebody who gives you money";
		if (c.debt_months == tune::WARN_DEBT[0]) this->Tell(NewsKind::CompanyWarning, 1, id, me, 0, 0, c.name + " has debts of " + Dollars(-c.cash) + ". " + help + ".", c.name, id);
		else if (c.debt_months == tune::WARN_DEBT[1]) this->Tell(NewsKind::CompanyWarning, 2, 0, me, 0, 0, c.name + " has been in debt for half a year. " + help + ".", c.name, id);
		else if (c.debt_months == tune::WARN_DEBT[2]) this->Tell(NewsKind::CompanyWarning, 2, 0, me, 0, 0, "Last warning: in three months " + c.name + " will be for sale. " + help + ".", c.name, id);
		else if (c.debt_months == tune::SALE_DEBT) { c.for_sale = true; this->Tell(NewsKind::CompanyForSale, 2, 0, me, 0, 0, c.name + " is for sale. If nobody buys it within three months, it closes.", c.name, id); }
		else if (c.debt_months >= tune::CLOSE_DEBT) closing.push_back(id);
	}
	if (best && this->companies.size() > 1) this->Reach(best, int32_t(Feat::First), 1, " is at the top of the league.");
	for (uint8_t id : closing) this->EndCompany(id, outside);
}

void Economy::NewYear(Outside &)
{
	const int32_t year = this->MoneyDate().year;
	for (auto &[id, c] : this->companies) {
		int64_t profit = c.years.back().Profit();
		/* A new player sees vehicles that earn and money that goes, so say where it went. */
		std::string why;
		const auto &rows = c.years.back().rows;
		int most = -1;
		for (int r = 0; r < ROWS; r++) if (Row(r) != Row::Loan && Row(r) != Row::Takeovers && rows[size_t(r)] < 0 && (most < 0 || rows[size_t(r)] < rows[size_t(most)])) most = r;
		if (profit < 0 && most >= 0) why = std::string(" The largest cost: ") + rv::NameOf(Row(most)) + ", " + Dollars(-rows[size_t(most)]) + ".";
		if (rows[size_t(Row::Interest)] < 0 && c.cash > c.loan / 2) why += " Pay back a part of your loan with money that you do not need now: that saves interest.";
		this->Tell(NewsKind::YearEnds, 1, id, {Party::Type::Head, id}, 0, 0, std::to_string(year) + " ends with a " + (profit >= 0 ? "profit of " + Dollars(profit) : "loss of " + Dollars(-profit)) + "." + why, std::to_string(year), id);
		if (profit > 0 && std::none_of(c.years.begin(), c.years.end() - 1, [](const Year &y) { return y.Profit() > 0; })) this->Reach(id, int32_t(Feat::Profit), 1, " closes its first year with a profit: " + Dollars(profit) + ".");
		this->NewBook(c, year + 1);
	}
}

std::vector<Score> Economy::League(const Outside &outside) const
{
	std::vector<Score> out;
	for (auto &[id, c] : this->companies) {
		Facts facts = outside.FactsOf(id);
		int32_t rating = RatingOf(c, facts, this->costs_index).total;
		out.push_back({id, c.name, c.manager, rating, ValueOf(c, facts), TitleOf(rating)});
	}
	std::sort(out.begin(), out.end(), [](const Score &a, const Score &b) { return a.rating != b.rating ? a.rating > b.rating : a.value != b.value ? a.value > b.value : a.company < b.company; });
	return out;
}

} // namespace rv
