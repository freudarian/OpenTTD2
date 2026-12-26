/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file save.cpp Implementation of saving and loading. */

#include "save.h"
#include "parallel.h"
#include "map_plan.h"
#include "save_mechanics.h"

#include <array>
#include <cstring>
#include <fstream>
#include <set>
#include <system_error>

namespace rf {

static constexpr char MAGIC[8] = {'R', 'I', 'V', 'F', 'O', 'L', 'D', '\n'};

static uint32_t Checksum(const uint8_t *data, size_t size)
{
	static const auto table = [] {
		std::array<uint32_t, 256> t{};
		for (uint32_t i = 0; i < 256; i++) {
			uint32_t c = i;
			for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
			t[i] = c;
		}
		return t;
	}();
	uint32_t crc = ~0u;
	for (size_t i = 0; i < size; i++) crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
	return ~crc;
}

/** Writes values one after another. */
class Writer {
public:
	uint32_t version = SAVE_VERSION;
	std::vector<uint8_t> data;

	template <typename T>
	void operator()(const T &value)
	{
		static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>);
		const size_t at = this->data.size();
		this->data.resize(at + sizeof(T));
		std::memcpy(this->data.data() + at, &value, sizeof(T));
	}

	void operator()(const std::string &text)
	{
		this->Count(text.size());
		this->data.insert(this->data.end(), text.begin(), text.end());
	}

	void operator()(const std::vector<uint16_t> &values)
	{
		this->Count(values.size());
		for (uint16_t v : values) (*this)(v);
	}

	void operator()(const std::vector<ListedTown> &towns)
	{
		this->Count(towns.size());
		for (const ListedTown &t : towns) {
			(*this)(t.name);
			(*this)(t.x);
			(*this)(t.z);
			(*this)(t.people);
			(*this)(t.city);
		}
	}

	/** Write the size of a list. */
	uint32_t Count(size_t count)
	{
		(*this)(static_cast<uint32_t>(count));
		return static_cast<uint32_t>(count);
	}
};

/** Reads the values back in the same order. */
class Reader {
public:
	const uint32_t version;

	Reader(const uint8_t *data, size_t size, uint32_t version) : version(version), at(data), end(data + size) {}

	template <typename T>
	void operator()(T &value)
	{
		if (static_cast<size_t>(this->end - this->at) < sizeof(T)) {
			this->failed = true;
			value = {};
			return;
		}
		std::memcpy(&value, this->at, sizeof(T));
		this->at += sizeof(T);
	}

	void operator()(std::string &text)
	{
		const uint32_t size = this->Count(0);
		text.assign(reinterpret_cast<const char *>(this->at), size);
		this->at += size;
	}

	void operator()(std::vector<uint16_t> &values)
	{
		values.resize(this->Count(0));
		for (uint16_t &v : values) (*this)(v);
	}

	void operator()(std::vector<ListedTown> &towns)
	{
		const uint32_t count = this->Count(0);
		towns.clear();
		for (uint32_t i = 0; i < count && !this->failed; i++) {
			ListedTown &t = towns.emplace_back();
			(*this)(t.name);
			(*this)(t.x);
			(*this)(t.z);
			(*this)(t.people);
			(*this)(t.city);
		}
	}

	/** Read the size of a list, in which each item takes at least one byte. */
	uint32_t Count(size_t)
	{
		uint32_t count = 0;
		(*this)(count);
		if (count > static_cast<size_t>(this->end - this->at)) {
			this->failed = true;
			return 0;
		}
		return count;
	}

	void Fail() { this->failed = true; }
	bool Succeeded() const { return !this->failed && this->at == this->end; }
	bool Failed() const { return this->failed; }

private:
	const uint8_t *at;
	const uint8_t *end;
	bool failed = false;
};

/** Gives the save code access to the private parts of the world. */
struct SaveAccess {
	static constexpr double LIMIT = 1e7;

	template <typename Tio>
	static void Value(Tio &io, std::optional<double> &value)
	{
		bool present = value.has_value();
		io(present);
		double v = value.value_or(0);
		io(v);
		value = present ? std::optional(v) : std::nullopt;
	}

	/** The same code reads and writes, so the two cannot differ. */
	template <typename Tio>
	static void Section(Tio &io, TrackSection &s, std::vector<Levelling> &levellings, std::pair<double, double> &part)
	{
		if (io.version >= 2) io(s.owner);
		io(s.start);
		io(s.end);
		io(s.draft.start_node);
		io(s.draft.end_node);
		io(s.draft.mode);
		Value(io, s.start_grade);
		Value(io, s.end_grade);
		s.draft.points.resize(io.Count(s.draft.points.size()));
		for (ControlPoint &p : s.draft.points) {
			io(p.pos.x);
			io(p.pos.z);
			io(p.height);
			io(p.radius);
		}
		s.spans.resize(io.Count(s.spans.size()));
		for (StructureSpan &span : s.spans) {
			io(span.type);
			io(span.from);
			io(span.to);
			if (io.version >= BRIDGES_SAVE_VERSION) io(span.bridge);
		}
		if (HasSignals(io)) {
			io(part.first);
			io(part.second);
		}
		if (io.version < 3) return;
		levellings.resize(io.Count(levellings.size()));
		for (Levelling &l : levellings) {
			for (double *v : {&l.from, &l.start, &l.end, &l.to, &l.from_height, &l.from_grade, &l.ramp_before, &l.grade, &l.ramp_after, &l.to_grade}) io(*v);
		}
	}

	template <typename Tio>
	static void Packets(Tio &io, std::vector<CargoPacket> &packets)
	{
		packets.resize(io.Count(packets.size()));
		for (CargoPacket &p : packets) {
			if (io.version >= 5) io(p.cargo);
			io(p.amount);
			io(p.origin);
			io(p.origin_pos.x);
			io(p.origin_pos.z);
			io(p.periods);
			if (io.version < 5) continue;
			io(p.source.kind);
			io(p.source.index);
			if (io.version >= 12) io(p.earned);
		}
	}

	/** Only kinds of cargo with an amount are kept. */
	template <typename Tio>
	static void Amounts(Tio &io, CargoAmounts &amounts)
	{
		if (io.version < 5) return io(amounts[CargoType::Grain]);
		uint32_t kinds = 0;
		for (uint32_t amount : amounts.amounts) kinds += amount != 0;
		kinds = io.Count(kinds);
		size_t at = 0;
		for (uint32_t i = 0; i < kinds; i++, at++) {
			while (at + 1 < CARGO_TYPES && amounts.amounts[at] == 0) at++;
			CargoType cargo = static_cast<CargoType>(at);
			uint32_t amount = at < CARGO_TYPES ? amounts.amounts[at] : 0;
			io(cargo);
			io(amount);
			if constexpr (std::is_same_v<Tio, Reader>) {
				if (cargo >= CargoType::End) return io.Fail();
				amounts[cargo] = amount;
			}
		}
	}

	template <typename Tio>
	static void Stores(Tio &io, std::vector<IndustryStore> &stores)
	{
		stores.resize(io.Count(stores.size()));
		for (IndustryStore &s : stores) {
			io(s.cargo);
			for (uint32_t *v : {&s.amount, &s.total, &s.made, &s.moved, &s.last_made, &s.last_moved}) io(*v);
		}
	}

