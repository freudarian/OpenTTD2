// Riverfold: which building stands where in a town.
#include "rv/addon.h"
#include "rv/airfield.h"
#include "rv/town.h"

namespace rv {

static double Share(Random &r) { return r.Below(1000001) / 1e6; }
static Vec2 Way(double turn) { return {Cos(turn), Sin(turn)}; }

Zone ZoneAt(const TownData &t, Vec2 p)
{
	const int32_t people = std::max({t.people, t.homes + t.begun, 40});
	double v = (p - t.Centre()).Length() / t.Radius();
	/* Where a town ends there are small farms and sheds. */
	if (v > (people < 200 ? 0.75 : people < 4000 ? 0.92 : 0.96)) return Zone::Outside;
	const double heart = v * std::max(1.0, RulesOf(t.lay, t.roomy).wide); // Of the same size in metres.
	if (people < 200) return v < 0.3 ? Zone::Middle : Zone::Edge;
	if (people < 1000) return heart < 0.24 ? Zone::Centre : v < 0.6 ? Zone::Middle : Zone::Edge;
	if (people < 4000) return heart < 0.30 ? Zone::Centre : v < 0.70 ? Zone::Middle : Zone::Edge;
	return heart < 0.15 ? Zone::Core : heart < 0.42 ? Zone::Centre : v < 0.74 ? Zone::Middle : Zone::Edge;
}

static const District *DistrictAt(const std::vector<District> &all, Vec2 p)
{
	/* The newest one on top. */
	for (size_t i = all.size(); i-- > 0;) if (all[i].Has(p)) return &all[i];
	return nullptr;
}

/** Metres between the pavement and the front, and room beside the house. */
static double FrontGarden(Zone z, uint32_t seed, TownLay lay, bool roomy)
{
	const double v = Hash01(int32_t(seed), 3, 41);
	if (z != Zone::Outside) switch (lay) {
		case TownLay::Cold: return z == Zone::Core ? 0.3 : z == Zone::Centre ? 1.5 + 1.5 * v : z == Zone::Middle ? 5 + (roomy ? 3 : 1) * v : roomy ? 6 + 5 * v : 5 + 3 * v;
		case TownLay::Desert: return 0.3;
		case TownLay::Rainforest: return z == Zone::Core ? 0.3 : z == Zone::Centre ? 1 : z == Zone::Middle ? 3.5 + 3 * v : 4 + 4 * v; // Porches are 3 m deep.
		case TownLay::Toy: return z == Zone::Core ? 0.5 : z == Zone::Centre ? 2 : 4;
		default: break;
	}
	return z <= Zone::Centre ? 0.3 : z == Zone::Middle ? 1.2 + 1.5 * v : z == Zone::Edge ? 3.5 + 4.5 * v : 5 + 9 * v;
}
/** Whether this kind stands wall to wall here. In the desert most houses do, elsewhere only large ones outside the mild world. */
static bool InRow(BuildingKind kind, TownLay lay)
{
	const BuildingSpec &s = SpecOf(kind);
	if (lay == TownLay::Mild) return s.row;
	if (lay != TownLay::Desert) return s.row && s.least_floors >= 4;
	const BuildingKind like = LikeOf(kind);
	return s.row || like == BuildingKind::Cottage || like == BuildingKind::WingHouse || like == BuildingKind::GardenHouse || like == BuildingKind::Workshop;
}
static double SideRoom(Zone z, BuildingKind kind, uint32_t seed, TownLay lay, bool roomy)
{
	double v = Hash01(int32_t(seed), 4, 41);
	const bool row = InRow(kind, lay);
	if (z != Zone::Outside) switch (lay) {
		case TownLay::Cold: return z <= Zone::Centre ? (row ? 0 : 3 + 2 * v) : roomy ? (z == Zone::Middle ? 5 + 3 * v : 6 + 5 * v) : 3 + 1.5 * v;
		case TownLay::Desert: return row ? 0 : 1.5;
		case TownLay::Rainforest: return z <= Zone::Centre ? (row ? 0 : 2 + v) : z == Zone::Middle ? 3 + 2 * v : 4 + 3 * v;
		case TownLay::Toy: return z <= Zone::Centre && row ? 0 : roomy ? 4 : 3;
		default: break;
	}
	if (z <= Zone::Centre) return row ? 0 : 2 + 2 * v;
	if (z == Zone::Middle) return row ? (v < 0.75 ? 0 : 2.5 * v) : 2 + 2.5 * v;
	return (row ? 1.5 : 3) + (z == Zone::Outside ? 14 : 7) * v;
}

/** How often a town builds this kind in a zone. 0: never. */
static int Often(int n, const TownData &t, Zone zone, const District *d, int32_t year, bool work)
{
	const int k = int(LikeOf(BuildingKind(n))); // One of an add-on is counted as what it is like.
	const BuildingSpec &s = SpecOf(BuildingKind(n));
	if (s.once || year < s.from || year > s.until || t.Size() < s.size) return 0;
	int often = s.often[int(zone)];
	const bool flats = k == int(BuildingKind::TownFlats) || k == int(BuildingKind::ModernFlats) || k == int(BuildingKind::TerracedFlats);
	if (d && d->wish != Wish::Mixed) {
		/* A district asks for one use, but the size still follows from the town. */
		bool shop = k == int(BuildingKind::Shop) || k == int(BuildingKind::Inn) || k == int(BuildingKind::MarketHall) || k == int(BuildingKind::DepartmentStore) || k == int(BuildingKind::Supermarket);
		bool craft = k == int(BuildingKind::Workshop) || k == int(BuildingKind::Warehouse);
		bool office = k == int(BuildingKind::Offices) || k == int(BuildingKind::GlassTower);
		bool wanted = d->wish == Wish::Homes ? s.homes > 0 && s.jobs == 0 : d->wish == Wish::Shops ? shop : d->wish == Wish::Workshops ? craft : d->wish == Wish::Offices ? office : false;
		if (!wanted) return 0;
		often = std::max(often, 6);
	} else if (work ? s.jobs == 0 : s.homes == 0) return 0;
	if (d && d->floors && s.least_floors > d->floors) return 0;
	if (d && d->dense == 2 && flats) often = often * 3 + 10;
	if (d && d->dense == 0 && (flats || s.row)) often /= 4;
	/* Large ones are few. */
	if (k == int(BuildingKind::MarketHall) && t.have[k] * 6000 > t.people) often = 0;
	if (k == int(BuildingKind::Supermarket) && t.have[k] * 1800 > t.people) often = 0;
	if (k == int(BuildingKind::Warehouse) && t.stops.empty()) often /= 3;
	if (k == int(BuildingKind::Park) && t.have[k] * 3000 > t.people) often = 0;
	if (flats && t.people < 2500) often /= 3;
	if (k == int(BuildingKind::Offices) && t.people < 2500) often /= 5;
	return often;
}

BuildingKind Choose(const TownLand &w, const TownData &t, Vec2 p, bool work, Random &random, uint32_t)
{
	const Zone zone = ZoneAt(t, p);
	const District *d = DistrictAt(w.districts, p);
	std::vector<int> weight(size_t(BuildingsEnd()), 0);
	int sum = 0;
	for (int n = 0; n < BuildingsEnd(); n++) sum += weight[size_t(n)] = Often(n, t, zone, d, w.year, work);
	if (sum == 0) return BuildingKind::COUNT;
	int pick = int(random.Below(uint32_t(sum)));
	for (int n = 0; n < BuildingsEnd(); n++) if ((pick -= weight[size_t(n)]) < 0) return BuildingKind(n);
	return BuildingKind::COUNT;
}

/** The whole house stands in the strip. A bend may cut off a little of a corner. */
static bool Within(const District &d, const Building &b)
{
	const Vec2 f = b.Front(), l = f.Left(), p = b.p.XY();
	for (int j = -1; j <= 1; j += 2) for (int i = -1; i <= 1; i++) if (!d.Has(p + l * ((b.width / 2.0 - 0.5) * i) + f * ((b.depth / 2.0 - 0.8) * j))) return false;
	return true;
}

bool Fit(const TownLand &w, const TownData &t, BuildingKind kind, const Frontage &at, uint32_t seed, Building &b, uint32_t instead, const ByHand *hand, Vec2 size)
{
	const Edge &e = *w.net.GetEdge(at.edge);
	if (!HasDoors(e.road)) return false; // No doors there.
	const BuildingSpec &spec = SpecOf(kind);
	if (size.x <= 0) size = {double(spec.width), double(spec.depth)};
	const double half = size.x / 2.0;
	/* A little away from the corner, where the pavement is round. */
	if (at.s < e.cut_a + half * 0.6 || at.s > e.Length() - e.cut_b - half * 0.6 || at.s < 0 || at.s > e.Length()) return false;
	for (double s : {at.s, std::max(0.0, at.s - half), std::min(e.Length(), at.s + half)}) if (e.On(s) != Bed::Ground) return false;
	const Vec2 out = e.path.Direction(at.s).Left() * at.side, road = e.path.At(at.s);
	b = {};
	b.town = t.id; b.kind = kind; b.seed = seed; b.width = size.x; b.depth = size.y; b.started = w.day; b.year = w.year;
	b.zone = ZoneAt(t, road + out * 15);
	double garden = hand ? hand->garden : FrontGarden(b.zone, seed, t.lay, t.roomy), side = hand ? 0 : SideRoom(b.zone, kind, seed, t.lay, t.roomy);
	Vec2 p = road + out * (RulesOf(e).side + garden + size.y / 2.0);
	b.turn = Atan2(-out.y, -out.x) + (hand ? hand->turn : 0);
	b.p = {p.x, p.y, 0};
	const District *d = nullptr;
	if (!hand && !w.districts.empty()) {
		d = DistrictAt(w.districts, p);
		/* Plots further from the road: the house moves back until it stands in the strip, and leaves the land before it alone. */
		for (double far = 4; far < 48 && !(d && d->plots); far += 6) if (const District *o = DistrictAt(w.districts, road + out * (RulesOf(e).side + far)); o && o->plots) d = o;
		if (d && d->plots && !Within(*d, b)) {
			const District *strip = d;
			for (int k = 1; k <= 50 && !Within(*strip, b); k++) { b.p.x += out.x; b.p.y += out.y; garden += 1; }
			p = b.p.XY();
			if (!Within(*strip, b) || DistrictAt(w.districts, p) != strip) return false;
		}
	} else d = DistrictAt(w.districts, p);
	if (d && !hand && (d->frozen || d->wish == Wish::Empty || (d->wish == Wish::Park && kind != BuildingKind::Park))) return false;
	uint32_t range = uint32_t(spec.most_floors - spec.least_floors + 1);
	b.floors = uint8_t(spec.least_floors + Hash(int32_t(seed), 5, 41) % range);
	if (b.zone == Zone::Core && range > 1) b.floors = uint8_t(std::min<int>(spec.most_floors, b.floors + 1 + int(range) / 4));
	if (hand && hand->floors) b.floors = uint8_t(std::clamp(hand->floors, int(spec.least_floors), int(spec.most_floors)));
	else if (d && d->floors) b.floors = std::max<uint8_t>(spec.least_floors, std::min(b.floors, d->floors));

	const Vec2 f = b.Front(), l = f.Left();
	const double hx = std::abs(l.x) * half + std::abs(f.x) * b.depth / 2, hy = std::abs(l.y) * half + std::abs(f.y) * b.depth / 2;
	if (std::abs(p.x) + hx > w.land.Reach().x - 20 || std::abs(p.y) + hy > w.land.Reach().y - 20) return false;

	/* The ground floor follows the street, so that the door is never below the ground. */
	const double street = e.Z(at.s) - RulesOf(Kind::Road).drop;
	double low = 1e9, high = -1e9, sum = 0, door = -1e9;
	for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
		Vec2 q = p + l * (half * i) + f * (b.depth / 2 * j);
		double z = w.land.Height(q.x, q.y);
		if (z < 1.0 || w.land.Water(q.x, q.y, z) != Terrain::NO_WATER) return false;
		low = std::min(low, z); high = std::max(high, z); sum += z;
		if (j == 1) door = std::max(door, z);
	}
	const double most = 0.35 + 0.16 * garden;
	b.p.z = street + std::clamp(sum / 9 - street, -0.10 * garden, most) + 0.15;
	if (high - b.p.z > 4.5 || b.p.z - low > 4.5 || door - b.p.z > 0.55) return false; // Behind a deep garden the land is no longer as high as the street.

