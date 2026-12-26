/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file save_mechanics.h The part of a save with industries, news, settings and the economy. Only for save.cpp. */

#ifndef RIVERFOLD_SIM_SAVE_MECHANICS_H
#define RIVERFOLD_SIM_SAVE_MECHANICS_H

#include "world.h"

#include <type_traits>

namespace rf {

/** Save version in which this part was added. */
constexpr uint32_t MECHANICS_SAVE_VERSION = 8;
/** The same for the models and the life of vehicles. */
constexpr uint32_t VEHICLES_SAVE_VERSION = 10;
/** The same for what orders can do, timetables and groups. */
constexpr uint32_t ORDERS_SAVE_VERSION = 12;
/** The same for disasters, land and signs. */
constexpr uint32_t ESTATE_SAVE_VERSION = 13;
/** The same for buses and trucks. */
constexpr uint32_t ROAD_VEHICLES_SAVE_VERSION = 16;
/** The same for stations with several platforms. */
constexpr uint32_t PLATFORMS_SAVE_VERSION = 19;
/** The same for fields that change. */
constexpr uint32_t FIELDS_SAVE_VERSION = 24;
/** The same for the looks and service times of a company. */
constexpr uint32_t FLEET_SAVE_VERSION = 26;
/** The same for tram tracks. */
constexpr uint32_t TRAMS_SAVE_VERSION = 27;
/** The same for ships and canals. */
constexpr uint32_t SHIPS_SAVE_VERSION = 30;

/** The same for places to stop, semaphores and services by reliability. */
constexpr uint32_t STOPS_SAVE_VERSION = 29;
/** The same for overhead wires, orders to refit, and crashes. */
constexpr uint32_t WIRES_SAVE_VERSION = 32;

/** Is this the class that reads a save? Only that one can fail. */
template <typename Tio>
constexpr bool IS_READER = requires(Tio &io) { io.Fail(); };

/** Reads and writes with the same code, like SaveAccess. This part comes at the end of a save. */
struct MechanicsAccess {
	/** For tests, which cannot wait for a certain offer. */
	static std::vector<Subsidy> &OpenSubsidies(World &w) { return w.subsidies; }
	static void Send(World &w, VisitorKind kind) { w.SendVisitor(kind); }
	static void SinkMine(World &w) { w.SinkMine(); }
	static void Close(World &w, uint32_t industry) { w.RemoveIndustry(industry); }
	static void Destroy(World &w, Vec2 low, Vec2 high) { w.DestroyGround(low, high); }

	static std::map<FacilityID, Facility> &Facilities(World &w) { return w.facilities; }
	static std::map<uint32_t, Visitor> &Visitors(World &w) { return w.visitors; }

	template <typename Tio, typename T>
	static void Vector(Tio &io, T &pos)
	{
		io(pos.x);
		io(pos.z);
	}

	/** One byte before there could be fifteen companies. */
	template <typename Tio>
	static void Mask(Tio &io, CompanyMask &mask)
	{
		if (io.version >= VEHICLES_SAVE_VERSION) return io(mask);
		uint8_t narrow = static_cast<uint8_t>(mask);
		io(narrow);
		mask = narrow;
	}

	template <typename Tio>
	static void Settings(Tio &io, GameSettings &s)
	{
		io(s.start_year);
		uint32_t count = io.Count(static_cast<size_t>(SettingID::End));
		for (uint32_t i = 0; i < count; i++) {
			int64_t value = i < static_cast<uint32_t>(SettingID::End) ? GetSettingValue(s, static_cast<SettingID>(i)) : 0;
			io(value);
			if constexpr (IS_READER<Tio>) {
				if (!ChangeSettingValue(s, static_cast<SettingID>(i), value)) return io.Fail();
			}
		}
	}

