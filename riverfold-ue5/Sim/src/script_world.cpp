// Riverfold: what the words of a script do in the world. The language itself is in script.cpp.
#include "rv/addon.h"
#include "rv/tuning.h"
#include "rv/world.h"
#include "rv/safe.h"
#include <algorithm>

namespace rv {

/** Behind the numbers of companies, so that name() can tell them apart. */
int64_t World::NumberOf(const Party &p) { return p.type == Party::Type::None ? 0 : (int64_t(p.id) + 32) * 8 + int64_t(p.type); }

/** What a number of a place means. None: nothing that exists. */
Party World::PlaceOf(int64_t number) const
{
	number -= 256;
	if (number < 8 || number / 8 > UINT32_MAX || number % 8 >= int64_t(Party::Type::COUNT)) return {};
	const Party p{Party::Type(number % 8), uint32_t(number / 8)};
	switch (p.type) {
		case Party::Type::Town: return this->towns->list.contains(p.id) ? p : Party{};
		case Party::Type::Industry: { auto i = this->economy->industries.find(p.id); return i != this->economy->industries.end() && !i->second.gone ? p : Party{}; }
		case Party::Type::Head: return p.id < 256 && this->economy->companies.contains(uint8_t(p.id)) ? p : Party{};
		default: return {};
	}
}

Result World::Run(uint8_t, const ScriptCommand &c, const Parallel &)
{
	Result r;
	if (!this->economy) { r.message = "There are no stories here."; return r; }
	if (auto *put = std::get_if<PutScript>(&c)) {
		auto old = this->scripts.all.find(put->id);
		if (put->id && old == this->scripts.all.end()) { r.message = "This story or rival does not exist any more."; return r; }
		if (!put->id && this->scripts.all.size() >= Scripts::MOST) { r.message = "A game can have at most " + std::to_string(Scripts::MOST) + " of them."; return r; }
		Script now;
		std::vector<ScriptProblem> problems;
		if (!now.Read(put->lines, problems)) { r.message = problems.empty() ? "This text cannot be read." : "Line " + std::to_string(problems[0].line) + ": " + problems[0].text; return r; }
		if (put->id && old->second.program->kind != now.program->kind) { r.message = "A story cannot become a rival, or the other way around."; return r; }
		now.id = put->id ? put->id : this->scripts.next++;
		now.random.state = (uint64_t(this->map ? this->map->Choices().seed : 0) * 2654435761u + now.id * 77777u) ^ this->tick;
		now.pages.clear();
		if (put->id) { now.company = old->second.company; now.pages = old->second.pages; } // Pages that are open still go away when somebody closes them.
		if (now.program->kind == ScriptKind::Story ? this->story.begun : now.company != 0) now.Happens(Event::Start);
		if (this->scripts.all.empty()) this->scripts.day = this->economy->clock.calendar;
		r.id = now.id;
		this->scripts.all[now.id] = std::move(now);
	} else {
		auto *drop = std::get_if<DropScript>(&c);
		auto *stop = std::get_if<StopScript>(&c);
		auto found = this->scripts.all.find(drop ? drop->id : stop->id);
		if (found == this->scripts.all.end()) { r.message = "This story or rival does not exist any more."; return r; }
		r.id = found->first;
		if (drop) this->scripts.all.erase(found);
		else { found->second.off = stop->stop; found->second.faults = 0; if (stop->stop) found->second.waiting.clear(); }
	}
	r.ok = true;
	return r;
}

/** Once in each day of the money clock: what happened since then. */
void World::TellScripts()
{
	const std::vector<Story::Ended> ended = std::move(this->story.ended);
	this->story.ended.clear();
	if (this->scripts.all.empty()) return;
	for (const Story::Ended &e : ended) this->scripts.Tell(ScriptKind::Story, e.done ? Event::Done : Event::Failed, {e.company, e.goal});
	const int32_t today = this->economy->clock.calendar;
	if (today == this->scripts.day) return;
	const Date now = DateOf(today), old = DateOf(this->scripts.day);
	this->scripts.day = today;
	for (ScriptKind kind : {ScriptKind::Story, ScriptKind::Rival}) {
		if (kind == ScriptKind::Story && !this->story.begun) continue;
		this->scripts.Tell(kind, Event::Day);
		if (now.month != old.month || now.year != old.year) this->scripts.Tell(kind, Event::Month);
		if (now.year != old.year) this->scripts.Tell(kind, Event::Year);
	}
	/* Pages that nobody reads any more make room for others. */
	for (auto &[id, s] : this->scripts.all) std::erase_if(s.pages, [&](uint32_t page) {
		for (auto &[n, career] : this->story.careers) if (std::find(career.open.begin(), career.open.end(), page) != career.open.end()) return false;
		PutPage away;
		away.page.id = page; away.drop = true;
		this->story.Do(0, away);
		return true;
	});
}

/** One of them each step, in turn, so that no step takes long. */
void World::StepScripts()
{
	if (this->scripts.all.empty()) return;
	auto &all = this->scripts.all;
	auto at = all.upper_bound(this->scripts.turn);
	for (size_t n = 0; n < all.size(); n++, ++at) {
		if (at == all.end()) at = all.begin();
		Script &s = at->second;
		if (s.off || s.waiting.empty()) continue;
		Rival *r = nullptr;
		if (s.program->kind == ScriptKind::Rival) {
			auto found = this->rivals.all.find(s.company);
			if (found == this->rivals.all.end()) continue;
			if (auto c = this->economy->companies.find(s.company); c != this->economy->companies.end() && c->second.by_hand) continue;
			r = &found->second;
		}
		this->scripts.turn = s.id;
		const Script::Waiting now = std::move(s.waiting.front());
		s.waiting.erase(s.waiting.begin());
		std::vector<RivalIdea> none;
		this->LetHear(s, r, now.event, now.about, none);
		return;
	}
}

bool World::LetHear(Script &script, Rival *rival, Event event, const std::vector<int64_t> &about, std::vector<RivalIdea> &ideas)
{
	return script.Call(event, about, [&](Word word, const std::vector<Value> &given, Value &out, std::string &why) {
		if (rival && word == Word::Ideas && event != Event::Think) { why = "This works only in \"on think\"."; return false; }
		return rival && word >= Word::Me ? this->AskedByRival(*rival, ideas, word, given, out, why) : this->Asked(script, word, given, out, why);
	}, this->economy->clock.calendar);
}

bool World::Asked(Script &script, Word word, const std::vector<Value> &given, Value &out, std::string &why)
{
	Economy &e = *this->economy;
	auto number = [&](size_t i) { return given[i].one.number; };
	auto words = [&](size_t i) -> const std::string & { return given[i].one.words; };
	auto no = [&](std::string text) { why = std::move(text); return false; };
	auto company = [&](size_t i) -> Company * { auto c = number(i) > 0 && number(i) < 256 ? e.companies.find(uint8_t(number(i))) : e.companies.end(); if (c == e.companies.end()) { why = "There is no company " + std::to_string(number(i)) + "."; return nullptr; } return &c->second; };
	auto town = [&](size_t i) -> const TownData * { const Party p = this->PlaceOf(number(i)); if (p.type != Party::Type::Town) { why = "This is not a town."; return nullptr; } return &rv::ItemOf(this->towns->list, p.id); };
	auto industry = [&](size_t i) -> Industry * { const Party p = this->PlaceOf(number(i)); if (p.type != Party::Type::Industry) { why = "This is not an industry, or it has closed."; return nullptr; } return &rv::ItemOf(e.industries, p.id); };
	auto cargo = [&](size_t i, Cargo &c) { const int found = Goods().Find(Good::Cargo, words(i)); if (found < 0) { why = "There is no cargo \"" + words(i) + "\"."; return false; } c = Cargo(found); return true; };
	auto middle = [&](size_t i, Vec2 &at) {
		const Party p = this->PlaceOf(number(i));
		if (p.type == Party::Type::Town) at = rv::ItemOf(this->towns->list, p.id).Centre();
		else if (p.type == Party::Type::Industry) at = rv::ItemOf(e.industries, p.id).site->Middle();
		else { why = "This place does not exist."; return false; }
		return true;
	};
	/* 0 means everybody. */
	auto who = [&](size_t i, uint8_t &c) { c = 0; if (!number(i)) return true; const Company *one = company(i); if (one) c = one->id; return one != nullptr; };
	auto answer = [&](const Answer &a) { why = a.message; if (a.ok) out = Value(int64_t(a.id)); return a.ok; };

	switch (word) {
		case Word::Money: if (number(0) > Script::MOST / 100 || number(0) < -Script::MOST / 100) return no("This number is too large."); out = Value(Dollars(number(0) * 100)); return true;
		case Word::Year: out = Value(int64_t(e.Today().year)); return true;
		case Word::MonthNow: out = Value(int64_t(e.Today().month)); return true;
		case Word::Today: out = Value(int64_t(e.clock.calendar)); return true;
		case Word::Date:
			if (number(0) < 1 || number(0) > 9999 || number(1) < 1 || number(1) > 12 || number(2) < 1 || number(2) > 31) return no("This is not a date.");
			out = Value(int64_t(DayOf(int32_t(number(0)), int32_t(number(1)), int32_t(number(2)))));
			return true;
		case Word::Companies: { std::vector<Atom> all; for (auto &[id, c] : e.companies) all.push_back({false, id, {}}); out = Value(std::move(all)); return true; }
		case Word::Towns: {
			std::vector<const TownData *> list;
			for (auto &[id, t] : this->towns->list) list.push_back(&t);
			std::stable_sort(list.begin(), list.end(), [](const TownData *a, const TownData *b) { return a->people > b->people; });
			std::vector<Atom> all;
			for (const TownData *t : list) if (all.size() < Script::LIST) all.push_back({false, NumberOf({Party::Type::Town, t->id}), {}});
			out = Value(std::move(all));
			return true;
		}
		case Word::Industries: {
			int kind = -1;
			if (!words(0).empty()) if (kind = Goods().Find(Good::Industry, words(0)); kind < 0) return no("There is no industry \"" + words(0) + "\".");
			std::vector<Atom> all;
			for (auto &[id, i] : e.industries) if (!i.gone && (kind < 0 || int(i.kind) == kind) && all.size() < Script::LIST) all.push_back({false, NumberOf({Party::Type::Industry, id}), {}});
			out = Value(std::move(all));
			return true;
		}
		case Word::Name: {
			const Party p = this->PlaceOf(number(0));
			if (p.type == Party::Type::Town) out = Value(rv::ItemOf(this->towns->list, p.id).name);
			else if (p.type == Party::Type::Industry) out = Value(rv::ItemOf(e.industries, p.id).name);
			else if (const Company *c = company(0)) out = Value(c->name);
			else return no("This place or company does not exist.");
			return true;
		}
		case Word::People: {
			if (!number(0)) { int64_t sum = 0; for (auto &[id, t] : this->towns->list) sum += t.people; out = Value(sum); return true; }
			const TownData *t = town(0);
			if (t) out = Value(int64_t(t->people));
			return t != nullptr;
		}
		case Word::Distance: { Vec2 a, b; if (!middle(0, a) || !middle(1, b)) return false; out = Value(int64_t((a - b).Length())); return true; }
		case Word::Makes: case Word::Taken: {
			const Industry *i = industry(0);
			Cargo c;
			if (!i || !cargo(1, c)) return false;
			int64_t sum = 0;
			const Slots &slots = SlotsOf(i->kind);
			if (!i->past.empty()) for (size_t k = 0; k < slots.out.size(); k++) if (slots.out[k] == c) sum += word == Word::Makes ? i->past.back().made[k] : i->past.back().taken[k];
			out = Value(sum);
			return true;
		}
		case Word::CargosOf: {
			const Industry *i = industry(0);
			if (!i) return false;
			std::vector<Atom> all;
			for (Cargo c : SlotsOf(i->kind).out) all.push_back({true, 0, Goods().from[size_t(Good::Cargo)][size_t(c)].key});
			out = Value(std::move(all));
			return true;
		}
		case Word::Takes: {
			Cargo c;
			if (!cargo(1, c)) return false;
			const Party p = this->PlaceOf(number(0));
			if (p.type == Party::Type::None || p.type == Party::Type::Head) return no("This place does not exist.");
			out = Value(int64_t(p.type == Party::Type::Town ? TownTakes(c) || c == Cargo::People || c == Cargo::Mail : SlotsOf(rv::ItemOf(e.industries, p.id).kind).In(c) >= 0));
			return true;
		}
		case Word::Opinion: { const TownData *t = town(0); const Company *c = t ? company(1) : nullptr; if (c) out = Value(int64_t(t->OpinionOf(c->id))); return c != nullptr; }
		case Word::Cash: if (const Company *c = company(0)) { out = Value(c->cash / 100); return true; } return false;
		case Word::Loan: if (const Company *c = company(0)) { out = Value(c->loan / 100); return true; } return false;
		case Word::Worth: if (const Company *c = company(0)) { out = Value(ValueOf(*c, this->FactsOf(c->id)) / 100); return true; } return false;
		case Word::Performance: if (const Company *c = company(0)) { out = Value(int64_t(RatingOf(*c, this->FactsOf(c->id), e.costs_index).total)); return true; } return false;
		case Word::Computer: if (const Company *c = company(0)) { out = Value(int64_t(c->computer)); return true; } return false;
		case Word::Log: script.Write(e.clock.calendar, 0, words(0)); return true;

		case Word::Goal: {
			static const char *const kinds[] = {"carry", "connect", "value", "cash", "people", "performance"};
			static_assert(std::size(kinds) == size_t(GoalKind::COUNT));
			PutGoal put;
			Goal &g = put.goal;
			size_t k = 0;
			while (k < std::size(kinds) && words(0) != kinds[k]) k++;
			if (k == std::size(kinds)) return no("There is no kind \"" + words(0) + "\". There are: carry, connect, value, cash, people, performance.");
			g.kind = GoalKind(k);
			const bool money = g.kind == GoalKind::Value || g.kind == GoalKind::Cash;
			if (number(1) < 1 || number(1) > Script::MOST / 100) return no("Choose an amount.");
			g.amount = number(1) * (money ? 100 : 1);
			if (!words(2).empty() && !cargo(2, g.cargo)) return false;
			for (size_t i : {3, 4}) if (number(i)) { const Party p = this->PlaceOf(number(i)); if (p.type == Party::Type::None) return no("This place does not exist."); (i == 3 ? g.from : g.to) = p; }
			if (number(5) < 0 || number(5) > 1000000) return no("Choose a number of days.");
			g.until = number(5) ? e.clock.calendar + int32_t(number(5)) : 0;
			if (number(6) < 0 || number(6) > 1000000000 || number(7) < -1000000 || number(7) > 1000000) return no("This number is not possible.");
			g.reward = number(6) * 100; g.points = int32_t(number(7));
			g.again = number(9) != 0;
			g.must = false; // The script itself says who wins.
			g.text = words(10);
			uint8_t to = 0;
			if (!who(8, to)) return false;
			g.waits = to != 0; // Without a company it is also for those that come later.
			const Answer a = this->story.Do(0, put, e, this->spots);
			if (a.ok) this->story.GiveGoal(to, a.id);
			return answer(a);
		}
		case Word::DropGoal: {
			PutGoal put;
			if (number(0) < 1 || number(0) > UINT32_MAX) return no("Choose a goal.");
			put.goal.id = uint32_t(number(0)); put.drop = true;
			return answer(this->story.Do(0, put, e, this->spots));
		}
		case Word::Have: {
			const Company *c = company(1);
			if (!c) return false;
			const Progress *p = number(0) > 0 && number(0) <= UINT32_MAX ? this->story.Of(c->id, uint32_t(number(0))) : nullptr;
			if (!p) return no("This company does not have this goal.");
			const Goal &g = rv::ItemOf(this->story.goals, uint32_t(number(0)));
			const int64_t have = g.kind == GoalKind::Connect ? std::min(p->have, p->back) : p->have;
			out = Value(g.kind == GoalKind::Value || g.kind == GoalKind::Cash ? have / 100 : std::min(have, Script::MOST));
			return true;
		}
		case Word::Page: {
			PutPage put;
			StoryPage &p = put.page;
			p.title = words(0);
			p.when = StoryPage::When::Called;
			auto text = [](const Atom &a) { return a.text ? a.words : std::to_string(a.number); };
			if (given[1].many) for (const Atom &a : given[1].list) p.text.push_back(text(a)); else p.text.push_back(text(given[1].one));
			for (const Atom &a : given[2].list) p.buttons.push_back({text(a), 0, 0, 0});
			uint8_t to = 0;
			if (!who(3, to)) return false;
			if (number(4)) { Vec2 at; if (!middle(4, at)) return false; p.look = true; p.x = int32_t(std::llround(at.x * 1000)); p.y = int32_t(std::llround(at.y * 1000)); }
			const Answer a = this->story.Do(0, put);
			if (a.ok) { this->story.Open(to, a.id); script.pages.push_back(a.id); }
			return answer(a);
		}
		case Word::News: {
			if (words(0).empty() || words(0).size() > 400) return no("Write a short text.");
			uint8_t to = 0;
			if (!who(1, to)) return false;
			Vec2 at;
			Party about;
			if (number(2)) { if (!middle(2, at)) return false; about = this->PlaceOf(number(2)); }
			e.Tell(NewsKind::Message, 1, to, about, int32_t(std::llround(at.x * 1000)), int32_t(std::llround(at.y * 1000)), words(0), script.program->name, to);
			return true;
		}
		case Word::Give: {
			const Company *c = company(0);
			if (!c) return false;
			if (number(1) < -1000000000 || number(1) > 1000000000) return no("This is too much at once.");
			if (const int64_t then = c->cash + number(1) * 100; number(1) > 0 ? then > tune::MOST_CASH : then < -tune::MOST_CASH) return no(number(1) > 0 ? "This company has more than enough." : "This company owes too much already.");
			if (number(1)) e.Post(c->id, Row::Other, number(1) * 100);
			return true;
		}
		case Word::Win: case Word::Lose: if (const Company *c = company(0)) { out = Value(int64_t(this->story.End(c->id, word == Word::Win, e))); return true; } return false;
		case Word::Production: {
			Industry *i = industry(0);
			if (!i) return false;
			if (SpecOf(i->kind).type != WorksClass::Producer) return no("This industry makes as much as others bring.");
			if (number(1) < 10 || number(1) > 400) return no("Choose from 10 to 400 per cent.");
			i->level = int32_t(number(1) * 10);
			i->change = "Because of the story."; i->change_day = e.clock.day;
			return true;
		}
		default: return no("This does nothing here.");
	}
}

} // namespace rv
