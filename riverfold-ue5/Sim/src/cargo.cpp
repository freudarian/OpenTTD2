// Riverfold: kinds of cargo, loads and prices.
#include "own.h"
#include "rv/cargo.h"
#include "rv/tuning.h"

namespace rv {

/*
 * Prices: coal gives 600 for a tonne over a kilometre. A train of 180 tonnes that goes 5 km once gets 540,000.
 * Other kinds are set by how much of them fits in a train of the same length, and by how much trouble they are:
 * a second step in a chain and impatient kinds pay more. Patience: raw materials bear an early train of 40 km/h over
 * about 10 km. People and mail bear it over about 3 km, and need 150 km/h for a trip over the whole region.
 * Goods of the toy world are light, and its vehicles take two to four times as many of them. So each one pays less: what counts is a full truck.
 */
const CargoSpec &OwnCargo(Cargo kind)
{
	using G = CargoGroup;
	using L = CargoLook;
	static const CargoSpec specs[CARGOS + 1] = {
		{"passengers", "", G::People, L::People, 80, 27000, 240, 140, 10},
		{"mail", "bags of", G::People, L::Bags, 60, 31000, 260, 150, 25},
		{"coal", "tonnes of", G::Raw, L::Heap, 1000, 60000, 480, 90, 95},
		{"iron ore", "tonnes of", G::Raw, L::Heap, 1000, 62000, 480, 90, 95},
		{"stone", "tonnes of", G::Raw, L::Heap, 1000, 52000, 600, 80, 100},
		{"wood", "tonnes of", G::Raw, L::Logs, 1000, 68000, 480, 90, 85},
		{"grain", "tonnes of", G::Raw, L::Heap, 1000, 72000, 420, 100, 65},
		{"animals", "", G::Raw, L::Animals, 450, 47000, 300, 115, 25},
		{"fish", "tonnes of", G::Raw, L::Crates, 1000, 98000, 260, 130, 10},
		{"oil", "cubic metres of", G::Raw, L::Tank, 870, 64000, 480, 90, 90},
		{"steel", "tonnes of", G::Product, L::Stack, 1000, 94000, 420, 95, 90},
		{"planks", "tonnes of", G::Product, L::Stack, 1000, 90000, 420, 95, 85},
		{"fuel", "cubic metres of", G::Product, L::Tank, 800, 92000, 400, 100, 80},
		{"chemicals", "cubic metres of", G::Product, L::Tank, 1000, 97000, 400, 100, 75},
		{"food", "tonnes of", G::Product, L::Crates, 1000, 112000, 280, 125, 15},
		{"goods", "crates of", G::Product, L::Containers, 600, 88000, 300, 125, 45},
		{"valuables", "cases of", G::Valuable, L::Safe, 150, 145000, 240, 150, 40},
		{"paper", "tonnes of", G::Product, L::Rolls, 1000, 101000, 380, 105, 65},
		{"gold", "cases of", G::Valuable, L::Safe, 400, 158000, 300, 130, 60},
		{"fruit", "tonnes of", G::Raw, L::Crates, 1000, 93000, 270, 125, 15},
		{"copper ore", "tonnes of", G::Raw, L::Heap, 1000, 66000, 480, 90, 95},
		{"copper", "tonnes of", G::Product, L::Stack, 1000, 99000, 420, 95, 90},
		{"rubber", "cubic metres of", G::Raw, L::Rolls, 900, 81000, 400, 100, 70},
		{"precious stones", "cases of", G::Valuable, L::Safe, 100, 171000, 280, 135, 60},
		{"drinking water", "cubic metres of", G::Raw, L::Tank, 1000, 66000, 420, 95, 70},
		{"buttons", "buckets of", G::Raw, L::Heap, 500, 30000, 460, 90, 90},
		{"yarn", "balls of", G::Raw, L::Rolls, 400, 27000, 420, 95, 70},
		{"paint", "pots of", G::Raw, L::Tank, 900, 55000, 420, 95, 75},
		{"moonberries", "baskets of", G::Raw, L::Crates, 600, 43000, 280, 120, 15},
		{"kites", "", G::Product, L::Stack, 100, 27000, 300, 120, 40},
		{"plush friends", "", G::Product, L::Crates, 200, 27000, 320, 115, 50},
		{"moonberry jam", "jars of", G::Product, L::Crates, 700, 62000, 300, 120, 35},
		{"nothing", "", G::Raw, L::Heap, 1, 0, 1, 1, 100},
	};
	return specs[std::min(int(kind), CARGOS)];
}

bool Packet::SamePast(const Packet &o) const
{
	if (this->kind != o.kind || this->from != o.from || this->to != o.to || this->goal != o.goal || this->home != o.home || this->line != o.line || this->station != o.station || this->x != o.x || this->y != o.y || this->left != o.left) return false;
	if (this->credits.size() != o.credits.size()) return false;
	for (size_t i = 0; i < o.credits.size(); i++) if (this->credits[i].company != o.credits[i].company) return false;
	return true;
}

Packet Split(Packet &packet, int32_t amount)
{
	Packet part = packet;
	part.amount = std::clamp(amount, 0, packet.amount);
	if (packet.amount == 0) return part;
	for (size_t i = 0; i < part.credits.size(); i++) {
		part.credits[i].cents = MulDiv(packet.credits[i].cents, part.amount, packet.amount);
		packet.credits[i].cents -= part.credits[i].cents;
	}
	packet.amount -= part.amount;
	return part;
}

void Load::Add(Packet packet)
{
	if (packet.amount <= 0) return;
	for (Packet &p : this->packets) {
		if (!p.SamePast(packet)) continue;
		const int64_t both = int64_t(p.amount) + packet.amount;
		p.seen = int32_t((int64_t(p.seen) * p.amount + int64_t(packet.seen) * packet.amount) / both);
		p.looks = int32_t((int64_t(p.looks) * p.amount + int64_t(packet.looks) * packet.amount) / both);
		p.amount += packet.amount;
		for (size_t i = 0; i < p.credits.size(); i++) p.credits[i].cents += packet.credits[i].cents;
		return;
	}
	this->packets.push_back(std::move(packet));
}

Load Load::Take(Cargo kind, int32_t amount)
{
	Load out;
	for (Packet &p : this->packets) {
		if (amount <= 0) break;
		if (p.kind != kind) continue;
		Packet part = Split(p, amount);
		amount -= part.amount;
		out.Add(std::move(part));
	}
	std::erase_if(this->packets, [](const Packet &p) { return p.amount == 0; });
	return out;
}

int32_t Load::Amount(Cargo kind) const { int32_t sum = 0; for (const Packet &p : this->packets) if (p.kind == kind) sum += p.amount; return sum; }
int32_t Load::Amount() const { int32_t sum = 0; for (const Packet &p : this->packets) sum += p.amount; return sum; }

int64_t MulDiv(int64_t a, int64_t b, int64_t c) { return a / c * b + a % c * b / c; }

int32_t Metres(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
	double dx = double(x1) - x0, dy = double(y1) - y0;
	return int32_t(std::sqrt(dx * dx + dy * dy) / 1000);
}

int64_t FairTicks(Cargo kind, int32_t metres)
{
	const CargoSpec &spec = SpecOf(kind);
	return spec.patience * 20ll + int64_t(metres) * 72 / spec.speed;
}

int32_t PriceShare(Cargo kind, int32_t metres, int64_t ticks)
{
	int64_t fair = FairTicks(kind, metres);
	int64_t late = std::clamp<int64_t>((ticks - fair) * 1000 / fair, 0, 10000);
	int64_t lost = late <= 500 ? late * tune::LATE_SLOW / 1000 : (500 * tune::LATE_SLOW + (late - 500) * tune::LATE_FAST) / 1000;
	return int32_t(std::max<int64_t>(1000 - lost, tune::LATE_LEAST));
}

int32_t StreetFare(Cargo kind, int32_t metres)
{
	return kind == Cargo::People ? std::max(metres, std::min(tune::SHORT_RIDE, metres * 2)) : metres; // Twice the metres and no more: in played games stops next to each other earned the most with four times.
}

int64_t UnitPay(Cargo kind, int32_t metres, int64_t ticks, int64_t index)
{
	int64_t full = int64_t(SpecOf(kind).price) * metres / 1000;
	return MulDiv(full * PriceShare(kind, metres, ticks) / 1000 * tune::PAYMENTS / 100, index, 1000000);
}

} // namespace rv