	/* Roads and tracks. */
	const double wide = std::max(hx, hy) + 12;
	for (uint32_t id : w.net.Near(p.x - wide, p.y - wide, p.x + wide, p.y + wide)) {
		const Edge &o = *w.net.GetEdge(id);
		double free = o.kind == Kind::Road ? RulesOf(o).side + 0.25 : o.kind == Kind::Canal ? RulesOf(o).side + 1 : 5.5;
		const double drop = RulesOf(o).drop;
		for (size_t k = 0; k < o.line.size(); k++) {
			const Vec2 q = o.line[k];
			if (std::abs(q.x - p.x) > wide || std::abs(q.y - p.y) > wide) continue;
			const double far = b.Distance(q), z = o.z[k] - drop;
			if (far < free) return false;
			/* The land beside a road stays at the height of the road, so the walls must reach it. */
			if (far > free + 6 || o.bridge[k]) continue;
			if (z > b.p.z + 1.2 || z < b.p.z - 4.5) return false;
			low = std::min(low, z);
		}
	}
	/* Other buildings: against each other, or with room for a path. */
	for (const BuildingPtr &o : w.buildings.Near(p - Vec2{LONGEST * 2, LONGEST * 2}, p + Vec2{LONGEST * 2, LONGEST * 2})) {
		if (o->id == instead || (o->p.XY() - p).Length() > (Vec2{b.width, b.depth}.Length() + Vec2{o->width, o->depth}.Length()) / 2 + 12) continue;
		if (Overlap(b, *o, -0.04)) return false;
		if (side > 0 && Overlap(b, *o, std::min(side, t.lay == TownLay::Mild ? 3.0 : 12.0))) return false;
		if (!Overlap(b, *o, 2)) continue;
		/* The walls of the higher one must reach the ground of the lower one. */
		if (b.p.z - 0.2 < o->p.z - o->base) return false;
		low = std::min(low, o->p.z - 0.2);
	}
	/* Before the door the ground must be able to come down to the floor. */
	for (double across : {-0.6, 0.0, 0.6}) {
		const Vec2 q = p + f * (b.depth / 2 + 0.6) + l * across;
		if ((w.land.Height(q.x, q.y) - b.p.z) * w.land.Kept(int(std::floor(q.x + 0.5)), int(std::floor(q.y + 0.5))) / 255 > 0.3) return false;
	}
	b.base = std::max(0.5, b.p.z - std::min(low, street) + 0.4);
	for (const SitePtr &s : w.sites) {
		Vec2 m = s->Middle();
		if (std::abs(m.x - p.x) > 260 || std::abs(m.y - p.y) > 260) continue;
		double free = SpecOf(s->kind).siting == Siting::AwayFromHouses ? 60 : 3;
		for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) if (s->Distance(p + l * (half * i) + f * (b.depth / 2 * j)) < free) return false;
		if (b.Distance(m) < 8) return false;
	}
	if (w.around) for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) if (w.around->ForeignLand(p + l * (half * i) + f * (b.depth / 2 * j))) return false;
	if (w.around && w.around->layout && b.p.z + 4 + 3.2 * b.floors > FreeAbove(*w.around->layout, p)) return false; // Aircraft come down here.
	if (w.around) for (const Paved &c : PavedIn(w.around->layout.get(), w.around->rails.get(), w.around->streets.get(), p - Vec2{hx + 12, hy + 12}, p + Vec2{hx + 12, hy + 12})) if (b.Distance(c.p) < c.radius + 1.5) return false;
	if (w.around) for (int j = -1; j <= 1; j += 2) for (int i = -1; i <= 1; i += 2) for (const SitePtr &h : w.around->heads) {
		Vec2 q = p + l * (half * i) + f * (b.depth / 2 * j) - h->Middle();
		if (q.Length() < Headquarters::HALF * 1.45 + 2) return false;
	}
	return true;
}