	/** Companies, stations, businesses and news. */
	template <typename Tio>
	static void Economy(Tio &io, World &w)
	{
		io(w.mode);
		w.companies.resize(io.Count(w.companies.size()));
		for (Company &c : w.companies) {
			io(c.name);
			io(c.money);
			for (size_t i = 0; i < (io.version >= 8 ? c.totals.size() : 5); i++) io(c.totals[i]);
			c.deliveries.resize(io.Count(c.deliveries.size()));
			for (Delivery &d : c.deliveries) {
				io(d.tick);
				io(d.origin);
				io(d.destination);
				if (io.version >= 5) io(d.cargo);
				io(d.amount);
				io(d.metres);
				io(d.periods);
				io(d.income);
			}
			Amounts(io, c.delivered);
			io(c.trains_bought);
		}
		w.industries.resize(io.Count(w.industries.size()));
		for (Industry &i : w.industries) {
			io(i.kind);
			io(i.building);
			if (io.version >= 5) {
				Stores(io, i.outputs);
				Stores(io, i.inputs);
			} else {
				/* A farm or mill that knew only grain. */
				uint32_t stock = 0, total = 0;
				io(stock);
				io(total);
				if (i.kind < IndustryKind::End) i = MakeIndustry(i.kind, i.building);
				for (auto *stores : {&i.outputs, &i.inputs}) {
					for (IndustryStore &s : *stores) {
						if (s.cargo != CargoType::Grain) continue;
						s.amount = stock;
						s.total = total;
					}
				}
			}
			io(i.working);
		}
		w.news.resize(io.Count(w.news.size()));
		for (NewsItem &n : w.news) {
			io(n.tick);
			io(n.type);
			if (io.version == 7 && static_cast<uint8_t>(n.type) >= 7) {
				/* Version 7 had its own numbers for the news of towns. IsSane() refuses numbers that are too high. */
				n.type = static_cast<NewsType>(static_cast<uint8_t>(NewsType::TownFounded) + static_cast<uint8_t>(n.type) - 7);
			}
			io(n.company);
			io(n.place);
			if (io.version < 4 && n.place == "The old mill") n.place = "the old mill";
			if (io.version < 4 && n.place == "Hill Farm barn") n.place = "Hill Farm";
			io(n.amount);
			if (io.version >= 5) io(n.cargo);
		}
		Amounts(io, w.wasted);
	}

	template <typename Tio>
	static void FacilityState(Tio &io, [[maybe_unused]] FacilityID id, Facility &f)
	{
		io(f.kind);
		io(f.owner);
		io(f.section);
		io(f.from);
		io(f.to);
		io(f.side);
		io(f.name);
		io(f.pos.x);
		io(f.pos.z);
		io(f.heading);
		io(f.height);
		if (io.version < 5) {
			StationCargo &grain = f.Cargo(CargoType::Grain);
			uint32_t waiting = 0;
			io(waiting);
			io(f.arrivals);
			grain.rated = f.arrivals > 0;
			grain.since_pickup = 0;
			if (waiting > 0) grain.packets.push_back({CargoType::Grain, waiting, id, f.pos});
			return;
		}
		io(f.arrivals);
		const uint32_t kinds = io.Count(CARGO_TYPES);
		if constexpr (std::is_same_v<Tio, Reader>) {
			if (kinds > CARGO_TYPES) return io.Fail();
		}
		for (uint32_t i = 0; i < kinds; i++) {
			StationCargo &c = f.cargo[i];
			io(c.rated);
			for (uint8_t *v : {&c.rating, &c.since_pickup, &c.last_speed, &c.last_age, &c.fraction}) io(*v);
			Packets(io, c.packets);
			if (io.version >= 10) {
				io(c.crowd);
			} else {
				c.crowd = c.Waiting() / 2;
			}
		}
		if (io.version < ROAD_VEHICLES_SAVE_VERSION) return;
		io(f.road);
		io(f.town);
		if (io.version < AIRCRAFT_SAVE_VERSION || !f.IsAirport()) return;
		io(f.airport);
		io(f.blocks);
		if constexpr (std::is_same_v<Tio, Reader>) {
			if (f.airport >= AirportKind::End) return io.Fail();
		}
	}

	/** The points and structures of a road or canal. */
	template <typename Tio>
	static void Curve(Tio &io, RoadShape &shape)
	{
		shape.points.resize(io.Count(shape.points.size()));
		for (ControlPoint &p : shape.points) {
			for (double *v : {&p.pos.x, &p.pos.z, &p.height, &p.radius}) io(*v);
		}
		shape.spans.resize(io.Count(shape.spans.size()));
		for (StructureSpan &span : shape.spans) {
			io(span.type);
			io(span.from);
			io(span.to);
			if (io.version >= BRIDGES_SAVE_VERSION) io(span.bridge);
		}
	}

	static bool IsSaneCurve(const World &w, const RoadShape &shape)
	{
		for (const ControlPoint &p : shape.points) {
			if (!(w.terrain.Contains(p.pos) && std::abs(p.height) < 1000 && p.radius >= 0 && p.radius < LIMIT)) return false;
		}
		for (const StructureSpan &span : shape.spans) {
			if (span.type > StructureType::Tunnel || span.bridge >= BridgeKind::End || !(span.from >= 0 && span.to >= span.from && span.to < LIMIT)) return false;
		}
		return shape.points.size() >= 2 && !shape.spans.empty();
	}

	/** What buses, trucks, ships and aircraft have in common. */
	template <typename Tio>
	static void CarrierState(Tio &io, Carrier &v)
	{
		v.vehicles.resize(io.Count(v.vehicles.size()));
		for (Vehicle &part : v.vehicles) {
			io(part.kind);
			io(part.cargo_type);
			Packets(io, part.cargo);
			MechanicsAccess::Life(io, part.life);
		}
		MechanicsAccess::Life(io, v.life);
		io(v.owner);
		io(v.name);
		io(v.speed);
		io(v.running);
		io(v.status);
		v.orders.resize(io.Count(v.orders.size()));
		for (Order &o : v.orders) {
			io(o.station);
			io(o.load);
			io(o.unload);
		}
		MechanicsAccess::OrdersOf(io, v);
		io(v.current_order);
		io(v.at_station);
		io(v.to_depot);
		io(v.stop_ticks);
		io(v.age_ticks);
		Packets(io, v.unloaded);
		for (Money *m : {&v.value, &v.income, &v.costs}) io(*m);
		io(v.built);
		io(v.trips);
		io(v.waited);
	}

	template <typename Tio>
	static void RoadVehicleState(Tio &io, RoadVehicle &v)
	{
		CarrierState(io, v);
		auto lane = [&io](RoadLane &l) {
			io(l.road);
			io(l.reversed);
		};
		lane(v.lane);
		io(v.at);
		for (std::vector<RoadLane> *lanes : {&v.behind, &v.path}) {
			lanes->resize(io.Count(lanes->size()));
			for (RoadLane &l : *lanes) lane(l);
		}
		for (FacilityID *id : {&v.target, &v.depot}) io(*id);
		io(v.side);
		for (bool *b : {&v.lost, &v.turn_back, &v.overtaking, &v.entering}) io(*b);
		for (uint32_t *n : {&v.door, &v.overtake_ticks, &v.blocked_ticks, &v.wreck_ticks}) io(*n);
		if (io.version < PLATFORMS_SAVE_VERSION) return;
		MechanicsAccess::OnTheWay(io, v);
		io(v.last_stop);
		if (io.version >= FLEET_SAVE_VERSION) io(v.life.own_service_days);
		if (io.version >= SHIPS_SAVE_VERSION) io(v.life.service_percent);
	}

