// Riverfold: great works. A growing town wishes for one, a company pays for it in five parts, and everybody can bring the goods. See Docs/towns.md.
#include "rv/tuning.h"
#include "rv/world.h"
#include "rv/safe.h"

namespace rv {

/* Sizes as in rvart/great.h. */
const GreatSpec GREAT[GREATS] = {
	/* name               kind                   width depth people       price  days   raw made visits good days */
	{"park",              BuildingKind::Park,        90,  70,   800,   300000000,  365,  300,    0,  300,  365},
	{"market hall",       BuildingKind::MarketHall,  56,  36,  2000,   800000000,  548,  400,  200,  500,  365},
	{"theatre",           BuildingKind::Theatre,     44,  58,  5000,  1600000000,  730,  600,  400,  900,  730},
	{"stadium",           BuildingKind::Stadium,    130, 100, 10000,  4000000000, 1095, 1500,  900, 2000, 1095},
	/* For a town that has all of those. The square and the glass tower have other names as ordinary buildings. */
	{"botanical garden",  BuildingKind::Square,     110,  80, 20000, 10000000000, 1095, 1500,  900, 1500, 1095},
	{"museum",            BuildingKind::Museum,      90,  60, 40000, 20000000000, 1460, 2000, 1500, 2000, 1095},
	{"observation tower", BuildingKind::GlassTower,  50,  50, 70000, 40000000000, 1460, 1500, 3000, 3000, 1460},
};

const GreatSpec &GreatOf(BuildingKind kind) { for (const GreatSpec &g : GREAT) if (g.kind == kind) return g; return GREAT[0]; }
const char *NameOf(const Building &b) { return b.great == GreatStep::None ? SpecOf(b.kind).name : GreatOf(b.kind).name; }

/** What a climate has for building: something raw, and something from a factory. */
static const Cargo RAW[4][2] = {{Cargo::Stone, Cargo::Wood}, {Cargo::Stone, Cargo::Wood}, {Cargo::Planks, NOTHING}, {Cargo::Buttons, NOTHING}};
static const Cargo MADE[4][2] = {{Cargo::Planks, Cargo::Steel}, {Cargo::Goods, Cargo::Paper}, {Cargo::Copper, NOTHING}, {Cargo::Kites, NOTHING}};
constexpr double QUARRY_NEAR = 4000, MAKER_FAR = 12000; ///< Metres. Stone suits a building best, but only from near by.
constexpr int32_t REST = 6 * 365, REFUSED = 3 * 365, NO_PLACE = 365; ///< Days until the next wish: after an opening, after nobody came, and when there was no plot.
constexpr int32_t WISH_STANDS = 3 * 365, OTHERS_WAIT = 365; ///< Companies of the computer let the player be first.
constexpr int32_t CARTS = 3650;          ///< In so many days the town would bring everything itself.
constexpr int32_t LIKED = 120;           ///< A good name.
constexpr int TOWNS_EACH = 12, MORE_PEOPLE = 30000; ///< One open wish for so many towns, and a second work of a kind for so many more people.

int GreatWork::Share() const
{
	const int64_t all = int64_t(this->need[0]) + this->need[1];
	return all <= 0 ? 1000 : int((int64_t(this->got[0]) + this->got[1]) * 1000 / all);
}
int GreatWork::Far(int32_t day) const { return int(std::min<int64_t>(this->Share(), std::max<int64_t>(0, int64_t(day - this->since) * 1000 / GREAT[this->which].days))); }

/** The same work, one step further. */
void World::StepOfGreat(TownData &t, GreatStep step)
{
	const BuildingPtr old = this->towns->buildings.Find(t.great.building, t.great.Middle());
	if (!old || old->great == step) return;
	Building b = *old;
	b.great = step;
	if (step == GreatStep::Finished) b.kept = t.great.patron; // Its name stands on the board.
	/* The ground is made level when the work begins. */
	if (old->great == GreatStep::Wished) { this->towns->buildings.Remove(*old); this->Raise(b); this->towns->Count(t.id, this->economy->clock.day); return; }
	this->towns->buildings.Add(std::make_shared<Building>(b));
	this->homes_copy = nullptr;
}

/** The nearest works that makes one of two things. */
static Cargo NearestOf(const Economy &e, const Cargo (&kinds)[2], Vec2 p)
{
	Cargo best = NOTHING;
	double near = MAKER_FAR;
	for (const Cargo c : kinds) if (c != NOTHING) for (auto &[id, i] : e.industries) if (i.state != WorkState::Building && SlotsOf(i.kind).Out(c) >= 0) {
		const double far = (i.site->Middle() - p).Length();
		if (c == Cargo::Stone && far < QUARRY_NEAR) return c;
		if (far < near) { near = far; best = c; }
	}
	return best;
}

/** A new wish, when the time is right for it. */
static bool Wishes(const Towns &all, const TownData &t, int32_t day)
{
	if (day < t.great.rest || t.frozen || t.people < GREAT[0].people || t.GoodStops(day) == 0) return false;
	if (std::none_of(t.opinion.begin(), t.opinion.end(), [](const auto &o) { return o.second >= LIKED; })) return false;
	const auto open = std::count_if(all.list.begin(), all.list.end(), [](const auto &o) { return o.second.great.state == GreatWork::State::Wished; });
	return open < std::max<int64_t>(2, int64_t(all.list.size()) / TOWNS_EACH);
}

void World::MonthOfGreat(TownData &t)
{
	Economy &e = *this->economy;
	GreatWork &g = t.great;
	const int32_t day = e.clock.day;
	auto end = [&](int32_t rest) { const uint8_t below = g.below; g = GreatWork(); g.below = below; g.rest = day + rest; };
	const Party me{Party::Type::Town, t.id};
	if (g.state == GreatWork::State::None) {
		if (!Wishes(*this->towns, t, day) || t.random.Below(6) != 0) return;
		std::array<int, GREATS> has{};
		const double reach = t.Radius() * 1.6 + 200;
		for (const BuildingPtr &b : this->towns->buildings.Near(t.Centre() - Vec2{reach, reach}, t.Centre() + Vec2{reach, reach})) if (b->town == t.id && b->great != GreatStep::None) for (int k = 0; k < GREATS; k++) has[size_t(k)] += GREAT[k].kind == b->kind;
		const int climate = std::clamp(e.settings[Setting::Climate], 0, 3);
		const std::array<Cargo, 2> kinds{NearestOf(e, RAW[climate], t.Centre()), NearestOf(e, MADE[climate], t.Centre())};
		const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, 0);
		/* First a usual one that it doesn't have yet, then something larger (also when there is no room for that one), and then one more of the same. The largest first. */
		std::vector<int> order;
		for (int k = GREATS_USUAL - 1; k >= 0; k--) if (!has[size_t(k)]) order.push_back(k);
		for (int k = GREATS - 1; k >= GREATS_USUAL; k--) order.push_back(k);
		for (int k = GREATS_USUAL - 1; k >= 0; k--) if (has[size_t(k)]) order.push_back(k);
		for (const int k : order) {
			const GreatSpec &spec = GREAT[k];
			if (k >= g.below || t.people < spec.people || has[size_t(k)] > (t.people - spec.people) / MORE_PEOPLE) continue;
			if (kinds[0] == NOTHING && kinds[1] == NOTHING) break;
			Building b;
			if (!PlanGreat(this->LandFor(around.get()), t, spec, b)) continue;
			const int64_t size = std::clamp<int64_t>(800 + int64_t(150) * (t.people - spec.people) / spec.people, 800, 1250); // In thousandths.
			b.great = GreatStep::Wished; b.id = this->towns->next_building++;
			g.state = GreatWork::State::Wished; g.which = uint8_t(k); g.building = b.id; g.since = day;
			g.x = int32_t(std::lround(b.p.x * 1000)); g.y = int32_t(std::lround(b.p.y * 1000));
			g.kind = kinds;
			g.need = {int32_t(spec.raw * size / 1000), int32_t(spec.made * size / 1000)};
			/* Without a maker of one kind, the other one counts for all. */
			for (size_t i = 0; i < 2; i++) if (g.kind[i] == NOTHING) { g.need[1 - i] += g.need[i]; g.need[i] = 0; }
			if (g.need[1] == 0) g.kind[1] = NOTHING;
			g.part = spec.price * size / 1000 / GREAT_PARTS;
			this->Stand(b);
			e.Tell(NewsKind::GreatWished, 1, 0, me, g.x, g.y, t.name + " plans a great " + spec.name + " and looks for a sponsor. The project costs " + Dollars(e.Cost(g.part) * GREAT_PARTS) + ", in " + std::to_string(GREAT_PARTS) + " payments.", t.name);
			return;
		}
		g.below = GREATS;
		g.rest = day + NO_PLACE;
		return;
	}
	const bool left = g.state == GreatWork::State::Building && g.paid < GREAT_PARTS && day - g.last > GREAT_GIVEN_UP;
	if (left || (g.state == GreatWork::State::Wished && day - g.since >= WISH_STANDS)) {
		if (left) e.Tell(NewsKind::GreatEnds, 1, 0, me, g.x, g.y, "Nobody pays for the great " + std::string(GREAT[g.which].name) + " of " + t.name + " any more. The town clears the plot, and will ask for something else later.", t.name, g.patron);
		if (const BuildingPtr b = this->towns->buildings.Find(g.building, g.Middle())) { this->Demolish(*b); this->towns->Count(t.id, day); }
		g.below = g.which ? g.which : uint8_t(GREATS);
		end(REFUSED);
		return;
	}
	/* A company of the computer: four fifths of the price is there without a loan, or comes in while it is built. */
	if (g.state == GreatWork::State::Wished ? day - g.since >= OTHERS_WAIT : g.paid < GREAT_PARTS && (g.patron == 0 || day - g.last > GREAT_UNPAID)) {
		const int64_t part = e.Cost(g.part), most = part * (GREAT_PARTS - g.paid) * 4 / 5;
		uint8_t who = 0;
		for (auto &[id, o] : t.opinion) {
			auto c = e.companies.find(id);
			if (o < LIKED || id == g.patron || c == e.companies.end() || !c->second.computer || c->second.by_hand || (who && o <= t.OpinionOf(who))) continue;
			const auto &years = c->second.years;
			const bool rich = c->second.cash - c->second.loan > most, earns = c->second.cash > part + MulDiv(300000000, e.costs_index, 1000000) && years.size() > 1 && years[years.size() - 2].Profit() * GREAT[g.which].days / 365 > most;
			const auto busy = std::count_if(this->towns->list.begin(), this->towns->list.end(), [&](const auto &other) { return other.second.great.state == GreatWork::State::Building && other.second.great.patron == id; });
			if ((rich || earns) && busy < 2) who = id;
		}
		if (who) { const uint8_t before = this->payer; this->payer = who; this->Run(who, BuildGreat{t.id}); this->payer = before; return; }
	}
	if (g.state != GreatWork::State::Building) return;