	/** The buildings that were added, and the numbers of those that are gone. */
	template <typename Tio>
	static void Buildings(Tio &io, World &w)
	{
		const size_t natural = w.land->Buildings().size();
		std::vector<uint32_t> gone;
		for (uint32_t i = 0; i < natural; i++) {
			if (w.buildings[i].pos != w.land->Buildings()[i].pos) gone.push_back(i);
		}
		gone.resize(io.Count(gone.size()));
		for (uint32_t &i : gone) {
			io(i);
			if constexpr (IS_READER<Tio>) {
				if (i >= natural) return io.Fail();
				w.RemoveBuilding(i);
			}
		}
		const uint32_t added = io.Count(w.buildings.size() - natural);
		for (uint32_t i = 0; i < added; i++) {
			if constexpr (IS_READER<Tio>) w.buildings.push_back({BuildingKind::House, {}, {}, {}});
			Building &b = w.buildings[natural + i];
			io(b.kind);
			io(b.name);
			io(b.place);
			Vector(io, b.pos);
			io(b.heading);
			Vector(io, b.half_size);
			io(b.height);
			if constexpr (IS_READER<Tio>) {
				/* Written so that it is false for NaN. */
				if (!(b.kind < BuildingKind::End && std::abs(b.heading) < 10 && b.half_size.x >= 0 && b.half_size.x < 100 && b.half_size.z >= 0 && b.half_size.z < 100 && b.height >= 0 && b.height < 1000)) return io.Fail();
				if (w.terrain.Contains(b.pos)) {
					w.ChangeBuildingLocks(b, 1);
				} else if (!(b.pos.x < -1e6 && b.pos.z < -1e6)) {
					return io.Fail();
				}
			}
		}
	}

	template <typename Tio>
	static void Industries(Tio &io, World &w)
	{
		for (Industry &i : w.industries) {
			for (IndustryStore &s : i.outputs) io(s.rate);
			for (auto *stores : {&i.outputs, &i.inputs}) {
				for (IndustryStore &s : *stores) {
					s.months.resize(io.Count(s.months.size()));
					for (IndustryMonth &m : s.months) {
						io(m.made);
						io(m.moved);
					}
				}
			}
			i.buildings.resize(io.Count(i.buildings.size()));
			for (uint32_t &b : i.buildings) io(b);
			Vector(io, i.pos);
			io(i.level);
			io(i.closing);
			io(i.closed);
			io(i.founder);
			io(i.opened);
			io(i.last_worked);
		}
		io(w.industry_planner.wanted);
		io(w.industry_planner.change_counter);
		const uint32_t kinds = io.Count(INDUSTRY_KINDS);
		for (uint32_t k = 0; k < kinds; k++) {
			IndustryPlanner::Kind none;
			IndustryPlanner::Kind &kind = k < INDUSTRY_KINDS ? w.industry_planner.kinds[k] : none;
			for (uint32_t *v : {&kind.chance, &kind.target, &kind.longest_wait, &kind.wait}) io(*v);
		}
	}

	template <typename Tio>
	static void Link(Tio &io, NewsLink &link)
	{
		io(link.kind);
		io(link.id);
		Vector(io, link.pos);
	}

	template <typename Tio>
	static void News(Tio &io, World &w)
	{
		for (NewsItem &n : w.news) {
			Link(io, n.link);
			Link(io, n.link2);
			io(n.place2);
			io(n.other);
			Mask(io, n.served);
			io(n.value);
			io(n.industry);
		}
	}

	/** Only for kinds of cargo with an amount. */
	template <typename Tio>
	static void Delivered(Tio &io, CargoAmounts &delivered)
	{
		uint32_t used = 0;
		for (size_t i = 0; i < CARGO_TYPES; i++) used |= delivered.amounts[i] != 0 ? 1u << i : 0;
		io(used);
		for (size_t i = 0; i < 32; i++) {
			if ((used >> i & 1) == 0) continue;
			uint32_t none = 0;
			io(i < CARGO_TYPES ? delivered.amounts[i] : none);
		}
	}

	template <typename Tio>
	static void OneQuarter(Tio &io, Quarter &q)
	{
		io(q.income);
		io(q.expenses);
		Delivered(io, q.delivered);
		io(q.performance);
		io(q.value);
	}

