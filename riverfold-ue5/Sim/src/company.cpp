// Riverfold: books, value, performance.
#include "rv/company.h"
#include "rv/tuning.h"

namespace rv {

const char *NameOf(Row row)
{
	static const char *names[ROWS + 1] = {
		"Building", "New vehicles", "Sold vehicles", "Running trains", "Running road vehicles", "Running ships", "Running aircraft", "Stations", "Tracks, roads and signals",
		"Income from trains", "Income from road vehicles", "Income from ships", "Income from aircraft", "Shares of transfers", "Subsidies", "Interest", "Loan", "Towns", "Gifts", "Other companies", "Headquarters", "Industries", "Other", ""};
	return names[std::min(int(row), ROWS)];
}

void Company::Post(Row row, int64_t cents, Reason why)
{
	if (cents == 0 || this->years.empty()) return;
	this->cash += cents;
	Year &year = this->years.back();
	year.rows[int(row)] += cents;
	year.detail[{row, why}] += cents;
	if (row != Row::Loan && row != Row::Takeovers) (cents > 0 ? this->now.income : this->now.costs) += cents;
}

int64_t ValueOf(const Company &c, const Facts &facts) { return std::max<int64_t>(facts.property + c.cash - c.loan, 100); }

Rating RatingOf(const Company &c, const Facts &facts, int64_t index)
{
	Rating r;
	/* The last four quarters. */
	int64_t best = 0, weakest = 0, carried = 0;
	uint64_t kinds = 0;
	size_t n = std::min<size_t>(c.quarters.size(), 4);
	for (size_t i = c.quarters.size() - n; i < c.quarters.size(); i++) {
		const Quarter &q = c.quarters[i];
		int64_t profit = q.income + q.costs;
		best = std::max(best, profit);
		weakest = i == c.quarters.size() - n ? profit : std::min(weakest, profit);
		carried += q.delivered;
		kinds |= q.kinds;
	}
	if (n < 4) weakest = std::min<int64_t>(weakest, 0);
	constexpr int64_t MILLION = 100000000;
	auto part = [&](Rating::Part p, const char *name, int32_t most, int64_t have, int64_t need) {
		int32_t points = int32_t(std::clamp<int64_t>(MulDiv(have, most, need), 0, most));
		r.parts[p] = {name, points, most, have, need};
		r.total += points;
	};
	/* A company that does one thing well stays under two thirds. */
	part(Rating::Vehicles, "Vehicles that earn money", 120, facts.earning, 100);
	part(Rating::Places, "Stations that are served", 130, facts.served, 60);
	part(Rating::Worst, "The vehicle that earns the least in a year", 80, facts.old_vehicles ? facts.worst : 0, MulDiv(20000000, index, 1000000));
	part(Rating::Steady, "The weakest quarter of the last year", 90, weakest, MulDiv(5 * MILLION, index, 1000000));
	part(Rating::Best, "The best quarter of the last year", 110, best, MulDiv(12 * MILLION, index, 1000000));
	part(Rating::Carried, "Amount carried in the last year", 220, carried, 40000);
	part(Rating::Kinds, "Kinds of cargo in the last year", 110, std::popcount(kinds), 10);
	part(Rating::Money, "Money in the bank", 80, c.cash, MulDiv(30 * MILLION, index, 1000000));
	/* Without a loan this part is full, once the company earns something. */
	int64_t most_loan = MulDiv(20 * MILLION, index, 1000000);
	part(Rating::SmallLoan, "A small loan", 60, c.delivered_ever > 0 ? std::max<int64_t>(most_loan - c.loan, 0) : 0, most_loan);
	return r;
}

const char *TitleOf(int32_t rating)
{
	static const char *titles[] = {"Handcart Owner", "Lane Runner", "Ferry Hand", "Halt Keeper", "Line Builder", "Junction Master", "Valley Carrier", "River Baron", "Keeper of the Network", "Maker of Riverfold", "Legend of the Rails"};
	return titles[std::clamp(rating, 0, 1000) / 100];
}

int64_t NetworkCost(const Facts &f)
{
	/* A large network costs more for each piece: twice as much at NETWORK_DOUBLE metres. */
	auto cost = [](int64_t amount, int64_t each, int64_t twice) { return amount * each + MulDiv(amount * each, amount, twice); };
	return cost(f.track, tune::TRACK_MONTH, tune::NETWORK_DOUBLE) + cost(f.road, tune::ROAD_MONTH, tune::NETWORK_DOUBLE) + cost(f.canal, tune::CANAL_MONTH, tune::NETWORK_DOUBLE) +
		cost(f.signals, tune::SIGNAL_MONTH, tune::NETWORK_DOUBLE / 100) + cost(f.airports, tune::AIRPORT_MONTH, tune::NETWORK_DOUBLE / 20000);
}

std::string MoneyText(int64_t cents)
{
	std::string digits = std::to_string((cents < 0 ? -cents : cents) / 100), out = cents <= -100 ? "-" : "";
	for (size_t i = 0; i < digits.size(); i++) { if (i > 0 && (digits.size() - i) % 3 == 0) out += ','; out += digits[i]; }
	return out;
}

std::string Dollars(int64_t cents) { return cents < 0 ? "- $ " + MoneyText(-cents) : "$ " + MoneyText(cents); }

int64_t Meter::Run(int64_t cents_a_year, int32_t ticks)
{
	constexpr int64_t YEAR = 365ll * tune::DAY_TICKS;
	int64_t all = this->rest + cents_a_year * ticks;
	this->rest = all % YEAR;
	return all / YEAR;
}

} // namespace rv