	template <typename Tio>
	static void AircraftState(Tio &io, Aircraft &a)
	{
		CarrierState(io, a);
		MechanicsAccess::OnTheWay(io, a);
		io(a.life.own_service_days);
		io(a.life.service_percent);
		for (Vehicle &v : a.vehicles) io(v.hold);
		for (double *d : {&a.pos.x, &a.pos.y, &a.pos.z, &a.heading}) io(*d);
		io(a.airport);
		for (uint8_t *n : {&a.place, &a.previous, &a.rotor}) io(*n);
		io(a.goal);
		for (bool *b : {&a.at_rest, &a.too_far}) io(*b);
		io(a.crash_ticks);
	}

	static bool IsSane(const World &w, const Aircraft &a)
	{
		if (a.vehicles.size() != 2 || !IsAircraft(a.vehicles[0].kind) || a.vehicles[1].kind != VehicleKind::MailHold) return false;
		for (const std::vector<CargoPacket> *packets : {&a.vehicles[0].cargo, &a.vehicles[1].cargo, &a.unloaded}) {
			if (std::any_of(packets->begin(), packets->end(), [](const CargoPacket &p) { return p.cargo >= CargoType::End; })) return false;
		}
		for (const Vehicle &v : a.vehicles) {
			if (v.cargo_type >= CargoType::End || v.hold > 10000 || v.Amount() > v.Capacity()) return false;
		}
		if (a.owner == 0 || a.owner > w.companies.size() || a.status >= TrainStatus::End || a.current_order > a.orders.size() || (a.at_station != INVALID_ID && !w.facilities.contains(a.at_station))) return false;
		if (!(std::abs(a.pos.x) < LIMIT && std::abs(a.pos.y) < 10000 && std::abs(a.pos.z) < LIMIT && std::abs(a.heading) < 10 && a.speed >= 0 && a.speed < 2000)) return false;
		/* Someone in the air can have an airport that is gone. */
		auto airport = w.facilities.find(a.airport);
		if (airport == w.facilities.end() || !airport->second.IsAirport()) return a.goal == AirportGoal::Flying;
		const AirportSpec &spec = airport->second.AsAirport();
		if (a.goal == AirportGoal::Any || a.goal >= AirportGoal::End || a.place >= spec.places.size() || a.previous >= spec.places.size()) return false;
		/* There must be a way on for what it wants. */
		const auto steps = spec.StepsAt(a.place);
		return steps.size() == 1 || std::any_of(steps.begin(), steps.end(), [&a](const AirportStep &s) { return s.goal == a.goal || s.goal == AirportGoal::Any; });
	}

	/** Airports, aircraft, and what their companies choose for them. */
	template <typename Tio>
	static bool AllAircraft(Tio &io, World &w)
	{
		if (io.version < AIRCRAFT_SAVE_VERSION) return true;
		for (Company &c : w.companies) {
			io(c.aircraft_bought);
			io(c.aircraft_service_days);
			io(c.aircraft_service_percent);
		}
		const uint32_t count = io.Count(w.aircraft.size());
		if constexpr (std::is_same_v<Tio, Reader>) {
			for (uint32_t i = 0; i < count; i++) {
				TrainID id;
				io(id);
				Aircraft a;
				AircraftState(io, a);
				if (io.Failed() || id == INVALID_ID || w.trains.contains(id) || w.road_vehicles.contains(id) || !IsSane(w, a) || !w.aircraft.emplace(id, std::move(a)).second) return false;
			}
			return !io.Failed();
		} else {
			for (auto &[id, a] : w.aircraft) {
				io(id);
				AircraftState(io, a);
			}
			return true;
		}
	}

	static bool IsSane(const World &w, const RoadVehicle &v)
	{
		if (v.vehicles.size() != 1 || !IsRoadVehicle(v.vehicles[0].kind) || v.vehicles[0].cargo_type >= CargoType::End || v.vehicles[0].Amount() > v.Spec().capacity) return false;
		if (v.owner == 0 || v.owner > w.companies.size() || v.status >= TrainStatus::End || v.door > rules::DEPOT_DOOR_TICKS || v.current_order > v.orders.size()) return false;
		for (const std::vector<CargoPacket> *packets : {&v.vehicles[0].cargo, &v.unloaded}) {
			if (std::any_of(packets->begin(), packets->end(), [](const CargoPacket &p) { return p.cargo >= CargoType::End; })) return false;
		}
		const Road *road = w.roads.Get(v.lane.road);
		if (road == nullptr || !(v.at >= 0 && v.at <= road->Length() + 1 && v.speed >= 0 && v.speed < 200 && v.side >= 0 && v.side <= 1)) return false;
		for (const std::vector<RoadLane> *lanes : {&v.behind, &v.path}) {
			if (std::any_of(lanes->begin(), lanes->end(), [&w](const RoadLane &l) { return w.roads.Get(l.road) == nullptr; })) return false;
		}
		if (v.at_station != INVALID_ID && !w.facilities.contains(v.at_station)) return false;
		auto depot = w.facilities.find(v.depot);
		return v.depot == INVALID_ID || (depot != w.facilities.end() && depot->second.kind == FacilityKind::RoadDepot);
	}

	template <typename Tio>
	static bool RoadVehicles(Tio &io, World &w)
	{
		if (io.version < ROAD_VEHICLES_SAVE_VERSION) return true;
		for (Company &c : w.companies) io(c.road_vehicles_bought);
		const uint32_t count = io.Count(w.road_vehicles.size());
		if constexpr (std::is_same_v<Tio, Reader>) {
			for (uint32_t i = 0; i < count; i++) {
				TrainID id;
				io(id);
				RoadVehicle v;
				RoadVehicleState(io, v);
				if (io.Failed() || id == INVALID_ID || w.trains.contains(id) || !IsSane(w, v)) return false;
				const auto [it, is_new] = w.road_vehicles.emplace(id, std::move(v));
				if (!is_new) return false;
				w.EnterTraffic(id, it->second);
			}
		} else {
			for (auto &[id, v] : w.road_vehicles) {
				io(id);
				RoadVehicleState(io, v);
			}
		}
		if constexpr (std::is_same_v<Tio, Reader>) return !io.Failed();
		return true;
	}

	template <typename Tio>
	static void Water(Tio &io, WaterPlace &p)
	{
		io(p.pos.x);
		io(p.pos.z);
		io(p.level);
		io(p.canal);
		io(p.at);
	}

	static bool IsSane(const World &w, const WaterPlace &p)
	{
		if (!(w.terrain.Contains(p.pos) && std::abs(p.level) < 1000 && p.at >= 0 && p.at < LIMIT)) return false;
		return p.canal == INVALID_ID || (w.canals.contains(p.canal) && p.at <= w.canals.at(p.canal).Length() + 1);
	}

	template <typename Tio>
	static void ShipState(Tio &io, Ship &s)
	{
		CarrierState(io, s);
		MechanicsAccess::OnTheWay(io, s);
		io(s.life.own_service_days);
		io(s.life.service_percent);
		Water(io, s.place);
		io(s.heading);
		s.path.resize(io.Count(s.path.size()));
		for (WaterPlace &p : s.path) Water(io, p);
		io(s.target);
		io(s.depot);
		io(s.lost);
	}

