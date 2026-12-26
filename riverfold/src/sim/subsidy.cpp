/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file subsidy.cpp Offers and payment of subsidies. Adapted from OpenTTD's src/subsidy.cpp. */

#include "subsidy.h"
#include "world.h"

namespace rf {

std::string World::PlaceName(CargoSource source) const
{
	return source.kind == SourceKind::Industry && source.index < this->industries.size() ? IndustryName(*this, this->industries[source.index]) : std::string();
}

Vec2 World::PlaceOf(CargoSource source) const
{
	return source.kind == SourceKind::Industry && source.index < this->industries.size() ? this->industries[source.index].pos : Vec2{};
}

void World::AddSubsidyNews(NewsType type, const Subsidy &subsidy)
{
	auto link = [this](CargoSource place) { return NewsLink{place.kind == SourceKind::Town ? NewsLinkKind::Town : NewsLinkKind::Industry, place.index, this->PlaceOf(place)}; };
	NewsItem item{this->tick, type, subsidy.company, this->PlaceName(subsidy.from)};
	item.cargo = subsidy.cargo;
	item.place2 = this->PlaceName(subsidy.to);
	item.link = link(subsidy.from);
	item.link2 = link(subsidy.to);
	item.value = this->settings.subsidy_multiplier;
	this->AddNews(std::move(item));
}

/** Offer a subsidy, unless the places are too far apart or it is offered already. */
bool World::OfferSubsidy(const Subsidy &subsidy)
{
	if (subsidy.from == subsidy.to || this->subsidies.size() >= rules::MAX_SUBSIDIES) return false;
	const Vec2 away = this->PlaceOf(subsidy.to) - this->PlaceOf(subsidy.from);
	if (std::abs(away.x) + std::abs(away.z) > rules::SUBSIDY_DISTANCE) return false;
	if (std::any_of(this->subsidies.begin(), this->subsidies.end(), [&subsidy](const Subsidy &s) { return s.cargo == subsidy.cargo && s.from == subsidy.from && s.to == subsidy.to; })) return false;
	this->subsidies.push_back(subsidy);
	this->AddSubsidyNews(NewsType::SubsidyOffered, subsidy);
	return true;
}

/** Try one random industry, and one random place to bring its cargo to. */
bool World::FindIndustrySubsidy()
{
	if (this->industries.empty()) return false;
	const uint32_t from = this->RandomBelow(static_cast<uint32_t>(this->industries.size()));
	const Industry &source = this->industries[from];
	if (source.closed || source.outputs.empty()) return false;
	const IndustryStore &store = source.outputs[this->RandomBelow(static_cast<uint32_t>(source.outputs.size()))];
	if (store.last_made == 0 || store.PercentMoved() > rules::SUBSIDY_MOST_MOVED) return false;
	const uint32_t to = this->RandomBelow(static_cast<uint32_t>(this->industries.size()));
	if (this->industries[to].closed || this->industries[to].Input(store.cargo) == nullptr) return false;
	return this->OfferSubsidy({store.cargo, {SourceKind::Industry, from}, {SourceKind::Industry, to}});
}

void World::TickSubsidies()
{
	for (size_t i = 0; i < this->subsidies.size();) {
		if (--this->subsidies[i].months > 0) {
			i++;
			continue;
		}
		const Subsidy old = this->subsidies[i];
		this->subsidies.erase(this->subsidies.begin() + static_cast<ptrdiff_t>(i));
		this->AddSubsidyNews(old.company == 0 ? NewsType::SubsidyWithdrawn : NewsType::SubsidyEnds, old);
	}
	if (!this->settings.subsidies) return;
	/* One in 16 months, for cargo from an industry. Offers for passengers and cargo from towns take three more. */
	if (this->RandomBelow(16) != 3) return;
	for (int tries = 0; tries < 1000 && !this->FindIndustrySubsidy(); tries++) {}
}

/** Forget subsidies from or to a place that is gone. */
void World::DeleteSubsidiesWith(CargoSource place)
{
	std::erase_if(this->subsidies, [place](const Subsidy &s) { return s.from == place || s.to == place; });
}

/** Income with the inflation and the subsidy, if there is one. The first company that delivers wins an open offer. */
Money World::WithSubsidy(Money income, CargoType cargo, CargoSource source, const Facility &station, CompanyID company)
{
	if (this->economy.payment != EconomyState::ONE) income = static_cast<Money>(static_cast<double>(income) * static_cast<double>(this->economy.payment) / EconomyState::ONE);
	if (source.kind == SourceKind::None) return income;
	bool subsidised = false;
	for (Subsidy &s : this->subsidies) {
		if (s.cargo != cargo || s.from != source || (s.company != 0 && s.company != company)) continue;
		if (s.to.kind != SourceKind::Industry || !Serves(*this, station, this->industries[s.to.index])) continue;
		subsidised = true;
		if (s.company != 0) continue;
		s.company = company;
		s.months = 12u * this->settings.subsidy_years;
		this->AddSubsidyNews(NewsType::SubsidyAwarded, s);
	}
	if (!subsidised) return income;
	switch (this->settings.subsidy_multiplier) {
		case 0: return income + income / 2;
		case 1: return income * 2;
		case 2: return income * 3;
		default: return income * 4;
	}
}

} // namespace rf
