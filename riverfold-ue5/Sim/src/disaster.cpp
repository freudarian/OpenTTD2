// Riverfold: disasters in the world. The looks, stories and numbers are our own.
#include "rv/addon.h"
#include "rv/world.h"
#include "rv/airfield.h"
#include "rv/bays.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>

namespace rv {

using Phase = Disaster::Phase;
constexpr int SECOND = 20;
constexpr int QUIET_MONTHS = 12, ONE_IN = 48;  // At least a year of rest, then once in four years.
constexpr int REBUILD_DAYS = 90, DIG_DAYS = 60;
constexpr double DIP = 32, BURNT = 45;         // Metres.

bool InTime(DisasterKind kind, int32_t year)
{
	switch (kind) {
		case DisasterKind::Airship: return year >= 1905 && year < 1965;
		case DisasterKind::Visitors: return year >= 1938;
		case DisasterKind::Raid: return year >= 1925;
		case DisasterKind::Submarine: return year >= 1910;
		default: return true;
	}
}

Vec3 Disaster::Where(int64_t tick, double part) const
{
	double t = this->Part(tick, part);
	/* Slowly at the end, or faster and faster down. */
	if (this->phase == Phase::Falls) t = t * t; else if (this->kind != DisasterKind::Raid) t = t * (2 - t);
	return {Lerp(this->from.x, this->to.x, t), Lerp(this->from.y, this->to.y, t), Lerp(this->from.z, this->to.z, t)};
}

static bool IsMine(Works kind) { const Works w = LikeOf(kind); return w == Works::CoalMine || w == Works::IronMine || w == Works::CopperMine || w == Works::GemMine || w == Works::GoldMine; }

/** Open ground without anything that somebody has made. */
bool World::Empty(Vec2 p, double room) const
{
	const Vec2 half = this->land.Reach();
	if (std::abs(p.x) > half.x - room - 50 || std::abs(p.y) > half.y - room - 50) return false;
	for (int k = 0; k < 8; k++) for (double far : {0.0, room, room + 60}) {
		const Vec2 q = p + Vec2{Cos(k * PI / 4), Sin(k * PI / 4)} * far;
		const double h = this->land.Height(q.x, q.y);
		if (h < 6 || this->land.Water(q.x, q.y, h) != Terrain::NO_WATER) return false;
	}
	for (uint32_t id : this->net->Near(p.x - room - 20, p.y - room - 20, p.x + room + 20, p.y + room + 20)) for (Vec2 q : this->net->GetEdge(id)->line) if ((q - p).Length() < room + 16) return false;
	for (const BuildingPtr &b : this->towns->buildings.Near(p - Vec2{room + LONGEST, room + LONGEST}, p + Vec2{room + LONGEST, room + LONGEST})) if (b->Distance(p) < room + 5) return false;
	for (const SitePtr &s : *this->economy->Sites()) if (s->Distance(p) < room + 8) return false;
	for (auto &[id, c] : this->economy->companies) if (c.head.built && (Vec2{c.head.x / 1000.0, c.head.y / 1000.0} - p).Length() < room + 30) return false;
	const Place place = this->Here();
	for (const Paved &c : PavedIn(place.layout, place.rails, place.streets, p - Vec2{room + 60, room + 60}, p + Vec2{room + 60, room + 60})) if ((c.p - p).Length() < room + c.radius + 5) return false;
	return !this->lands->At(p) && !MarkAt(this->map.get(), this->lands.get(), p, room);
}

void World::Tell(const Disaster &d, const std::string &who, const std::string &text)
{
	this->economy->Tell(NewsKind::Disaster, 2, 0, {}, int32_t(std::lround(d.to.x * 1000)), int32_t(std::lround(d.to.y * 1000)), text, who);
}

/** Begins one, when there is a place for it. */
bool World::Strike(DisasterKind kind)
{
	Random &random = this->disasters.random;
	const Vec2 half = this->land.Reach();
	Disaster d;
	d.id = this->disasters.next; d.kind = kind; d.begun = int64_t(this->tick);
	d.seed = random.Below(1000000);
	/* In a straight line from beyond the edge of the map. */
	auto flies = [&](Vec3 to, double speed, double height) {
		const double turn = random.Below(6283) / 1000.0;
		const Vec2 way{Cos(turn), Sin(turn)};
		const double far = std::min(6000.0, std::max(half.x, half.y) + 1500);
		d.to = to;
		d.from = {to.x - way.x * far, to.y - way.y * far, to.z + height};
		d.length = int32_t(far / speed * SECOND);
	};
	auto ground = [&](Vec2 p, double above) { return Vec3{p.x, p.y, std::max(this->land.Height(p.x, p.y), 0.0) + above}; };
	switch (kind) {
		case DisasterKind::Airship: {
			if (this->spots.empty()) return false;
			std::vector<const Slab *> fields;
			for (auto &[id, s] : this->stations->Plan()->slabs) if (s.field.runways) fields.push_back(&s);
			if (!fields.empty() && random.Below(2)) {
				/* It tries to reach an airport, and nearly does it well. */
				const Slab &s = *fields[random.Below(uint32_t(fields.size()))];
				const Vec2 p = PlanOf(s)->At(s.field.length * 0.5, 0);
				flies({p.x, p.y, s.z + 220}, 45, 80);
				this->disasters.now[d.id] = d; this->disasters.next++;
				return true;
			}
			for (int n = 0; n < 60; n++) {
				const TownSpot &t = this->spots[random.Below(uint32_t(this->spots.size()))];
				const double turn = random.Below(6283) / 1000.0;
				const double far = t.radius + 200 + random.Below(900);
				const Vec2 p = t.centre + Vec2{Cos(turn), Sin(turn)} * far;
				if (!this->Empty(p, BURNT + 10)) continue;
				flies(ground(p, 220), 45, 80);
				d.target = t.id;
				this->disasters.now[d.id] = d; this->disasters.next++;
				return true;
			}
			return false;
		}
		case DisasterKind::Visitors: {
			std::vector<uint32_t> trucks;
			for (auto &[id, v] : this->traffic->vehicles) if (v.state == TrainState::Driving && v.speed > 3) trucks.push_back(id);
			std::vector<uint32_t> tracks;
			for (const EdgePtr &e : this->net->edges) {
				if (!e || e->kind != Kind::Track || e->Length() < 120 || HoldsStop(*this->stations->Plan(), e->id) || HoldsRails(*this->railway->Plan(), *this->net, e->id) || this->railway->Holds(e->id)) continue;
				if (std::any_of(e->bridge.begin(), e->bridge.end(), [](uint8_t b) { return b != 0; })) continue;
				tracks.push_back(e->id);
			}
			if (trucks.empty() && tracks.empty()) return false;
			const uint32_t pick = random.Below(uint32_t(trucks.size() + tracks.size()));
			const bool chase = !trucks.empty() && (tracks.empty() || pick % 2 == 0);
			if (chase) {
				d.target = trucks[pick % trucks.size()];
				Vec3 a;
				if (!this->traffic->Point(rv::ItemOf(this->traffic->vehicles, d.target), 0, a)) return false;
				d.phase = Phase::Follows;
				d.from = d.to = {a.x, a.y, a.z + 28};
				d.length = 25 * SECOND;
			} else {
				const Edge &e = *this->net->GetEdge(tracks[pick % tracks.size()]);
				const Vec3 p = e.At(e.Length() / 2);
				d.to = {p.x, p.y, p.z + 1};
				d.from = {p.x + 900, p.y + 500, p.z + 1500};
				d.length = 12 * SECOND;
			}
			this->disasters.now[d.id] = d; this->disasters.next++;
			return true;
		}
		case DisasterKind::Raid: case DisasterKind::CaveIn: {
			std::vector<uint32_t> places;
			for (auto &[id, i] : this->economy->industries) if (i.state != WorkState::Building && (kind == DisasterKind::Raid ? SpecOf(i.kind).type == WorksClass::Factory && SpecOf(i.kind).siting != Siting::InTown : IsMine(i.kind))) places.push_back(id);
			if (places.empty()) return false;
			d.target = places[random.Below(uint32_t(places.size()))];
			const Vec2 p = rv::ItemOf(this->economy->industries, d.target).site->Middle();
			if (kind == DisasterKind::Raid) flies(ground(p, 160), 95, 0);
			else { d.from = d.to = ground(p, 0); d.length = 8 * SECOND; }
			this->disasters.now[d.id] = d; this->disasters.next++;
			return true;
		}
		default: {
			const SeaPtr sea = this->ships->SeaFor({90, 60, 60});
			if (!sea) return false;
			for (int n = 0; n < 400; n++) {
				const double x = random.Below(uint32_t(2 * half.x)) - half.x;
				const double y = random.Below(uint32_t(2 * half.y)) - half.y;
				const double turn = random.Below(6283) / 1000.0;
				const Vec2 p{x, y}, q = p + Vec2{Cos(turn), Sin(turn)} * 180;
				if (!sea->Straight(p, q, 2)) continue;
				d.from = {p.x, p.y, -14}; d.to = {p.x + (q.x - p.x) / 6, p.y + (q.y - p.y) / 6, 0};
				d.length = 10 * SECOND;
				this->disasters.now[d.id] = d; this->disasters.next++;
				return true;
			}
			return false;
		}
	}
}

/** The phase is over. False: so is the disaster. */
bool World::NextPhase(Disaster &d)
{
	auto go = [&](Phase phase, Vec3 to, int32_t length) { d.from = d.to; d.to = to; d.phase = phase; d.begun = int64_t(this->tick); d.length = length; return true; };
	const Vec2 at = d.to.XY();
	switch (d.kind) {
		case DisasterKind::Airship: {
			const double z = this->land.Height(at.x, at.y);
			if (d.phase == Phase::Comes) { const Vec2 down = d.target ? at + Vec2{40, 25} : at; return go(Phase::Falls, {down.x, down.y, this->land.Height(down.x, down.y)}, 7 * SECOND); }
			if (d.phase == Phase::Stays) return false;
			if (!d.target) {
				std::string name = "an airport";
				for (auto &[id, s] : this->stations->Plan()->slabs) if (s.field.size && OnBays(s, at, 0)) name = rv::ItemOf(this->stations->all, s.station).name;
				this->Tell(d, name, "An airship came down on the runway of " + name + ", a little harder than the captain had promised. Everybody walked away, and the fire brigade got to use its new hose.");
				return go(Phase::Stays, {at.x, at.y, z}, 60 * SECOND);
			}
			std::string town = "the town";
			for (const TownSpot &t : this->spots) if (t.id == d.target) town = t.name;
			this->woods_copy = nullptr;
			this->woods->ClearAlong({at}, BURNT);
			this->scars.MarkAlong({at}, BURNT * 0.6, this->woods->month);
			static const char *cargo[] = {"a brass band", "forty crates of cheese", "a prize-winning pig", "the new mayor's piano"};
			this->Tell(d, town, "An airship lost its gas and came down outside " + town + ". The crew and " + cargo[d.seed % 4] + " got out in time. The trees did not.");
			return go(Phase::Stays, {at.x, at.y, z}, 60 * SECOND);
		}
		case DisasterKind::Visitors: {
			const Vec3 away{d.to.x - 700, d.to.y + 900, d.to.z + 1500};
			if (d.phase == Phase::Leaves) return false;
			if (d.phase == Phase::Follows) {
				if (auto v = this->traffic->vehicles.find(d.target); v != this->traffic->vehicles.end()) {
					if (v->second.state == TrainState::Driving) { v->second.state = TrainState::Broken; v->second.timer = 40 * SECOND; }
					this->Tell(d, v->second.name, "Lights in the sky followed " + v->second.name + " along the road. The driver has parked, and would like to speak to somebody in charge.");
				}
				d.target = 0;
				return go(Phase::Leaves, away, 6 * SECOND);
			}
			if (d.phase == Phase::Comes) {
				/* It closes the track. When a train has come in the meantime, it thinks better of it. */
				const Hit h = this->net->Nearest(at, 6, Kind::Track);
				if (!h.edge || this->railway->Holds(h.edge) || std::any_of(this->railway->Plan()->shuts.begin(), this->railway->Plan()->shuts.end(), [&](auto &x) { return x.second.edge == h.edge; })) { d.target = 0; return go(Phase::Leaves, away, 6 * SECOND); }
				auto rails = std::make_shared<Rails>(*this->railway->Plan());
				Shut x;
				x.id = x.row = rails->next++; x.edge = h.edge; x.from = std::max(0.0, h.s - 45); x.to = std::min(this->net->GetEdge(h.edge)->Length(), h.s + 45);
				rails->shuts[x.id] = x;
				d.target = x.row;
				this->SetNet(this->net, rails);
				const TownSpot *near = nullptr;
				for (const TownSpot &t : this->spots) if (!near || (t.centre - at).Length() < (near->centre - at).Length()) near = &t;
				const std::string town = near ? near->name : "here";
				this->Tell(d, town, "Something large and round has landed on the railway near " + town + ". No train can pass. Scientists are on their way with a very long stick.");
				return go(Phase::Stays, d.to, 2 * MONTH);
			}
			auto rails = std::make_shared<Rails>(*this->railway->Plan());
			std::erase_if(rails->shuts, [&](auto &x) { return x.second.company == 0 && x.second.row == d.target; });
			this->SetNet(this->net, rails);
			d.target = 0;
			return go(Phase::Leaves, away, 6 * SECOND);
		}
		case DisasterKind::Raid: {
			if (d.phase == Phase::Leaves) return false;
			if (auto i = this->economy->industries.find(d.target); i != this->economy->industries.end()) {
				const std::string name = i->second.name;
				this->economy->Ruin(d.target, REBUILD_DAYS, 1000);
				this->Tell(d, name, "Two aeroplanes without any marks flew over, and " + name + " burned to the ground. Nobody was hurt, because it was lunch time. It will be built again.");
			}
			return go(Phase::Leaves, {d.to.x * 1.5 - d.from.x * 0.5, d.to.y * 1.5 - d.from.y * 0.5, d.to.z}, std::max(1, d.length / 2));
		}
		case DisasterKind::CaveIn: {
			if (d.phase == Phase::Stays) return false;
			auto i = this->economy->industries.find(d.target);
			if (i == this->economy->industries.end()) return false;
			const std::string name = i->second.name;
			const WorksSite &site = *i->second.site;
			this->economy->Ruin(d.target, DIG_DAYS, 700);
			const double round = Vec2{double(SpecOf(site.kind).half_width), double(SpecOf(site.kind).half_depth)}.Length();
			bool dip = false;
			for (int k = 0; k < 24 && !dip; k++) {
				const double turn = (k + d.seed % 24) * PI / 12;
				const Vec2 p = site.Middle() + Vec2{Cos(turn), Sin(turn)} * (round + DIP + 12 + 15 * (k % 3));
				if (!this->Empty(p, DIP + 3)) continue;
				std::vector<LandChange> log;
				for (int n = 0; n < 8; n++) this->land.Apply(Brush::Lower, p.x, p.y, DIP, 1, 0.05, 0, this->Workers(), log, {}, uint32_t(this->tick) + uint32_t(n));
				for (const LandChange &c : log) this->changed.push_back(c.tile);
				this->woods_copy = nullptr;
				this->woods->ClearAlong({p}, DIP * 0.7);
				d.to = {p.x, p.y, this->land.Height(p.x, p.y)};
				dip = true;
			}
			this->Tell(d, name, "The ground " + std::string(dip ? "beside " : "below ") + name + " has sunk. All miners were at a birthday party on the surface. It takes two months to dig a new way in, and there will be less to find.");
			d.from = d.to;
			return go(Phase::Stays, d.to, 30 * SECOND);
		}
		default: {
			const Vec3 way{d.to.x - d.from.x, d.to.y - d.from.y, 0};
			if (d.phase == Phase::Leaves) return false;
			if (d.phase == Phase::Comes) {
				this->Tell(d, "", "A submarine came up, looked around for a minute, and asked a fisherman for the way. It would not say where to.");
				return go(Phase::Stays, {d.to.x + way.x * 3, d.to.y + way.y * 3, 0}, 60 * SECOND);
			}
			return go(Phase::Leaves, {d.to.x + way.x / 3, d.to.y + way.y / 3, -14}, 10 * SECOND);
		}
	}
}

void World::EndDisasters()
{
	if (std::any_of(this->railway->Plan()->shuts.begin(), this->railway->Plan()->shuts.end(), [](auto &x) { return x.second.company == 0; })) {
		auto rails = std::make_shared<Rails>(*this->railway->Plan());
		std::erase_if(rails->shuts, [](auto &x) { return x.second.company == 0; });
		this->SetNet(this->net, rails);
	}
	this->disasters.now.clear();
	this->disasters.quiet = 0;
}

void World::StepDisasters()
{
	for (auto it = this->disasters.now.begin(); it != this->disasters.now.end();) {
		Disaster &d = it->second;
		if (d.phase == Phase::Follows) {
			auto v = this->traffic->vehicles.find(d.target);
			Vec3 a;
			if (v != this->traffic->vehicles.end() && this->traffic->Point(v->second, 0, a)) d.from = d.to = {a.x, a.y, a.z + 28}; else d.begun = int64_t(this->tick) - d.length;
		}
		if (int64_t(this->tick) - d.begun >= d.length && !this->NextPhase(d)) it = this->disasters.now.erase(it); else ++it;
	}
	if (this->tick % MONTH != 700 || !this->economy->settings[Setting::Disasters]) return;
	if (++this->disasters.quiet < QUIET_MONTHS || !this->disasters.now.empty() || this->disasters.random.Below(ONE_IN) != 0) return;
	std::vector<DisasterKind> kinds;
	for (int k = 0; k < int(DisasterKind::COUNT); k++) if (InTime(DisasterKind(k), this->economy->Today().year)) kinds.push_back(DisasterKind(k));
	const uint32_t first = this->disasters.random.Below(uint32_t(kinds.size()));
	for (size_t n = 0; n < kinds.size(); n++) if (this->Strike(kinds[(first + n) % kinds.size()])) { this->disasters.quiet = 0; break; }
}

} // namespace rv