	template <typename Tio>
	static void Companies(Tio &io, World &w)
	{
		for (Company &c : w.companies) {
			io(c.president);
			io(c.colour);
			io(c.computer);
			io(c.gone);
			io(c.founded);
			io(c.loan);
			OneQuarter(io, c.quarter);
			c.quarters.resize(io.Count(c.quarters.size()));
			for (Quarter &q : c.quarters) OneQuarter(io, q);
			for (auto &year : c.years) {
				for (Money &m : year) io(m);
			}
			io(c.months_in_trouble);
			io(c.sale_value);
			Mask(io, c.asked);
			io(c.offered_to);
			io(c.offer_until);
			io(c.headquarters);
			io(c.headquarters_level);
		}
		std::vector<std::pair<TrainID, TrainResult>> results(w.train_results.begin(), w.train_results.end());
		results.resize(io.Count(results.size()));
		for (auto &[id, r] : results) {
			io(id);
			io(r.at_new_year);
			io(r.last_year);
		}
		std::vector<std::pair<FacilityID, uint64_t>> unloaded(w.last_unloaded.begin(), w.last_unloaded.end());
		unloaded.resize(io.Count(unloaded.size()));
		for (auto &[id, tick] : unloaded) {
			io(id);
			io(tick);
		}
		std::vector<std::pair<FacilityID, uint32_t>> accepts(w.station_accepts.begin(), w.station_accepts.end());
		accepts.resize(io.Count(accepts.size()));
		for (auto &[id, cargoes] : accepts) {
			io(id);
			io(cargoes);
		}
		if constexpr (IS_READER<Tio>) {
			w.train_results = {results.begin(), results.end()};
			w.last_unloaded = {unloaded.begin(), unloaded.end()};
			w.station_accepts = {accepts.begin(), accepts.end()};
		}
	}

	template <typename Tio>
	static void Subsidies(Tio &io, World &w)
	{
		w.subsidies.resize(io.Count(w.subsidies.size()));
		for (Subsidy &s : w.subsidies) {
			io(s.cargo);
			for (CargoSource *place : {&s.from, &s.to}) {
				io(place->kind);
				io(place->index);
			}
			io(s.months);
			io(s.company);
		}
	}

	template <typename Tio>
	static void Vehicles(Tio &io, World &w)
	{
		/* A later version may know more models. This one leaves them out. */
		const uint32_t count = io.Count(w.models.size());
		if (count < w.models.size()) w.StartModels(); // The save knows fewer.
		for (uint32_t i = 0; i < count; i++) {
			VehicleModel none;
			VehicleModel &m = i < w.models.size() ? w.models[i] : none;
			io(m.stage);
			io(m.name);
			io(m.appears);
			io(m.age);
			for (uint16_t *v : {&m.reliability, &m.reliability_start, &m.reliability_best, &m.reliability_end}) io(*v);
			for (uint32_t *v : {&m.growing, &m.steady, &m.declining}) io(*v);
			for (CompanyMask *v : {&m.hidden, &m.preview_for, &m.asked}) io(*v);
			io(m.offered_to);
			io(m.offer_days);
		}
		for (Company &c : w.companies) {
			io(c.renew.active);
			io(c.renew.months);
			io(c.renew.money);
			io(c.renew.keep_length);
			io(c.preview_pause);
			c.replacements.resize(io.Count(c.replacements.size()));
			for (ReplaceRule &r : c.replacements) {
				io(r.from);
				io(r.to);
				io(r.when_old);
			}
		}
		for (auto &[id, t] : w.trains) {
			Life(io, t.life);
			for (Vehicle &v : t.vehicles) Life(io, v.life);
		}
	}

	template <typename Tio>
	static void Life(Tio &io, TrainLife &life)
	{
		io(life.serviced);
		for (uint32_t *v : {&life.service_days, &life.breaks_in, &life.broken_for, &life.breakdowns}) io(*v);
		io(life.to_service);
	}

	template <typename Tio>
	static void Life(Tio &io, VehicleLife &life)
	{
		io(life.built);
		io(life.value);
		io(life.age);
		io(life.old_at);
		io(life.reliability);
		io(life.decay);
		io(life.strain);
	}

	template <typename Tio>
	static void Orders(Tio &io, World &w)
	{
		std::vector<std::pair<uint32_t, TrainGroup>> groups(w.groups.begin(), w.groups.end());
		groups.resize(io.Count(groups.size()));
		for (auto &[id, g] : groups) {
			io(id);
			io(g.name);
			io(g.owner);
			io(g.parent);
			io(g.colour);
			io(g.protect);
		}
		if constexpr (IS_READER<Tio>) w.groups = {groups.begin(), groups.end()};
		for (Company &c : w.companies) {
			for (ReplaceRule &r : c.replacements) io(r.group);
		}
		for (auto &[id, t] : w.trains) OrdersOf(io, t);
	}