	static bool IsSane(const World &w, const Ship &s)
	{
		if (s.vehicles.size() != 1 || !CanRefit(s.vehicles[0].kind, s.vehicles[0].cargo_type, w.land->GetClimate()) || s.vehicles[0].Amount() > s.Spec().capacity) return false;
		if (s.owner == 0 || s.owner > w.companies.size() || s.status >= TrainStatus::End || s.current_order > s.orders.size() || !(s.speed >= 0 && s.speed < 200) || !(std::abs(s.heading) < 10) || !IsSane(w, s.place)) return false;
		for (const std::vector<CargoPacket> *packets : {&s.vehicles[0].cargo, &s.unloaded}) {
			if (std::any_of(packets->begin(), packets->end(), [](const CargoPacket &p) { return p.cargo >= CargoType::End; })) return false;
		}
		if (!std::all_of(s.path.begin(), s.path.end(), [&w](const WaterPlace &p) { return IsSane(w, p); })) return false;
		if (s.at_station != INVALID_ID && !w.facilities.contains(s.at_station)) return false;
		auto depot = w.facilities.find(s.depot);
		return s.depot == INVALID_ID || (depot != w.facilities.end() && depot->second.kind == FacilityKind::ShipDepot);
	}

	template <typename Tio>
	static void CanalState(Tio &io, Canal &c, RoadShape &shape)
	{
		io(c.owner);
		for (CanalEnd *e : {&c.start, &c.end}) {
			io(e->water);
			io(e->canal);
			io(e->at);
		}
		io(c.level);
		c.locks.resize(io.Count(c.locks.size()));
		for (CanalLock &l : c.locks) {
			for (double *v : {&l.at, &l.before, &l.after}) io(*v);
		}
		Curve(io, shape);
	}

	static void WriteShips(Writer &io, World &w)
	{
		io.Count(w.canals.size());
		for (auto &[id, canal] : w.canals) {
			io(id);
			RoadShape shape{canal.shape->points, canal.shape->spans, {}};
			CanalState(io, canal, shape);
		}
		for (auto &[id, f] : w.facilities) {
			if (f.TakesCargo()) io(f.by_ship);
			if (f.IsOnWater()) Water(io, f.berth);
		}
		for (Company &c : w.companies) {
			io(c.ships_bought);
			io(c.ship_service_days);
			io(c.ship_service_percent);
		}
		io.Count(w.ships.size());
		for (auto &[id, s] : w.ships) {
			io(id);
			ShipState(io, s);
		}
	}

	static bool ReadShips(Reader &io, World &w)
	{
		if (io.version < SHIPS_SAVE_VERSION) return true;
		for (uint32_t n = io.Count(0); n > 0; n--) {
			CanalID id;
			io(id);
			Canal c;
			auto shape = std::make_shared<RoadShape>();
			CanalState(io, c, *shape);
			if (io.Failed() || id == INVALID_ID || w.canals.contains(id) || c.owner > w.companies.size() || !(std::abs(c.level) < 1000) || !IsSaneCurve(w, *shape)) return false;
			shape->alignment = Alignment(shape->points);
			if (!shape->alignment.IsValid() || shape->alignment.HorizontalLength() > rules::CANAL_MAX_LENGTH) return false;
			c.shape = std::move(shape);
			for (const CanalLock &l : c.locks) {
				if (!(l.at > 0 && l.at < c.Length() && std::abs(l.before) < 1000 && std::abs(l.after) < 1000)) return false;
			}
			w.AddCanal(id, c);
		}
		for (const auto &[id, c] : w.canals) {
			for (const CanalEnd &e : {c.start, c.end}) {
				if (e.canal != INVALID_ID && (!w.canals.contains(e.canal) || !(e.at >= 0 && e.at <= w.canals.at(e.canal).Length()))) return false;
			}
		}
		for (auto &[id, f] : w.facilities) {
			if (f.TakesCargo()) io(f.by_ship);
			if (!f.IsOnWater()) continue;
			Water(io, f.berth);
			if (io.Failed() || !IsSane(w, f.berth)) return false;
		}
		for (Company &c : w.companies) {
			io(c.ships_bought);
			io(c.ship_service_days);
			io(c.ship_service_percent);
			if (!IsServiceTime(c.ship_service_days) || (c.ship_service_percent != 0 && !IsServicePercent(c.ship_service_percent))) return false;
		}
		for (uint32_t n = io.Count(0); n > 0; n--) {
			TrainID id;
			io(id);
			Ship s;
			ShipState(io, s);
			if (io.Failed() || id == INVALID_ID || w.trains.contains(id) || w.road_vehicles.contains(id) || !IsSane(w, s) || !w.ships.emplace(id, std::move(s)).second) return false;
		}
		return !io.Failed();
	}

	/** Versions 7 to 10 were made beside version 6, and do not have what is new in it. */
	template <typename Tio>
	static bool HasSignals(const Tio &io) { return io.version == 6 || io.version >= 11; }

	template <typename Tio>
	static void SignalState(Tio &io, Signal &s)
	{
		io(s.owner);
		io(s.section);
		io(s.at);
		io(s.type);
		io(s.faces);
	}

	/** Trains of older versions had a line for themselves, with the whole line as their route. */
	static void OldTrain(World &w, Train &t)
	{
		t.limit = std::clamp(t.Leading() + t.direction * t.speed * t.speed, t.RouteStart(), t.RouteEnd());
		if (!t.running && t.speed == 0 && !t.test) {
			for (const auto &[id, f] : w.facilities) {
				if (f.kind == FacilityKind::Depot && w.TrainAt(id) != INVALID_ID && &w.trains.at(w.TrainAt(id)) == &t) return w.PutInDepot(t, id);
			}
		}
		t.may_turn = t.speed == 0;
		TrimRoute(t, 5);
	}

	template <typename Tio>
	static void TrainState(Tio &io, Train &t)
	{
		t.vehicles.resize(io.Count(t.vehicles.size()));
		for (Vehicle &v : t.vehicles) {
			io(v.kind);
			if (io.version >= 5) io(v.cargo_type);
			if (io.version >= 2) Packets(io, v.cargo);
		}
		t.route.resize(io.Count(t.route.size()));
		for (RouteLeg &leg : t.route) {
			io(leg.section);
			io(leg.reversed);
			io(leg.start);
			io(leg.length);
		}
		io(t.position);
		io(t.speed);
		io(t.direction);
		io(t.wait_ticks);
		io(t.running);
		io(t.status);
		if (io.version < 2) {
			t.test = true;
			t.name = "Test train";
			return;
		}
		io(t.owner);
		io(t.test);
		io(t.name);
		t.orders.resize(io.Count(t.orders.size()));
		for (Order &o : t.orders) {
			io(o.station);
			io(o.load);
			io(o.unload);
		}
		io(t.current_order);
		io(t.at_station);
		io(t.to_depot);
		io(t.stop_ticks);
		io(t.age_ticks);
		Packets(io, t.unloaded);
		io(t.value);
		io(t.income);
		io(t.costs);
		io(t.trips);
		io(t.waited);
		if (io.version >= 5) io(t.built);
		if (!HasSignals(io)) return;
		io(t.limit);
		io(t.arriving);
		io(t.depot);
		io(t.may_turn);
		io(t.lost);
		io(t.retry);
		io(t.waiting);
	}

