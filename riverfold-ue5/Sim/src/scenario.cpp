// Riverfold: goals, pages and scores of a scenario. What the sandbox and a new start do with the world is in scenario_world.cpp.
#include "rv/scenario.h"
#include "rv/safe.h"
#include <algorithm>

namespace rv {

static Answer No(std::string why) { return {false, std::move(why), 0, 0}; }
static bool Fine(const std::string &text, size_t most) { return text.size() <= most && IsText(text); }

/* ---------------------------------------------------------------- Making */

Answer Story::Do(uint8_t, const SetStory &c)
{
	if (!Fine(c.title, 80) || !Fine(c.maker, 80) || c.about.size() > 40 || c.ranks.size() > 20) return No("This text is too long, or has a sign that cannot be used.");
	for (const std::string &p : c.about) if (!Fine(p, 2000)) return No("This text is too long, or has a sign that cannot be used.");
	for (const Rank &r : c.ranks) if (!Fine(r.name, 80) || r.name.empty()) return No("Each rank needs a short name.");
	this->title = c.title; this->maker = c.maker; this->about = c.about; this->ranks = c.ranks;
	std::stable_sort(this->ranks.begin(), this->ranks.end(), [](const Rank &a, const Rank &b) { return a.points < b.points; });
	return {true, "", 0, 0};
}

static bool Exists(const Party &p, const Economy &economy, const std::vector<TownSpot> &towns)
{
	if (p.type == Party::Type::Industry) return economy.industries.contains(p.id);
	if (p.type == Party::Type::Town) return std::any_of(towns.begin(), towns.end(), [&](const TownSpot &t) { return t.id == p.id; });
	return p.type == Party::Type::None;
}

Answer Story::Do(uint8_t, const PutGoal &c, const Economy &economy, const std::vector<TownSpot> &towns)
{
	const Goal &g = c.goal;
	if (g.id && !this->goals.contains(g.id)) return No("This goal does not exist any more.");
	if (c.drop) {
		if (!g.id) return No("Choose a goal.");
		for (auto &[id, p] : this->pages) {
			if ((p.when == StoryPage::When::Done || p.when == StoryPage::When::Failed) && p.goal == g.id) return No("The page \"" + p.title + "\" waits for this goal. Change that first.");
			for (const PageButton &b : p.buttons) if (b.goal == g.id) return No("A button on the page \"" + p.title + "\" brings this goal. Change that first.");
		}
		this->goals.erase(g.id);
		for (auto &[id, career] : this->careers) career.goals.erase(g.id);
		return {true, "", 0, g.id};
	}
	if (!g.id && this->goals.size() >= 100) return No("A scenario can have at most 100 goals.");
	if (g.kind >= GoalKind::COUNT || g.amount <= 0 || g.amount > 1000000000000000) return No("Choose an amount.");
	if (g.kind == GoalKind::Rating && g.amount > 1000) return No("The performance goes from 0 to 1,000.");
	if (g.kind == GoalKind::Connect && (g.from.type == Party::Type::None || g.to.type == Party::Type::None || g.from == g.to)) return No("Choose two places.");
	if (g.kind == GoalKind::People && g.to.type != Party::Type::None && g.to.type != Party::Type::Town) return No("Choose a town, or none for the whole map.");
	if (!Exists(g.from, economy, towns) || !Exists(g.to, economy, towns)) return No("This place does not exist.");
	if (g.points < -1000000 || g.points > 1000000 || g.reward < 0 || g.reward > 100000000000 || g.until < 0) return No("This number is not possible.");
	if (g.again && g.must) return No("A goal that goes on for ever cannot be needed to win.");
	if (!Fine(g.text, 400)) return No("This text is too long, or has a sign that cannot be used.");
	Goal now = g;
	if (!now.id) now.id = this->next++;
	this->goals[now.id] = now;
	return {true, "", 0, now.id};
}

Answer Story::Do(uint8_t, const PutPage &c)
{
	const StoryPage &p = c.page;
	if (p.id && !this->pages.contains(p.id)) return No("This page does not exist any more.");
	if (c.drop) {
		if (!p.id) return No("Choose a page.");
		for (auto &[id, other] : this->pages) if (id != p.id) for (const PageButton &b : other.buttons) if (b.page == p.id) return No("A button on the page \"" + other.title + "\" leads here. Change that first.");
		this->pages.erase(p.id);
		for (auto &[id, career] : this->careers) { std::erase(career.open, p.id); std::erase(career.shown, p.id); }
		return {true, "", 0, p.id};
	}
	if (!p.id && this->pages.size() >= 200) return No("A scenario can have at most 200 pages.");
	if (!Fine(p.title, 120) || p.text.size() > 40 || p.buttons.size() > 6) return No("This page is too long.");
	for (const std::string &t : p.text) if (!Fine(t, 2000)) return No("This page is too long, or has a sign that cannot be used.");
	if (p.when >= StoryPage::When::COUNT || p.day < 0) return No("Choose when this page comes.");
	if ((p.when == StoryPage::When::Done || p.when == StoryPage::When::Failed) && !this->goals.contains(p.goal)) return No("Choose the goal that this page waits for.");
	static const uint8_t png[] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
	if (!p.picture.empty() && (p.picture.size() > MOST_PICTURE || p.picture.size() < 8 || !std::equal(png, png + 8, p.picture.begin()))) return No("A picture must be a PNG of at most 300 kilobytes.");
	for (const PageButton &b : p.buttons) {
		if (!Fine(b.text, 60) || b.text.empty()) return No("Each button needs a short text.");
		if (b.page && b.page != p.id && !this->pages.contains(b.page)) return No("The button \"" + b.text + "\" leads to a page that does not exist.");
		if (b.goal && !this->goals.contains(b.goal)) return No("The button \"" + b.text + "\" brings a goal that does not exist.");
		if (b.money < -100000000000 || b.money > 100000000000) return No("This number is not possible.");
	}
	StoryPage now = p;
	if (!now.id) now.id = this->next++;
	this->pages[now.id] = now;
	return {true, "", 0, now.id};
}

/* ---------------------------------------------------------------- Playing */

void Story::Begin()
{
	this->careers.clear();
	this->begun = true;
	this->used = false;
}

void Story::Show(Career &career, uint32_t page) const
{
	if (!this->pages.contains(page) || std::find(career.open.begin(), career.open.end(), page) != career.open.end()) return;
	if (std::find(career.shown.begin(), career.shown.end(), page) == career.shown.end()) career.shown.push_back(page);
	career.open.push_back(page);
}
void Story::Give(Career &career, uint32_t goal) const { if (this->goals.contains(goal)) career.goals.try_emplace(goal); }

Answer Story::Do(uint8_t company, const PressButton &c, Economy &economy)
{
	auto career = this->careers.find(company);
	if (career == this->careers.end() || !economy.companies.contains(company)) return No("This page is closed already.");
	std::vector<uint32_t> &open = career->second.open;
	auto here = std::find(open.begin(), open.end(), c.page);
	auto page = this->pages.find(c.page);
	if (here == open.end() || page == this->pages.end()) return No("This page is closed already.");
	const std::vector<PageButton> &buttons = page->second.buttons;
	if (c.button >= std::max<size_t>(buttons.size(), 1)) return No("This button does not exist.");
	int64_t cost = 0;
	if (!buttons.empty()) {
		const PageButton &b = buttons[c.button];
		if (b.money < 0) if (std::string no = economy.CannotPay(company, -b.money); !no.empty()) return No(no);
		cost = -b.money;
		if (b.money) economy.Post(company, Row::Other, b.money);
		if (b.goal) this->Give(career->second, b.goal);
	}
	open.erase(here);
	/* The next page comes at once, before others that wait. */
	if (!buttons.empty() && buttons[c.button].page) {
		this->Show(career->second, buttons[c.button].page);
		if (open.size() > 1 && open.back() == buttons[c.button].page) std::rotate(open.begin(), open.end() - 1, open.end());
	}
	return {true, "", cost, 0};
}

void Story::Count(const Handed &load)
{
	if (!this->begun) return;
	auto career = this->careers.find(load.company);
	if (career == this->careers.end()) return;
	for (auto &[id, p] : career->second.goals) {
		if (p.state != Progress::State::Open) continue;
		const Goal &g = rv::ItemOf(this->goals, id);
		if (g.cargo != NOTHING && g.cargo != load.kind) continue;
		if (g.kind == GoalKind::Carry && (g.from.type == Party::Type::None || g.from == load.from) && (g.to.type == Party::Type::None || g.to == load.to)) p.have += load.amount;
		if (g.kind == GoalKind::Connect && g.from == load.from && g.to == load.to) p.have += load.amount;
		if (g.kind == GoalKind::Connect && g.from == load.to && g.to == load.from) p.back += load.amount;
	}
}

void Story::Finish(uint8_t company, Career &career, const Goal &goal, Progress &p, bool done, Economy &economy, const std::vector<TownSpot> &towns)
{
	this->ended.push_back({company, goal.id, done});
	p.state = done ? Progress::State::Done : Progress::State::Failed;
	p.day = economy.clock.calendar;
	const std::string who = rv::ItemOf(economy.companies, company).name;
	if (done && goal.reward) economy.Post(company, Row::Other, goal.reward);
	economy.Tell(done ? NewsKind::GoalDone : NewsKind::GoalFailed, 1, company, {Party::Type::Head, company}, 0, 0, (done ? "Done: " : "Too late: ") + this->TextOf(goal, economy, towns), who, company);
	for (auto &[id, page] : this->pages) if (page.goal == goal.id && page.when == (done ? StoryPage::When::Done : StoryPage::When::Failed)) this->Show(career, id);
}

void Story::Day(Economy &economy, const std::vector<TownSpot> &towns, const Outside &outside)
{
	if (!this->begun) return;
	const int32_t today = economy.clock.calendar;
	std::erase_if(this->careers, [&](const auto &c) { return !economy.companies.contains(c.first); });
	int64_t everybody = 0;
	for (const TownSpot &t : towns) everybody += t.people;
	for (auto &[id, company] : economy.companies) {
		auto [found, fresh] = this->careers.try_emplace(id);
		Career &career = found->second;
		if (fresh) for (auto &[n, g] : this->goals) if (!g.waits) this->Give(career, n);
		for (auto &[n, page] : this->pages) {
			if (std::find(career.shown.begin(), career.shown.end(), n) != career.shown.end()) continue;
			if (page.when == StoryPage::When::Start || (page.when == StoryPage::When::Day && today >= page.day)) this->Show(career, n);
		}
		/* These take a while to work out, so once in a month, but for each company on another day. */
		const bool count = fresh || economy.clock.day % 30 == id % 30;
		Facts facts;
		bool known = false;
		auto ask = [&]() -> const Facts & { if (!known) facts = outside.FactsOf(id); known = true; return facts; };
		for (auto &[n, p] : career.goals) {
			if (p.state != Progress::State::Open) continue;
			const Goal &g = rv::ItemOf(this->goals, n);
			const bool late = g.until && today >= g.until;
			switch (g.kind) {
				case GoalKind::Value: if (count || late) p.have = ValueOf(company, ask()); break;
				case GoalKind::Rating: if (count || late) p.have = RatingOf(company, ask(), economy.costs_index).total; break;
				case GoalKind::Cash: p.have = company.cash - company.loan; break;
				case GoalKind::People:
					p.have = g.to.type == Party::Type::None ? everybody : 0;
					for (const TownSpot &t : towns) if (g.to == Party{Party::Type::Town, t.id}) p.have = t.people;
					break;
				default: break;
			}
			if (!g.again && p.have >= g.amount && (g.kind != GoalKind::Connect || p.back >= g.amount)) this->Finish(id, career, g, p, true, economy, towns);
			else if (late && g.again) p.state = Progress::State::Done; // It counts no further.
			else if (late) this->Finish(id, career, g, p, false, economy, towns);
		}
		if (career.end != Career::End::Playing) continue;
		int needed = 0, done = 0, failed = 0;
		for (auto &[n, g] : this->goals) {
			if (!g.must) continue;
			auto p = career.goals.find(n);
			/* One that no button has brought yet is not needed now. */
			if (p == career.goals.end()) continue;
			needed++;
			done += p->second.state == Progress::State::Done;
			failed += p->second.state == Progress::State::Failed;
		}
		if (!needed || (!failed && done < needed)) continue;
		this->End(id, !failed, economy);
	}
}

bool Story::End(uint8_t company, bool won, Economy &economy)
{
	auto found = this->careers.find(company);
	if (found == this->careers.end() || found->second.end != Career::End::Playing || !economy.companies.contains(company)) return false;
	Career &career = found->second;
	career.end = won ? Career::End::Won : Career::End::Lost;
	career.day = economy.clock.calendar;
	const std::string name = this->title.empty() ? "this scenario" : "\"" + this->title + "\"", who = rv::ItemOf(economy.companies, company).name;
	economy.Tell(won ? NewsKind::StoryWon : NewsKind::StoryLost, 2, won ? 0 : company, {Party::Type::Head, company}, 0, 0,
		!won ? who + " cannot win " + name + " any more. You can go on as long as you like." : who + " has reached every goal of " + name + ", with " + std::to_string(this->PointsOf(company)) + " points." + (this->used ? " The sandbox was used." : ""), who, company);
	for (auto &[n, page] : this->pages) if (page.when == (won ? StoryPage::When::Won : StoryPage::When::Lost)) this->Show(career, n);
	return true;
}

void Story::GiveGoal(uint8_t company, uint32_t goal) { for (auto &[id, career] : this->careers) if (!company || id == company) this->Give(career, goal); }
void Story::Open(uint8_t company, uint32_t page) { for (auto &[id, career] : this->careers) if (!company || id == company) this->Show(career, page); }

/* ---------------------------------------------------------------- To look at */

const Progress *Story::Of(uint8_t company, uint32_t goal) const
{
	auto career = this->careers.find(company);
	if (career == this->careers.end()) return nullptr;
	auto p = career->second.goals.find(goal);
	return p == career->second.goals.end() ? nullptr : &p->second;
}

int64_t Story::PointsOf(uint8_t company) const
{
	int64_t sum = 0;
	auto career = this->careers.find(company);
	if (career == this->careers.end()) return 0;
	for (auto &[id, p] : career->second.goals) {
		const Goal &g = rv::ItemOf(this->goals, id);
		const int64_t have = g.kind == GoalKind::Connect ? std::min(p.have, p.back) : p.have;
		if (g.again) sum += std::max<int64_t>(std::min<int64_t>(have / g.amount, 1000000), 0) * g.points;
		else if (p.state == Progress::State::Done) sum += g.points;
	}
	return sum;
}

std::vector<Standing> Story::Table(const Economy &economy) const
{
	std::vector<Standing> out;
	for (auto &[id, c] : economy.companies) {
		Standing s;
		s.company = id; s.name = c.name; s.points = this->PointsOf(id);
		if (auto career = this->careers.find(id); career != this->careers.end()) {
			s.end = career->second.end;
			for (auto &[n, p] : career->second.goals) s.done += p.state == Progress::State::Done && !rv::ItemOf(this->goals, n).again;
		}
		for (const Rank &r : this->ranks) if (s.points >= r.points) s.rank = r.name;
		out.push_back(std::move(s));
	}
	std::stable_sort(out.begin(), out.end(), [](const Standing &a, const Standing &b) { return a.points > b.points; });
	return out;
}

std::string Story::TextOf(const Goal &g, const Economy &economy, const std::vector<TownSpot> &towns) const
{
	if (!g.text.empty()) return g.text;
	auto number = [](int64_t n) { return MoneyText(n * 100); };
	auto name = [&](const Party &p) -> std::string {
		if (p.type == Party::Type::Industry) { auto i = economy.industries.find(p.id); return i == economy.industries.end() ? "an industry that has closed" : i->second.name; }
		for (const TownSpot &t : towns) if (p == Party{Party::Type::Town, t.id}) return t.name;
		return "somewhere";
	};
	auto load = [&] { return g.cargo == NOTHING ? number(g.amount) + " units of cargo" : number(g.amount) + " " + (SpecOf(g.cargo).unit[0] ? std::string(SpecOf(g.cargo).unit) + " " : "") + SpecOf(g.cargo).name; };
	std::string out;
	switch (g.kind) {
		case GoalKind::Carry: out = "Carry " + load() + (g.from.type != Party::Type::None ? " from " + name(g.from) : "") + (g.to.type != Party::Type::None ? " to " + name(g.to) : ""); break;
		case GoalKind::Connect: out = "Connect " + name(g.from) + " and " + name(g.to) + ": carry " + load() + " in each direction"; break;
		case GoalKind::Value: out = "Be worth " + MoneyText(g.amount); break;
		case GoalKind::Cash: out = "Have " + MoneyText(g.amount) + " of your own, without the loan"; break;
		case GoalKind::People: out = (g.to.type == Party::Type::None ? std::string("Let ") + number(g.amount) + " people live on this map" : "Let " + name(g.to) + " grow to " + number(g.amount) + " people"); break;
		default: out = "Reach a performance of " + number(g.amount); break;
	}
	if (g.until) out += " before " + rv::TextOf(DateOf(g.until));
	return out + ".";
}

bool Story::Healthy() const
{
	for (auto &[id, g] : this->goals) if (!id || id >= this->next || g.id != id || g.amount <= 0) return false;
	for (auto &[id, p] : this->pages) if (!id || id >= this->next || p.id != id) return false;
	for (auto &[id, c] : this->careers) {
		for (auto &[goal, p] : c.goals) if (!this->goals.contains(goal)) return false;
		for (const std::vector<uint32_t> *list : {&c.open, &c.shown}) for (uint32_t page : *list) if (!this->pages.contains(page)) return false;
	}
	return true;
}

} // namespace rv