	template <typename Tio>
	static void OrdersOf(Tio &io, Carrier &t)
	{
		io(t.sharing);
		io(t.group);
		for (Order &o : t.orders) {
			io(o.kind);
			io(o.depot);
			io(o.condition);
			io(o.comparator);
			for (uint32_t *v : {&o.value, &o.jump, &o.wait, &o.travel, &o.top_speed}) io(*v);
			io(o.wait_fixed);
			io(o.travel_fixed);
		}
		TrainClock &c = t.clock;
		io(c.time);
		io(c.late);
		for (uint64_t *v : {&c.start, &c.last_departure, &c.next_departure}) io(*v);
		io(c.round_trip);
		for (bool *v : {&c.started, &c.measuring, &c.keep_waits, &c.emptied, &c.unbunching}) io(*v);
	}

	/** Disasters, land and signs. */
	template <typename Tio>
	static void Estate(Tio &io, World &w)
	{
		io(w.days_to_disaster);
		std::vector<std::pair<uint32_t, Visitor>> visitors(w.visitors.begin(), w.visitors.end());
		visitors.resize(io.Count(visitors.size()));
		for (auto &[id, v] : visitors) {
			io(id);
			io(v.kind);
			io(v.stage);
			Vector(io, v.pos);
			io(v.height);
			io(v.heading);
			Vector(io, v.goal);
			io(v.age);
			io(v.target);
		}
		std::vector<std::pair<uint32_t, Sign>> signs(w.signs.begin(), w.signs.end());
		signs.resize(io.Count(signs.size()));
		for (auto &[id, s] : signs) {
			io(id);
			io(s.owner);
			Vector(io, s.pos);
			io(s.text);
		}
		std::vector<std::pair<PlotKey, CompanyID>> plots(w.plots.begin(), w.plots.end());
		plots.resize(io.Count(plots.size()));
		for (auto &[key, owner] : plots) {
			io(key.first);
			io(key.second);
			io(owner);
		}
		if constexpr (IS_READER<Tio>) {
			w.visitors = {visitors.begin(), visitors.end()};
			w.signs = {signs.begin(), signs.end()};
			w.plots = {plots.begin(), plots.end()};
		}
		for (Company &c : w.companies) io(c.second_colour);
		for (Industry &i : w.industries) io(i.unfinished);
	}

	/** What orders say about stations on the way. */
	template <typename Tio>
	static void OnTheWay(Tio &io, Carrier &carrier)
	{
		for (Order &o : carrier.orders) {
			io(o.via);
			io(o.calls);
		}
	}

	/** Stations with several platforms, and orders to pass a station. */
	template <typename Tio>
	static void Platforms(Tio &io, World &w)
	{
		for (auto &[id, f] : w.facilities) io(f.main);
		for (auto &[id, t] : w.trains) OnTheWay(io, t);
	}

	/** The looks of companies, and what players choose for their vehicles. */
	template <typename Tio>
	static void Fleet(Tio &io, World &w)
	{
		for (Company &c : w.companies) {
			io(c.train_service_days);
			io(c.road_service_days);
			io(c.face.style);
			io(c.face.bits);
			const size_t schemes = io.version >= SHIPS_SAVE_VERSION ? c.paint.size() : static_cast<size_t>(PaintScheme::PassengerShip);
			for (size_t i = 0; i < schemes; i++) {
				io(c.paint[i].colour);
				io(c.paint[i].second);
			}
		}
		for (auto &[id, g] : w.groups) io(g.second_colour);
		for (auto &[id, t] : w.trains) {
			io(t.life.own_service_days);
			io(t.pass_red);
		}
	}

	/** Places to stop, semaphores and services by reliability. */
	template <typename Tio>
	static void Stops(Tio &io, World &w)
	{
		for (auto &[id, t] : w.trains) {
			for (Order &o : t.orders) io(o.stop);
			io(t.life.service_percent);
		}
		for (auto &[id, s] : w.signals) io(s.semaphore);
		for (Company &c : w.companies) {
			io(c.train_service_percent);
			io(c.road_service_percent);
		}
	}