	template <typename Tio>
	static void Whole(Tio &io, World &w)
	{
		io(w.seed);
		if (io.version >= 4) {
			MapSize size = w.land->Size();
			uint32_t land_version = w.land->RulesVersion();
			io(size.width);
			io(size.height);
			io(land_version);
			if (const MapSettings *chosen = w.land->Settings(); chosen != nullptr) {
				MapSettings settings = *chosen;
				MapSettings::ForEach(settings, land_version, [&io](auto &value) { io(value); });
			}
		}
		io(w.random_state);
		io(w.tick);
		if (io.version < 2) io(w.companies[0].money);
		io(w.next_id);
		if (io.version >= 4) {
			Changes(io, w);
		} else if constexpr (std::is_same_v<Tio, Reader>) {
			OldLand(io, w);
		}
	}

	/** Give small numbers of both signs a small code. */
	static uint32_t Fold(int32_t value) { return static_cast<uint32_t>(value) << 1 ^ (value < 0 ? UINT32_MAX : 0); }
	static int32_t Unfold(uint32_t code) { return static_cast<int32_t>(code >> 1 ^ (code & 1 ? UINT32_MAX : 0)); }

	/** A number in as few bytes as it needs. */
	template <typename Tio>
	static void Small(Tio &io, uint32_t &value)
	{
		if constexpr (std::is_same_v<Tio, Reader>) {
			value = 0;
			for (int shift = 0; shift < 35; shift += 7) {
				uint8_t byte;
				io(byte);
				value |= static_cast<uint32_t>(byte & 127) << shift;
				if (byte < 128) return;
			}
			io.Fail();
		} else {
			uint32_t rest = value;
			for (; rest >= 128; rest >>= 7) io(static_cast<uint8_t>(rest | 128));
			io(static_cast<uint8_t>(rest));
		}
	}

	/** What players changed about the land. */
	template <typename Tio>
	static void Changes(Tio &io, World &w)
	{
		std::vector<TerrainChange> changes = w.terrain.Changes();
		changes.resize(io.Count(changes.size()));
		std::vector<TreeID> felled(w.felled.begin(), w.felled.end());
		uint32_t last_index = 0;
		int32_t last_height = 0;
		for (TerrainChange &c : changes) {
			if (io.version < 7 || io.version == 8) { // Version 8 did not have the changes of 7.
				io(c.index);
				io(c.after);
				continue;
			}
			/* Samples next to each other differ little, so the steps between them take less room. */
			uint32_t index = c.index - last_index, height = Fold(c.after - last_height);
			Small(io, index);
			Small(io, height);
			c.index = last_index += index;
			c.after = last_height = static_cast<int32_t>(static_cast<uint32_t>(last_height) + static_cast<uint32_t>(Unfold(height)));
		}
		felled.resize(io.Count(felled.size()));
		for (TreeID &t : felled) io(t);
		if (io.version >= 20) {
			std::vector<std::pair<TreeID, PlantedTree>> planted(w.planted.begin(), w.planted.end());
			planted.resize(io.Count(planted.size()));
			for (auto &[id, p] : planted) {
				io(id);
				io(p.tree.pos.x);
				io(p.tree.pos.z);
				io(p.tree.size);
				io(p.tree.kind);
				io(p.age);
				if constexpr (std::is_same_v<Tio, Reader>) {
					const Vec2 at = p.tree.pos;
					if (id / 256 >= w.locks.size() || !(at.x >= 0 && at.z >= 0 && at.x <= w.terrain.SizeX() && at.z <= w.terrain.SizeZ()) || !(p.tree.size > 0 && p.tree.size < 2) || p.tree.kind >= LAND_TREE_KINDS || p.age > PlantedTree::GROWN || id % 256 < w.terrain.GetBlock(id / 256)->trees.size()) return io.Fail();
					w.planted.emplace(id, p);
				}
			}
		}

		if constexpr (std::is_same_v<Tio, Reader>) {
			const uint32_t samples = static_cast<uint32_t>(w.terrain.SamplesX()) * static_cast<uint32_t>(w.terrain.SamplesZ());
			std::vector<uint32_t> blocks;
			for (size_t i = 0; i < changes.size(); i++) {
				if (changes[i].index >= samples || std::abs(static_cast<int64_t>(changes[i].after)) > 1000000) return io.Fail();
			}
			for (size_t i = 0; i < changes.size(); i++) {
				/* Make the blocks of the next part together. */
				if (constexpr size_t PART = 200000; i % PART == 0) {
					blocks.clear();
					for (size_t k = i; k < std::min(i + PART, changes.size()); k++) {
						const uint32_t block = w.terrain.BlockOf(w.terrain.ColumnOf(changes[k].index), w.terrain.RowOf(changes[k].index));
						if (blocks.empty() || blocks.back() != block) blocks.push_back(block);
					}
					w.terrain.Prepare(blocks);
				}
				w.terrain.SetRaw(changes[i].index, changes[i].after);
			}
			for (TreeID t : felled) {
				if (!w.planted.contains(t) && (t / 256 >= w.locks.size() || t % 256 >= w.terrain.GetBlock(t / 256)->trees.size())) return io.Fail();
				w.felled.insert(t);
			}
		}
	}

	/** Versions 1 to 3 hold the height of every sample of the River Bend. */
	static void OldLand(Reader &io, World &w)
	{
		for (uint32_t i = 0; i < 1025 * 1025; i++) {
			int32_t height;
			io(height);
			if (std::abs(height) > 1000000) return io.Fail();
			w.terrain.SetRaw(i, height);
		}
		const std::vector<TreeID> &trees = w.land->HomeTrees();
		const uint32_t count = io.Count(0);
		if (count != trees.size()) return io.Fail();
		for (uint32_t i = 0; i < count; i++) {
			bool standing;
			io(standing);
			if (!standing) w.felled.insert(trees[i]);
		}
	}

	static const std::vector<std::shared_ptr<LockBlock>> &Locks(const World &world) { return world.locks; }

	template <typename Tio>
	static void RoadState(Tio &io, Road &r, RoadShape &shape)
	{
		io(r.owner);
		io(r.town);
		io(r.start);
		io(r.end);
		io(r.from);
		io(r.to);
		if (io.version >= 20) io(r.one_way);
		if (io.version >= TRAMS_SAVE_VERSION) {
			io(r.tram);
			io(r.tram_owner);
		}
		Curve(io, shape);
	}

	template <typename Tio>
	static void Mask(Tio &io, CompanyMask &mask)
	{
		if (io.version >= 10) return io(mask);
		uint8_t narrow = static_cast<uint8_t>(mask);
		io(narrow);
		mask = narrow;
	}

	template <typename Tio>
	static void TownState(Tio &io, Town &t)
	{
		io(t.name);
		io(t.centre.x);
		io(t.centre.z);
		io(t.heart);
		io(t.city);
		io(t.layout);
		io(t.growing);
		io(t.growth_rate);
		io(t.grow_counter);
		io(t.time_until_rebuild);
		io(t.fund_months);
		io(t.road_work_months);
		io(t.exclusive);
		io(t.exclusive_months);
		/* There were at most eight companies before version 10. */
		const size_t companies = io.version >= 10 ? MAX_COMPANIES : 8;
		Mask(io, t.statues);
		for (size_t i = 0; i < companies; i++) io(t.ratings[i]);
		Mask(io, t.have_ratings);
		for (size_t i = 0; i < companies; i++) io(t.unwanted[i]);
		for (TownSupply *s : {&t.passengers, &t.mail}) {
			for (uint32_t *v : {&s->made, &s->moved, &s->last_made, &s->last_moved}) io(*v);
		}
		if (io.version >= 14) {
			io(t.food);
			io(t.last_food);
		}
		if (io.version >= 18) {
			io(t.water);
			io(t.last_water);
		}
	}

