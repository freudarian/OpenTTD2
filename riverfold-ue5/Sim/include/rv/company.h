// Riverfold: companies, their books, their value and their performance.
#pragma once
#include "rv/cargo.h"

namespace rv {

/** Rows of the books. New ones only at the end. Together they are exactly the change in the money of the company. */
enum class Row : uint8_t {
	Building, NewVehicles, SoldVehicles,
	RunTrains, RunRoad, RunShips, RunAircraft,
	Stations, Network,
	EarnTrains, EarnRoad, EarnShips, EarnAircraft,
	Transfers,     ///< Shares of trips that another company finished.
	Subsidies, Interest, Loan, Towns, Gifts, Takeovers, Headquarters, Industries, Other,
	COUNT
};
constexpr int ROWS = int(Row::COUNT);
const char *NameOf(Row row);

enum class Fleet : uint8_t { Trains, Road, Ships, Aircraft, COUNT };
constexpr Row EarnRow(Fleet f) { return Row(int(Row::EarnTrains) + int(f)); }
constexpr Row RunRow(Fleet f) { return Row(int(Row::RunTrains) + int(f)); }

/** What a sum was for, so that the player can follow it back. */
struct Reason {
	enum class Type : uint8_t { None, Vehicle, Station, Line, Industry, Town, Company, COUNT } type = Type::None;
	uint32_t id = 0;
	auto operator<=>(const Reason &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.type, s.id); }
};
struct Entry {
	Row row = Row::Other;
	Reason why;
	auto operator<=>(const Entry &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.row, s.why); }
};

struct Year {
	int32_t year = 0;
	int64_t start = 0;                 ///< Money when it began.
	std::array<int64_t, ROWS> rows{};
	std::map<Entry, int64_t> detail;   ///< Only for the last three years.
	int64_t Total() const { int64_t sum = 0; for (int64_t v : this->rows) sum += v; return sum; }
	int64_t Profit() const { return this->Total() - this->rows[int(Row::Loan)] - this->rows[int(Row::Takeovers)]; } ///< Without borrowing and buying companies.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.year, s.start, s.rows, s.detail); }
};

/** For the graphs. */
struct Quarter {
	int64_t income = 0, costs = 0, value = 0;
	int64_t delivered = 0;             ///< Units of all kinds.
	uint64_t kinds = 0;                ///< One bit for each kind of cargo.
	int32_t rating = 0;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.income, s.costs, s.value, s.delivered, s.kinds, s.rating); }
};

/** What the rest of the world knows about a company. The world fills it in when it is asked. */
struct Facts {
	int32_t vehicles = 0, earning = 0; ///< Earning: made a profit in the last year.
	int32_t old_vehicles = 0;          ///< At least two years old.
	int64_t worst = 0;                 ///< Smallest yearly profit of those.
	int32_t losing = 0;                ///< Vehicles that lose money.
	int32_t stations = 0, served = 0;  ///< Parts of stations, and stations where a vehicle came in the last three months.
	int64_t property = 0;              ///< What vehicles and buildings are worth now, in cents.
	int64_t track = 0, road = 0, canal = 0; ///< Metres.
	int32_t signals = 0, airports = 0;
};

/** Performance from 0 to 1,000, in parts. */
struct Rating {
	enum Part { Vehicles, Places, Worst, Steady, Best, Carried, Kinds, Money, SmallLoan, PARTS };
	struct Line { const char *name; int32_t points, most; int64_t have, need; } parts[PARTS];
	int32_t total = 0;
};

struct Headquarters {
	bool built = false;
	int32_t x = 0, y = 0;              ///< Millimetres.
	double turn = 0, z = 0;
	uint8_t size = 0;                  ///< 0 to 4.
	std::array<int64_t, 2> made{};     ///< Parts of people and mail.
	static constexpr double HALF = 13; ///< Half the side of the site.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.built, s.x, s.y, s.turn, s.z, s.size, s.made); }
};

enum class Livery : uint8_t { Steam, Diesel, Electric, Coach, Wagon, Bus, Truck, Tram, Ship, Aircraft, COUNT };
constexpr int COLOURS = 16;            ///< Of the palette. The picture decides how they look.
constexpr int FACE_PARTS = 10;

struct Company {
	uint8_t id = 0;
	std::string name, manager;
	bool named = false;                ///< The player chose the name.
	std::array<uint8_t, 2> colours{};
	std::map<Livery, std::array<uint8_t, 2>> liveries; ///< Only kinds with colours of their own.
	std::array<uint8_t, FACE_PARTS> face{}; ///< One choice out of 256 for each part. The picture takes the remainder.
	int32_t founded = 0;               ///< Day.
	bool computer = false, by_hand = false; ///< By hand: a player has taken it from the computer, which waits until it is left again. See Sandbox::What::Play.
	Headquarters head;

	int64_t cash = 0, loan = 0;
	int32_t debt_months = 0;
	bool for_sale = false;
	std::deque<Year> years;            ///< This year at the back.
	std::deque<Quarter> quarters;      ///< The last whole one at the back.
	Quarter now;
	int64_t delivered_ever = 0;
	bool scenic = false;               ///< Had a line with the full payment for its view.

	void Post(Row row, int64_t cents, Reason why = {});
	template <class S, class A> static void Fields(S &s, A &a)
	{
		a(s.id, s.name, s.manager, s.named, s.colours, s.liveries, s.face, s.founded, s.computer, s.head);
		a(s.cash, s.loan, s.debt_months, s.for_sale, s.years, s.quarters, s.now, s.delivered_ever); a.Since(12, s.scenic); a.Since(18, s.by_hand);
	}
};

int64_t ValueOf(const Company &company, const Facts &facts);
Rating RatingOf(const Company &company, const Facts &facts, int64_t costs_index);
const char *TitleOf(int32_t rating); ///< For the league table.
int64_t NetworkCost(const Facts &facts); ///< For a month, before the rise of costs.
std::string MoneyText(int64_t cents); ///< "1,250,000": only the number.
std::string Dollars(int64_t cents);   ///< "$ 1,250", "- $ 30": for every sentence, because the windows change that into the money of each player (rvui/style.h).

/** Turns a cost for a year into whole cents for each step, without losing a part. */
struct Meter {
	int64_t rest = 0;
	int64_t Run(int64_t cents_a_year, int32_t ticks);
	template <class S, class A> static void Fields(S &s, A &a) { a(s.rest); }
};

} // namespace rv