uint8_t TouchesOf(const Buildings &all, const Building &b)
{
	uint8_t out = 0;
	const Vec2 l = b.Front().Left(), p = b.p.XY();
	/* Seen from the street the left side of the house is where the front turned to the right points. */
	for (const BuildingPtr &o : all.Near(p - Vec2{LONGEST, LONGEST}, p + Vec2{LONGEST, LONGEST})) {
		if (o->id == b.id || !Overlap(b, *o, 0.35) || o->Front().Dot(b.Front()) < 0.8) continue;
		double at = (o->p.XY() - p).Dot(l);
		if (std::abs(at) > b.width * 0.4) out |= at > 0 ? 2 : 1;
	}
	return out;
}

bool Counted(BuildingKind kind) { return kind < BuildingKind::COUNT || !SpecOf(kind).once; }

BuildingKind Missing(const TownData &t, int32_t year, uint32_t skip, const Buildings *all, const std::set<BuildingKind> &skipped)
{
	struct Want { BuildingKind kind; int32_t people; };
	static const Want list[] = {
		{BuildingKind::Chapel, 90}, {BuildingKind::Square, 350}, {BuildingKind::Church, 260}, {BuildingKind::School, 420}, {BuildingKind::TownHall, 1100}, {BuildingKind::PostOffice, 1200},
		{BuildingKind::FireStation, 1800}, {BuildingKind::Hospital, 2400}, {BuildingKind::Theatre, 3000}, {BuildingKind::Museum, 5000}, {BuildingKind::Stadium, 7000},
	};
	for (const Want &want : list) {
		const BuildingSpec &s = SpecOf(want.kind);
		if ((skip >> int(want.kind) & 1) || t.people < want.people || t.have[int(want.kind)] > 0 || t.Size() < s.size || year < s.from) continue;
		if (want.kind == BuildingKind::Chapel && t.people >= 260) continue; // It gets a church.
		return want.kind;
	}
	if (all) for (int k = BUILDINGS + 1; k < int(Beyond<BuildingKind>()); k++) {
		const BuildingKind kind = BuildingKind(k);
		const BuildingSpec &s = SpecOf(kind);
		if (!s.once || t.people < s.people || t.Size() < s.size || year < s.from || year > s.until || skipped.contains(kind)) continue;
		const Vec2 far{t.Radius() * 1.6 + 200, t.Radius() * 1.6 + 200};
		const std::vector<BuildingPtr> near = all->Near(t.Centre() - far, t.Centre() + far);
		if (std::none_of(near.begin(), near.end(), [&](const BuildingPtr &b) { return b->town == t.id && b->kind == kind; })) return kind;
	}
	return BuildingKind::COUNT;
}