	/* The town has carts of its own. */
	const int32_t all = g.need[0] + g.need[1];
	int32_t bring = std::max(0, int32_t(int64_t(all) * (day - g.since) / CARTS) - g.carts);
	for (size_t i : {1, 0}) { const int32_t put = std::min(bring, g.need[i] - g.got[i]); g.got[i] += put; g.carts += put; bring -= put; }
	const int far = g.Far(day);
	if (g.paid < GREAT_PARTS) {
		if (far * GREAT_PARTS < g.paid * 1000) { if (g.patron) g.last = day; return; } // Nothing is due now.
		const int64_t cost = e.Cost(g.part);
		if (g.patron == 0 || !e.CannotPay(g.patron, cost).empty()) return;
		e.Post(g.patron, Row::Towns, -cost);
		g.paid++; g.last = day;
		this->StepOfGreat(t, GreatStep(int(GreatStep::Fence) + g.paid - 1));
		return;
	}
	if (far < 1000) return;
	this->StepOfGreat(t, GreatStep::Finished);
	const GreatSpec &spec = GREAT[g.which];
	const uint8_t patron = g.patron;
	const auto c = e.companies.find(patron);
	t.good_until = day + spec.good_days;
	if (c != e.companies.end()) {
		if (std::find(t.friends.begin(), t.friends.end(), patron) == t.friends.end()) t.friends.push_back(patron);
		this->towns->Judge(t.id, patron, 100);
		const uint8_t before = this->payer;
		this->payer = patron;
		this->Advertise(t, SpecOf(Favour::LargeAdverts));
		this->payer = before;
	}
	const std::string who = c == e.companies.end() ? "" : " " + c->second.name + " is the sponsor.";
	e.Tell(NewsKind::GreatOpens, 2, 0, me, g.x, g.y, "The great " + std::string(spec.name) + " of " + t.name + " opens." + who, t.name, patron);
	g.below = GREATS;
	end(REST);
}