	/** Overhead wires, orders to refit, and crashes. */
	template <typename Tio>
	static void Railways(Tio &io, World &w)
	{
		for (auto &[id, s] : w.sections) io(s.draft.wires);
		for (auto &[id, t] : w.trains) {
			for (Order &o : t.orders) io(o.refit);
			io(t.unprotected);
			io(t.wreck_ticks);
		}
	}

	static bool IsFleetSane(const World &w)
	{
		auto is_colour = [](uint8_t c) { return c < 16 || c == Paint::FOLLOW; };
		for (const auto &[id, g] : w.groups) {
			if (!is_colour(g.second_colour)) return false;
		}
		return std::all_of(w.companies.begin(), w.companies.end(), [&](const Company &c) {
			return IsServiceTime(c.train_service_days) && IsServiceTime(c.road_service_days) && (c.train_service_percent == 0 || IsServicePercent(c.train_service_percent)) && (c.road_service_percent == 0 || IsServicePercent(c.road_service_percent)) && c.face.style < ManagerFace::STYLES && std::all_of(c.paint.begin(), c.paint.end(), [&](const Paint &p) { return is_colour(p.colour) && is_colour(p.second); });
		});
	}

	/** Fields of farms. The place of the first ones follows from the land, so for those one byte is enough. */
	template <typename Tio>
	static void Fields(Tio &io, World &w)
	{
		constexpr uint8_t GONE = 15;
		const size_t first = w.land->Fields().size();
		w.fields.resize(io.Count(w.fields.size()));
		if constexpr (IS_READER<Tio>) {
			if (w.fields.size() < first) return io.Fail();
		}
		for (size_t i = 0; i < w.fields.size(); i++) {
			FarmField &f = w.fields[i];
			uint8_t state = static_cast<uint8_t>((f.gone ? GONE : f.crop) | f.age << 4 | (f.HasFarm() ? 0x80 : 0));
			io(state);
			if (i >= first) {
				io(f.industry);
				io(f.fence);
				for (Vec2 &c : f.corners) {
					io(c.x);
					io(c.z);
				}
			}
			if constexpr (IS_READER<Tio>) {
				f.gone = (state & 15) == GONE;
				f.crop = f.gone ? 0 : state & 15;
				f.age = state >> 4 & 7;
				if ((state & 0x80) == 0) f.industry = FarmField::NO_FARM;
				const bool inside = std::all_of(f.corners.begin(), f.corners.end(), [&w](Vec2 c) { return w.terrain.Contains(c); });
				if (!inside || f.crop >= FarmField::CROPS || f.fence > 6 || (f.HasFarm() && f.industry >= w.industries.size())) return io.Fail();
			}
		}
		if constexpr (IS_READER<Tio>) w.IndexFields();
	}

	static bool IsEstateSane(const World &w)
	{
		/* Written so that it is false for NaN. */
		auto is_place = [](Vec2 p) { return std::abs(p.x) < 1e6 && std::abs(p.z) < 1e6; };
		for (const auto &[id, v] : w.visitors) {
			if (v.kind >= VisitorKind::End || v.stage >= VisitorStage::End || !is_place(v.pos) || !is_place(v.goal) || !(std::abs(v.height) < 1e5) || !(std::abs(v.heading) < 10)) return false;
			const bool attacks = v.kind == VisitorKind::Jet || v.kind == VisitorKind::Helicopter;
			if (attacks && v.target >= w.industries.size() && v.stage != VisitorStage::Passing) return false;
		}
		for (const auto &[id, s] : w.signs) {
			if (s.owner > w.companies.size() || !w.terrain.Contains(s.pos) || s.text.size() > Sign::MAX_TEXT) return false;
		}
		for (const auto &[key, owner] : w.plots) {
			if (owner == 0 || owner > w.companies.size()) return false;
		}
		for (const auto &[id, f] : w.facilities) {
			if (f.main == INVALID_ID) continue;
			const auto first = w.facilities.find(f.main);
			if (first == w.facilities.end() || first->second.main != INVALID_ID || (f.kind == FacilityKind::Waypoint ? !first->second.IsWaypoint() : !f.TakesCargo() || !first->second.IsStation()) || first->second.owner != f.owner) return false;
		}
		return std::all_of(w.companies.begin(), w.companies.end(), [](const Company &c) { return c.second_colour < 16; });
	}