/** Streets of a town, the nearest to a wished distance from the centre first. */
static std::vector<uint32_t> StreetsAt(const TownLand &w, const TownData &t, double wished)
{
	const Vec2 c = t.Centre();
	const double r = t.Radius() * 1.15;
	std::vector<std::pair<double, uint32_t>> near;
	for (uint32_t id : w.net.Near(c.x - r, c.y - r, c.x + r, c.y + r)) {
		const Edge &e = *w.net.GetEdge(id);
		if (e.kind != Kind::Road) continue;
		double d = (e.line[e.line.size() / 2] - c).Length();
		if (d < r) near.push_back({std::abs(d - wished), id});
	}
	std::sort(near.begin(), near.end());
	std::vector<uint32_t> out;
	for (auto &[d, id] : near) out.push_back(id);
	return out;
}

bool PlanSpecial(const TownLand &w, TownData &t, BuildingKind own, Building &out)
{
	const BuildingKind kind = LikeOf(own);
	double far = kind == BuildingKind::Stadium ? 1.0 : kind == BuildingKind::Hospital ? 0.7 : kind == BuildingKind::School || kind == BuildingKind::FireStation ? 0.5 : kind == BuildingKind::Square || kind == BuildingKind::Church || kind == BuildingKind::TownHall ? 0.0 : 0.25;
	int looked = 0;
	for (uint32_t id : StreetsAt(w, t, far * t.Radius())) {
		if (++looked > 40) break;
		const double length = w.net.GetEdge(id)->Length();
		for (double s = 6; s < length; s += 5) for (int side = -1; side <= 1; side += 2) {
			uint32_t seed = t.random.Next();
			if (!Fit(w, t, own, {id, side, s}, seed, out, 0, nullptr, kind == BuildingKind::Square ? Vec2{RulesOf(t.lay, t.roomy).green_x, RulesOf(t.lay, t.roomy).green_y} : Vec2{})) continue;
			out.reason = 4;
			return true;
		}
	}
	return false;
}

