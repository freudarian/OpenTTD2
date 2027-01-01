// Riverfold: what the player does with vehicles of every kind: orders, groups, rules. And their age and service.
#include "rv/dispatch.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>
#include <set>

namespace rv {

using namespace tune;

static std::string Tidy(const std::string &name) { return ShortText(name, 40); }
static Answer No(const std::string &why) { return {false, why, 0, 0}; }

std::string Dispatch::NewName(uint8_t company) const
{
	std::set<std::string> used;
	std::string word = this->Word();
	word[0] = char(word[0] - 'a' + 'A');
	this->Each([&](const Unit &t) { if (t.company == company) used.insert(t.name); });
	for (int n = 1;; n++) if (std::string s = word + " " + std::to_string(n); !used.contains(s)) return s;
}
bool Dispatch::InGroup(uint32_t group, uint32_t in) const
{
	for (int k = 0; k < 64 && group; k++) { if (group == in) return true; auto g = this->groups.find(group); group = g == this->groups.end() ? 0 : g->second.parent; }
	return in == 0;
}
Unit *Dispatch::Mine(uint8_t company, uint32_t train, Answer &a)
{
	Unit *t = this->Get(train);
	const std::string one = std::string("This ") + this->Word();
	if (!t) { a = No(one + " no longer exists."); return nullptr; }
	if (t->company != company) { a = No(one + " belongs to another company."); return nullptr; }
	if (t->state == TrainState::Crashed) { a = No(one + " is wrecked."); return nullptr; }
	return t;
}
Unit *Dispatch::InShed(uint8_t company, uint32_t train, Answer &a)
{
	Unit *t = this->Mine(company, train, a);
	if (t && (t->state != TrainState::InDepot || !t->stopped)) { a = No(t->name + " must stand still in a " + this->Shed() + " first."); return nullptr; }
	return t;
}

bool Dispatch::GroupOf(uint8_t company, uint32_t group) const { auto g = this->groups.find(group); return !group || (g != this->groups.end() && g->second.company == company); }

const Swap *Dispatch::RuleOf(uint8_t company, uint32_t group, uint16_t model) const
{
	bool apart = false;
	for (int k = 0; k < 64; k++) {
		if (!group && apart) return nullptr;
		for (const Swap &s : this->swaps) if (s.company == company && s.group == group && s.from == model) return &s;
		if (!group) return nullptr;
		auto up = this->groups.find(group);
		if (up == this->groups.end()) { group = 0; continue; }
		apart |= up->second.apart; group = up->second.parent;
	}
	return nullptr;
}
const Habits &Dispatch::HabitsOf(uint8_t company) const
{
	const auto h = this->habits.find(company);
	return h == this->habits.end() ? rv::Nothing<Habits>() : h->second;
}

Swap *Dispatch::RuleFor(const Unit &t, uint16_t model, bool old)
{
	Swap *rule = const_cast<Swap *>(this->RuleOf(t.company, t.group, model));
	return rule && (old || !rule->old) ? rule : nullptr;
}
bool Dispatch::Renews(const Unit &t, uint16_t model, int32_t built, int32_t life, const Economy &e) const
{
	const Habits &habit = this->HabitsOf(t.company);
	const bool old = habit.Old(e.clock.day - built, life);
	const Swap *rule = this->RuleOf(t.company, t.group, model);
	if (rule && rule->old && !old) rule = nullptr;
	return (rule || (habit.renew && old)) && this->Sells(t.company, rule ? rule->to : model, e.Today().year);
}
int32_t Dispatch::ColourOf(const Unit &t) const
{
	auto g = this->groups.find(t.group);
	for (int k = 0; k < 64 && g != this->groups.end(); k++) { if (g->second.colour >= 0) return g->second.colour; g = this->groups.find(g->second.parent); }
	return -1;
}

void Dispatch::Tell(const Unit &t, NewsKind kind, int weight, const std::string &text, Scene &scene) const
{
	/* What holds for all vehicles of a model is told once in a year, not by each of them. */
	if (kind == NewsKind::TrainReplace) for (const News &n : scene.economy.news) if (n.kind == kind && n.company == t.company && n.text == text && scene.economy.clock.calendar - n.day < 365) return;
	Vec3 p = this->PlaceOf(t);
	scene.economy.Tell(kind, weight, t.company, {}, int32_t(std::lround(p.x * 1000)), int32_t(std::lround(p.y * 1000)), text, t.name, t.company, int32_t(t.id));
}

void Dispatch::Vex(Unit &t, Unit::Trouble trouble, Scene &scene)
{
	using Trouble = Unit::Trouble;
	const int64_t tick = scene.economy.clock.tick;
	if (t.trouble != trouble) { t.trouble = trouble; t.trouble_since = tick; if (trouble == Trouble::None) t.told = false; }
	if (t.told || trouble == Trouble::None || trouble == Trouble::Heavy) return;
	if (tick - t.trouble_since < (trouble == Trouble::NoWay ? 600 : 0)) return;
	t.told = true;
	const bool lost = trouble == Trouble::NoWay || trouble == Trouble::NoDepot;
	this->Tell(t, lost ? NewsKind::TrainLost : NewsKind::TrainOrders, 1, t.name + (lost ? " finds no way to its goal." : trouble == Trouble::NoOrders ? " has nowhere to go: its orders are empty." : " has orders that never arrive anywhere."), scene);
}

std::string Dispatch::CannotFollow(uint8_t company, const std::vector<Order> &orders, const Scene &scene) const
{
	for (const Order &o : orders) {
		if (o.kind >= OrderKind::COUNT || o.load >= Loading::COUNT || o.unload >= Unloading::COUNT || o.turn >= Side::COUNT || o.ask >= Ask::COUNT || (o.refit != NOTHING && (o.any || !Known(o.refit))) || o.travel < 0 || o.stand < 0 || o.most_kmh < 0) return "This order is not possible.";
		/* A goal may be gone. That is told, not refused. */
		if (o.kind == OrderKind::Station) if (auto s = scene.stations.all.find(o.target); s != scene.stations.all.end() && !scene.stations.MayStop(o.target, company)) return s->second.name + " belongs to another company. Ask them to share their stations.";
		if (o.kind == OrderKind::Waypoint || o.kind == OrderKind::Depot) if (Mark m = this->MarkOf(o.kind, o.target); m.there && m.company && m.company != company) return m.name + " belongs to another company.";
	}
	return "";
}

/* ---------------------------------------------------------------- Age and service */

bool Dispatch::Wear(Unit &t, bool moving, Random &random, Scene &scene)
{
	const Economy &e = scene.economy;
	const int32_t best = this->BestOf(t, scene.economy.Today().year, e.clock.day);
	t.reliability = std::min(t.reliability, best);
	if (t.state == TrainState::InDepot) return false;
	t.reliability = std::max<int32_t>(t.reliability - int32_t(int64_t(best) * WEAR / 1000000), int32_t(int64_t(best) * WORN / 1000));
	const int32_t how = e.settings[Setting::Breakdowns];
	if (how == 0 || !moving) return false;
	const uint32_t luck = random.Below(uint32_t(how == 1 ? BREAK_FEW : BREAK_MANY) * 1000);
	return int32_t(luck) < 1000 - t.reliability / 1000;
}

bool Dispatch::Emptied(Unit &t)
{
	for (const Hold &h : t.holds) if (h.load.Amount() > 0) { t.caller.why = "It is not empty, so it was not changed for another cargo."; return false; }
	return true;
}

uint64_t Dispatch::MayBring(const Unit &t, int order, const Scene &scene) const
{
	const auto l = this->lists.find(t.list);
	if (l == this->lists.end() || order < 0 || order >= int(l->second.orders.size())) return 0;
	const std::vector<Order> &orders = l->second.orders;
	if (rv::ItemOf(orders, size_t(order)).load == Loading::Nothing) return 0;
	const uint32_t here = rv::ItemOf(orders, size_t(order)).target;
	std::map<uint32_t, uint64_t> stands; // At each stop: what may be loaded and unloaded where it can stand.
	for (const Order &o : orders) if (o.kind == OrderKind::Station && !o.pass && scene.stations.all.contains(o.target)) stands[o.target] = 0;
	std::array<uint64_t, size_t(StopKind::COUNT)> kinds_at{};
	for (size_t k = 0; k < kinds_at.size(); k++) if (this->StopsAt(t, StopKind(k))) for (int c = 0; c < CargosEnd(); c++) if (Carries(StopKind(k), Cargo(c))) kinds_at[k] |= 1ull << c;
	for (const auto &[id, b] : scene.stations.Plan()->berths) if (auto s = stands.find(b.station); s != stands.end() && b.kind < StopKind::COUNT) s->second |= kinds_at[size_t(b.kind)];
	uint64_t can = this->CanCarry(t), out = 0;
	for (const auto &[id, kinds] : stands) can &= kinds;
	for (const Order &o : orders) {
		if (o.kind != OrderKind::Station || o.pass || o.target == here || o.unload == Unloading::Keep) continue;
		const auto s = scene.stations.all.find(o.target);
		if (s == scene.stations.all.end()) continue;
		/* Who has a goal of their own decides for themselves. */
		out |= o.unload != Unloading::Accepted || !s->second.looked ? ~0ull : s->second.accepts | scene.stations.real;
	}
	return can & out;
}

Cargo Dispatch::NextCargo(const Unit &t, Cargo now, const Scene &scene)
{
	const uint64_t any = t.caller.any;
	return any ? Stations::Most(scene.stations.WaitsFor(t.caller), now, [any](Cargo c) { return any >> int(c) & 1; }) : t.caller.refit;
}

bool Dispatch::CameInside(Unit &t, Cargo &refit)
{
	const bool sent = t.to_depot;
	bool stay = t.to_depot && t.stay;
	t.to_depot = t.stay = false;
	if (const Order *o = this->OrderOf(t); !sent && o && ((o->kind == OrderKind::Depot && o->target == t.depot) || o->kind == OrderKind::NearestDepot)) {
		stay = o->stay; refit = o->refit; t.spread = o->even;
		this->NextOrder(t);
	}
	return stay;
}

void Dispatch::Serviced(Unit &t, bool stay, Scene &scene)
{
	t.reliability = this->BestOf(t, scene.economy.Today().year, scene.economy.clock.day);
	t.serviced = scene.economy.clock.day;
	t.breakdowns = 0;
	if (!stay) return;
	t.stopped = true;
	this->Tell(t, NewsKind::TrainWaits, 1, t.name + " waits in " + this->MarkOf(OrderKind::Depot, t.depot).name + ".", scene);
}

void Dispatch::YearEnds(Scene &scene)
{
	/* One message for each company: in a large one hundreds would push all other news out of the list. It names the line that loses the most, because there something can be done. */
	struct Lost { const Unit *worst = nullptr; int many = 0; int64_t most = 0, all = 0; };
	std::map<uint8_t, std::map<uint32_t, Lost>> lost; // By the list of orders.
	this->Each([&](Unit &t) {
		const int64_t older = t.earned_before - t.cost_before;
		t.earned_before = t.earned; t.cost_before = t.cost;
		t.earned = t.cost = 0;
		t.whole_year = scene.economy.clock.day - this->BuiltOf(t) >= 365;
		const int64_t last = t.earned_before - t.cost_before;
		t.losing = t.whole_year && last < 0 && last + older < 0 && (scene.economy.clock.day - this->BuiltOf(t) >= 730 || !this->Stops(StopKind::Dock, {}));
		if (!t.losing || (t.stopped && t.state == TrainState::InDepot)) return;
		Lost &l = lost[t.company][t.list];
		l.many++; l.all -= last;
		if (const int64_t less = t.cost_before - t.earned_before; less > l.most) { l.most = less; l.worst = &t; }
	});
	for (auto &[company, lines] : lost) {
		const Lost *line = nullptr;
		int many = 0;
		for (auto &[list, l] : lines) { many += l.many; if (!line || l.all > line->all) line = &l; }
		const Unit &worst = *line->worst;
		const std::string word = this->Word();
		auto count = [&](int n) { return std::to_string(n) + " " + word + (word == "aircraft" ? "" : "s"); };
		std::string text = many == 1 ? worst.name + " lost " + Dollars(line->most) + " last year." : count(many) + " lost money last year. ";
		if (many > 1) {
			std::string name;
			if (auto l = this->lists.find(worst.list); l != this->lists.end()) {
				name = l->second.name;
				int stops = 0;
				if (name.empty()) for (const Order &o : l->second.orders) if (o.kind == OrderKind::Station && stops < 2) name += (stops++ ? " and " : "") + this->NameOf(o, scene);
			}
			text += line->many == 1 || name.empty() ? "The worst is " + worst.name + ", with " + Dollars(line->most) + "." : "The worst line is " + name + ": " + count(line->many) + ", with " + Dollars(line->all) + " together.";
		}
		this->Tell(worst, NewsKind::TrainLoss, 0, text, scene);
	}
}

/* ---------------------------------------------------------------- Commands */

Answer Dispatch::Shared(uint8_t company, const RunTrain &c, Scene &scene)
{
	Answer a;
	Unit *t = this->Mine(company, c.train, a);
	if (!t) return a;
	if (c.run) if (std::string why = this->NotReady(*t); !why.empty()) return No(why);
	t->stopped = !c.run;
	if (c.run) { t->stay = false; this->Restart(*t); this->Opens(*t, scene); }
	return {true, "", 0, t->id};
}

Answer Dispatch::Shared(uint8_t company, const SkipTo &c, Scene &)
{
	Answer a;
	Unit *t = this->Mine(company, c.train, a);
	if (!t) return a;
	const int n = int(rv::ItemOf(this->lists, t->list).orders.size());
	if (!n) return No(std::string("This ") + this->Word() + " has no orders.");
	if (c.order >= n) return No("This order no longer exists.");
	/* While it still loads, the current one ends now. */
	const int32_t to = c.order < 0 ? (t->order + 1) % n : c.order;
	if (t->state == TrainState::AtStation) { t->caller.phase = Caller::Phase::Done; if (!t->calls_at) t->order = (to + n - 1) % n; t->arrived = -1000000000; }
	else t->order = to;
	t->visited = 0;
	this->Forget(*t);
	return {true, "", 0, t->id};
}

std::string Dispatch::WhyNot(uint32_t unit, const std::vector<Order> &orders, const Scene &scene) const
{
	const Unit *t = this->Get(unit);
	if (!t) return std::string("This ") + this->Word() + " no longer exists.";
	if (orders.size() > 200) return "A list can have at most 200 orders.";
	if (std::string why = this->CannotFollow(t->company, orders, scene); !why.empty()) return why;
	std::string never;
	this->Each([&](const Unit &x) { if (x.list == t->list && never.empty()) never = this->Refuses(x, orders, scene); });
	return never;
}
bool Dispatch::StopsAt(const Unit &t, StopKind kind) const { auto l = this->lists.find(t.list); return l != this->lists.end() && this->Stops(kind, l->second); }

uint64_t SealOf(const std::vector<Order> &orders) { Hasher h; h(orders); return h.hash ? h.hash : 1; }

Answer Dispatch::Shared(uint8_t company, const SetOrders &c, Scene &scene)
{
	Answer a;
	Unit *t = this->Mine(company, c.train, a);
	if (!t) return a;
	if (c.seen && c.seen != SealOf(rv::ItemOf(this->lists, t->list).orders)) {
		/* While times are measured the list changes at every stop, and that is nobody's change. */
		bool measured = false;
		this->Each([&](const Unit &x) { measured |= x.list == t->list && x.fill; });
		if (!measured) return No("Somebody else changed these orders just before you. This is the new list: look at it, and try again.");
	}
	if (c.orders.size() > 200) return No("A list can have at most 200 orders.");
	if (std::string why = this->CannotFollow(company, c.orders, scene); !why.empty()) return No(why);
	std::string never;
	this->Each([&](Unit &x) { if (x.list == t->list && never.empty()) never = this->Refuses(x, c.orders, scene); });
	if (!never.empty()) return No(never);
	OrderList &l = rv::ItemOf(this->lists, t->list);
	const std::vector<Order> old = l.orders;
	l.orders = c.orders;
	const int n = int(l.orders.size());
	this->Each([&](Unit &x) {
		if (x.list != l.id) return;
		/* Each one goes on with the order that it was busy with, wherever that is now. */
		int now = -1;
		if (x.order < int(old.size())) {
			const Order &was = old[x.order];
			for (int i = 0; i < n; i++) if (l.orders[i].kind == was.kind && l.orders[i].target == was.target && (now < 0 || std::abs(i - x.order) < std::abs(now - x.order))) now = i;
		}
		const bool same = now >= 0 && l.orders[now] == old[x.order];
		x.order = now >= 0 ? now : n ? std::min<int>(x.order, n - 1) : 0;
		if (x.fill_from >= n) { x.fill = false; x.fill_from = -1; }
		if (!same) {
			if (x.state == TrainState::AtStation && now < 0 && !x.calls_at) { x.caller.phase = Caller::Phase::Done; x.order = n ? (x.order + n - 1) % n : 0; }
			else if (x.state == TrainState::AtStation && now >= 0 && !x.calls_at) { x.caller.load = l.orders[now].load; x.caller.unload = l.orders[now].unload; }
			else this->Forget(x);
		}
	});
	l.told = 0;
	this->SyncLine(l.id, scene);
	this->Opens(*t, scene);
	a = {true, "", 0, t->id};
	if (std::vector<std::string> odd = this->OddOf(l, scene); !odd.empty()) a.message = odd[0];
	return a;
}

Answer Dispatch::Shared(uint8_t company, const UseOrders &c, Scene &scene)
{
	Answer a;
	Unit *t = this->Mine(company, c.train, a);
	if (!t) return a;
	const uint32_t old = t->list;
	if (c.from == 0) {
		t->list = this->NewList(company, rv::ItemOf(this->lists, old).orders);
	} else {
		const Unit *f = this->Get(c.from);
		if (!f) return No(std::string("That ") + this->Word() + " no longer exists.");
		if (f->company != company) return No(std::string("That ") + this->Word() + " belongs to another company.");
		if (f->list == old) return No("They share their orders already.");
		if (std::string why = this->Refuses(*t, rv::ItemOf(this->lists, f->list).orders, scene); !why.empty()) return No(why);
		t->list = c.share ? f->list : this->NewList(company, rv::ItemOf(this->lists, f->list).orders);
		if (t->state == TrainState::AtStation) t->caller.phase = Caller::Phase::Done;
		t->order = 0; t->fill = false; t->fill_from = -1; t->round_from = -1;
		this->Forget(*t);
	}
	const uint32_t now = t->list;
	this->SyncLine(old, scene); this->SyncLine(now, scene); this->Opens(*t, scene);
	this->Clean();
	return {true, "", 0, t->id};
}

Answer Dispatch::Shared(uint8_t company, const NameTrain &c, Scene &)
{
	Answer a;
	Unit *t = this->Mine(company, c.train, a);
	if (!t) return a;
	const std::string name = Tidy(c.name);
	bool used = false;
	this->Each([&](const Unit &x) { used |= x.id != c.train && x.company == company && x.name == name; });
	if (used && !name.empty()) return No(std::string("Another ") + this->Word() + " has this name.");
	t->name = name.empty() ? this->NewName(company) : name;
	return {true, "", 0, t->id};
}

Answer Dispatch::Shared(uint8_t company, const NameOrders &c, Scene &)
{
	Answer a;
	Unit *t = this->Mine(company, c.train, a);
	if (!t) return a;
	rv::ItemOf(this->lists, t->list).name = Tidy(c.name);
	return {true, "", 0, t->id};
}
Answer Dispatch::Shared(uint8_t company, const FillTimes &c, Scene &)
{
	Answer a;
	Unit *t = this->Mine(company, c.train, a);
	if (!t) return a;
	this->Each([&](Unit &x) { if (x.list == t->list) { x.fill = false; x.fill_from = -1; } });
	t->fill = c.fill;
	rv::ItemOf(this->lists, t->list).only_rides = c.fill && c.rides;
	return {true, "", 0, t->id};
}

Answer Dispatch::Shared(uint8_t company, const Spacing &c, Scene &scene)
{
	Answer a;
	Unit *t = this->Mine(company, c.train, a);
	if (!t) return a;
	if (c.every < 0 || c.every > 2000000 || std::abs(c.start) > 2000000) return No("This distance is not possible.");
	OrderList &l = rv::ItemOf(this->lists, t->list);
	l.every = c.every; l.start = scene.economy.clock.tick + c.start; l.last_left = -1;
	return {true, "", 0, t->id};
}

Answer Dispatch::Shared(uint8_t company, const MakeGroup &c, Scene &)
{
	if (!this->GroupOf(company, c.parent)) return No("This group no longer exists.");
	Group g;
	g.id = this->next++; g.company = company; g.parent = c.parent;
	g.name = Tidy(c.name).empty() ? "Group " + std::to_string(g.id) : Tidy(c.name);
	this->groups[g.id] = g;
	return {true, "", 0, g.id};
}

Answer Dispatch::Shared(uint8_t company, const ChangeGroup &c, Scene &)
{
	auto g = this->groups.find(c.group);
	if (g == this->groups.end() || g->second.company != company) return No("This group no longer exists.");
	if (c.remove) {
		const uint32_t parent = g->second.parent;
		this->Each([&](Unit &t) { if (t.group == c.group) t.group = parent; });
		for (auto &[id, o] : this->groups) if (o.parent == c.group) o.parent = parent;
		std::erase_if(this->swaps, [&](const Swap &s) { return s.group == c.group; });
		this->groups.erase(g);
		return {true, "", 0, c.group};
	}
	if (std::string name = Tidy(c.name); !name.empty()) g->second.name = name;
	g->second.colour = std::clamp(c.colour, -1, COLOURS - 1);
	return {true, "", 0, c.group};
}

Answer Dispatch::Shared(uint8_t company, const MoveGroup &c, Scene &)
{
	auto g = this->groups.find(c.group);
	if (g == this->groups.end() || g->second.company != company || !this->GroupOf(company, c.parent)) return No("This group no longer exists.");
	if (c.parent && this->InGroup(c.parent, c.group)) return No("A group cannot go into itself, or into a group that is inside it.");
	/* Nobody looks deeper than 64. */
	auto parent_of = [&](uint32_t id) { auto x = this->groups.find(id); return x == this->groups.end() ? 0 : x->second.parent; };
	int above = 0, below = 0;
	for (uint32_t id = c.parent; id && above < 100; id = parent_of(id)) above++;
	for (auto &[id, o] : this->groups) if (this->InGroup(id, c.group)) { int n = 1; for (uint32_t x = id; x != c.group; x = parent_of(x)) n++; below = std::max(below, n); }
	if (above + below > 60) return No("There are too many groups inside each other.");
	g->second.parent = c.parent;
	return {true, "", 0, c.group};
}
Answer Dispatch::Shared(uint8_t company, const KeepApart &c, Scene &)
{
	auto g = this->groups.find(c.group);
	if (g == this->groups.end() || g->second.company != company) return No("This group no longer exists.");
	g->second.apart = c.apart;
	return {true, "", 0, c.group};
}
Answer Dispatch::Shared(uint8_t company, const RenewNow &c, Scene &scene)
{
	Answer a;
	Unit *t = this->Mine(company, c.train, a);
	if (!t) return a;
	if (t->state != TrainState::InDepot || !t->stopped) return No(t->name + " must stand still in a " + this->Shed() + " first.");
	if (std::string why = this->Renew(*t, scene); !why.empty()) return No(why);
	return {true, "", 0, c.train};
}
Answer Dispatch::Shared(uint8_t company, const ResetLate &c, Scene &)
{
	Answer a;
	Unit *t = this->Mine(company, c.train, a);
	if (!t) return a;
	if (c.all) this->Each([&](Unit &x) { if (x.list == t->list) x.late = 0; }); else t->late = 0;
	return {true, "", 0, c.train};
}

Answer Dispatch::Shared(uint8_t company, const JoinGroup &c, Scene &)
{
	Answer a;
	Unit *t = this->Mine(company, c.train, a);
	if (!t) return a;
	if (!this->GroupOf(company, c.group)) return No("This group no longer exists.");
	t->group = c.group;
	return {true, "", 0, c.train};
}

Answer Dispatch::Shared(uint8_t company, const GroupRun &c, Scene &scene)
{
	if (!this->GroupOf(company, c.group)) return No("This group no longer exists.");
	if (c.what >= GroupRun::COUNT) return No("This is not possible.");
	int went = 0, lost = 0;
	this->Each([&](Unit &t) {
		if (t.company != company || !this->InGroup(t.group, c.group) || t.state == TrainState::Crashed) return;
		if (c.what == GroupRun::Renew) {
			if (t.to_depot || t.stopped || t.state == TrainState::InDepot || !this->Stale(t, scene.economy)) return;
			(this->ToDepot(company, t.id, false, scene).ok ? went : lost)++;
		} else if (c.what == GroupRun::Service) { if (!t.to_depot && t.state != TrainState::InDepot) this->ToDepot(company, t.id, false, scene); }
		else this->Shared(company, RunTrain{t.id, c.what == GroupRun::Start}, scene);
	});
	if (c.what == GroupRun::Renew && !went) return No(lost ? "No way leads from them to a depot." : "Nothing new waits for them, or they are on their way already.");
	if (lost) return {true, lost == 1 ? std::string("One of them finds no way to a depot.") : std::to_string(lost) + " of them find no way to a depot.", 0, c.group};
	return {true, "", 0, c.group};
}

Answer Dispatch::Shared(uint8_t company, const ReplaceModel &c, Scene &)
{
	if (!this->GroupOf(company, c.group)) return No("This group no longer exists.");
	const std::string bad = this->BadSwap(c.from, c.to);
	std::erase_if(this->swaps, [&](const Swap &s) { return s.company == company && s.group == c.group && s.from == c.from; });
	if (c.stop) return {true, "", 0, 0};
	if (c.from == c.to) return No("Choose another model.");
	if (!bad.empty()) return No(bad);
	Swap s;
	s.company = company; s.group = c.group; s.from = c.from; s.to = c.to; s.shorten = c.shorten; s.old = c.old;
	this->swaps.push_back(s);
	return {true, "", 0, 0};
}

Answer Dispatch::Shared(uint8_t company, const Renewal &c, Scene &)
{
	if (std::abs(int64_t(c.months)) > Habits::MOST_MONTHS) return No("Choose at most " + std::to_string(Habits::MOST_MONTHS) + " months before or after the end of its life.");
	Habits &h = this->habits[company];
	h.renew = c.on; h.keep = std::max<int64_t>(c.keep, 0); h.months = c.months;
	return {true, "", 0, 0};
}
Answer Dispatch::Shared(uint8_t company, const ServiceEvery &c, Scene &)
{
	if (c.days < 0 || c.days > 3650 || (!c.train && c.days < 10)) return No("Choose between 10 and 3,650 days.");
	if (!c.train) { this->habits[company].service = c.days; return {true, "", 0, 0}; }
	Answer a;
	Unit *t = this->Mine(company, c.train, a);
	if (!t) return a;
	t->service_days = c.days;
	return {true, "", 0, c.train};
}

/* ---------------------------------------------------------------- Companies that disappear */

void Dispatch::ListsMerged(uint8_t from, uint8_t to)
{
	/* Both have a "Train 1". The new ones get the next free number. */
	std::set<std::string> used;
	this->Each([&](const Unit &t) { if (t.company == to) used.insert(t.name); });
	std::string word = this->Word();
	word[0] = char(word[0] - 'a' + 'A');
	int n = 1;
	this->Each([&](Unit &t) {
		if (t.company != from) return;
		t.company = to;
		while (!used.insert(t.name).second) t.name = word + " " + std::to_string(n++);
	});
	for (auto &[id, l] : this->lists) if (l.company == from) l.company = to;
	for (auto &[id, g] : this->groups) if (g.company == from) g.company = to;
	std::erase_if(this->swaps, [&](const Swap &s) { return s.company == from; });
	this->habits.erase(from);
	this->Leaves(from, to);
}
void Dispatch::ListsClosed(uint8_t company)
{
	std::erase_if(this->groups, [&](auto &g) { return g.second.company == company; });
	std::erase_if(this->swaps, [&](const Swap &s) { return s.company == company; });
	this->habits.erase(company);
	this->Leaves(company, 0);
}

} // namespace rv