	template <typename Tio>
	static void HouseState(Tio &io, House &h)
	{
		io(h.town);
		io(h.type);
		io(h.variant);
		io(h.stage);
		io(h.progress);
		io(h.owner);
		io(h.pos.x);
		io(h.pos.z);
		io(h.heading);
		io(h.height);
		io(h.built);
		if (io.version >= 20) io(h.keep);
	}

	/** Roads and towns. */
	static void WriteTowns(Writer &io, World &w)
	{
		io.Count(w.roads.Roads().size());
		for (const auto &[id, road] : w.roads.Roads()) {
			io(id);
			Road r = road;
			RoadShape shape{road.shape->points, road.shape->spans, {}};
			RoadState(io, r, shape);
		}
		io.Count(w.road_works.size());
		for (auto &[id, until] : w.road_works) {
			io(id);
			io(until);
		}
		io.Count(w.towns.size());
		for (auto &[id, town] : w.towns) {
			io(id);
			TownState(io, town);
		}
		io.Count(w.houses.size());
		for (auto &[id, house] : w.houses) {
			io(id);
			HouseState(io, house);
		}
	}

	static bool ReadTowns(Reader &io, World &w)
	{
		struct LoadedRoad {
			RoadID id = INVALID_ID;
			Road road;
			std::shared_ptr<RoadShape> shape; ///< Empty when the road has the curve of the one before it.
			std::vector<uint32_t> samples;
			bool good = false;
		};
		std::vector<LoadedRoad> loaded;
		for (uint32_t n = io.Count(0); n > 0; n--) {
			LoadedRoad l;
			io(l.id);
			l.shape = std::make_shared<RoadShape>();
			RoadState(io, l.road, *l.shape);
			const Road &r = l.road;
			if (io.Failed() || l.id == INVALID_ID || r.owner > w.companies.size() || r.start == INVALID_ID || r.end == INVALID_ID || !IsSaneCurve(w, *l.shape)) return false;
			loaded.push_back(std::move(l));
		}
		/* Pieces of one road can share the curve again. */
		std::shared_ptr<const RoadShape> last;
		for (LoadedRoad &l : loaded) {
			if (last != nullptr && last->points == l.shape->points && last->spans == l.shape->spans) {
				l.shape.reset();
			} else {
				last = l.shape;
			}
			l.road.shape = last;
		}
		ForAll(loaded.size(), 200, [&loaded](size_t i) {
			if (RoadShape *shape = loaded[i].shape.get(); shape != nullptr) shape->alignment = Alignment(shape->points);
		});
		ForAll(loaded.size(), 200, [&loaded, &w](size_t i) {
			LoadedRoad &l = loaded[i];
			const Road &r = l.road;
			if (!r.shape->alignment.IsValid() || !(r.from >= 0 && r.to > r.from && r.to <= r.shape->alignment.HorizontalLength())) return;
			/* Every place on the road, and the ground beside it, must be on the map. */
			for (double at = 0; at < r.Length() + 8; at += 8) {
				const Vec2 p = r.At(at).pos.Flat();
				if (!(p.x >= 10 && p.z >= 10 && p.x <= w.terrain.SizeX() - 10 && p.z <= w.terrain.SizeZ() - 10)) return;
			}
			l.samples = SamplesOfRoad(w.terrain, r);
			l.good = true;
		});
		for (const LoadedRoad &l : loaded) {
			if (!l.good || w.roads.Get(l.id) != nullptr) return false;
			w.AddRoad(l.id, l.road, l.samples);
		}
		for (uint32_t n = io.version == 23 || io.version >= 25 ? io.Count(0) : 0; n > 0; n--) {
			RoadID id;
			uint64_t until;
			io(id);
			io(until);
			if (io.Failed() || w.roads.Get(id) == nullptr) return false;
			w.road_works.emplace(id, until);
		}
		for (uint32_t n = io.Count(0); n > 0; n--) {
			TownID id;
			io(id);
			Town t;
			TownState(io, t);
			if (io.Failed() || id == INVALID_ID || w.towns.contains(id) || !w.terrain.Contains(t.centre) || t.layout >= TownLayout::End || t.exclusive > w.companies.size()) return false;
			w.UpdateTownZones(t);
			w.towns.emplace(id, std::move(t));
		}
		for (uint32_t n = io.Count(0); n > 0; n--) {
			HouseID id;
			io(id);
			House h;
			HouseState(io, h);
			if (io.Failed() || id == INVALID_ID || w.houses.contains(id) || !w.towns.contains(h.town) || h.type >= CountHouseSpecs() || h.stage > House::STAGES || h.owner > w.companies.size()) return false;
			if (!(w.terrain.Contains(h.pos) && std::abs(h.heading) < 10 && std::abs(h.height) < 1000)) return false;
			w.AddHouse(id, h);
		}
		return !io.Failed();
	}

	static std::vector<uint8_t> Pack(const World &world)
	{
		World &w = const_cast<World &>(world); // Shared with reading. Writing does not change anything.
		Writer io;
		Whole(io, w);
		io.Count(w.sections.size());
		for (auto &[id, section] : w.sections) {
			io(id);
			std::vector<Levelling> levellings = section.alignment.Levellings();
			std::pair part{section.alignment.Offset(), section.alignment.HorizontalLength()};
			Section(io, section, levellings, part);
		}
		Economy(io, w);
		io.Count(w.facilities.size());
		for (auto &[id, facility] : w.facilities) {
			io(id);
			FacilityState(io, id, facility);
		}
		io.Count(w.trains.size());
		for (auto &[id, train] : w.trains) {
			io(id);
			TrainState(io, train);
		}
		io.Count(w.signals.size());
		for (auto &[id, signal] : w.signals) {
			io(id);
			SignalState(io, signal);
		}
		WriteTowns(io, w);
		MechanicsAccess::State(io, w);
		RoadVehicles(io, w);
		WriteShips(io, w);
		AllAircraft(io, w);
		return std::move(io.data);
	}

	static bool IsSane(const World &w, const TrackSection &s)
	{
		if (s.owner == 0 || s.start == INVALID_ID || s.end == INVALID_ID || s.start == s.end || s.draft.points.size() < 2 || s.draft.mode > StructureMode::Tunnel) return false;
		for (const ControlPoint &p : s.draft.points) {
			/* Written so that it is false for NaN. */
			if (!(w.terrain.Contains(p.pos) && std::abs(p.height) < 1000 && p.radius >= 0 && p.radius < LIMIT)) return false;
		}
		for (const StructureSpan &span : s.spans) {
			if (span.type > StructureType::Tunnel || span.bridge >= BridgeKind::End || !(span.from >= 0 && span.to >= span.from && span.to < LIMIT)) return false;
		}
		return !s.spans.empty();
	}