	static bool AreOrdersSane(const World &w)
	{
		for (const auto &[id, g] : w.groups) {
			if (id == INVALID_ID || g.owner == 0 || g.owner > w.companies.size() || (g.colour != TrainGroup::NO_COLOUR && g.colour >= 16)) return false;
			/* Every group is in the end part of no group. */
			size_t steps = 0;
			for (uint32_t parent = g.parent; parent != 0; steps++) {
				auto it = w.groups.find(parent);
				if (it == w.groups.end() || it->second.owner != g.owner || steps > w.groups.size()) return false;
				parent = it->second.parent;
			}
		}
		std::map<uint32_t, const Carrier *> sharers;
		for (const auto &[id, carrier] : w.Carriers()) {
			const Carrier &t = *carrier;
			if (t.group != 0 && (!w.groups.contains(t.group) || w.groups.at(t.group).owner != t.owner)) return false;
			for (const Order &o : t.orders) {
				if (o.stop >= StopPlace::End || o.refit > CargoType::End || o.kind >= OrderKind::End || o.depot >= DepotAction::End || o.condition >= OrderCondition::End || o.comparator >= OrderComparator::End) return false;
				if (o.kind == OrderKind::Conditional && o.jump >= t.orders.size()) return false;
			}
			if (t.sharing == 0) continue;
			const auto [first, is_new] = sharers.emplace(t.sharing, &t);
			if (!is_new && (first->second->orders.size() != t.orders.size() || first->second->owner != t.owner)) return false;
		}
		return true;
	}

	/** The world has models already, but for the first day of the game. */
	static void UpgradeVehicles(World &w)
	{
		w.StartModels();
		for (auto &[id, t] : w.trains) {
			if (t.test || t.vehicles.empty()) continue;
			t.life.serviced = w.tick;
			Money price = 0;
			for (const Vehicle &v : t.vehicles) price += GetVehicleSpec(v.kind).price;
			Money left = t.value;
			for (Vehicle &v : t.vehicles) {
				v.life = w.MakeVehicle(v.kind).life;
				v.life.built = t.built;
				v.life.age = static_cast<uint32_t>((w.tick - std::min(t.built, w.tick)) / calendar::DAY);
				v.life.value = t.value * GetVehicleSpec(v.kind).price / price;
				left -= v.life.value;
			}
			t.vehicles[0].life.value += left;
		}
	}

	template <typename Tio>
	static void State(Tio &io, World &w)
	{
		if (io.version >= MECHANICS_SAVE_VERSION) {
			Mechanics(io, w);
			/* Industries made too much before version 10, in shorter periods. */
			for (size_t i = 0; i < w.industries.size() && io.version < VEHICLES_SAVE_VERSION; i++) {
				for (IndustryStore &s : w.industries[i].outputs) {
					if (s.rate > 0) s.rate = std::max(1u, s.rate * 5 / 6);
				}
			}
		} else {
			Upgrade(w);
		}
		if (io.version >= VEHICLES_SAVE_VERSION) {
			Vehicles(io, w);
		} else {
			UpgradeVehicles(w);
		}
		if (io.version >= ORDERS_SAVE_VERSION) Orders(io, w);
		if (io.version >= PLATFORMS_SAVE_VERSION) Platforms(io, w);
		if (io.version >= FIELDS_SAVE_VERSION) {
			Fields(io, w);
		} else if constexpr (IS_READER<Tio>) {
			for (size_t i = 0; i < w.industries.size(); i++) {
				if (w.industries[i].closed) w.LeaveFields(static_cast<uint32_t>(i));
			}
		}
		if (io.version >= FLEET_SAVE_VERSION) Fleet(io, w);
		if (io.version >= STOPS_SAVE_VERSION) Stops(io, w);
		if (io.version >= WIRES_SAVE_VERSION) {
			Railways(io, w);
		} else {
			/* Nobody could buy electric locomotives. Those that are known by now are for sale at once, without a year of offers. */
			for (size_t i = 0; i < w.models.size(); i++) {
				const VehicleKind kind = static_cast<VehicleKind>(i);
				if (GetVehicleSpec(kind).IsElectric()) w.models[i] = MakeModel(kind, w.seed, w.settings.start_year, static_cast<int32_t>(w.tick / calendar::MONTH), w.settings.never_expire, w.land->GetClimate());
			}
		}
		if (io.version >= ESTATE_SAVE_VERSION) return Estate(io, w);
		for (Company &c : w.companies) c.second_colour = c.colour;
	}

