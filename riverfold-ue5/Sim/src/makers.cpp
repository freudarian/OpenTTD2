// Riverfold: the makers of vehicles: new models, offers to one company before the others, and what each company calls them.
#include "rv/dispatch.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>

namespace rv {

using namespace tune;

static Answer No(const std::string &why) { return {false, why, 0, 0}; }

std::string Dispatch::ModelName(uint8_t company, uint16_t model) const
{
	if (auto h = this->habits.find(company); h != this->habits.end()) if (auto n = h->second.names.find(model); n != h->second.names.end()) return n->second;
	return model < this->Wares() ? this->WareOf(model).name : "";
}
bool Dispatch::Hidden(uint8_t company, uint16_t model) const
{
	auto h = this->habits.find(company);
	return h != this->habits.end() && std::binary_search(h->second.hidden.begin(), h->second.hidden.end(), model);
}
void Dispatch::Heed(const Economy &e) { this->keeps = e.settings[Setting::OldModels]; this->climate = e.settings[Setting::Climate]; }
bool Dispatch::Sells(uint8_t company, uint16_t model, int32_t year) const
{
	if (model >= this->Wares()) return false;
	const Ware w = this->WareOf(model);
	if (!(w.climates >> this->climate & 1)) return false;
	if (year >= w.from && (year <= w.until || this->keeps)) return true;
	for (const Offer &o : this->offers) if (o.model == model && o.taken && o.company == company) return true;
	return false;
}
const Offer *Dispatch::OfferFor(uint8_t company) const { for (const Offer &o : this->offers) if (!o.taken && o.company == company && company) return &o; return nullptr; }

void Dispatch::Makers(int32_t &known, bool quiet, Random &random, Scene &scene)
{
	Economy &e = scene.economy;
	const int32_t year = e.Today().year, day = e.clock.day;
	this->Heed(e);
	if (year != known) {
		if (known && !quiet) for (size_t i = 0; i < this->Wares(); i++) {
			const Ware w = this->WareOf(i);
			if (!(w.climates >> this->climate & 1)) continue;
			if (w.from == year) e.Tell(NewsKind::VehicleNew, 2, 0, {}, 0, 0, std::string("A new ") + w.what + " can be bought: the " + w.name + ". " + w.about, w.name, 0, this->FirstWare() + int32_t(i));
			/* Some of next year's models go to one company first. */
			if (w.from != year + 1 || !w.leads) continue;
			const bool offered = int(random.Below(100)) < OFFER_CHANCE;
			const int32_t start = day + 10 + int32_t(random.Below(60));
			if (offered) this->offers.push_back({uint16_t(i), 0, false, start, {}});
		}
		known = year;
		std::erase_if(this->offers, [&](const Offer &o) { return o.model >= this->Wares() || this->WareOf(o.model).from <= year; });
	}
	if (quiet || this->offers.empty() || e.clock.tick % DAY_TICKS != 0) return;
	for (size_t i = 0; i < this->offers.size();) {
		Offer &o = this->offers[i];
		if (o.taken || day < o.until) { i++; continue; }
		/* The next company: any that has such vehicles and was not asked yet. */
		std::vector<uint8_t> can;
		for (auto &[id, c] : e.companies) {
			bool owns = false;
			this->Each([&](const Unit &u) { owns |= u.company == id; });
			if (owns && std::find(o.asked.begin(), o.asked.end(), id) == o.asked.end()) can.push_back(id);
		}
		if (can.empty()) { this->offers.erase(this->offers.begin() + i); continue; }
		o.company = can[random.Below(uint32_t(can.size()))];
		o.asked.push_back(o.company);
		o.until = day + OFFER_STANDS;
		const Ware w = this->WareOf(o.model);
		e.Tell(NewsKind::VehicleOffer, 2, o.company, {}, 0, 0, std::string("You can have the new ") + w.what + " before everybody else: the " + w.name + ". " + w.about + " The maker waits " + std::to_string(OFFER_STANDS) + " days for an answer.", w.name, o.company, this->FirstWare() + int32_t(o.model));
		i++;
	}
}

Answer Dispatch::Shared(uint8_t company, const AnswerOffer &c, Scene &scene)
{
	for (Offer &o : this->offers) {
		if (o.model != c.model || o.company != company || o.taken) continue;
		if (!c.yes) { o.company = 0; o.until = scene.economy.clock.day; return {true, "", 0, c.model}; }
		o.taken = true;
		const Ware w = this->WareOf(o.model);
		scene.economy.Tell(NewsKind::VehicleOffer, 1, 0, {}, 0, 0, rv::ItemOf(scene.economy.companies, company).name + " gets the first " + w.name + ". Others can buy it next year.", w.name, company, this->FirstWare() + int32_t(o.model));
		return {true, "", 0, c.model};
	}
	return No("This offer no longer stands.");
}

Answer Dispatch::Shared(uint8_t company, const NameModel &c, Scene &)
{
	if (c.model >= this->Wares()) return No("This model does not exist.");
	const std::string name = ShortText(c.name, 40);
	std::map<uint16_t, std::string> &names = this->habits[company].names;
	if (name.empty() || name == this->WareOf(c.model).name) { names.erase(c.model); return {true, "", 0, c.model}; }
	for (size_t i = 0; i < this->Wares(); i++) if (i != c.model && this->ModelName(company, uint16_t(i)) == name) return No("Another model has this name.");
	names[c.model] = name;
	return {true, "", 0, c.model};
}

Answer Dispatch::Shared(uint8_t company, const HideModel &c, Scene &)
{
	if (c.model >= this->Wares()) return No("This model does not exist.");
	std::vector<uint16_t> &h = this->habits[company].hidden;
	std::erase(h, c.model);
	if (c.hide) h.insert(std::lower_bound(h.begin(), h.end(), c.model), c.model);
	return {true, "", 0, c.model};
}

void Dispatch::Leaves(uint8_t company, uint8_t heir)
{
	for (Offer &o : this->offers) if (o.company == company) { if (!o.taken) { o.company = 0; o.until = 0; } else o.company = heir; }
	std::erase_if(this->offers, [](const Offer &o) { return o.taken && !o.company; });
	for (auto &[id, h] : this->habits) {
		const bool guest = std::erase(h.guests, company) > 0;
		if (guest && heir && heir != id && !std::binary_search(h.guests.begin(), h.guests.end(), heir)) h.guests.insert(std::lower_bound(h.guests.begin(), h.guests.end(), heir), heir);
	}
}

} // namespace rv
