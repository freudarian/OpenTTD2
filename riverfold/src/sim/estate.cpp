/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */



/** @file estate.cpp Land that companies buy, and signs. Adapted from OpenTTD's src/object_cmd.cpp and src/signs_cmd.cpp. */

#include "world.h"

#include <algorithm>

namespace rf {

PlotKey PlotAt(Vec2 pos)
{
	return {static_cast<int32_t>(std::floor(pos.x / rules::PLOT_SIZE)), static_cast<int32_t>(std::floor(pos.z / rules::PLOT_SIZE))};
}

CompanyID World::LandOwner(Vec2 pos) const
{
	if (this->plots.empty()) return 0;
	const auto plot = this->plots.find(PlotAt(pos));
	return plot == this->plots.end() ? 0 : plot->second;
}

CompanyID World::LandOwnerNear(Vec2 pos, double reach, CompanyID company) const
{
	if (this->plots.empty()) return 0;
	const PlotKey low = PlotAt(pos - Vec2{reach, reach}), high = PlotAt(pos + Vec2{reach, reach});
	for (int32_t z = low.second; z <= high.second; z++) {
		for (int32_t x = low.first; x <= high.first; x++) {
			const auto plot = this->plots.find({x, z});
			if (plot != this->plots.end() && plot->second != company) return plot->second;
		}
	}
	return 0;
}

std::string World::LandProblem(CompanyID owner) const { return "This land belongs to " + this->GetCompany(owner).name + "."; }

/** Plots between two corners. Empty when a corner is not on the map, or when there are too many. */
static std::vector<PlotKey> PlotsBetween(const World &world, Vec2 a, Vec2 b)
{
	std::vector<PlotKey> plots;
	if (!world.Ground().Contains(a) || !world.Ground().Contains(b)) return plots;
	const PlotKey from = PlotAt({std::min(a.x, b.x), std::min(a.z, b.z)}), to = PlotAt({std::max(a.x, b.x), std::max(a.z, b.z)});
	if (static_cast<int64_t>(to.first - from.first + 1) * (to.second - from.second + 1) > rules::MOST_PLOTS) return plots;
	for (int32_t z = from.second; z <= to.second; z++) {
		for (int32_t x = from.first; x <= to.first; x++) plots.push_back({x, z});
	}
	return plots;
}

/** Is there room for a plot, without water, buildings, roads or tracks on it? */
bool World::IsPlotFree(PlotKey plot) const
{
	if (this->plots.contains(plot)) return false;
	const Vec2 low{plot.first * rules::PLOT_SIZE, plot.second * rules::PLOT_SIZE};
	const Vec2 high = low + Vec2{rules::PLOT_SIZE, rules::PLOT_SIZE};
	if (!this->terrain.Contains(low) || !this->terrain.Contains(high)) return false;
	for (int z = static_cast<int>(std::ceil(low.z / Terrain::SPACING)); z * Terrain::SPACING < high.z; z++) {
		for (int x = static_cast<int>(std::ceil(low.x / Terrain::SPACING)); x * Terrain::SPACING < high.x; x++) {
			const uint32_t index = this->terrain.Index(x, z);
			if (this->IsLocked(index) || this->IsRiver(index)) return false;
		}
	}
	return true;
}

CommandResult World::Run(const BuyLand &command, CompanyID company)
{
	std::vector<PlotKey> free = PlotsBetween(*this, command.from, command.to);
	if (free.empty()) return {"Choose a smaller piece of land on the map."};
	std::erase_if(free, [this](PlotKey p) { return !this->IsPlotFree(p); });
	if (free.empty()) return {"There is no free land here."};
	const Money cost = this->mode == GameMode::Creative ? 0 : this->ConstructionPrice(rules::PLOT_PRICE) * static_cast<Money>(free.size());
	if (!this->CanPay(company, cost)) return {"There is not enough money for this."};
	this->Book(company, LedgerKind::Construction, -cost);
	for (PlotKey p : free) this->plots.emplace(p, company);
	return {{}, cost};
}

CommandResult World::Run(const SellLand &command, CompanyID company)
{
	Money value = 0;
	for (PlotKey p : PlotsBetween(*this, command.from, command.to)) {
		const auto plot = this->plots.find(p);
		if (plot == this->plots.end() || plot->second != company) continue;
		this->plots.erase(plot);
		/* A fifth of the price comes back. */
		value += this->Inflated(rules::PLOT_PRICE) / 5;
	}
	if (value == 0) return {"None of this land is yours."};
	if (this->mode == GameMode::Creative) value = 0;
	this->Book(company, LedgerKind::Construction, value);
	return {{}, -value};
}

/* ---- Signs. ---- */

CommandResult World::Run(const PlaceSign &command, CompanyID company)
{
	if (!this->terrain.Contains(command.pos)) return {"This is not on the map."};
	if (command.text.empty() || command.text.size() > Sign::MAX_TEXT) return {"Choose a shorter text."};
	if (this->signs.size() >= rules::MOST_SIGNS) return {"There are too many signs."};
	const uint32_t id = this->next_id++;
	this->signs.emplace(id, Sign{company, command.pos, command.text});
	return {{}, 0, id};
}

CommandResult World::Run(const ChangeSign &command, CompanyID company)
{
	auto sign = this->signs.find(command.sign);
	if (sign == this->signs.end()) return {"There is no such sign."};
	if (command.text.size() > Sign::MAX_TEXT) return {"Choose a shorter text."};
	/* As in OpenTTD, everybody may change every sign, and it belongs to the last one who did. */
	if (command.text.empty()) {
		this->signs.erase(sign);
	} else {
		sign->second.text = command.text;
		sign->second.owner = company;
	}
	return {};
}

CommandResult World::Run(const MoveSign &command, CompanyID company)
{
	auto sign = this->signs.find(command.sign);
	if (sign == this->signs.end()) return {"There is no such sign."};
	if (!this->terrain.Contains(command.pos)) return {"This is not on the map."};
	sign->second.pos = command.pos;
	sign->second.owner = company;
	return {};
}

/** Give the land and signs of a company that ends to another one, or to nobody. */
void World::TransferEstate(CompanyID from, CompanyID to)
{
	if (to == 0) {
		std::erase_if(this->plots, [from](const auto &p) { return p.second == from; });
	} else {
		for (auto &[key, owner] : this->plots) {
			if (owner == from) owner = to;
		}
	}
	/* Signs stay, because someone else may still need them. */
	for (auto &[id, s] : this->signs) {
		if (s.owner == from) s.owner = to;
	}
}

} // namespace rf