	template <typename Tio>
	static void Mechanics(Tio &io, World &w)
	{
		Settings(io, w.settings);
		io(w.economy.months_to_change);
		io(w.economy.prices);
		io(w.economy.payment);
		Buildings(io, w);
		Industries(io, w);
		News(io, w);
		Companies(io, w);
		Subsidies(io, w);
	}

	/** Give a world from an older save what it did not have. */
	static void Upgrade(World &w)
	{
		const World fresh(w.seed, w.mode, w.land->Size());
		/* The first companies started with money of their own. */
		for (Company &c : w.companies) c.loan = 0;
		for (size_t i = 0; i < w.companies.size(); i++) w.companies[i].colour = static_cast<uint8_t>(i);
		for (Industry &i : w.industries) {
			auto same = std::find_if(fresh.industries.begin(), fresh.industries.end(), [&i](const Industry &f) { return f.building == i.building && f.kind == i.kind; });
			if (same == fresh.industries.end()) continue;
			Industry now = *same;
			for (IndustryStore &s : now.outputs) {
				if (const IndustryStore *old = i.Output(s.cargo); old != nullptr) {
					const uint32_t rate = s.rate;
					s = *old;
					s.rate = rate;
				}
			}
			for (IndustryStore &s : now.inputs) {
				if (const IndustryStore *old = i.Input(s.cargo); old != nullptr) s = *old;
			}
			now.working = i.working;
			now.last_worked = w.tick;
			i = std::move(now);
		}
	}

	static bool IsSane(const World &w)
	{
		if (w.economy.prices < EconomyState::ONE || w.economy.payment < EconomyState::ONE || w.settings.start_year < 0 || w.settings.start_year > 1000000) return false;
		for (const Industry &i : w.industries) {
			if (i.founder > w.companies.size() || i.level < Industry::LOWEST_LEVEL || i.level > Industry::HIGHEST_LEVEL || !w.terrain.Contains(i.pos)) return false;
			for (uint32_t b : i.buildings) {
				if (b >= w.buildings.size()) return false;
			}
			for (const IndustryStore &s : i.outputs) {
				if (s.rate > 10000) return false;
			}
		}
		if (!AreOrdersSane(w) || !IsEstateSane(w) || !IsFleetSane(w)) return false;
		if (std::all_of(w.companies.begin(), w.companies.end(), [](const Company &c) { return c.gone; })) return false;
		for (const Company &c : w.companies) {
			if (c.loan < 0 || c.colour >= 16 || c.headquarters_level > 4 || c.offered_to > w.companies.size() || c.quarters.size() > rules::MAX_QUARTERS) return false;
			if (c.headquarters != INVALID_ID && c.headquarters >= w.buildings.size()) return false;
		}
		for (const VehicleModel &m : w.models) {
			if (m.stage >= ModelStage::End || m.growing == 0 || m.declining == 0 || m.offered_to > w.companies.size() || (m.offered_to != 0 && m.offer_days == 0)) return false;
		}
		for (const Company &c : w.companies) {
			for (const ReplaceRule &r : c.replacements) {
				if (r.from >= VehicleKind::End || r.to >= VehicleKind::End) return false;
			}
		}
		for (const Subsidy &s : w.subsidies) {
			if (s.cargo >= CargoType::End || s.company > w.companies.size() || s.months == 0) return false;
			for (const CargoSource &place : {s.from, s.to}) {
				if (place.kind == SourceKind::Industry ? place.index >= w.industries.size() : place.kind != SourceKind::Town || !w.towns.contains(place.index)) return false;
			}
		}
		for (const NewsItem &n : w.news) {
			if (n.link.kind >= NewsLinkKind::End || n.link2.kind >= NewsLinkKind::End || n.industry >= IndustryKind::End) return false;
		}
		return true;
	}
};

} // namespace rf

#endif /* RIVERFOLD_SIM_SAVE_MECHANICS_H */