Result World::Run(uint8_t, const BuildGreat &c)
{
	Result r;
	auto found = this->towns->list.find(c.town);
	if (found == this->towns->list.end()) { r.message = "This town does not exist."; return r; }
	TownData &t = found->second;
	GreatWork &g = t.great;
	Economy &e = *this->economy;
	const int32_t day = e.clock.day;
	if (!e.companies.contains(this->payer)) { r.message = "This company does not exist."; return r; }
	const bool over = g.state == GreatWork::State::Building && g.paid < GREAT_PARTS && g.patron != this->payer && (g.patron == 0 || day - g.last > GREAT_UNPAID);
	if (g.state == GreatWork::State::None) { r.message = t.name + " plans no great work now."; return r; }
	if (g.state == GreatWork::State::Building && !over) { r.message = g.patron == this->payer ? "You are the sponsor already." : "Another company is the sponsor."; return r; }
	if (r.message = this->towns->Refuses(t.id, this->payer, "a great work", e.settings[Setting::Councils]); !r.message.empty()) return r;
	const int64_t cost = e.Cost(g.part);
	if (r.message = this->CannotPay(cost); !r.message.empty()) return r;
	if (!over) {
		g.state = GreatWork::State::Building; g.since = day;
		for (const Cargo kind : g.kind) if (kind != NOTHING) t.takes |= 1ull << int(kind);
		this->RefreshSpots();
	}
	g.patron = this->payer; g.paid++; g.last = day;
	this->StepOfGreat(t, GreatStep(int(GreatStep::Fence) + g.paid - 1));
	Past unused;
	this->Pay(cost, unused, r, Row::Towns);
	r.ok = true;
	return r;
}

} // namespace rv