	/** Check everything that other code relies on, so that a damaged save cannot crash the game. */
	static bool IsSane(const World &w)
	{
		if (w.mode > GameMode::Creative || w.companies.empty() || w.companies.size() > MAX_COMPANIES) return false;
		auto is_company = [&w](CompanyID id) { return id >= 1 && id <= w.companies.size(); };
		for (const auto &[id, s] : w.sections) {
			if (!is_company(s.owner)) return false;
		}
		for (const Industry &i : w.industries) {
			if (i.kind >= IndustryKind::End || i.building >= w.Buildings().size()) return false;
			/* The rules look up each cargo of the table. */
			const IndustrySpec &spec = GetIndustrySpec(i.kind);
			for (const auto *stores : {&i.outputs, &i.inputs}) {
				for (const IndustryStore &s : *stores) {
					if (s.cargo >= CargoType::End) return false;
				}
			}
			for (const auto &o : spec.outputs) {
				if (i.Output(o.cargo) == nullptr) return false;
			}
			for (const auto &o : spec.inputs) {
				if (i.Input(o.cargo) == nullptr) return false;
			}
		}
		for (const NewsItem &n : w.news) {
			if (n.type >= NewsType::End || n.cargo >= CargoType::End) return false;
		}
		for (const auto &[id, f] : w.facilities) {
			const TrackSection *s = w.GetSection(f.section);
			const Road *road = w.roads.Get(f.road);
			if (id == INVALID_ID || f.kind >= FacilityKind::End || !(is_company(f.owner) || (f.kind == FacilityKind::Buoy && f.owner == 0)) || (!f.IsOnWater() && !f.IsAirport() && (f.IsOnRoad() ? road == nullptr : s == nullptr))) return false;
			if (!(f.from >= 0 && f.to > f.from && f.to <= (f.IsAirport() ? 2 * f.AsAirport().HalfSize().x : f.IsOnWater() ? LIMIT : f.IsOnRoad() ? road->Length() : s->alignment.Length()) + 1e-6 && w.terrain.Contains(f.pos) && std::abs(f.heading) < 10 && std::abs(f.height) < 1000)) return false;
		}
		auto is_cargo = [](const std::vector<CargoPacket> &packets) { return std::all_of(packets.begin(), packets.end(), [](const CargoPacket &p) { return p.cargo < CargoType::End; }); };
		for (const auto &[id, f] : w.facilities) {
			for (const StationCargo &c : f.cargo) {
				if (!is_cargo(c.packets)) return false;
			}
		}
		for (const Company &c : w.companies) {
			if (std::any_of(c.deliveries.begin(), c.deliveries.end(), [](const Delivery &d) { return d.cargo >= CargoType::End; })) return false;
		}
		for (const auto &[id, s] : w.signals) {
			const TrackSection *section = w.GetSection(s.section);
			if (id == INVALID_ID || section == nullptr || !is_company(s.owner) || s.type >= SignalType::End || s.faces < 1 || s.faces > 3 || !(s.at > 0 && s.at < section->alignment.Length())) return false;
		}
		for (const auto &[id, t] : w.trains) {
			if (id == INVALID_ID || t.vehicles.empty() || t.route.empty() || std::abs(t.direction) != 1 || t.status >= TrainStatus::End || !is_company(t.owner)) return false;
			for (const Vehicle &v : t.vehicles) {
				if (v.kind >= VehicleKind::End || v.cargo_type >= CargoType::End || !is_cargo(v.cargo) || v.Amount() > v.Capacity()) return false;
			}
			if (!is_cargo(t.unloaded)) return false;
			for (const RouteLeg &leg : t.route) {
				if (!w.sections.contains(leg.section) || !(std::abs(leg.start) < LIMIT * 100 && std::abs(leg.length - w.sections.at(leg.section).alignment.Length()) < 1e-3)) return false;
			}
			if (!(t.speed >= 0 && t.speed < 200 && t.position >= t.RouteStart() - 1 && t.position <= t.RouteEnd() + 1 && t.limit >= t.RouteStart() - 1 && t.limit <= t.RouteEnd() + 1)) return false;
			if (t.depot != INVALID_ID && !w.facilities.contains(t.depot)) return false;
			if (t.current_order > t.orders.size() || (t.at_station != INVALID_ID && !w.facilities.contains(t.at_station))) return false;
		}
		return true;
	}

	static std::unique_ptr<World> Unpack(Reader &io, std::unique_ptr<World> w)
	{
		Whole(io, *w);
		if (io.Failed()) return nullptr;
		const uint32_t count = io.Count(0);
		for (uint32_t i = 0; i < count; i++) {
			SectionID id;
			io(id);
			TrackSection section;
			std::vector<Levelling> levellings;
			std::pair part{0.0, 0.0};
			Section(io, section, levellings, part);
			if (io.Failed() || id == INVALID_ID || w->sections.contains(id) || !IsSane(*w, section)) return nullptr;
			section.alignment = Alignment(section.draft.points, section.start_grade, section.end_grade);
			if (!section.alignment.IsValid()) return nullptr;
			if (!levellings.empty()) {
				for (const Levelling &l : levellings) {
					if (!l.IsSane(section.alignment.HorizontalLength())) return nullptr;
				}
				section.alignment = Alignment(section.draft.points, section.start_grade, section.end_grade, std::move(levellings));
			}
			const double whole = section.alignment.WholeLength();
			if (HasSignals(io) && (part.first != 0 || part.second != whole)) {
				if (!(part.first >= 0 && part.second > 1 && part.first + part.second <= whole + 1e-6)) return nullptr;
				section.alignment = section.alignment.Part(part.first, part.first + part.second);
			}
			w->AddSection(id, section);
			for (NodeID node : {section.start, section.end}) {
				if (w->nodes.at(node).sections.size() > 2 * rules::MAX_BRANCHES) return nullptr;
			}
		}
		if (io.version < 2) {
			bool has_train = false;
			io(has_train);
			if (has_train) TrainState(io, w->trains[w->next_id++]);
		} else {
			Economy(io, *w);
			for (uint32_t n = io.Count(0); n > 0 && !io.Failed(); n--) {
				FacilityID id;
				io(id);
				Facility f;
				FacilityState(io, id, f);
				if (io.Failed() || w->facilities.contains(id)) return nullptr;
				w->AddFacility(id, f);
			}
			for (uint32_t n = io.Count(0); n > 0 && !io.Failed(); n--) {
				TrainID id;
				io(id);
				TrainState(io, w->trains[id]);
			}
		}
		for (uint32_t n = HasSignals(io) ? io.Count(0) : 0; n > 0 && !io.Failed(); n--) {
			SignalID id;
			io(id);
			SignalState(io, w->signals[id]);
		}
		/* Version 8 had no towns yet. */
		if (io.Failed() || (io.version >= 7 && io.version != 8 && !ReadTowns(io, *w))) return nullptr;
		if (!io.Failed()) MechanicsAccess::State(io, *w);
		if (io.Failed() || !RoadVehicles(io, *w) || !ReadShips(io, *w) || !AllAircraft(io, *w)) return nullptr;
		if (io.version < ROAD_VEHICLES_SAVE_VERSION) {
			for (auto &[id, f] : w->facilities) f.town = TownNear(*w, f.pos, 1e9);
		}
		if (!io.Succeeded() || !IsSane(*w) || !MechanicsAccess::IsSane(*w)) return nullptr;
		w->UpdatePlaces();
		w->UpdateNetwork();
		if (!HasSignals(io)) {
			for (auto &[id, t] : w->trains) OldTrain(*w, t);
		}
		w->revision++;
		return w;
	}
};

