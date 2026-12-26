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

/** Is this the class that reads a save? Only that one can fail. */
template <typename Tio>
constexpr bool IS_READER = requires(Tio &io) { io.Fail(); };

/** Reads and writes with the same code, like SaveAccess. This part comes at the end of a save. */
struct MechanicsAccess {
	template <typename Tio, typename T>
	static void Vector(Tio &io, T &pos)
	{
		io(pos.x);
		io(pos.z);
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
			io(n.served);
			io(n.value);
			io(n.industry);
		}
	}

	template <typename Tio>
	static void State(Tio &io, World &w)
	{
		if (io.version < MECHANICS_SAVE_VERSION) return Upgrade(w);
		Settings(io, w.settings);
		io(w.economy.months_to_change);
		io(w.economy.prices);
		io(w.economy.payment);
		Buildings(io, w);
		Industries(io, w);
		News(io, w);
	}

	/** Give a world from an older save what it did not have. */
	static void Upgrade(World &w)
	{
		const World fresh(w.seed, w.mode, w.land->Size());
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
		for (const NewsItem &n : w.news) {
			if (n.link.kind >= NewsLinkKind::End || n.link2.kind >= NewsLinkKind::End || n.industry >= IndustryKind::End) return false;
		}
		return true;
	}
};

} // namespace rf

#endif /* RIVERFOLD_SIM_SAVE_MECHANICS_H */