bool PlanGreat(const TownLand &w, TownData &t, const GreatSpec &spec, Building &out)
{
	/* The middle of a town is full, so most stand near the edge. */
	const std::vector<uint32_t> streets = StreetsAt(w, t, t.Radius() * 0.8);
	/* Fit looks at nine places, which is enough for a house. A stream could run between them here. */
	auto dry = [&] {
		const Vec2 f = out.Front(), l = f.Left();
		const int across = int(std::ceil(out.width / 8)), deep = int(std::ceil(out.depth / 8));
		for (int j = 0; j <= deep; j++) for (int i = 0; i <= across; i++) {
			const Vec2 q = out.p.XY() + l * (out.width * (double(i) / across - 0.5)) + f * (out.depth * (double(j) / deep - 0.5));
			if (const double z = w.land.Height(q.x, q.y); z < 1.0 || w.land.Water(q.x, q.y, z) != Terrain::NO_WATER) return false;
		}
		return true;
	};
	for (const double size : {1.0, 0.8}) for (size_t k = 0; k < std::min<size_t>(streets.size(), 60); k++) {
		const double length = w.net.GetEdge(streets[k])->Length();
		for (double s = spec.width * size / 2; s < length; s += 12) for (int side = -1; side <= 1; side += 2) if (Fit(w, t, spec.kind, {streets[k], side, s}, t.random.Next(), out, 0, nullptr, Vec2{double(spec.width), double(spec.depth)} * size) && dry()) return true;
	}
	return false;
}

/** Slides a house along the street until it stands against its neighbour, if that is close. */
static void Slide(const TownLand &w, const TownData &t, Frontage at, uint32_t seed, Building &b, uint32_t instead)
{
	if (!InRow(b.kind, t.lay) || SideRoom(b.zone, b.kind, seed, t.lay, t.roomy) > 0) return;
	for (double way : {-1.0, 1.0}) {
		double near = 0, far = 4;
		Building o;
		if (Fit(w, t, b.kind, {at.edge, at.side, at.s + way * far}, seed, o, instead)) continue;
		for (int k = 0; k < 9; k++) { double m = (near + far) / 2; if (Fit(w, t, b.kind, {at.edge, at.side, at.s + way * m}, seed, o, instead)) near = m; else far = m; }
		Fit(w, t, b.kind, {at.edge, at.side, at.s + way * near}, seed, b, instead);
		return;
	}
}

/** Work follows people, and the work in industries near by counts too. */
static bool NeedsWork(const TownData &t) { return int64_t(t.jobs + t.work_near) * 100 < int64_t(std::max(1, t.homes + t.begun)) * 44; }

/** A house on the plots that somebody laid out beside a road. */
static bool PlanLaidOut(const TownLand &w, TownData &t, bool work, Building &out)
{
	std::vector<const District *> mine;
	for (const District &d : w.districts) if (d.plots == t.id && !d.frozen && d.corners.size() >= 8) mine.push_back(&d);
	if (mine.empty()) return false;
	Random &r = t.random;
	for (int n = 0; n < 8; n++) {
		const District &d = *mine[r.Below(uint32_t(mine.size()))];
		const size_t half = d.corners.size() / 4;
		const size_t i = r.Below(uint32_t(half - 1));
		const double u = Share(r);
		const uint32_t seed = r.Next();
		auto corner = [&](size_t k) { return Vec2{d.corners[2 * k] / 1000.0, d.corners[2 * k + 1] / 1000.0}; };
		const Vec2 front = corner(i) + (corner(i + 1) - corner(i)) * u, back = corner(2 * half - 1 - i) + (corner(2 * half - 2 - i) - corner(2 * half - 1 - i)) * u;
		const Vec2 q = (front + back) * 0.5;
		const Hit h = w.net.NearestDoor(front, 60);
		if (h.edge == 0) continue;
		const Edge &e = *w.net.GetEdge(h.edge);
		const Frontage at{h.edge, (q - e.path.At(h.s)).Dot(e.path.Direction(h.s).Left()) > 0 ? 1 : -1, h.s};
		const BuildingKind kind = Choose(w, t, q, work, r);
		if (kind == BuildingKind::COUNT) continue;
		for (int k = 0; k < 14; k++) {
			Frontage here = at;
			here.s += (k % 2 ? 1 : -1) * ((k + 1) / 2) * 5.0;
			if (!Fit(w, t, kind, here, seed, out) || !d.Has(out.p.XY())) continue;
			Slide(w, t, here, seed, out, 0);
			out.reason = work ? 2 : 1;
			return true;
		}
	}
	return false;
}