uint64_t World::Hash() const
{
	/* Everything that is saved counts, so nothing can be forgotten here. */
	uint64_t hash = 0xCBF29CE484222325ull;
	const std::vector<uint8_t> state = SaveAccess::Pack(*this);
	size_t i = 0;
	for (; i + 8 <= state.size(); i += 8) {
		uint64_t word;
		std::memcpy(&word, &state[i], 8);
		hash = (hash ^ word) * 0x100000001B3ull;
		hash ^= hash >> 29;
	}
	for (; i < state.size(); i++) hash = (hash ^ state[i]) * 0x100000001B3ull;
	/* A block without locks counts the same as no block. */
	const auto &blocks = SaveAccess::Locks(*this);
	for (size_t b = 0; b < blocks.size(); b++) {
		if (blocks[b] == nullptr) continue;
		for (size_t s = 0; s < blocks[b]->size(); s++) {
			if ((*blocks[b])[s] != 0) hash = (hash ^ (b << 20 | s << 8 | (*blocks[b])[s])) * 0x100000001B3ull;
		}
	}
	/* The land itself is not in the save, so check that it is the same too. */
	hash = (hash ^ this->land->Checksum()) * 0x100000001B3ull;
	return hash;
}

uint64_t World::QuickHash() const
{
	uint64_t hash = 0xCBF29CE484222325ull;
	auto add = [&hash](auto value) {
		uint64_t word = 0;
		static_assert(sizeof(value) <= sizeof(word));
		std::memcpy(&word, &value, sizeof(value));
		hash = (hash ^ word) * 0x100000001B3ull;
		hash ^= hash >> 29;
	};
	add(this->tick);
	add(this->random_state);
	add(this->next_id);
	add(this->economy.prices);
	for (size_t count : {this->sections.size(), this->facilities.size(), this->signals.size(), this->roads.Roads().size(), this->houses.size(), this->felled.size(), this->planted.size(), this->buildings.size(), this->signs.size(), this->plots.size()}) add(count);
	for (const Company &c : this->companies) add(c.money);
	for (const auto &[id, town] : this->towns) add(town.population);
	for (const Industry &i : this->industries) {
		for (const IndustryStore &s : i.outputs) add(s.amount);
	}
	for (const auto &[id, t] : this->trains) {
		add(t.position);
		add(t.speed);
		add(t.Amount());
	}
	for (const auto &[id, a] : this->aircraft) {
		add(a.pos.x);
		add(a.pos.y);
		add(a.speed);
		add(a.Amount());
	}
	for (const auto &[id, v] : this->road_vehicles) {
		add(v.at);
		add(v.speed);
		add(v.Amount());
	}
	return hash;
}

void World::ForgetEdits()
{
	this->undo_stack.clear();
	this->redo_stack.clear();
}

std::vector<uint8_t> PackWorld(const World &world)
{
	const std::vector<uint8_t> body = SaveAccess::Pack(world);
	Writer io;
	for (char c : MAGIC) io(c);
	io(SAVE_VERSION);
	io(static_cast<uint64_t>(body.size()));
	io(Checksum(body.data(), body.size()));
	io.data.insert(io.data.end(), body.begin(), body.end());
	return std::move(io.data);
}

std::unique_ptr<World> UnpackWorld(const std::vector<uint8_t> &data, std::string &error)
{
	constexpr size_t HEADER = sizeof(MAGIC) + 4 + 8 + 4;
	if (data.size() < HEADER || std::memcmp(data.data(), MAGIC, sizeof(MAGIC)) != 0) {
		error = "This is not a Riverfold save.";
		return nullptr;
	}
	Reader header(data.data() + sizeof(MAGIC), HEADER - sizeof(MAGIC), SAVE_VERSION);
	uint32_t version, checksum;
	uint64_t size;
	header(version);
	header(size);
	header(checksum);
	if (version > SAVE_VERSION) {
		error = "This save was made by a newer version of Riverfold.";
		return nullptr;
	}
	if (version < OLDEST_SAVE_VERSION || size != data.size() - HEADER || Checksum(data.data() + HEADER, data.size() - HEADER) != checksum) {
		error = "This save is damaged.";
		return nullptr;
	}
	Reader seed_reader(data.data() + HEADER, data.size() - HEADER, version);
	uint32_t seed;
	seed_reader(seed);
	MapSize size_of_map;
	uint32_t land_version = Land::VERSION;
	if (version >= 4) {
		seed_reader(size_of_map.width);
		seed_reader(size_of_map.height);
		seed_reader(land_version);
	}
	if (!IsValid(size_of_map)) {
		error = "This save is damaged.";
		return nullptr;
	}
	const bool new_map = land_version >= MapPlan::OLDEST_VERSION && land_version <= MapPlan::VERSION;
	MapSettings settings = MapSettings::ForOlderMap(land_version);
	if (new_map) {
		MapSettings::ForEach(settings, land_version, [&seed_reader](auto &value) { seed_reader(value); });
		const size_t points = static_cast<size_t>(size_of_map.width * MapSettings::PICTURE_POINTS + 1) * static_cast<size_t>(size_of_map.height * MapSettings::PICTURE_POINTS + 1);
		if (seed_reader.Failed() || !settings.IsValid() || (!settings.picture.empty() && settings.picture.size() != points)) {
			error = "This save is damaged.";
			return nullptr;
		}
	} else if (land_version != Land::VERSION) {
		error = "This save was made by a version of Riverfold with other land.";
		return nullptr;
	}

	Reader io(data.data() + HEADER, data.size() - HEADER, version);
	auto world = SaveAccess::Unpack(io, new_map ? std::make_unique<World>(seed, GameMode::Company, size_of_map, settings) : std::make_unique<World>(seed, GameMode::Company, size_of_map));
	if (world == nullptr) error = "This save is damaged.";
	return world;
}

std::string SaveWorld(const World &world, const std::filesystem::path &path)
{
	std::error_code ec;
	std::filesystem::create_directories(path.parent_path(), ec);
	const std::vector<uint8_t> data = PackWorld(world);

	std::filesystem::path temporary = path;
	temporary += ".tmp";
	{
		std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
		file.write(reinterpret_cast<const char *>(data.data()), static_cast<std::streamsize>(data.size()));
		file.flush();
		if (!file) return "The save could not be written. Is the disk full?";
	}
	if (std::filesystem::exists(path, ec)) {
		std::filesystem::path backup = path;
		backup += ".bak";
		std::filesystem::rename(path, backup, ec);
		if (ec) return "The previous save could not be kept as a backup, so nothing was replaced.";
	}
	std::filesystem::rename(temporary, path, ec);
	if (ec) return "The save could not be put in place.";
	return {};
}

static std::vector<uint8_t> ReadFile(const std::filesystem::path &path)
{
	std::ifstream file(path, std::ios::binary | std::ios::ate);
	if (!file) return {};
	std::vector<uint8_t> data(static_cast<size_t>(file.tellg()));
	file.seekg(0);
	file.read(reinterpret_cast<char *>(data.data()), static_cast<std::streamsize>(data.size()));
	return file ? data : std::vector<uint8_t>{};
}

std::unique_ptr<World> LoadWorld(const std::filesystem::path &path, std::string &error)
{
	std::error_code ec;
	std::filesystem::path backup = path;
	backup += ".bak";
	if (!std::filesystem::exists(path, ec) && !std::filesystem::exists(backup, ec)) {
		error = "There is no save yet.";
		return nullptr;
	}
	auto world = UnpackWorld(ReadFile(path), error);
	if (world != nullptr) return world;

	std::string ignored;
	world = UnpackWorld(ReadFile(backup), ignored);
	if (world != nullptr) error = "The save was damaged, so the backup before it was loaded.";
	return world;
}

} // namespace rf
