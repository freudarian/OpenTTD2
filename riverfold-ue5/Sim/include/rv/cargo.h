// Riverfold: what is carried, how loads are divided and joined, and what a trip earns.
#pragma once
#include "rv/archive.h"
#include "rv/math.h"
#include <array>

namespace rv {

/** New kinds only at the end, because saved games hold these numbers. */
enum class Cargo : uint8_t {
	People, Mail, Coal, IronOre, Stone, Wood, Grain, Animals, Fish, Oil, Steel, Planks, Fuel, Chemicals, Food, Goods, Valuables,
	Paper, Gold, Fruit, CopperOre, Copper, Rubber, Gems, Water,
	Buttons, Yarn, Paint, Moonberries, Kites, Plush, Jam,
	COUNT
};
constexpr int CARGOS = int(Cargo::COUNT);
constexpr Cargo NOTHING = Cargo::COUNT;
constexpr int MOST_CARGOS = 64;           ///< Those of add-ons too, because many places have one bit for each kind.
template <> uint64_t Beyond<Cargo>();     ///< Add-ons bring more, from COUNT + 1.
inline int CargosEnd() { return int(Beyond<Cargo>()); } ///< Go through all below this. CARGOS itself is NOTHING.
/** A number for each kind. Those of add-ons are only saved when there are any. */
struct PerCargo : std::array<int64_t, MOST_CARGOS> {
	int32_t kinds = CargosEnd();
	PerCargo() { this->fill(0); }
	template <class S, class A> static void Fields(S &s, A &a) { for (int i = 0; i < s.kinds; i++) if (i != CARGOS) a(s[size_t(i)]); }
};

enum class CargoGroup : uint8_t { People, Raw, Product, Valuable };
/** How it looks in a wagon and on a platform. */
enum class CargoLook : uint8_t { People, Bags, Heap, Logs, Stack, Sacks, Animals, Tank, Crates, Containers, Rolls, Safe };

struct CargoSpec {
	const char *name;        ///< In the middle of a sentence.
	const char *unit;        ///< "tonnes of coal": put the name after it.
	CargoGroup group;
	CargoLook look;
	int32_t kilograms;       ///< Weight of one unit.
	int32_t price;           ///< Cents for one unit over one kilometre, in time.
	int32_t patience;        ///< Seconds that any trip may take...
	int32_t speed;           ///< ...plus the distance at this speed in km/h, before the price falls.
	uint8_t waits;           ///< How well it bears waiting at a station: 0 badly, 100 as long as you like.
	bool town = false;       ///< Whether towns take it.
};
const CargoSpec &SpecOf(Cargo kind);

/** Something that makes or takes cargo. */
struct Party {
	enum class Type : uint8_t { None, Industry, Town, Head, COUNT } type = Type::None;
	uint32_t id = 0;         ///< For a headquarters: the number of the company.
	auto operator<=>(const Party &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.type, s.id); }
};

/** Saves a kind of cargo that can also be NOTHING. */
template <class A> void MaybeCargo(A &a, const Cargo &kind) { const uint8_t n = uint8_t(kind); a(n); }
template <class A> void MaybeCargo(A &a, Cargo &kind) { uint8_t n = uint8_t(kind); a(n); kind = Known(Cargo(n)) ? Cargo(n) : NOTHING; }

/** What a company gets when a load arrives, for the part of the trip that is done. */
struct Credit {
	uint8_t company = 0;
	int64_t cents = 0;
	bool operator==(const Credit &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.company, s.cents); }
};

/** Cargo with the same past. It is made in one place only, Economy::Make, so nothing can appear from nowhere. */
struct Packet {
	Cargo kind = Cargo::People;
	int32_t amount = 0;
	Party from;              ///< Who made it.
	Party to;                ///< Where it must go. Party::None: to anybody who takes it.
	uint32_t goal = 0;       ///< The station where it wants to get out. 0: cargo that goes to anybody.
	bool home = false;       ///< On the way back.
	uint32_t line = 0;       ///< The line that left it on a platform for the next one.
	uint32_t station = 0;    ///< The first station...
	int32_t x = 0, y = 0;    ///< ...and its place, in millimetres.
	int64_t left = -1;       ///< The tick when it left the first station. -1: it still waits there.
	std::vector<Credit> credits; ///< Shares of vehicles that carried it before. Not paid yet.
	int32_t seen = 0, looks = 0; ///< Of people: how beautiful the way was, see scenic.h. A look is 100 m, and gives 0 to 1000.

	int64_t Credited() const { int64_t sum = 0; for (const Credit &c : this->credits) sum += c.cents; return sum; }
	bool SamePast(const Packet &o) const;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.kind, s.amount, s.from, s.to, s.goal, s.home, s.line, s.station, s.x, s.y, s.left, s.credits); a.Since(12, s.seen); a.Since(12, s.looks); }
};

/** Takes a part of a packet. Amounts and credits together stay exactly the same. */
Packet Split(Packet &packet, int32_t amount);

/** The cargo in a vehicle, or on a platform. The oldest comes first. */
struct Load {
	std::vector<Packet> packets;

	void Add(Packet packet);
	Load Take(Cargo kind, int32_t amount);
	int32_t Amount(Cargo kind) const;
	int32_t Amount() const;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.packets); }
};

int64_t MulDiv(int64_t a, int64_t b, int64_t c);              ///< a * b / c, also when a * b is too large.
int32_t Metres(int32_t x0, int32_t y0, int32_t x1, int32_t y1); ///< In a straight line, from millimetres.
int64_t FairTicks(Cargo kind, int32_t metres);                ///< The longest time that still gives the full price.
int32_t PriceShare(Cargo kind, int32_t metres, int64_t ticks); ///< What is left of the price, in thousandths.
/** For how many metres is paid on a road: a short ride in a bus or a tram counts as a longer one. Not for trains and ships, or a line of 200 m would be the best one in the game. */
int32_t StreetFare(Cargo kind, int32_t metres);
/** What one unit earns, in cents. For the graph of prices too. @param index Rise of prices, in millionths. */
int64_t UnitPay(Cargo kind, int32_t metres, int64_t ticks, int64_t index = 1000000);

} // namespace rv