bool PlanPlot(const TownLand &w, TownData &t, Building &out)
{
	Random &r = t.random;
	const Vec2 c = t.Centre();
	const double reach = t.Radius() * 1.12;
	const bool work = NeedsWork(t);
	if (PlanLaidOut(w, t, work, out)) return true;
	for (int n = 0; n < 16; n++) {
		double u = Share(r);
		double v = Share(r);
		uint32_t seed = r.Next();
		Vec2 q = c + Way(v * 2 * PI) * (reach * std::sqrt(u));
		Hit h = w.net.Nearest(q, 60, Kind::Road);
		if (h.edge == 0) continue;
		const Edge &e = *w.net.GetEdge(h.edge);
		Frontage at{h.edge, (q - e.path.At(h.s)).Dot(e.path.Direction(h.s).Left()) > 0 ? 1 : -1, h.s};
		/* Not alone in a field: somebody lives near by, or it is the centre. */
		if ((q - c).Length() > 80 && w.buildings.Near(q - Vec2{75, 75}, q + Vec2{75, 75}).empty()) continue;
		BuildingKind kind = Choose(w, t, q, work, r);
		if (kind == BuildingKind::COUNT) continue;
		for (int k = 0; k < 14; k++) {
			Frontage here = at;
			here.s += (k % 2 ? 1 : -1) * ((k + 1) / 2) * 5.0;
			if (!Fit(w, t, kind, here, seed, out)) continue;
			Slide(w, t, here, seed, out, 0);
			out.reason = work ? 2 : 1;
			return true;
		}
	}
	return false;
}

/** From this age in days a building may give way to a larger one. */
static int32_t OldFrom(const Building &b) { return 365 * (b.floors > 3 ? 45 : 14); }
/** And the larger one has room for more than this. */
static int Beats(const Building &b) { return (b.Homes() + b.Jobs()) * 13 / 10; }

/** What must happen before something larger stands here, after the rules of PlanLarger. Empty: it stays as it is. */
std::string Towns::MoreOf(const Building &b, int32_t day, int32_t year) const
{
	const auto found = this->list.find(b.town);
	if (found == this->list.end() || b.kept || b.great != GreatStep::None || SpecOf(b.kind).once || LikeOf(b.kind) == BuildingKind::Park) return "";
	const TownData &t = found->second;
	const District *d = DistrictAt(this->districts, b.p.XY());
	auto larger = [&](Zone zone) {
		int best = -1, most = 0;
		for (int n = 0; n < BuildingsEnd(); n++) {
			const BuildingSpec &s = SpecOf(BuildingKind(n));
			const int floors = d && d->floors ? std::max<int>(s.least_floors, std::min<int>(s.most_floors, d->floors)) : s.most_floors, room = (s.homes + s.jobs) * floors;
			if (room <= Beats(b)) continue;
			/* The one that comes most often, for an example. */
			if (const int often = std::max(Often(n, t, zone, d, year, false), Often(n, t, zone, d, year, true)); often > most) { most = often; best = n; }
		}
		return best;
	};
	const Zone zone = ZoneAt(t, b.p.XY());
	if (const int kind = larger(zone); kind >= 0) {
		const std::string what = std::string("something larger here, for example: ") + SpecOf(BuildingKind(kind)).name + ".";
		if (const int32_t wait = OldFrom(b) - (day - b.started); wait > 0) return "In about " + std::to_string(wait / 365 + 1) + " years this building is old enough, and then the town can put " + what;
		return "It is old enough. " + t.name + " can put " + what + " That happens sooner when the town grows fast: with stops that are visited often, and with what the town needs.";
	}
	if (d && (d->floors || d->wish != Wish::Mixed || d->dense == 0)) return "The plan for this district allows nothing larger.";
	if (zone != Zone::Core) return "Nothing larger is built so far from the middle. When " + t.name + " grows, its centre becomes wider and can reach this place.";
	return "Nothing larger is built in a town of this size, in these years.";
}

