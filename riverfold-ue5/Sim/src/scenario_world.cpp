// Riverfold: scenarios and the sandbox in the world.
#include "rv/world.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>

namespace rv {

Result World::Run(uint8_t, const StoryCommand &c, const Parallel &parallel)
{
	Result r;
	if (!this->economy) { r.message = "There are no scenarios here."; return r; }
	Answer a;
	if (auto *x = std::get_if<SetStory>(&c)) a = this->story.Do(this->payer, *x);
	else if (auto *g = std::get_if<PutGoal>(&c)) a = this->story.Do(this->payer, *g, *this->economy, this->spots);
	else if (auto *p = std::get_if<PutPage>(&c)) a = this->story.Do(this->payer, *p);
	else if (auto *b = std::get_if<PressButton>(&c)) {
		auto page = this->story.pages.find(b->page);
		const bool buttons = page != this->story.pages.end() && !page->second.buttons.empty();
		a = this->story.Do(this->payer, *b, *this->economy);
		if (a.ok) for (auto &[id, s] : this->scripts.all) if (std::find(s.pages.begin(), s.pages.end(), b->page) != s.pages.end()) s.Happens(Event::Button, {this->payer, b->page, buttons ? b->button + 1 : 0});
	}
	else if (auto *n = std::get_if<BeginStory>(&c)) a = this->Begin(*n, parallel);
	else if (auto *s = std::get_if<Sandbox>(&c)) a = this->Play(*s);
	r.ok = a.ok; r.message = a.message; r.cost = a.cost; r.id = a.id;
	return r;
}

/** What is there now becomes the start of a scenario. */
Answer World::Begin(const BeginStory &c, const Parallel &)
{
	const SettingSpec &years = SpecOf(Setting::FirstYear);
	if (c.year < years.least || c.year > years.most) return {false, "Choose a year from " + std::to_string(years.least) + " to " + std::to_string(years.most) + ".", 0, 0};
	for (const BeginStory::Rule &rule : c.rules) {
		if (rule.setting == Setting::Climate || rule.setting == Setting::FirstYear) return {false, "The climate belongs to the map, and the year is chosen by itself.", 0, 0};
		const SettingSpec &spec = SpecOf(rule.setting);
		if (rule.value < spec.least || rule.value > spec.most) return {false, std::string(spec.name) + ": choose a number from " + std::to_string(spec.least) + " to " + std::to_string(spec.most) + ".", 0, 0};
	}
	const int32_t start = DayOf(c.year, 1, 1);
	for (auto &[id, g] : this->story.goals) if (g.until && g.until <= start) return {false, "This goal would be over before the scenario starts: " + this->story.TextOf(g, *this->economy, this->spots), 0, 0};
	this->past.clear();
	this->again.clear();
	this->EndDisasters();
	if (c.clean) {
		while (!this->economy->companies.empty()) this->economy->Do(0, CloseCompany{this->economy->companies.begin()->first}, *this);
		this->economy->Do(1, StartCompany{}, *this);
	}
	for (const BeginStory::Rule &rule : c.rules) this->economy->settings[rule.setting] = rule.value;
	this->FollowSettings();
	this->economy->Begin(c.year);
	this->story.Begin();
	this->story.Day(*this->economy, this->spots, *this);
	this->story.ended.clear();
	for (auto &[id, s] : this->scripts.all) if (s.program->kind == ScriptKind::Story) { s.Restart(); s.Happens(Event::Start); }
	this->scripts.day = this->economy->clock.calendar;
	return {true, "The scenario is ready. Save it now: that file is the scenario.", 0, 0};
}

Answer World::Play(const Sandbox &c)
{
	auto no = [](std::string why) { return Answer{false, std::move(why), 0, 0}; };
	Answer done{true, "", 0, 0};
	switch (c.what) {
		case Sandbox::What::Money:
			if (!this->economy->companies.contains(this->payer)) return no("This company does not exist.");
			if (c.value < -100000000000 || c.value > 100000000000 || c.value == 0) return no("Choose an amount.");
			if (const int64_t then = rv::ItemOf(this->economy->companies, this->payer).cash + c.value; c.value > 0 ? then > tune::MOST_CASH : then < -tune::MOST_CASH) return no("That is more than enough.");
			this->economy->Post(this->payer, Row::Other, c.value);
			break;
		case Sandbox::What::Year:
			if (c.value < 1800 || c.value > 3000) return no("Choose a year from 1800 to 3000.");
			this->economy->clock.calendar = DayOf(int32_t(c.value), 1, 1);
			this->economy->clock.part = 0;
			break;
		case Sandbox::What::Production: {
			auto i = this->economy->industries.find(c.id);
			if (i == this->economy->industries.end()) return no("This industry does not exist.");
			if (SpecOf(i->second.kind).type != WorksClass::Producer) return no("This industry makes as much as others bring.");
			if (c.value < 100 || c.value > 4000) return no("Choose from a tenth to four times the normal production.");
			i->second.level = int32_t(c.value);
			i->second.change = "Chosen by hand."; i->second.change_day = this->economy->clock.day;
			break;
		}
		case Sandbox::What::NoCrashes: this->story.no_crashes = c.value != 0; break;
		case Sandbox::What::RemoveAll: this->story.remove_all = c.value != 0; break;
		case Sandbox::What::Play: {
			auto at = this->economy->companies.find(uint8_t(c.id));
			if (c.id > 255 || at == this->economy->companies.end()) return no("This company does not exist.");
			at->second.by_hand = at->second.computer && c.value != 0;
			break;
		}
		default:
			if (c.value < 0 || c.value >= int64_t(DisasterKind::COUNT)) return no("This does not exist.");
			if (!this->Strike(DisasterKind(c.value))) return no("There is no place for this now.");
			break;
	}
	this->story.used = true;
	return done;
}

void World::StepStory()
{
	for (const Handed &load : this->economy->handed) this->story.Count(load);
	this->economy->handed.clear();
	if (this->economy->clock.tick % tune::DAY_TICKS != 0) return;
	std::vector<uint8_t> before;
	for (auto &[id, c] : this->story.careers) before.push_back(id);
	this->story.Day(*this->economy, this->spots, *this);
	if (this->story.begun) for (auto &[id, c] : this->story.careers) if (!std::binary_search(before.begin(), before.end(), id)) this->scripts.Tell(ScriptKind::Story, Event::Joins, {id});
	this->TellScripts();
}

/** Whose thing this is, for somebody who may remove everything. */
uint8_t World::OwnerOf(const Target &t) const
{
	if (t.platform) {
		const Layout &all = *this->stations->Plan();
		if (auto b = all.berths.find(t.platform); b != all.berths.end()) return rv::ItemOf(all.owners, b->second.station);
		if (auto s = all.slabs.find(t.platform); s != all.slabs.end()) return rv::ItemOf(all.owners, s->second.station);
	}
	if (t.depot) if (auto d = this->railway->Plan()->depots.find(t.depot); d != this->railway->Plan()->depots.end()) return d->second.company;
	if (t.yard) if (auto y = this->traffic->Plan()->yards.find(t.yard); y != this->traffic->Plan()->yards.end()) return y->second.company;
	if (t.harbour) {
		if (auto y = this->ships->Harbour()->yards.find(t.harbour); y != this->ships->Harbour()->yards.end()) return y->second.company;
		if (auto b = this->ships->Harbour()->buoys.find(t.harbour); b != this->ships->Harbour()->buoys.end()) return this->payer;
	}
	if (t.wall) if (auto w = this->lands->walls.find(t.wall); w != this->lands->walls.end()) return w->second->company;
	return t.edge ? this->net->GetEdge(t.edge)->owner : 0;
}

} // namespace rv
