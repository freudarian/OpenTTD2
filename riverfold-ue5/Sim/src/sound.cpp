// Riverfold: which sound happens where, music, and the camera that travels by itself.
#include "rv/sound.h"
#include "rv/addon.h"
#include "rv/tuning.h"
#include "rv/safe.h"

namespace rv {
namespace {
using G = SoundGroup;
constexpr double TAU = 2 * PI;
double Fade(double distance, double reach) { const double t = Clamp01(1 - distance / reach); return t * t; }
double Between(Vec3 a, Vec3 b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }
double High(const World &w, Vec3 ear) { return SmoothStep(tune::EAR_NEAR, tune::EAR_HIGH, ear.z - std::max(0.0, w.land.Height(ear.x, ear.y))); }
uint64_t Key(int kind, uint64_t id, uint64_t more = 0) { return uint64_t(kind) << 56 ^ id << 16 ^ more; }
Bed BedOf(const Network &net, uint32_t edge, double s)
{
	const auto e = net.GetEdge(edge);
	if (!e || e->bridge.empty()) return Bed::Ground;
	return Bed(e->bridge[size_t(std::clamp(s / e->Spacing() + 0.5, 0.0, double(e->bridge.size() - 1)))]);
}

Sound WorksSound(Works kind)
{
	switch (kind) {
		case Works::Quarry: return Sound::Quarry;
		case Works::CoalMine: case Works::IronMine: case Works::GoldMine: case Works::CopperMine: case Works::GemMine: return Sound::Mine;
		case Works::Forest: case Works::Sawmill: case Works::LumberWorks: case Works::RubberFarm: return Sound::Saw;
		case Works::Farm: return Sound::Animals;
		case Works::Mill: case Works::FoodWorks: case Works::PaperWorks: case Works::Printer: return Sound::Mill;
		case Works::Steelworks: case Works::Smelter: return Sound::Furnace;
		case Works::PowerStation: return Sound::Power;
		case Works::OilWells: case Works::OilRig: case Works::Refinery: case Works::Spring: case Works::WaterTower: return Sound::Pumps;
		case Works::ExportPort: case Works::FishingGround: return Sound::Harbour;
		case Works::ButtonHill: case Works::YarnMeadow: case Works::PaintSpring: case Works::MoonberryGrove: case Works::KiteWorks: case Works::PlushWorks: case Works::JamKitchen: case Works::BreezeTower: return Sound::Toys;
		case Works::FruitFarm: case Works::Bank: return Sound::COUNT;
		default: return Sound::Workshop;
	}
}
} // namespace

const SoundSpec &SpecOf(Sound sound)
{
	static const SoundSpec all[SOUNDS] = {
		{"steam", G::Vehicles, true, 900, 3}, {"diesel", G::Vehicles, true, 800, 4}, {"electric", G::Vehicles, true, 450, 3}, {"monorail", G::Vehicles, true, 450, 2}, {"motor", G::Vehicles, true, 260, 8},
		{"tram", G::Vehicles, true, 280, 3}, {"steamship", G::Vehicles, true, 700, 3}, {"motorship", G::Vehicles, true, 700, 3}, {"hovercraft", G::Vehicles, true, 900}, {"propeller", G::Vehicles, true, 1400, 4},
		{"jet", G::Vehicles, true, 2400, 3}, {"helicopter", G::Vehicles, true, 1200, 2}, {"wheels", G::Vehicles, true, 380}, {"squeal", G::Vehicles, true, 420},
		{"mine", G::Places, true, 600}, {"quarry", G::Places, true, 700}, {"saw", G::Places, true, 600}, {"mill", G::Places, true, 420}, {"furnace", G::Places, true, 650}, {"power", G::Places, true, 500},
		{"pumps", G::Places, true, 420}, {"workshop", G::Places, true, 420}, {"animals", G::Places, true, 450}, {"toys", G::Places, true, 420}, {"harbour", G::Places, true, 650}, {"market", G::Places, true, 260},
		{"travellers", G::Places, true, 200, 2}, {"traffic", G::Places, true, 350}, {"crossing", G::Vehicles, true, 380},
		{"birds", G::Places, true, 1}, {"crickets", G::Places, true, 1}, {"jungle", G::Places, true, 1}, {"wind", G::Weather, true, 1}, {"river", G::Places, true, 320}, {"waves", G::Places, true, 500},
		{"rain", G::Weather, true, 1}, {"storm", G::Weather, true, 1}, {"fire", G::Events, true, 700},
		{"churchbell", G::Events, false, 1100}, {"applause", G::Events, false, 700}, {"till", G::Events, false, 900}, {"press", G::Events, false, 1}, {"crash", G::Events, false, 3000}, {"thunder", G::Weather, false, 9000},
		{"whistle", G::Vehicles, false, 1000, 3}, {"horn", G::Vehicles, false, 800, 3}, {"shiphorn", G::Vehicles, false, 1600, 2}, {"defect", G::Events, false, 700}, {"rumble", G::Events, false, 3000},
		{"fanfare", G::Events, false, 1}, {"warning", G::Events, false, 1},
		{"laytrack", G::Building, false, 1}, {"layroad", G::Building, false, 1}, {"hammer", G::Building, false, 1}, {"dig", G::Building, false, 1}, {"splash", G::Building, false, 1}, {"demolish", G::Building, false, 1},
		{"plant", G::Building, false, 1}, {"fell", G::Building, false, 1}, {"buy", G::Building, false, 1}, {"sell", G::Building, false, 1}, {"click", G::Building, false, 1},
		{"tyres", G::Vehicles, true, 240}, {"windup", G::Vehicles, true, 600, 5}, {"town", G::Places, true, 1, 2}, {"woods", G::Places, true, 1}, {"meadow", G::Places, true, 1},
	};
	return all[int(sound)];
}

/* ---------------------------------------------------------------- Engines */

/* A steam engine has one cab, and is not built after 1960. So a model that somebody adds needs no field for its voice. */
/* In the toy world only the oldest engine and the oldest boats have steam, and trams, jets and the large aircraft sound as elsewhere. The rest has a spring or a small motor. */
template <class M> static bool Toy(const M &m) { return m.climates == 1 << int(Climate::Toy); }
Sound VoiceOf(const TrainModel &m)
{
	const Rail like = SpecOf(m.needs).like;
	if (like >= Rail::Electric) return like == Rail::Electric ? Sound::Electric : Sound::Monorail;
	if (Toy(m) && m.from >= 1900) return Sound::Windup;
	return !m.cab && m.from < 1960 ? Sound::Steam : Sound::Diesel;
}
Sound VoiceOf(const RoadModel &m) { return m.tram ? Sound::Tram : Toy(m) ? Sound::Windup : Sound::Motor; }
Sound VoiceOf(const ShipModel &m) { return m.kmh > 90 ? Sound::Hovercraft : m.from < 1920 ? Sound::SteamShip : Toy(m) ? Sound::Windup : Sound::MotorShip; }
Sound VoiceOf(const PlaneModel &m) { return Toy(m) && (m.Rises() || m.from < 1950) ? Sound::Windup : m.Rises() ? Sound::Helicopter : m.kmh > 600 ? Sound::Jet : Sound::Propeller; }

/** From 0 to 1, always the same for a number. */
static double Luck(uint64_t n) { n = (n ^ n >> 31) * 0x9e3779b97f4a7c15u; n = (n ^ n >> 29) * 0xd6e8feb86659fd93u; return double((n ^ n >> 32) & 0xffff) / 65536; }
/* Large ones are lower. Each model has its own tone, and each vehicle differs a little from its sisters. */
static Timbre Tuned(uint8_t kind, double size, uint64_t model, uint64_t id) { return {kind, (1.06 - 0.12 * Clamp01(size)) * (0.96 + 0.08 * Luck(model)) * (0.982 + 0.036 * Luck(id + 7)), Luck(id * 3 + 1)}; }
template <class M> static uint64_t Signature(const M &m) { return uint64_t(m.from) << 40 ^ uint64_t(m.length) << 20 ^ uint64_t(m.kmh); }
/* Which recording, from 0: Docs/atmosphere.md, "Which vehicle has which sound". */
static uint8_t KindOf(const TrainModel &m)
{
	switch (VoiceOf(m)) {
		case Sound::Steam: return m.tonnes < 50 ? 1 : m.from >= 1920 ? 2 : 0;
		case Sound::Diesel: return m.kmh >= 180 ? 3 : m.tonnes < 60 ? 2 : m.from >= 1985;
		case Sound::Electric: return m.from >= 1970 ? 1 : m.from < 1940 ? 2 : 0;
		case Sound::Monorail: return SpecOf(m.needs).like == Rail::Monorail;
		default: return m.from < 1945 ? 0 : 2;
	}
}
static uint8_t KindOf(const RoadModel &m)
{
	if (m.tram) return m.from >= 1960 ? 1 : m.from >= 1945 ? 2 : 0;
	if (Toy(m)) return m.from < 1945 ? 1 : 2;
	if (m.from < 1945) return m.from < 1920 ? 2 : 5;
	if (m.load == Cargo::People) return m.from >= 1990 ? 4 : m.from < 1970 ? 3 : 0;
	return m.kilograms < 6000 ? 7 : m.from >= 1970 ? 6 : 1;
}
static uint8_t KindOf(const ShipModel &m)
{
	switch (VoiceOf(m)) {
		case Sound::SteamShip: return m.load == Cargo::People ? 1 : m.from >= 1870 ? 2 : 0;
		case Sound::MotorShip: return m.length < 600 ? 1 : m.from >= 1960 ? 2 : 0;
		case Sound::Windup: return 3;
		default: return 0;
	}
}
static uint8_t KindOf(const PlaneModel &m)
{
	switch (VoiceOf(m)) {
		case Sound::Propeller: return m.from >= 1950 ? 1 : m.from < 1930 ? 2 : m.from >= 1945 ? 3 : 0;
		case Sound::Jet: return m.kmh > 1500 ? 2 : m.from >= 1980;
		case Sound::Helicopter: return m.from >= 1970;
		default: return 4; // A spring with a propeller.
	}
}

std::string FileOf(Sound sound, const Timbre &t) { const SoundSpec &s = SpecOf(sound); return t.kind && t.kind < s.kinds ? s.name + std::to_string(t.kind + 1) : s.name; }
Timbre TimbreOf(const TrainModel &m, uint32_t id) { return Tuned(KindOf(m), m.tonnes / 120.0, Signature(m), id); }
Timbre TimbreOf(const RoadModel &m, uint32_t id) { return Tuned(KindOf(m), m.kilograms / 16000.0, Signature(m), id); }
Timbre TimbreOf(const ShipModel &m, uint32_t id) { return Tuned(KindOf(m), m.length / 1500.0, Signature(m), id); }
Timbre TimbreOf(const PlaneModel &m, uint32_t id) { return Tuned(KindOf(m), m.length / 600.0, Signature(m), id); }
Timbre CallOf(const TrainModel &m, uint32_t id)
{
	const Sound v = VoiceOf(m);
	return Tuned(v == Sound::Steam ? m.tonnes < 50 ? 1 : m.tonnes > 90 ? 2 : 0 : v == Sound::Monorail || v == Sound::Windup ? 2 : v == Sound::Electric, m.tonnes / 120.0, Signature(m) + 1, id);
}
Timbre CallOf(const ShipModel &m, uint32_t id) { return Tuned(m.length < 600, m.length / 1500.0, Signature(m) + 1, id); }

double RateOf(const Voice &v)
{
	auto rate = [&] {
		const double s = v.speed;
		switch (v.sound) {
			/* It idles, and then climbs through four gears. In each it begins a little higher, as the steps between gears become smaller. */
			case Sound::Motor: {
				constexpr double UP[] = {0.015, 0.13, 0.27, 0.45, 1.0}, LOW[] = {1.05, 1.12, 1.17, 1.2};
				if (s < UP[0]) return 1.0;
				int gear = 0;
				while (gear < 3 && s >= UP[gear + 1]) gear++;
				return Lerp(LOW[gear], 1.42, Clamp01((s - UP[gear]) / (UP[gear + 1] - UP[gear])));
			}
			case Sound::Windup: return 0.85 + 0.6 * s;                // A spring ticks faster.
			case Sound::Tram: return 0.92 + 0.3 * Clamp01(s * 2);
			case Sound::Tyres: return 0.9 + 0.25 * s;
			case Sound::Steam: return 0.85 + 0.45 * s;                 // Faster beats.
			case Sound::Diesel: return 0.95 + 0.3 * v.effort;          // It turns as fast as its work asks, whatever the train does.
			case Sound::Electric: case Sound::Monorail: return 0.85 + 0.5 * s;
			case Sound::Wheels: return 0.85 + 0.35 * s;
			case Sound::SteamShip: case Sound::MotorShip: return 0.9 + 0.15 * s;
			case Sound::Propeller: case Sound::Jet: case Sound::Hovercraft: return 0.9 + 0.15 * v.effort;
			default: return 1.0;
		}
	};
	return std::clamp(rate() * v.timbre.pitch, 0.75, 1.6);
}

double EffortOf(const Railway &railway, const RealTrain &t)
{
	if (t.state != TrainState::Driving || t.stopped || t.made.power <= 0) return 0;
	const double v = t.speed, room = (t.stop >= 0 ? t.stop : t.claim) - t.head;
	if (v > 2 && v * v > 1.4 * std::max(1.0, room)) return 0; // It brakes.
	const double mass = t.made.mass * railway.weight / 100, top = std::max(1.0, t.made.kmh / 3.6);
	const double against = mass * 9.81 * (RideOf(t.made.needs).rolling + t.climb * railway.hills / 100) + tune::AIR * v * v;
	const double keep = std::max(0.0, against * v / (t.made.power * 1000.0)); // To hold its speed.
	return Clamp01(keep + SmoothStep(0.98, 0.7, v / top));
}
Smoke SmokeOf(const Railway &railway, const RealTrain &t)
{
	Smoke s;
	if (t.state == TrainState::InDepot || t.state == TrainState::Crashed || t.cars.empty()) return s;
	s.broken = t.state == TrainState::Broken;
	const double effort = EffortOf(railway, t);
	bool steam = false, diesel = false, electric = false;
	for (const RailCar &c : t.cars) if (const TrainModel &m = TrainModels()[c.model]; m.engine) { const Sound v = VoiceOf(m); steam |= v == Sound::Steam; diesel |= v == Sound::Diesel; electric |= v == Sound::Electric; }
	if (steam) { s.steam = 0.12 + 0.88 * effort; s.dark = 0.35 * effort * SmoothStep(8, 1, t.speed); }
	if (diesel) s.dark = std::max(s.dark, effort * SmoothStep(9, 1, t.speed)); // Dark puffs when it starts.
	if (electric) s.sparks = 0.15 * effort * SmoothStep(3, 12, t.speed);
	return s;
}

bool Awake(const Industry &i, int32_t day) { return i.state == WorkState::Working && day - std::max(i.last_taken, i.last_got) < 90; }

/* ---------------------------------------------------------------- What goes on */

std::vector<Voice> VoicesNear(const World &w, const Listener &l)
{
	std::vector<Voice> out;
	const Economy *economy = w.Money();
	const double high = High(w, l.ear);
	if (!economy || high >= 1) return out;
	auto add = [&](Sound sound, uint64_t key, Vec3 p, double loud, double speed = 0, double effort = 0, Bed on = Bed::Ground, const Timbre *timbre = nullptr) {
		loud *= Fade(Between(p, l.ear), SpecOf(sound).reach) * (1 - high);
		if (loud > 0.004) out.push_back({sound, key, p, std::min(loud, 1.0), speed, effort, on, timbre ? *timbre : Tuned(0, 0.5, uint64_t(sound), key)});
	};
	auto far = [&](double x, double y, double most) { return std::abs(x - l.ear.x) > most || std::abs(y - l.ear.y) > most; };
	const NetworkPtr net = w.Net();

	/* Trains: each engine, the wheels, and squeals in tight bends. */
	for (auto &[id, t] : w.Rail()->trains) {
		if (!t.Moves() || t.state == TrainState::Crashed || t.cars.empty()) continue;
		const Vec3 head = w.Rail()->HeadOf(t);
		if (far(head.x, head.y, 900 + t.made.length)) continue;
		const auto front = w.Rail()->Where(t);
		const Bed on = front.edge ? BedOf(*net, front.edge, front.s) : Bed::Ground;
		const double effort = EffortOf(*w.Rail(), t), pace = Clamp01(t.speed / 50);
		int engines = 0;
		Vec3 middle = head;
		for (int c = 0; c < int(t.cars.size()); c++) {
			Vec3 a, b;
			const bool there = w.Rail()->Pose(t, c, 0, a, b);
			const Vec3 at{(a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2};
			if (there && Between(at, l.ear) < Between(middle, l.ear)) middle = at; // The wheels sound from where they are nearest.
			const TrainModel &m = TrainModels()[t.cars[c].model];
			if (!there || !m.engine || engines >= 2) continue;
			const Timbre own = TimbreOf(m, id * 4 + uint32_t(engines));
			add(VoiceOf(m), Key(1, id, engines++), at, 0.35 + 0.65 * effort, pace, effort, on, &own);
		}
		if (t.speed > 0.5) {
			const bool floats = SpecOf(t.made.needs).like > Rail::Electric;
			if (!floats) add(Sound::Wheels, Key(2, id), middle, 0.2 + 0.6 * SmoothStep(0, 35, t.speed), pace, Clamp01(t.made.length / 300), on);
			const auto edge = front.edge ? net->GetEdge(front.edge) : nullptr;
			if (edge && !floats) if (const double tight = std::abs(edge->path.Curve(front.s)) * tune::TIGHT; tight > 1 && t.speed > 4) add(Sound::Squeal, Key(3, id), head, Clamp01((tight - 1) * 1.5) * SmoothStep(4, 14, t.speed), pace);
		}
	}
	/* Roads: buses, trucks and trams by themselves, and private cars as one hum. */
	const Traffic &roads = *w.Roads();
	for (auto &[id, t] : roads.vehicles) {
		if (t.state == TrainState::InDepot || t.state == TrainState::Crashed || t.way.empty()) continue;
		const Vec3 p = roads.HeadOf(t);
		if (far(p.x, p.y, 280)) continue;
		const double pace = Clamp01(t.speed / 30), effort = t.speed < 0.3 ? 0.1 : Clamp01(1.1 - t.speed / std::max(3.0, t.kmh / 3.6));
		const Timbre own = TimbreOf(t.Model(), id);
		add(VoiceOf(t.Model()), Key(4, id), p, 0.35 + 0.5 * std::max(pace, effort), pace, effort, Bed::Ground, &own);
		if (!t.Model().tram && t.speed > 0.5) add(Sound::Tyres, Key(15, id), p, 0.6 * SmoothStep(0, 25, t.speed), pace);
	}
	{
		Vec3 sum;
		int cars = 0;
		for (auto &[id, c] : roads.cars) {
			Vec3 p;
			if (c.speed < 1 || !roads.Point(c, 0, p) || Between(p, l.ear) > 350) continue;
			sum = {sum.x + p.x, sum.y + p.y, sum.z + p.z}; cars++;
		}
		if (cars) add(Sound::Traffic, Key(5, 0), {sum.x / cars, sum.y / cars, sum.z / cars}, Clamp01(0.15 + cars * 0.06), 0, Clamp01(cars / 14.0));
	}
	/* The bells of closed level crossings. */
	for (uint32_t id : net->Near(l.ear.x - 380, l.ear.y - 380, l.ear.x + 380, l.ear.y + 380)) {
		const auto e = net->GetEdge(id);
		if (!e || e->kind != Kind::Road || e->crossings.empty()) continue;
		const Street *street = roads.Map()->Of(id);
		if (street) for (size_t g = 0; g < street->gates.size(); g++) if (roads.GateClosed(e->id, g)) {
			const double s = (street->gates[g].from + street->gates[g].to) / 2;
			const Vec2 p = e->path.At(s);
			add(Sound::CrossingBell, Key(6, e->id, g), {p.x, p.y, e->Z(s)}, 0.6);
		}
	}
	for (auto &[id, s] : w.Fleet()->ships) {
		if (s.state == TrainState::InDepot || far(s.p.x, s.p.y, 900)) continue;
		const double pace = Clamp01(s.speed * 3.6 / std::max(1, s.Model().kmh));
		const Timbre own = TimbreOf(s.Model(), id);
		add(VoiceOf(s.Model()), Key(7, id), {s.p.x, s.p.y, std::max(0.0, w.land.Height(s.p.x, s.p.y))}, 0.2 + 0.7 * pace, pace, pace, Bed::Ground, &own);
	}
	for (auto &[id, a] : w.Air()->planes) {
		using P = Plane::Phase;
		if (a.state == TrainState::InDepot || a.phase == P::Wreck || a.phase == P::Parked || far(a.p.x, a.p.y, 2400)) continue;
		const bool pushed = a.phase == P::Pushing, up = a.sink > 1 || a.phase == P::Rising; // Climbing is loud, landing is quiet.
		const double effort = pushed ? 0.05 : up ? 1 : a.phase == P::Rolling ? 0.2 + 0.8 * SmoothStep(12, 30, a.speed) : a.phase == P::Landing ? 0.35 : 0.55;
		const Timbre own = TimbreOf(a.Model(), id);
		add(VoiceOf(a.Model()), Key(8, id), {a.p.x, a.p.y, a.z}, 0.15 + 0.85 * effort, Clamp01(a.speed / 120), effort, Bed::Ground, &own);
	}

	/* Places. */
	const Daylight light = DaylightAt((w.tick + l.part) * World::STEP, l.sky);
	const int32_t day = economy->clock.day;
	for (auto &[id, i] : economy->industries) {
		if (!i.site || far(i.site->x / 1000.0, i.site->y / 1000.0, 700) || !Awake(i, day)) continue;
		const Sound sound = WorksSound(LikeOf(i.kind));
		if (sound == Sound::COUNT) continue;
		const Vec2 p{i.site->x / 1000.0, i.site->y / 1000.0};
		add(sound, Key(9, id), {p.x, p.y, w.land.Height(p.x, p.y)}, 0.45 + 0.3 * Clamp01(i.level / 2000.0), 0, Clamp01(i.level / 2000.0));
	}
	for (auto &[id, s] : w.Stops()->all) {
		if (far(s.x / 1000.0, s.y / 1000.0, 700)) continue;
		const Vec2 p{s.x / 1000.0, s.y / 1000.0};
		const Vec3 at{p.x, p.y, std::max(0.0, w.land.Height(p.x, p.y))};
		if (const int people = s.waiting.Amount(Cargo::People); people > 3) {
			/* Some voices, and from about 120 people a crowd: one fades into the other. */
			const double loud = Clamp01(0.1 + people / 220.0), crowd = SmoothStep(80, 160, people);
			for (uint8_t kind : {uint8_t(0), uint8_t(1)}) {
				Timbre own = Tuned(kind, 0.5, uint64_t(Sound::Travellers), id);
				add(Sound::Travellers, Key(10, id, kind), at, loud * (kind ? crowd : 1 - crowd), 0, Clamp01(people / 220.0), Bed::Ground, &own);
			}
		}
		if (std::any_of(s.here.begin(), s.here.end(), [&](auto &h) { return w.Fleet()->ships.contains(h.first); })) add(Sound::Harbour, Key(11, id), at, 0.5, 0, 0.6);
	}
	if (light.hour > 7.5 && light.hour < 15) for (const BuildingPtr &b : w.Homes()->Near(l.ear.XY() - Vec2{260, 260}, l.ear.XY() + Vec2{260, 260})) {
		if (const BuildingKind kind = LikeOf(b->kind); kind == BuildingKind::MarketHall || kind == BuildingKind::Square) add(Sound::Market, Key(12, b->id), b->p, 0.5 * SmoothStep(7.5, 9, light.hour) * SmoothStep(15, 13.5, light.hour), 0, 0.5);
	}
	for (auto &[id, d] : w.Trouble().now) if (d.phase == Disaster::Phase::Stays && (d.kind == DisasterKind::Raid || d.kind == DisasterKind::Airship)) add(Sound::Fire, Key(13, id), d.Where(int64_t(w.tick)), 0.9, 0, 1);

	/* Nature: around the listener, so without a distance. */
	const MapPlan &map = *w.Map();
	const double x = l.ear.x, y = l.ear.y, z = map.Height(x, y);
	const Ground ground = map.GroundAt(x, y, z);
	const Season season = SeasonOf(economy->Today().day_of_year, map.Choices().climate, l.sky);
	const Weather weather = WeatherAt(map, {x, y}, (w.tick + l.part) * World::STEP, season, l.sky);
	auto around = [&](Sound sound, double loud, double effort) { loud *= 1 - high; if (loud > 0.02) out.push_back({sound, Key(14, uint64_t(sound)), l.ear, std::min(1.0, loud), 0, Clamp01(effort), Bed::Ground, {}}); };
	const double calm = 1 - std::max(weather.rain, weather.snow), wet = map.RiverDistance(x, y), green = Clamp01(0.35 + ground.forest + ground.marsh - ground.desert - ground.snow - 0.6 * ground.town);
	around(Sound::Birds, 0.45 * green * (1 - ground.jungle) * calm * light.day * (1 - 0.7 * weather.white) * (1 + 0.6 * light.glow * SmoothStep(12, 8, light.hour)), green); // Loudest at sunrise.
	around(Sound::Crickets, 0.35 * green * calm * (1 - light.day) * SmoothStep(9, 17, weather.degrees), green);
	around(Sound::Jungle, 0.55 * ground.jungle, ground.jungle);
	around(Sound::HighWind, 0.15 + 0.5 * SmoothStep(4, 13, weather.wind.Length()) - 0.12 * ground.town, weather.wind.Length() / 14);
	/* Streets: as loud as the town is large, and at night only what is left of it. */
	double city = 0;
	for (auto &[id, t] : w.Cities()->list) city = std::max(city, Clamp01(t.people / 8000.0) * Clamp01(2 - (t.Centre() - l.ear.XY()).Length() / 1500));
	if (const double loud = ground.town * (0.10 + 0.32 * city) * (1 - 0.4 * weather.rain) * (1 - high), awake = SmoothStep(5.5, 8.5, light.hour) * SmoothStep(23, 20, light.hour); city > 0) for (uint8_t kind : {uint8_t(0), uint8_t(1)})
		if (const double now = loud * (kind ? 0.6 * (1 - awake) : awake); now > 0.01) out.push_back({Sound::Town, Key(14, uint64_t(Sound::Town), kind), l.ear, now, 0, city, Bed::Ground, {kind, 1, 0}});
	around(Sound::Woods, ground.forest * (1 - ground.jungle) * (0.08 + 0.40 * SmoothStep(2, 11, weather.wind.Length())) * (1 - 0.6 * weather.white), weather.wind.Length() / 14);
	around(Sound::Meadow, 0.30 * Clamp01(1 - ground.forest - ground.town - ground.jungle - ground.desert - ground.snow - ground.rock) * calm * light.day * SmoothStep(12, 20, weather.degrees), 0.5);
	around(Sound::Rain, 0.7 * weather.rain, weather.rain);
	around(Sound::Storm, 0.6 * weather.thunder, weather.thunder);
	if (wet < 320) around(Sound::River, 0.4 * Fade((Vec2{wet, l.ear.z - z}).Length(), 320), 0.4);
	if (z < 6 && map.Water(x, y) == 0) around(Sound::Waves, 0.45, weather.wind.Length() / 14);

	/* The loudest first. Not more than a few of one kind, and nature always stays. */
	std::sort(out.begin(), out.end(), [](const Voice &a, const Voice &b) { return a.loud != b.loud ? a.loud > b.loud : a.key < b.key; });
	std::array<int, SOUNDS> have{};
	std::erase_if(out, [&](const Voice &v) { return ++have[int(v.sound)] > tune::SAME_SOUND; });
	if (out.size() > l.most) out.resize(l.most);
	return out;
}

Backdrop BackdropAt(const World &w, const Listener &l)
{
	Backdrop b;
	if (!w.Money()) return b;
	b.high = High(w, l.ear);
	const MapPlan &map = *w.Map();
	const Vec2 at = l.ear.XY();
	const double wide = std::clamp(l.ear.z * 1.2, 600.0, 4000.0);
	/* Some places around the point below. */
	constexpr int N = 12;
	for (int k = 0; k < N; k++) {
		const double turn = k * 2.399963, far = wide * std::sqrt((k + 0.5) / N);
		const Vec2 p = at + Vec2{Cos(turn), Sin(turn)} * far;
		if (!map.Inside(p.x, p.y)) continue;
		const double z = map.Height(p.x, p.y);
		const Ground g = map.GroundAt(p.x, p.y, z);
		if (map.Water(p.x, p.y, z) > z) { b.water += 1.0 / N; continue; }
		b.farm += double(g.farm) / N; b.forest += double(g.forest) / N; b.jungle += double(g.jungle) / N;
	}
	for (auto &[id, t] : w.Cities()->list) b.town += Clamp01(t.people / 5000.0) * Fade((t.Centre() - at).Length(), wide + 1000);
	for (auto &[id, i] : w.Money()->industries) if (i.site && Awake(i, w.Money()->clock.day)) b.work += 0.3 * Fade((Vec2{i.site->x / 1000.0, i.site->y / 1000.0} - at).Length(), wide + 1000);
	for (auto &[id, t] : w.Rail()->trains) if (t.speed > 1) { const Vec3 p = w.Rail()->HeadOf(t); b.traffic += 0.15 * Fade((p.XY() - at).Length(), wide + 1000); }
	const Season season = SeasonOf(w.Money()->Today().day_of_year, map.Choices().climate, l.sky);
	const Weather weather = WeatherAt(map, at, (w.tick + l.part) * World::STEP, season, l.sky);
	b.wind = Clamp01(weather.wind.Length() / 14 + 0.3 * b.high); b.rain = weather.rain;
	for (double *v : {&b.town, &b.work, &b.traffic}) *v = Clamp01(*v);
	return b;
}

/* ---------------------------------------------------------------- What happens once */

std::vector<Noted> Ears::Listen(const World &w, const Listener &l)
{
	std::vector<Noted> out;
	const Economy *economy = w.Money();
	if (!economy) return out;
	const uint32_t newest = economy->news.empty() ? 0 : economy->news.back().id;
	const int64_t before = int64_t(this->tick), now = int64_t(w.tick);
	if (!this->awake || now < before || now - before > 400) { // Just begun, or it has not listened for a while.
		this->awake = true; this->tick = w.tick; this->news = newest;
		return out;
	}
	if (now == before) return out;
	const double close = 1 - High(w, l.ear);
	auto add = [&](Sound sound, Vec3 p, double loud, int64_t money = 0, double delay = 0, Timbre timbre = {}) {
		loud *= Fade(Between(p, l.ear), SpecOf(sound).reach) * (sound == Sound::Thunder || sound == Sound::Crash ? 1 : close);
		if (loud > 0.01) out.push_back({sound, p, false, std::min(1.0, loud), delay, money, timbre});
	};
	auto all = [&](Sound sound) { if (std::none_of(out.begin(), out.end(), [&](const Noted &h) { return h.sound == sound && h.everywhere; })) out.push_back({sound, l.ear, true, 1, 0, 0, {}}); };
	auto fresh = [&](int64_t when) { return when > before && when <= now; };

	for (auto n = economy->news.rbegin(); n != economy->news.rend() && n->id > this->news; ++n) {
		if (n->company && n->company != l.company) continue;
		if (n->kind == NewsKind::FirstArrival) add(Sound::Applause, {n->x / 1000.0, n->y / 1000.0, w.land.Height(n->x / 1000.0, n->y / 1000.0)}, 1);
		if (n->kind == NewsKind::GoalDone || n->kind == NewsKind::StoryWon) all(Sound::Fanfare);
		else if (n->kind == NewsKind::CompanyWarning || n->kind == NewsKind::StoryLost) all(Sound::Warning);
		else if (n->weight == 2) all(Sound::Press);
	}
	std::set<uint32_t> still;
	std::map<uint32_t, int64_t> till;
	/* Money, departures and defects of every kind of vehicle. */
	auto unit = [&](const Unit &t, Vec3 p, Sound leaves, Timbre call = {}) {
		if (t.company == l.company && l.company) {
			/* Once for each visit, when everything is out. */
			auto told = this->paid.find(t.id);
			int64_t &now_told = till[t.id] = told == this->paid.end() ? t.caller.total : told->second;
			if (t.caller.total < now_told) now_told = 0;
			if (t.caller.phase != Caller::Phase::Unloading && t.caller.total > now_told) { add(Sound::Till, p, 0.4 + 0.6 * Clamp01(double(t.caller.total - now_told) / 3000000), t.caller.total - now_told); now_told = t.caller.total; }
		}
		if (fresh(t.left) && t.state == TrainState::Driving && leaves != Sound::COUNT) add(leaves, p, 0.6, 0, 0, call);
		if (t.state == TrainState::Broken) { still.insert(t.id); if (!this->broken.contains(t.id)) add(Sound::Defect, p, 0.9); }
	};
	for (auto &[id, t] : w.Rail()->trains) if (!t.cars.empty() && t.Moves()) unit(t, w.Rail()->HeadOf(t), VoiceOf(TrainModels()[t.cars[0].model]) == Sound::Steam ? Sound::Whistle : Sound::Horn, CallOf(TrainModels()[t.cars[0].model], id));
	for (auto &[id, t] : w.Roads()->vehicles) if (t.state != TrainState::InDepot && !t.way.empty()) unit(t, w.Roads()->HeadOf(t), Sound::COUNT);
	for (auto &[id, t] : w.Fleet()->ships) if (t.state != TrainState::InDepot) unit(t, {t.p.x, t.p.y, 0}, Sound::ShipHorn, CallOf(t.Model(), id));
	for (auto &[id, t] : w.Air()->planes) if (t.state != TrainState::InDepot) unit(t, {t.p.x, t.p.y, t.z}, Sound::COUNT);
	this->broken = std::move(still); this->paid = std::move(till);
	for (const Wreck &x : w.Rail()->wrecks) if (fresh(x.tick)) add(Sound::Crash, x.p, 1);
	for (const RoadWreck &x : w.Roads()->wrecks) if (fresh(x.tick)) add(Sound::Crash, x.p, 0.8);
	for (const AirWreck &x : w.Air()->wrecks) if (fresh(x.tick)) add(Sound::Crash, x.p, 1);
	for (auto &[id, d] : w.Trouble().now) if (fresh(d.begun) && (d.kind == DisasterKind::CaveIn || d.phase == Disaster::Phase::Stays) && d.kind != DisasterKind::Submarine && d.kind != DisasterKind::Visitors) add(Sound::Rumble, d.Where(now), 1);

	/* Church bells at eight, noon and six. */
	const double from = before * World::STEP, to = now * World::STEP, h0 = HourAt(from, l.sky), h1 = HourAt(to, l.sky);
	if (l.sky.hold < 0) for (double hour : {8.0, 12.0, 18.0}) if (h0 < hour && h1 >= hour && h1 - h0 < 6) {
		for (const BuildingPtr &b : w.Homes()->Near(l.ear.XY() - Vec2{1100, 1100}, l.ear.XY() + Vec2{1100, 1100})) if (const BuildingKind kind = LikeOf(b->kind); kind == BuildingKind::Church || kind == BuildingKind::Chapel) add(Sound::ChurchBell, b->p, 0.8, 0, 0, Tuned(0, Luck(b->id) * 2 - 0.5, b->id, b->id));
	}
	const MapPlan &map = *w.Map();
	const Season season = SeasonOf(economy->Today().day_of_year, map.Choices().climate, l.sky);
	for (const Strike &s : StrikesIn(map, l.ear.XY(), 9000, from, to, season, l.sky)) {
		const double far = (s.p - l.ear.XY()).Length();
		add(Sound::Thunder, {s.p.x, s.p.y, 800}, 1, 0, far / 340, Tuned(0, Clamp01(far / 6000), uint64_t(std::abs(s.p.x)), uint64_t(std::abs(s.p.y))));
	}
	std::stable_sort(out.begin(), out.end(), [](const Noted &a, const Noted &b) { return a.loud > b.loud; });
	std::array<int, SOUNDS> have{};
	std::erase_if(out, [&](const Noted &h) { return ++have[int(h.sound)] > tune::SAME_SOUND; });
	this->tick = w.tick; this->news = newest;
	return out;
}

Sound SoundOf(const Command &command)
{
	return std::visit([](const auto &c) -> Sound {
		using T = std::decay_t<decltype(c)>;
		auto vehicle = [](const auto &what) {
			return std::visit([](const auto &v) -> Sound {
				using V = std::decay_t<decltype(v)>;
				if constexpr (std::is_same_v<V, BuyTrain> || std::is_same_v<V, CopyTrain> || std::is_same_v<V, BuyRoad> || std::is_same_v<V, CopyRoad> || std::is_same_v<V, BuyShip> || std::is_same_v<V, CopyShip> || std::is_same_v<V, BuyPlane> || std::is_same_v<V, CopyPlane>) return Sound::Buy;
				else if constexpr (std::is_same_v<V, SellCars> || std::is_same_v<V, SellRoad> || std::is_same_v<V, SellShip> || std::is_same_v<V, SellPlane>) return Sound::Sell;
				else return Sound::Click;
			}, what);
		};
		if constexpr (std::is_same_v<T, Sculpt>) return Sound::Dig;
		else if constexpr (std::is_same_v<T, DeepenRiver>) return Sound::Splash;
		else if constexpr (std::is_same_v<T, Build>) return c.draft.kind == Kind::Track ? Sound::LayTrack : c.draft.kind == Kind::Canal ? Sound::Splash : Sound::LayRoad;
		else if constexpr (std::is_same_v<T, Remove> || std::is_same_v<T, Clear>) return Sound::Demolish;
		else if constexpr (std::is_same_v<T, BuildRails>) return c.draft.tool == RailTool::Remove ? Sound::Demolish : c.draft.tool == RailTool::Close || c.draft.tool == RailTool::Open ? Sound::Click : Sound::Hammer;
		else if constexpr (std::is_same_v<T, BuildRoads>) return c.draft.tool == RoadTool::Remove ? Sound::Demolish : c.draft.tool == RoadTool::Rule ? Sound::Click : Sound::Hammer;
		else if constexpr (std::is_same_v<T, BuildHarbour>) return c.draft.tool == HarbourTool::Remove ? Sound::Demolish : Sound::Splash;
		else if constexpr (std::is_same_v<T, BuildStation>) return c.draft.kind == StopKind::Dock ? Sound::Splash : Sound::Hammer;
		else if constexpr (std::is_same_v<T, NewBridge> || std::is_same_v<T, PutMark>) return Sound::Hammer;
		else if constexpr (std::is_same_v<T, ChangeRail>) return Sound::LayTrack;
		else if constexpr (std::is_same_v<T, ChangeRoad> || std::is_same_v<T, BuildRing>) return Sound::LayRoad;
		else if constexpr (std::is_same_v<T, PlantTrees>) return Sound::Plant;
		else if constexpr (std::is_same_v<T, FellTrees>) return Sound::Fell;
		else if constexpr (std::is_same_v<T, BuyLand>) return Sound::Buy;
		else if constexpr (std::is_same_v<T, TrainCommand> || std::is_same_v<T, TrafficCommand> || std::is_same_v<T, ShipCommand> || std::is_same_v<T, PlaneCommand>) return vehicle(c);
		else if constexpr (std::is_same_v<T, EconomyCommand>) return std::holds_alternative<PlaceHead>(c) || std::holds_alternative<FoundIndustry>(c) ? Sound::Hammer : Sound::Click;
		else if constexpr (std::is_same_v<T, TownCommand>) return std::holds_alternative<FoundTown>(c) || std::holds_alternative<PutBuilding>(c) || std::holds_alternative<ChangePlot>(c) ? Sound::Hammer : Sound::Click;
		else if constexpr (std::is_same_v<T, Settle>) return Sound::COUNT;
		else return Sound::Click;
	}, command.what);
}

/* ---------------------------------------------------------------- Music */

int NextPiece(const std::vector<Piece> &pieces, const std::vector<int> &own, int32_t year, bool dark, uint32_t seed, uint32_t played, int last)
{
	std::vector<int> fit;
	if (!own.empty()) { for (int i : own) if (i >= 0 && i < int(pieces.size())) fit.push_back(i); }
	else {
		for (int i = 0; i < int(pieces.size()); i++) if (year >= pieces[i].from && year <= pieces[i].until && (dark || !pieces[i].night)) fit.push_back(i);
		if (fit.empty()) for (int i = 0; i < int(pieces.size()); i++) fit.push_back(i); // Better another time than silence.
	}
	if (fit.empty()) return -1;
	const uint32_t round = played / uint32_t(fit.size()), place = played % uint32_t(fit.size());
	for (size_t i = fit.size() - 1; i > 0; i--) std::swap(fit[i], fit[Hash(int32_t(i), int32_t(round), seed) % (i + 1)]);
	if (fit[place] == last && fit.size() > 1) return fit[(place + 1) % fit.size()];
	return fit[place];
}

/* One line: maker, license and link belong together. */
#define SHAW "Jason Shaw (audionautix.com)"
#define BY3 "CC BY 3.0 US", "https://creativecommons.org/licenses/by/3.0/us/"
#define MACLEOD "Kevin MacLeod (incompetech.com)"
#define BY4 "CC BY 4.0", "https://creativecommons.org/licenses/by/4.0/"
const std::vector<Song> &Songs()
{
	static const std::vector<Song> all{
		{"travel-light", "Travel Light", SHAW, BY3, 113.1},
		{"river-meditation", "River Meditation", SHAW, BY3, 178.1},
		{"solo-acoustic-guitar", "Solo Acoustic Guitar", SHAW, BY3, 191.5},
		{"bossa-antigua", "Bossa Antigua", MACLEOD, BY4, 283.4},
		{"just-as-soon", "Just As Soon", MACLEOD, BY4, 228.1},
		{"one-fine-day", "One Fine Day", SHAW, BY3, 103.3},
		{"twelve-mornings", "12 Mornings", SHAW, BY3, 152.8},
		{"porch-swing-days", "Porch Swing Days", MACLEOD, BY4, 215.7},
		{"backbay-lounge", "Backbay Lounge", MACLEOD, BY4, 262.5},
		{"george-street-shuffle", "George Street Shuffle", MACLEOD, BY4, 263.5},
		{"laid-back-guitars", "Laid Back Guitars", MACLEOD, BY4, 242.2},
		{"meditation-impromptu", "Meditation Impromptu 01", MACLEOD, BY4, 210.2},
	};
	return all;
}
#undef SHAW
#undef BY3
#undef MACLEOD
#undef BY4

std::string Song::Name() const
{
	std::string out = this->title;
	const size_t last = out.find_last_not_of("0123456789");
	if (last != std::string::npos && last + 1 < out.size() && last > 0 && out[last] == ' ') out.erase(last);
	return out;
}
std::string Song::Artist() const { const std::string all = this->maker; return all.substr(0, all.find(" (")); }

namespace {
/* Seconds. The songs are recorded with their own beginning and end, so the fades there are short. */
constexpr double FADE_IN = 1.5, FADE_OUT = 4, FADE_SKIP = 1.2, REST_LEAST = 6, REST_MORE = 18, FADE_PAUSE = 0.35, FIRST_SECONDS = 4;
}

void Jukebox::Back()
{
	/* Late in a song the first time means: this one again. */
	if (!this->back && this->song >= 0 && this->at > FIRST_SECONDS) this->back = 1; else this->back = std::max(this->back, 1) + 1;
	this->skip = true; this->hold = false;
}
int Jukebox::Choose(const std::vector<Piece> &pieces, const MusicWish &wish)
{
	std::vector<int> fit;
	std::vector<char> in(pieces.size()); // Quick, because players may bring thousands of songs.
	for (int i : wish.own) if (i >= 0 && i < int(pieces.size()) && !in[size_t(i)]) { in[size_t(i)] = 1; fit.push_back(i); }
	if (fit.empty()) for (int i = 0; i < int(pieces.size()); i++) if (wish.year >= pieces[size_t(i)].from && wish.year <= pieces[size_t(i)].until && (wish.dark || !pieces[size_t(i)].night)) fit.push_back(i);
	if (fit.empty()) for (int i = 0; i < int(pieces.size()); i++) fit.push_back(i);
	if (fit.empty()) return -1;
	/* Back, and forward again. */
	if (this->back > 0 && !this->heard.empty()) {
		for (; this->back > 1 && this->heard.size() > 1; this->back--) { this->ahead.push_back(this->heard.back()); this->heard.pop_back(); }
		this->back = 0;
		if (this->heard.back() < int(pieces.size())) return this->heard.back();
	}
	this->back = 0;
	while (!this->ahead.empty()) {
		const int next = this->ahead.back();
		this->ahead.pop_back();
		if (std::find(fit.begin(), fit.end(), next) != fit.end()) { this->heard.push_back(next); return next; }
	}
	/* When each was heard for the last time: -1 is never. The third that waits longest may come, by chance, so the order differs and nothing comes back soon. */
	std::vector<int> last(pieces.size(), -1);
	for (size_t k = 0; k < this->heard.size(); k++) if (this->heard[k] >= 0 && this->heard[k] < int(pieces.size())) last[size_t(this->heard[k])] = int(k);
	auto when = [&](int i) { return last[size_t(i)]; };
	std::stable_sort(fit.begin(), fit.end(), [&](int a, int b) { return when(a) < when(b); });
	size_t may = std::max<size_t>(1, fit.size() / 3);
	size_t fresh = 0;
	while (fresh < fit.size() && when(fit[fresh]) < 0) fresh++;
	may = std::max(may, fresh); // All that were never heard are equal.
	const int out = fit[Hash(int32_t(this->played++), 77, this->seed) % may];
	this->heard.push_back(out);
	if (this->heard.size() > 200) this->heard.erase(this->heard.begin(), this->heard.begin() + 100);
	return out;
}

Jukebox::Now Jukebox::Step(double seconds, const std::vector<Piece> &pieces, const std::vector<double> &lengths, const MusicWish &wish)
{
	seconds = std::clamp(seconds, 0.0, 1.0); // After a long loading nothing is jumped over.
	Now now;
	const bool quiet = !wish.on || wish.volume <= 0;
	this->soft += std::clamp(std::clamp(wish.hush, 0.0, 1.0) - this->soft, -seconds / 3, seconds / 0.4);
	if (this->song >= int(pieces.size())) this->song = -1; // Another list.
	this->held = std::clamp(this->held + (this->hold ? -seconds : seconds) / FADE_PAUSE, 0.0, 1.0);
	this->open = std::clamp(this->open + (wish.mute ? -seconds : seconds) / FADE_PAUSE, 0.0, 1.0);
	if (this->song < 0) {
		if (this->hold) return now;
		this->rest -= seconds;
		if (this->skip) { this->rest = 0; this->skip = false; }
		if (quiet || this->rest > 0) return now;
		this->song = this->Choose(pieces, wish);
		if (this->song < 0) { this->rest = 5; return now; }
		this->at = 0; this->level = 1;
		now.begins = true;
	} else if (this->held > 0) this->at += seconds;
	/* Off, or the next one, please. */
	const bool leaves = quiet || this->skip;
	if (leaves) this->level -= seconds / FADE_SKIP;
	const double length = size_t(this->song) < lengths.size() ? lengths[size_t(this->song)] : 0, left = length - this->at;
	if (this->level <= 0 || left <= 0) {
		this->rest = this->skip ? 0.4 : quiet ? 1 : REST_LEAST + REST_MORE * Hash01(int32_t(this->played), 78, this->seed);
		this->song = -1; this->skip = false;
		return {};
	}
	if (!leaves) this->level = std::min(1.0, this->level + seconds / FADE_SKIP);
	auto smooth = [](double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); };
	now.song = this->song; now.at = this->at; now.paused = this->held <= 0;
	now.loud = std::clamp(wish.volume, 0.0, 1.0) * smooth(this->at / FADE_IN + 0.05) * smooth(left / FADE_OUT) * smooth(this->level) * smooth(this->held) * smooth(this->open) * (1 - 0.65 * this->soft);
	return now;
}

/* ---------------------------------------------------------------- The camera that travels */

View NextView(const World &w, uint32_t seed, uint32_t number)
{
	using W = View::What;
	View v;
	if (!w.Money()) return v;
	auto chance = [&](int k) { return Hash01(int32_t(number), k, seed); };
	auto pick = [&](const std::vector<uint32_t> &list) { return list[size_t(chance(1) * list.size())]; };
	v.turn = chance(2) * TAU; v.round = (chance(3) < 0.5 ? -1 : 1) * (0.015 + 0.02 * chance(4)); v.seconds = 16 + 12 * chance(5);
	auto at = [&](Vec2 p) { v.p = {p.x, p.y, std::max(0.0, w.land.Height(p.x, p.y))}; };
	/* A train in every second view, and the rest in between. What does not exist is skipped. */
	static constexpr W ORDER[] = {W::Train, W::Town, W::Train, W::Harbour, W::Train, W::Industry, W::Ship, W::Valley, W::Train, W::Airport};
	for (uint32_t k = 0; k < std::size(ORDER); k++) {
		std::vector<uint32_t> list;
		v.what = ORDER[(number + k) % std::size(ORDER)];
		switch (v.what) {
			case W::Train:
				for (auto &[id, t] : w.Rail()->trains) if (t.speed > 3 && t.state == TrainState::Driving) list.push_back(id);
				if (list.empty()) continue;
				v.id = pick(list); v.p = w.Rail()->HeadOf(rv::ItemOf(w.Rail()->trains, v.id)); v.distance = 60 + 120 * chance(6); v.slope = 0.12 + 0.3 * chance(7); v.seconds += 8;
				return v;
			case W::Ship:
				for (auto &[id, s] : w.Fleet()->ships) if (s.speed > 2) list.push_back(id);
				if (list.empty()) continue;
				v.id = pick(list); { const Ship &s = rv::ItemOf(w.Fleet()->ships, v.id); at(s.p); } v.distance = 120 + 200 * chance(6); v.slope = 0.15 + 0.25 * chance(7);
				return v;
			case W::Town:
				for (auto &[id, t] : w.Cities()->list) if (t.people > 100) list.push_back(id);
				if (list.empty()) continue;
				v.id = pick(list); { const TownData &t = rv::ItemOf(w.Cities()->list, v.id); at(t.Centre()); v.distance = std::max(250.0, t.Radius() * 1.4); } v.slope = 0.35 + 0.35 * chance(7);
				return v;
			case W::Harbour: case W::Airport:
				for (auto &[id, b] : w.Stops()->Plan()->berths) if (b.kind == (v.what == W::Harbour ? StopKind::Dock : StopKind::Air)) list.push_back(b.station);
				if (list.empty()) continue;
				v.id = pick(list); { const Station &s = rv::ItemOf(w.Stops()->all, v.id); at({s.x / 1000.0, s.y / 1000.0}); } v.distance = v.what == W::Harbour ? 260 : 600; v.slope = 0.25 + 0.3 * chance(7);
				return v;
			case W::Industry:
				for (auto &[id, i] : w.Money()->industries) if (i.site && Awake(i, w.Money()->clock.day)) list.push_back(id);
				if (list.empty()) continue;
				v.id = pick(list); { const Industry &i = rv::ItemOf(w.Money()->industries, v.id); at({i.site->x / 1000.0, i.site->y / 1000.0}); } v.distance = 300; v.slope = 0.3 + 0.3 * chance(7);
				return v;
			default: {
				const auto &rivers = w.Map()->Rivers();
				v.id = 0; v.distance = 900 + 900 * chance(6); v.slope = 0.25 + 0.25 * chance(7); v.seconds += 6;
				if (rivers.empty()) { const Vec2 h = w.Map()->Half(); at({(chance(8) - 0.5) * h.x, (chance(9) - 0.5) * h.y}); return v; }
				const River &r = rivers[size_t(chance(8) * rivers.size())];
				if (r.points.empty()) { at({0, 0}); return v; }
				{
					const Vec2 p = r.points[size_t(chance(9) * r.points.size())].p.XY(), h = w.Map()->Half() * 0.9; // A river goes on beyond the edge.
					at({std::clamp(p.x, -h.x, h.x), std::clamp(p.y, -h.y, h.y)});
				}
				return v;
			}
		}
	}
	return v;
}

} // namespace rv