/** An old and small building gives way to a larger one. */
bool PlanLarger(const TownLand &w, TownData &t, Building &out, std::vector<BuildingPtr> &old)
{
	Random &r = t.random;
	old.clear();
	const Vec2 c = t.Centre();
	const double reach = t.Radius() * 1.12;
	const bool work = NeedsWork(t);
	for (int n = 0; n < 14; n++) {
		double u = Share(r);
		double v = Share(r);
		uint32_t seed = r.Next();
		Vec2 q = c + Way(v * 2 * PI) * (reach * 0.85 * u);
		BuildingPtr b = w.buildings.At(q, 8);
		if (!b || b->town != t.id || b->kept || b->great != GreatStep::None || SpecOf(b->kind).once || LikeOf(b->kind) == BuildingKind::Park) continue;
		const int32_t age = w.day - b->started;
		if (age < OldFrom(*b)) continue;
		Hit h = w.net.Nearest(b->p.XY() + b->Front() * (b->depth / 2 + 4), 24, Kind::Road);
		if (h.edge == 0) continue;
		const Edge &e = *w.net.GetEdge(h.edge);
		Frontage at{h.edge, (b->p.XY() - e.path.At(h.s)).Dot(e.path.Direction(h.s).Left()) > 0 ? 1 : -1, h.s};
		BuildingKind kind = Choose(w, t, b->p.XY(), work, r);
		if (kind == BuildingKind::COUNT) continue;
		const BuildingSpec &spec = SpecOf(kind);
		/* A wide one needs the plots of its neighbours as well. Offices and towers in the heart of a city get more of them: without that, few find a place there. */
		const bool tall = spec.least_floors >= 5 && ZoneAt(t, b->p.XY()) == Zone::Core;
		std::vector<BuildingPtr> gone{b};
		int value = Beats(*b);
		Buildings left = w.buildings;
		left.Remove(*b);
		bool allowed = true;
		TownLand then{w.land, w.net, left, w.sites, w.districts, w.around, w.rules, w.day, w.year};
		for (int k = 0; k < (tall ? 7 : 3) && allowed; k++) {
			Building made;
			if (Fit(then, t, kind, at, seed, made)) {
				if (made.Homes() + made.Jobs() <= value) break;
				Slide(then, t, at, seed, made, 0);
				made.reason = 3;
				out = made; old = gone;
				return true;
			}
			/* Which neighbour is in the way? */
			Vec2 p = e.path.At(at.s) + e.path.Direction(at.s).Left() * (at.side * (RulesOf(e).side + 1 + spec.depth / 2.0));
			Building want;
			want.p = {p.x, p.y, 0}; want.turn = b->turn; want.width = spec.width; want.depth = spec.depth;
			BuildingPtr next;
			for (const BuildingPtr &o : left.Near(p - Vec2{LONGEST * 2, LONGEST * 2}, p + Vec2{LONGEST * 2, LONGEST * 2})) if (!next && Overlap(want, *o, 2.0)) next = o;
			if (!next || next->kept || next->great != GreatStep::None || SpecOf(next->kind).once || next->floors > (tall ? 5 : 3) || w.day - next->started < 365 * 14) { allowed = false; break; }
			gone.push_back(next);
			value += (next->Homes() + next->Jobs()) * 13 / 10;
			left.Remove(*next);
		}
	}
	return false;
}

/* ---------------------------------------------------------------- A town on a new map */

static double RoadLength(const Network &net) { double sum = 0; for (const EdgePtr &e : net.edges) if (e) sum += e->Length(); return sum; }

/** Streets until they are long enough together. */
static void MoreStreets(const TownLand &w, NewTown &out, double wanted)
{
	const double full = out.town.Radius();
	int failed = 0;
	for (double have = RoadLength(out.net); have < wanted && failed < 14;) {
		/* From the centre outwards. */
		double reach = std::clamp(full * std::sqrt((have * 0.72 + 160) / wanted), 100.0, full * 1.1);
		Plan plan;
		if (!PlanStreet(w, out.town, failed > 4 ? full * 1.15 : reach, plan)) { failed++; continue; }
		failed = 0;
		out.net = *plan.after;
		have += plan.length;
	}
}

void MakeStreets(const Terrain &land, const TownRules &rules, NewTown &out, int32_t people, int32_t year)
{
	static const std::vector<SitePtr> no_sites;
	static const std::vector<District> no_districts;
	TownLand w{land, out.net, out.buildings, no_sites, no_districts, nullptr, rules, 0, year};
	Plan plan;
	bool ok = false;
	for (double length = std::clamp(out.town.Radius() * 0.8, 90.0, 240.0); !ok && length > 40; length *= 0.75) ok = PlanMainStreet(w, out.town, length, plan);
	if (!ok) return;
	out.net = *plan.after;
	/* About one building for each 9 people, 13 m of street for each, houses on both sides. */
	double buildings = people < 1000 ? people / 6.5 : 154 + (people - 1000) / 14.0;
	MoreStreets(w, out, 100 + buildings * 9.5 * RulesOf(out.town.lay, out.town.roomy).streets);
}

/** Fills streets with houses from the centre until there are enough. */
static void Fill(const TownLand &w, NewTown &out, int32_t people)
{
	TownData &t = out.town;
	const double radius = t.Radius();
	auto put = [&](Building b) {
		b.id = out.next++;
		/* Older in the centre. */
		int32_t age = 365 * (15 + int32_t(t.random.Below(55)));
		b.started = w.day - age;
		b.year = w.year - age / 365;
		const BuildingSpec &s = SpecOf(b.kind);
		if (b.year < s.from) { b.year = s.from; b.started = w.day - std::max(BUILD_DAYS, 365 * (w.year - s.from)); }
		t.homes += b.Homes(); t.jobs += b.Jobs(); t.have[size_t(LikeOf(b.kind))] += Counted(b.kind); t.buildings++;
		out.buildings.Add(std::make_shared<Building>(b));
	};
	uint32_t skip = 0;
	std::set<BuildingKind> skipped;
	for (int n = 0; n < 60; n++) {
		BuildingKind kind = Missing(t, w.year, skip, &out.buildings, skipped);
		if (kind == BuildingKind::COUNT) break;
		Building b;
		if (PlanSpecial(w, t, kind, b)) put(b); else if (kind > BuildingKind::COUNT) skipped.insert(kind); else skip |= 1u << int(kind); // No room now. It comes later.
	}
	struct Side { double far; uint32_t edge; int side; };
	std::vector<Side> sides;
	for (const EdgePtr &e : out.net.edges) if (e) for (int side = -1; side <= 1; side += 2) sides.push_back({(e->line[e->line.size() / 2] - t.Centre()).Length() + 12 * Hash01(int32_t(e->id), side, 43), e->id, side});
	std::sort(sides.begin(), sides.end(), [](const Side &a, const Side &b) { return a.far != b.far ? a.far < b.far : a.edge != b.edge ? a.edge < b.edge : a.side < b.side; });
	for (const Side &row : sides) {
		const double length = out.net.GetEdge(row.edge)->Length();
		for (double s = 1; s < length;) {
			if (t.homes >= people) return;
			const Vec2 p = out.net.GetEdge(row.edge)->path.At(s);
			const Zone zone = ZoneAt(t, p);
			/* Some plots stay open, most of them at the edge. */
			if (t.random.Below(100) < (zone == Zone::Outside ? 30u : zone == Zone::Edge ? 16u : zone == Zone::Middle ? 6u : 2u)) { s += 9; continue; }
			bool work = int64_t(t.jobs) * 100 < int64_t(t.homes) * 38 && t.random.Below(3) == 0;
			BuildingKind kind = Choose(w, t, p, work, t.random);
			uint32_t seed = t.random.Next();
			if (kind == BuildingKind::COUNT || (p - t.Centre()).Length() > radius * 1.3) { s += 8; continue; }
			const double half = SpecOf(kind).width / 2.0;
			Building b;
			bool done = false;
			for (double more = 0; more < 13 && !done; more += 1) if (Fit(w, t, kind, {row.edge, row.side, s + half + more}, seed, b)) {
				/* Back towards the last one, until they touch. */
				double near = more, back = std::max(0.0, more - 1);
				for (int k = 0; k < 7 && near > back; k++) { double m = (near + back) / 2; Building o; if (Fit(w, t, kind, {row.edge, row.side, s + half + m}, seed, o)) { near = m; b = o; } else back = m; }
				put(b);
				s += half * 2 + near + SideRoom(b.zone, kind, seed, t.lay, t.roomy) * 0.5;
				done = true;
			}
			if (!done) s += 7;
		}
	}
}

void MakeHouses(const Terrain &land, const TownRules &rules, const std::vector<SitePtr> &sites, NewTown &out, int32_t people, int32_t day, int32_t year)
{
	static const std::vector<District> no_districts;
	std::vector<SitePtr> near;
	for (const SitePtr &s : sites) if ((s->Middle() - out.town.Centre()).Length() < out.town.Radius() * 1.5 + 400) near.push_back(s);
	/* Streets must go around the industries that came since they were made. */
	Surroundings around;
	around.map = std::shared_ptr<const MapPlan>(std::shared_ptr<void>(), land.Map());
	around.sites = std::make_shared<const std::vector<SitePtr>>(near);
	Woods none(around.map);
	around.woods = std::shared_ptr<const Woods>(std::shared_ptr<void>(), &none);
	auto blocks = std::make_shared<Buildings>();
	for (int round = 0; round < 6; round++) {
		*blocks = out.buildings;
		around.buildings = blocks;
		TownLand w{land, out.net, out.buildings, near, no_districts, &around, rules, day, year};
		Fill(w, out, people);
		if (out.town.homes >= people) break;
		double have = RoadLength(out.net);
		*blocks = out.buildings;
		MoreStreets(w, out, have * 1.15 + 160);
		if (RoadLength(out.net) <= have + 1) break;
	}
	/* Streets at the edge where nobody came to live are not built. */
	for (bool again = true; again;) {
		again = false;
		for (size_t id = 1; id < out.net.edges.size(); id++) {
			const EdgePtr e = out.net.edges[id];
			if (!e || out.net.nodes.size() < 5) continue;
			const bool loose_a = out.net.GetNode(e->a)->edges.size() == 1, loose_b = out.net.GetNode(e->b)->edges.size() == 1;
			if (!loose_a && !loose_b) continue;
			bool used = false;
			const Vec2 m = e->line[e->line.size() / 2];
			const double wide = e->Length() / 2 + LONGEST + 12;
			for (const BuildingPtr &b : out.buildings.Near(m - Vec2{wide, wide}, m + Vec2{wide, wide})) {
				/* The street in front of its door. */
				const Vec2 door = b->p.XY() + b->Front() * (b->depth / 2 + 7);
				for (size_t k = 0; k < e->line.size() && !used; k++) used = (e->line[k] - door).Length() < 13;
				if (used) break;
			}
			if (used) continue;
			out.net.RemoveEdge(uint32_t(id));
			for (uint32_t node : {e->a, e->b}) if (out.net.GetNode(node)) UpdateCuts(out.net, node);
			again = true;
		}
	}
}

} // namespace rv
