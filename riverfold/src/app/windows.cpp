/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file windows.cpp Windows for the company, the vehicles, the settings and the land. */

#include "ui.h"

#include "sim/town_names.h"

#include <numeric>
#include <random>

namespace rf {

/* ---- Parts of windows. ---- */

bool Game::TextField(const Rect &box, const std::string &id, std::string &value, const std::string &empty, bool secret)
{
	const bool typing = this->field == id;
	this->field_drawn |= typing;
	const bool over = box.Contains(this->input.x, this->input.y);
	this->rects.push_back({box, typing ? wi::Color(70, 52, 30, 255) : over ? BUTTON_HOVER : BUTTON, 5});
	auto hide = [secret](const std::string &text) { return secret ? std::string(text.size(), '*') : text; };
	const std::string shown = typing ? hide(this->field_text) + "|" : value.empty() ? empty : hide(value);
	this->Text(box.x + 9, box.y + box.h / 2 - 9, shown, 16, value.empty() && !typing ? INK_DIM : INK);
	this->buttons.push_back({id, box});
	if (!typing) {
		if (over && this->left_pressed && this->field.empty()) {
			this->field = id;
			this->field_drawn = true;
			this->field_text = value;
		}
		return false;
	}
	this->field_text += this->input.typed;
	if (this->input.IsPressed(wi::input::KEYBOARD_BUTTON_BACKSPACE) && !this->field_text.empty()) {
		/* Take a whole letter away. */
		while (this->field_text.size() > 1 && (this->field_text.back() & 0xC0) == 0x80) this->field_text.pop_back();
		this->field_text.pop_back();
	}
	const bool done = this->input.IsPressed(wi::input::KEYBOARD_BUTTON_ENTER) || (this->left_pressed && !over);
	if (done || this->input.IsPressed(wi::input::KEYBOARD_BUTTON_ESCAPE)) {
		this->field.clear();
		this->input.pressed.clear();
		if (done) value = this->field_text;
		return done;
	}
	return false;
}

/** Names beside each other. @return The chosen one. */
int Game::Tabs(double x, double &y, double width, const std::vector<std::string> &names, int chosen)
{
	const double w = (width - 6 * (names.size() - 1.0)) / names.size();
	for (size_t i = 0; i < names.size(); i++) {
		if (this->Button({x + i * (w + 6), y, w, 30}, names[i], static_cast<int>(i) == chosen)) chosen = static_cast<int>(i);
	}
	y += 42;
	return chosen;
}

/** The 16 colours. @return The one that was clicked, or -1. */
int Game::ColourChoice(double x, double &y, double width, const std::string &name, int chosen)
{
	this->Text(x, y + 4, name, 15, INK_DIM);
	int clicked = -1;
	const double from = x + width - 16 * 20;
	for (int i = 0; i < 16; i++) {
		const Rect box{from + i * 20, y, 18, 24};
		const Colour c = CompanyPaint(static_cast<uint8_t>(i));
		auto part = [](float v) { return static_cast<uint8_t>(std::lround(255 * std::pow(std::clamp(v, 0.0f, 1.0f), 1 / 2.2f))); };
		if (i == chosen) this->rects.push_back({{box.x - 2, box.y - 2, box.w + 4, box.h + 4}, INK, 4});
		this->rects.push_back({box, wi::Color(part(c.r), part(c.g), part(c.b), 255), 3});
		this->buttons.push_back({Format("%s %d", name.c_str(), i), box});
		if (this->left_pressed && box.Contains(this->input.x, this->input.y)) clicked = i;
	}
	y += 32;
	return clicked;
}

/* ---- Settings. ---- */

struct SettingRow {
	SettingID id;
	const char *name;
	const char *help;
	std::vector<const char *> values = {}; ///< Without them it is a number.
	int64_t step = 1;
	const char *unit = "%lld";
};

static const std::vector<SettingRow> &SettingRows(int page)
{
	static const std::vector<const char *> SWITCH = {"Off", "On"};
	static const std::vector<const char *> LEVELS = {"Low", "Medium", "High"};
	static const std::vector<SettingRow> PAGES[] = {
		{
			{SettingID::Interest, "Interest", "On the loan, for each year.", {}, 1, "%lld%%"},
			{SettingID::MaxLoan, "Highest loan", "Before inflation.", {}, 1000000, "\u00A3"},
			{SettingID::Inflation, "Inflation", "Prices rise for 170 years, and income rises more slowly.", SWITCH},
			{SettingID::Recessions, "Recessions", "Now and then there is much less cargo for some months.", SWITCH},
			{SettingID::ConstructionCosts, "Building costs", "Of everything that is built, bought and demolished.", LEVELS},
			{SettingID::RunningCosts, "Running costs", "Of vehicles and networks.", LEVELS},
			{SettingID::CostlyNetworks, "Upkeep grows with the network", "Track, roads and stations cost more to keep the more you have.", SWITCH},
			{SettingID::Subsidies, "Subsidies", "Extra income for the first company that connects two places.", SWITCH},
			{SettingID::SubsidyMultiplier, "Income with a subsidy", "", {"1.5 times", "Double", "Triple", "Four times"}},
			{SettingID::SubsidyYears, "Length of a subsidy", "", {}, 1, "%lld years"},
			{SettingID::FeederShare, "Share for transfers", "Part of the income of a leg that a vehicle gets when it hands cargo over.", {}, 5, "%lld%%"},
			{SettingID::CargoAging, "Cargo loses value", "Per cent of the normal loss for each day on the way.", {}, 10, "%lld%%"},
			{SettingID::Bankruptcy, "Bankruptcy", "Companies with too much debt end.", SWITCH},
			{SettingID::GiveMoney, "Gifts between companies", "", SWITCH},
			{SettingID::InfiniteMoney, "Endless money", "Costs still count, but nothing is ever too expensive.", SWITCH},
			{SettingID::EndYear, "Year of the final score", "The game goes on after it. 0 means never.", {}, 10, "%lld"},
		},
		{
			{SettingID::Breakdowns, "Breakdowns", "", {"None", "Reduced", "Normal"}},
			{SettingID::ServiceWithoutBreakdowns, "Service without breakdowns", "Visit depots even when nothing ever breaks down.", SWITCH},
			{SettingID::NeverExpire, "Old models stay for sale", "", SWITCH},
			{SettingID::MaxTrains, "Most trains", "Of each company.", {}, 50, "%lld"},
			{SettingID::MaxRoadVehicles, "Most buses and trucks", "Of each company.", {}, 50, "%lld"},
			{SettingID::FreightWeight, "Weight of freight", "Makes trains with cargo heavier, so they need more power.", {}, 1, "%lld times"},
			{SettingID::ImprovedLoading, "First come, first loaded", "Vehicles that came first get the cargo first.", SWITCH},
			{SettingID::StationSpread, "Size of stations", "How far the platforms of one station can be apart.", {}, 2, "%lld x 16 m"},
			{SettingID::DriveLeft, "Drive on the left", "It can only change while there are no buses or trucks.", SWITCH},
			{SettingID::CrossCompetitors, "Cross the tracks of others", "Level crossings with roads and tracks of other companies.", SWITCH},
		},
		{
			{SettingID::TownGrowth, "Growth of towns", "", {"Only when paid", "Slow", "Normal", "Fast", "Very fast"}},
			{SettingID::TownStreets, "Towns build streets", "", SWITCH},
			{SettingID::TownCrossings, "Streets may cross tracks", "", SWITCH},
			{SettingID::TownCargo, "Cargo from towns", "Passengers and mail.", {}, 10, "%lld%%"},
			{SettingID::Councils, "Mood of the councils", "How much they put up with.", {"Lenient", "Tolerant", "Hostile", "Permissive"}},
			{SettingID::FoundTowns, "Companies found towns", "", {"No", "Yes", "With any streets"}},
			{SettingID::PlaceHouses, "Companies place houses", "", {"No", "Under construction", "Finished"}},
			{SettingID::Bribes, "Bribes", "", SWITCH},
			{SettingID::ExclusiveRights, "Exclusive rights", "A town can allow only one company.", SWITCH},
			{SettingID::PayForBuildings, "Pay for new buildings", "A company can pay a town to grow.", SWITCH},
			{SettingID::PayForRoadWorks, "Pay for road works", "They close all streets of a town.", SWITCH},
		},
		{
			{SettingID::Economy, "Changes in production", "", {"Halves or doubles", "Many small steps", "Never"}},
			{SettingID::NewIndustries, "New industries open", "", SWITCH},
			{SettingID::RawIndustries, "Fund mines and farms", "May companies build industries that need no supplies?", {"No", "Build", "Search for a place"}},
			{SettingID::SeveralIndustries, "Several of a kind in a town", "", SWITCH},
			{SettingID::OnlyRawIndustries, "Only mines and farms open", "Factories only come when somebody pays.", SWITCH},
			{SettingID::IndustryCargo, "Cargo from industries", "", {}, 10, "%lld%%"},
			{SettingID::TreesSpread, "Woods grow", "Planted woods spread, and felled trees come back.", SWITCH},
			{SettingID::Disasters, "Disasters", "Airships, UFOs and worse.", SWITCH},
		},
	};
	return PAGES[page];
}

void Game::SettingsPanel(double x, double &y, double width)
{
	this->Text(x, y, "Settings of this game", 21, INK);
	y += 36;
	this->settings_page = this->Tabs(x, y, width, {"Economy", "Traffic", "Town rules", "World"}, this->settings_page);
	std::string help = "Put the mouse on a line to read what it does.";
	for (const SettingRow &r : SettingRows(this->settings_page)) {
		const int64_t value = GetSettingValue(this->world->Settings(), r.id);
		if (Rect{x, y, width, 30}.Contains(this->input.x, this->input.y)) help = std::string(r.name) + ". " + r.help;
		int64_t next = value;
		if (r.values.empty()) {
			const bool money = std::string_view(r.unit) == "\u00A3";
			double number = static_cast<double>(value);
			if (this->NumberField(x, y, width, r.name, number, static_cast<double>(r.step), money ? "\u00A3%.0f" : "%.0f")) next = std::llround(number);
			/* Show the unit in the box too. */
			if (!money && this->field != r.name) this->texts[this->texts.size() - 2].text = Format(r.unit, static_cast<long long>(value));
		} else {
			this->Text(x, y + 6, r.name, 15, INK_DIM);
			if (this->Button({x + width - 168, y, 168, 28}, r.values[static_cast<size_t>(value) % r.values.size()], r.values.size() == 2 && value != 0)) next = (value + 1) % static_cast<int64_t>(r.values.size());
			this->buttons.back().label = r.name;
		}
		if (next != value) {
			this->Do(ChangeSetting{r.id, next}, [this](const CommandResult &result) { if (!result.Succeeded()) this->Say(result.error, true); });
		}
		y += 32;
	}
	y += 4;
	this->Paragraph(x, y, width, help, 14, INK_DIM);
}

/* ---- The company. ---- */

/** Short, for tables. */
static std::string ShortMoney(Money money)
{
	const double size = std::abs(static_cast<double>(money));
	if (size >= 1e7) return Format("%s\u00A3%.1fm", money < 0 ? "-" : "", size / 1e6);
	if (size >= 1e4) return Format("%s\u00A3%.0fk", money < 0 ? "-" : "", size / 1e3);
	return FormatMoney(money);
}

void Game::FinancePage(double x, double &y, double width)
{
	const Company &c = this->world->GetCompany(this->me);
	static const char *const NAMES[] = {"Construction", "Vehicles", "Running costs", "Maintenance", "Income from cargo", "Interest", "Buildings", "Other"};
	const double step = 96, last = x + width;
	const int year = this->world->Today().year;
	for (int i = 0; i < 3; i++) this->Text(last - (i + 1) * step, y, Format("%d", year - i), 15, INK_DIM, wi::font::WIFALIGN_RIGHT);
	this->Text(last, y, std::string("Always"), 15, INK_DIM, wi::font::WIFALIGN_RIGHT);
	y += 24;
	std::array<Money, 4> sums{};
	auto line = [&](const char *name, const std::array<Money, 4> &values, wi::Color colour) {
		this->Text(x, y, name, 15, colour);
		for (int i = 0; i < 4; i++) this->Text(i == 3 ? last : last - (i + 1) * step, y, ShortMoney(values[i]), 15, values[i] < 0 ? INK_BAD : values[i] > 0 ? INK_GOOD : INK_DIM, wi::font::WIFALIGN_RIGHT);
		y += 23;
	};
	for (size_t k = 0; k < static_cast<size_t>(LedgerKind::End); k++) {
		std::array<Money, 4> values{c.years[0][k], c.years[1][k], c.years[2][k], c.totals[k]};
		for (int i = 0; i < 4; i++) sums[i] += values[i];
		line(NAMES[k], values, INK_DIM);
	}
	this->rects.push_back({{x, y, width, 1}, INK_DIM, 0});
	y += 6;
	line("Total", sums, INK);
	y += 8;
	auto row = [&](const char *name, Money value, int size) {
		this->Text(x, y, name, size, INK_DIM);
		this->Text(last, y, FormatMoney(value), size, value < 0 ? INK_BAD : INK, wi::font::WIFALIGN_RIGHT);
		y += size + 8;
	};
	row("Loan", c.loan, 16);
	row("Balance", c.money, 19);
	if (this->Button({x, y, 120, 32}, "Borrow", false, c.loan < this->world->MostToBorrow())) this->Do(BorrowMoney{}, "The bank lends you money.");
	if (this->Button({x + 128, y, 120, 32}, "Repay", false, c.loan > 0)) this->Do(RepayMoney{}, "Part of the loan is paid back.");
	this->Text(last, y + 8, Format("%.1f%% interest, up to %s", static_cast<double>(this->world->Settings().interest), ShortMoney(this->world->MostToBorrow()).c_str()), 14, INK_DIM, wi::font::WIFALIGN_RIGHT);
	y += 44;
	this->Text(x, y, std::string("Deliveries"), 17, INK);
	y += 27;
	if (c.deliveries.empty()) this->Paragraph(x, y, width, "Nothing has been delivered yet.", 15, INK_DIM);
	for (size_t i = 0; i < std::min<size_t>(8, c.deliveries.size()); i++) {
		const Delivery &d = c.deliveries[c.deliveries.size() - 1 - i];
		this->Text(x, y, Format("%s   %s, %u m", DateText(d.tick).c_str(), CargoText(d.cargo, d.amount).c_str(), d.metres), 15, INK_DIM);
		this->Text(last, y, FormatMoney(d.income), 15, INK_GOOD, wi::font::WIFALIGN_RIGHT);
		y += 22;
	}
}

std::string Game::DateText(uint64_t tick) const
{
	static const char *const MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
	const Date d = DateOf(tick, this->world->Settings().start_year);
	return Format("%d %s %d", d.day, MONTHS[d.month - 1], d.year);
}

void Game::GraphPage(double x, double &y, double width)
{
	static const char *const NAMES[] = {"Profit", "Income", "Cargo", "Performance", "Value"};
	static const char *const TITLES[] = {"Profit of each quarter", "Income of each quarter", "Cargo delivered in each quarter", "Performance, up to 1000", "Value of the company"};
	for (int i = 0; i < 5; i++) {
		const double w = (width - 24) / 5;
		if (this->Button({x + i * (w + 6), y, w, 28}, NAMES[i], this->graph == i)) this->graph = i;
	}
	y += 40;
	const Company &c = this->world->GetCompany(this->me);
	/* Oldest first, and the quarter that is not over yet at the end. */
	std::vector<double> values;
	auto value = [&](const Quarter &q) -> double {
		switch (this->graph) {
			case 0: return static_cast<double>(q.income + q.expenses);
			case 1: return static_cast<double>(q.income);
			case 2: { double sum = 0; for (size_t i = 0; i < CARGO_TYPES; i++) sum += q.delivered[static_cast<CargoType>(i)]; return sum; }
			case 3: return q.performance;
			default: return static_cast<double>(q.value);
		}
	};
	for (size_t i = c.quarters.size(); i-- > 0;) values.push_back(value(c.quarters[i]));
	/* The last two are only known when the quarter ends. */
	if (this->graph < 3) values.push_back(value(c.quarter));
	this->Text(x, y, TITLES[this->graph], 16, INK);
	y += 26;
	const double tall = 210;
	const Rect box{x, y, width, tall};
	this->rects.push_back({box, wi::Color(8, 12, 13, 160), 4});
	y += tall;
	if (values.empty()) {
		this->Text(x + width / 2, box.y + tall / 2, "This starts when the first quarter is over.", 15, INK_DIM, wi::font::WIFALIGN_CENTER);
	} else {
		double low = 0, high = 1;
		for (double v : values) {
			low = std::min(low, v);
			high = std::max(high, v);
		}
		const double inner = tall - 44, zero = box.y + 24 + inner * high / (high - low), slot = (width - 16) / static_cast<double>(rules::MAX_QUARTERS + 1);
		auto text = [&](double v) { return this->graph == 2 || this->graph == 3 ? Format("%.0f", v) : ShortMoney(static_cast<Money>(v)); };
		this->rects.push_back({{x + 8, zero, width - 16, 1}, INK_DIM, 0});
		this->Text(x + 8, box.y + 4, "Most: " + text(*std::max_element(values.begin(), values.end())), 13, INK_DIM);
		std::string shown = "Last: " + text(values.back());
		for (size_t i = 0; i < values.size(); i++) {
			const double left = x + 8 + (rules::MAX_QUARTERS + 1 - values.size() + i) * slot, h = inner * std::abs(values[i]) / (high - low);
			const bool over = Rect{left, box.y, slot, tall}.Contains(this->input.x, this->input.y);
			this->rects.push_back({{left + 1, values[i] >= 0 ? zero - h : zero, slot - 2, std::max(1.0, h)}, over ? BUTTON_ACTIVE : values[i] < 0 ? INK_BAD : INK_GOOD, 2});
			if (over) {
				const uint64_t back = (values.size() - 1 - i + (this->graph < 3 ? 0 : 1)) * 3 * uint64_t{calendar::MONTH};
				const Date d = DateOf(this->world->TickCount() >= back ? this->world->TickCount() - back : 0, this->world->Settings().start_year);
				shown = Format("Quarter %d of %d: ", (d.month - 1) / 3 + 1, d.year) + text(values[i]);
			}
		}
		this->Text(x + width - 8, box.y + 4, shown, 13, INK, wi::font::WIFALIGN_RIGHT);
	}
	y += 14;

	/* What cargo pays, as the graph of payment rates in OpenTTD. */
	this->Text(x, y, std::string("Pay for 100 units over 2 km"), 16, INK);
	this->Text(x + width - 150, y + 2, std::string("in 1 minute"), 13, INK_DIM, wi::font::WIFALIGN_RIGHT);
	this->Text(x + width, y + 2, std::string("in 5 minutes"), 13, INK_DIM, wi::font::WIFALIGN_RIGHT);
	y += 25;
	const Climate climate = this->world->GetLand().Settings() != nullptr ? this->world->GetLand().Settings()->climate : Climate::Temperate;
	std::set<CargoType> cargoes{CargoType::Passengers, CargoType::Mail};
	for (const Industry &i : this->world->Industries()) {
		if (!i.closed) for (const IndustryStore &s : i.outputs) cargoes.insert(s.cargo);
	}
	for (CargoType cargo : cargoes) {
		this->Text(x, y, GetCargoSpec(cargo).name, 15, INK_DIM);
		for (int k = 0; k < 2; k++) {
			const Money pay = DeliveryIncome(cargo, 100, 2000, static_cast<uint32_t>((k == 0 ? 60 : 300) * TICKS_PER_SECOND / scale::CARGO_AGING_TICKS), climate);
			this->Text(x + width - (k == 0 ? 150 : 0), y, FormatMoney(pay), 15, INK, wi::font::WIFALIGN_RIGHT);
		}
		y += 21;
	}
	y += 6;
}

void Game::PerformancePage(double x, double &y, double width)
{
	const Score score = this->world->GetScore(this->me);
	for (size_t i = 0; i < SCORE_KINDS; i++) {
		const ScoreKind kind = static_cast<ScoreKind>(i);
		const ScoreSpec &spec = GetScoreSpec(kind);
		const bool money = kind == ScoreKind::LowestProfit || kind == ScoreKind::LowestIncome || kind == ScoreKind::HighestIncome || kind == ScoreKind::Money || kind == ScoreKind::Loan;
		auto text = [money](int64_t v) { return money ? ShortMoney(v) : Format("%lld", static_cast<long long>(v)); };
		this->Text(x, y, spec.name, 15, INK_DIM);
		this->Text(x + width, y, Format("%u of %u points", score.Points(kind), spec.points), 15, INK, wi::font::WIFALIGN_RIGHT);
		y += 21;
		this->rects.push_back({{x, y, width - 170, 10}, wi::Color(8, 12, 13, 180), 3});
		const double part = spec.points == 0 ? 0 : static_cast<double>(score.Points(kind)) / spec.points;
		if (part > 0) this->rects.push_back({{x, y, (width - 170) * part, 10}, part >= 1 ? INK_GOOD : BUTTON_ACTIVE, 3});
		this->Text(x + width, y - 3, text(score.amounts[i]) + " of " + text(spec.needed), 13, INK_DIM, wi::font::WIFALIGN_RIGHT);
		y += 20;
	}
	y += 4;
	this->Text(x, y, Format("Total: %u of 1000. History would call you: %s.", score.total, PerformanceTitle(score.total)), 16, INK);
	y += 30;
	/* The other companies, best first. */
	int place = 1;
	for (CompanyID id : this->world->Ranking()) {
		const Company &c = this->world->GetCompany(id);
		this->Text(x, y, Format("%d. %s", place++, c.name.c_str()), 15, id == this->me ? INK : INK_DIM);
		this->Text(x + width, y, c.quarters.empty() ? std::string("new") : Format("%u points", c.quarters[0].performance), 15, INK_DIM, wi::font::WIFALIGN_RIGHT);
		y += 22;
	}
}

void Game::SubsidyPage(double x, double &y, double width)
{
	if (!this->world->Settings().subsidies) this->Paragraph(x, y, width, "Subsidies are switched off in the settings.", 15, INK_DIM);
	for (bool won : {false, true}) {
		this->Text(x, y, won ? "Running subsidies" : "Offers for the first company to connect", 17, INK);
		y += 26;
		bool any = false;
		for (const Subsidy &s : this->world->Subsidies()) {
			if ((s.company != 0) != won) continue;
			any = true;
			const double top = y;
			std::string text = std::string(GetCargoSpec(s.cargo).name) + " from " + this->world->PlaceName(s.from) + " to " + this->world->PlaceName(s.to);
			if (won) text += ", by " + this->world->GetCompany(s.company).name;
			this->Paragraph(x + 6, y, width - 120, text, 15, INK);
			this->Text(x + width, top, Format("%u months", s.months), 15, INK_DIM, wi::font::WIFALIGN_RIGHT);
			if (this->left_pressed && Rect{x, top, width, y - top}.Contains(this->input.x, this->input.y)) this->LookAt(this->world->PlaceOf(s.from), 700);
		}
		if (!any) this->Paragraph(x + 6, y, width - 6, "None at this moment.", 15, INK_DIM);
		y += 8;
	}
}

void Game::CompanyPage(double x, double &y, double width)
{
	const Company c = this->world->GetCompany(this->me);
	auto name = [&](const char *label, const char *id, std::string value, auto command) {
		this->Text(x, y + 6, label, 15, INK_DIM);
		if (this->TextField({x + 130, y, width - 130, 30}, id, value, "Click to write a name")) this->Do(command(value), "The name is changed.");
		y += 38;
	};
	name("Company", "Name of the company", c.name, [](const std::string &v) { return RenameCompany{v}; });
	name("Manager", "Name of the manager", c.president, [](const std::string &v) { return RenamePresident{v}; });
	if (const int colour = this->ColourChoice(x, y, width, "First colour", c.colour); colour >= 0) this->Do(SetCompanyColour{static_cast<uint8_t>(colour)}, "New paint for all vehicles.");
	if (const int colour = this->ColourChoice(x, y, width, "Second colour", c.second_colour); colour >= 0) this->Do(SetCompanyColour{static_cast<uint8_t>(colour), true}, "New paint for all vehicles.");
	y += 6;

	/* Some kinds of vehicles can look different. */
	static const char *const SCHEMES[] = {"Steam locomotives", "Diesel locomotives", "Electric locomotives", "Coaches behind steam", "Coaches behind diesel", "Electric coaches", "Freight wagons", "Buses", "Trucks"};
	this->Text(x, y + 6, "Paint for", 15, INK_DIM);
	if (this->Button({x + 130, y, 30, 28}, "<")) this->paint_scheme = (this->paint_scheme + 8) % 9;
	this->Text(x + 165 + (width - 290) / 2, y + 14, SCHEMES[this->paint_scheme], 15, INK, wi::font::WIFALIGN_CENTER);
	if (this->Button({x + width - 120, y, 30, 28}, ">")) this->paint_scheme = (this->paint_scheme + 1) % 9;
	const PaintScheme scheme = static_cast<PaintScheme>(this->paint_scheme);
	Paint paint = c.paint[static_cast<size_t>(this->paint_scheme)];
	if (this->Button({x + width - 84, y, 84, 28}, "As all", paint.colour == Paint::FOLLOW)) this->Do(SetPaint{scheme, {}});
	y += 36;
	if (const int colour = this->ColourChoice(x, y, width, "Its colour", paint.colour); colour >= 0) {
		paint.colour = static_cast<uint8_t>(colour);
		this->Do(SetPaint{scheme, paint});
	}
	y += 8;
	auto row = [&](const char *label, const std::string &value) {
		this->Text(x, y, label, 15, INK_DIM);
		this->Text(x + width, y, value, 15, INK, wi::font::WIFALIGN_RIGHT);
		y += 22;
	};
	uint32_t trains = 0, road = 0, stations = 0;
	for (const auto &[id, t] : this->world->Trains()) trains += t.owner == this->me && !t.test;
	for (const auto &[id, v] : this->world->RoadVehicles()) road += v.owner == this->me;
	for (const auto &[id, f] : this->world->Facilities()) stations += f.owner == this->me && f.IsStation();
	row("Founded", this->DateText(c.founded));
	row("Vehicles", Format("%u trains, %u buses and trucks", trains, road));
	row("Stations and stops", Format("%u", stations));
	row("Value of the company", FormatMoney(this->world->CompanyValue(this->me)));
	const NetworkCosts net = this->world->GetNetworkCosts(this->me);
	if (net.Total() != 0) row("Upkeep of the network", FormatMoney(net.Total()) + " a month");
	y += 8;
	const bool built = c.headquarters != INVALID_ID;
	const double b = (width - 8) / 2;
	if (this->Button({x, y, b, 32}, built ? "Move the headquarters" : "Build a headquarters", this->tool == Tool::Headquarters)) this->tool = Tool::Headquarters;
	if (this->Button({x + b + 8, y, b, 32}, "Look at the headquarters", false, built)) this->LookAt(this->world->Buildings()[c.headquarters].pos, 160);
	y += 40;
	this->Paragraph(x, y, width, built ? "It grows when the company does well." : "The first time is free. The building grows when the company does well.", 14, INK_DIM);

	/* The others: sell-offs and offers. */
	for (CompanyID id = 1; id <= this->world->Companies().size(); id++) {
		const Company &other = this->world->GetCompany(id);
		if (id == this->me || other.gone) continue;
		this->Text(x, y + 6, other.name, 15, INK);
		const bool offered = other.offered_to == this->me, buy = offered || other.computer;
		if (buy && this->Button({x + width - 210, y, 210, 28}, "Buy for " + ShortMoney(offered ? other.sale_value : this->world->TakeoverPrice(id)))) this->Do(BuyCompany{id, !offered}, "Bought for");
		y += 34;
	}
}

void Game::CompanyPanel(double x, double &y, double width)
{
	this->Text(x, y, this->world->GetCompany(this->me).name, 21, INK);
	y += 36;
	this->company_page = this->Tabs(x, y, width, {"Money", "Graphs", "Score", "Subsidies", "Owner"}, this->company_page);
	switch (this->company_page) {
		case 0: this->FinancePage(x, y, width); break;
		case 1: this->GraphPage(x, y, width); break;
		case 2: this->PerformancePage(x, y, width); break;
		case 3: this->SubsidyPage(x, y, width); break;
		default: this->CompanyPage(x, y, width); break;
	}
}

/* ---- Vehicles. ---- */

void Game::VehicleList(double x, double &y, double width)
{
	this->Text(x, y, "Vehicles", 21, INK);
	y += 36;
	this->vehicle_kind = this->Tabs(x, y, width, {"All", "Trains", "Buses", "Trucks", "Trams"}, this->vehicle_kind);

	/* Groups. */
	std::vector<uint32_t> groups{0};
	for (const auto &[id, g] : this->world->Groups()) if (g.owner == this->me) groups.push_back(id);
	size_t at = static_cast<size_t>(std::find(groups.begin(), groups.end(), this->shown_group) - groups.begin()) % groups.size();
	if (this->Button({x, y, 30, 30}, "<")) at = (at + groups.size() - 1) % groups.size();
	this->buttons.back().label = "Group before";
	if (this->Button({x + width - 146, y, 30, 30}, ">")) at = (at + 1) % groups.size();
	this->buttons.back().label = "Group next";
	this->shown_group = groups[at];
	if (this->shown_group == 0) {
		this->Text(x + 36 + (width - 188) / 2, y + 15, "All groups", 16, INK, wi::font::WIFALIGN_CENTER);
	} else {
		TrainGroup to = this->world->Groups().at(this->shown_group);
		if (this->TextField({x + 36, y, width - 188, 30}, "Name of the group", to.name)) this->Do(ChangeGroup{this->shown_group, to}, "The name is changed.");
	}
	if (this->Button({x + width - 110, y, 110, 30}, "New group")) {
		this->Do(CreateGroup{}, [this](const CommandResult &result) { if (result.Succeeded()) this->shown_group = result.id; });
	}
	y += 38;
	if (this->shown_group != 0 && this->world->Groups().contains(this->shown_group)) {
		TrainGroup to = this->world->Groups().at(this->shown_group);
		if (const int colour = this->ColourChoice(x, y, width, "Colour", to.colour); colour >= 0) {
			to.colour = to.colour == colour ? TrainGroup::NO_COLOUR : static_cast<uint8_t>(colour);
			this->Do(ChangeGroup{this->shown_group, to});
		}
		const double b = (width - 12) / 3;
		if (this->Button({x, y, b, 30}, "Start all")) this->Do(RunVehiclesIn{this->shown_group, true}, "They are on their way.");
		if (this->Button({x + b + 6, y, b, 30}, "Stop all")) this->Do(RunVehiclesIn{this->shown_group, false}, "They stop.");
		if (this->Button({x + 2 * (b + 6), y, b, 30}, "Delete group")) {
			this->Do(DeleteGroup{this->shown_group});
			this->shown_group = 0;
		}
		y += 38;
	}

	struct Row { TrainID id; const Carrier *carrier; Money profit; };
	std::vector<Row> rows;
	for (const auto &[id, t] : std::as_const(*this->world).Carriers()) {
		const auto road = this->world->RoadVehicles().find(id);
		const int kind = road == this->world->RoadVehicles().end() ? 1 : road->second.IsTram() ? 4 : road->second.IsBus() ? 2 : 3;
		if (t->owner != this->me || (this->vehicle_kind != 0 && kind != this->vehicle_kind)) continue;
		if (this->shown_group != 0 && !this->world->IsInGroup(t->group, this->shown_group)) continue;
		rows.push_back({id, t, this->world->ProfitThisYear(id)});
	}
	static const char *const SORTS[] = {"Name", "Profit this year", "Profit last year", "Age", "Reliability"};
	this->Text(x, y + 5, Format("%u vehicles, sorted by", static_cast<uint32_t>(rows.size())), 15, INK_DIM);
	if (this->Button({x + width - 170, y, 170, 28}, SORTS[this->vehicle_sort])) this->vehicle_sort = (this->vehicle_sort + 1) % 5;
	this->buttons.back().label = "Sort vehicles";
	y += 38;
	std::stable_sort(rows.begin(), rows.end(), [&](const Row &a, const Row &b) {
		switch (this->vehicle_sort) {
			case 1: return a.profit > b.profit;
			case 2: return this->world->GetTrainResult(a.id).last_year > this->world->GetTrainResult(b.id).last_year;
			case 3: return a.carrier->built < b.carrier->built;
			case 4: return a.carrier->vehicles[0].life.reliability < b.carrier->vehicles[0].life.reliability;
			default: return a.carrier->name.size() != b.carrier->name.size() ? a.carrier->name.size() < b.carrier->name.size() : a.carrier->name < b.carrier->name;
		}
	});
	constexpr size_t ROWS = 11;
	const size_t pages = std::max<size_t>(1, (rows.size() + ROWS - 1) / ROWS);
	this->vehicle_page = std::min(this->vehicle_page, pages - 1);
	if (rows.empty()) this->Paragraph(x, y, width, "There are no vehicles here. Buy them in a depot, and choose a group in their window.", 15, INK_DIM);
	for (size_t i = this->vehicle_page * ROWS; i < std::min(rows.size(), (this->vehicle_page + 1) * ROWS); i++) {
		const Row &r = rows[i];
		const Rect line{x, y - 3, width, 42};
		if (line.Contains(this->input.x, this->input.y)) {
			this->rects.push_back({line, BUTTON_HOVER, 4});
			if (this->left_pressed) {
				const bool on_road = this->world->RoadVehicles().contains(r.id);
				this->OpenLink({on_road ? NewsLinkKind::RoadVehicle : NewsLinkKind::Train, r.id, {}});
			}
		}
		const bool bad = r.carrier->status == TrainStatus::NoRoute || r.carrier->status == TrainStatus::NoOrders || r.carrier->status == TrainStatus::Wrecked;
		this->Text(x + 6, y, r.carrier->name, 16, bad ? INK_BAD : INK);
		this->Text(x + 6, y + 20, r.carrier->CargoText(), 13, INK_DIM);
		this->Text(x + width - 6, y, FormatMoney(r.profit) + " this year", 15, r.profit < 0 ? INK_BAD : INK_GOOD, wi::font::WIFALIGN_RIGHT);
		this->Text(x + width - 6, y + 20, FormatMoney(this->world->GetTrainResult(r.id).last_year) + " last year", 13, INK_DIM, wi::font::WIFALIGN_RIGHT);
		y += 46;
	}
	if (pages > 1) {
		if (this->Button({x, y, 90, 30}, "Back", false, this->vehicle_page > 0)) this->vehicle_page--;
		this->Text(x + width / 2, y + 15, Format("%d of %d", static_cast<int>(this->vehicle_page + 1), static_cast<int>(pages)), 15, INK_DIM, wi::font::WIFALIGN_CENTER);
		if (this->Button({x + width - 90, y, 90, 30}, "More", false, this->vehicle_page + 1 < pages)) this->vehicle_page++;
		y += 38;
	}
}

/** Name, group, service and age of one vehicle. */
void Game::VehicleDetails(TrainID id, double x, double &y, double width)
{
	const Carrier t = *this->world->GetCarrier(id);
	std::string name = t.name;
	this->Text(x, y + 6, "Name", 15, INK_DIM);
	if (this->TextField({x + 90, y, width - 90, 30}, "Name of the vehicle", name)) this->Do(RenameTrain{id, name}, "The name is changed.");
	y += 38;

	std::vector<uint32_t> groups{0};
	for (const auto &[number, g] : this->world->Groups()) if (g.owner == this->me) groups.push_back(number);
	const size_t at = static_cast<size_t>(std::find(groups.begin(), groups.end(), t.group) - groups.begin()) % groups.size();
	size_t next = at;
	this->Text(x, y + 6, "Group", 15, INK_DIM);
	if (this->Button({x + 90, y, 30, 28}, "<")) next = (at + groups.size() - 1) % groups.size();
	this->Text(x + 90 + (width - 200) / 2, y + 14, t.group == 0 ? std::string("None") : this->world->Groups().at(t.group).name, 15, INK, wi::font::WIFALIGN_CENTER);
	if (this->Button({x + width - 110, y, 30, 28}, ">")) next = (at + 1) % groups.size();
	if (next != at) this->Do(AddToGroup{id, groups[next]});
	if (this->Button({x + width - 74, y, 74, 28}, "New")) this->Do(AddToGroup{id, NEW_GROUP}, "It has a new group.");
	this->buttons.back().label = "New group for this vehicle";
	y += 38;

	const bool by_percent = t.life.service_percent != 0;
	if (this->Button({x, y, (width - 6) / 2, 28}, "Service after a time", !by_percent) && by_percent) this->Do(SetServiceDays{id, 150});
	if (this->Button({x + (width + 6) / 2, y, (width - 6) / 2, 28}, "By its reliability", by_percent) && !by_percent) this->Do(SetServiceDays{id, 20, true, true});
	y += 34;
	double days = by_percent ? t.life.service_percent : t.life.service_days;
	if (by_percent) {
		if (this->NumberField(x, y, width, "Service after losing", days, 5, "%.0f%%")) this->Do(SetServiceDays{id, static_cast<uint32_t>(std::clamp(std::round(days), 5.0, 90.0)), true, true}, "It goes to a depot when it needs one.");
	} else if (this->NumberField(x, y, width, "Service, days", days, 10, "%.0f")) {
		days = std::round(days);
		this->Do(SetServiceDays{id, static_cast<uint32_t>(days < 5 ? 0 : std::min(days, 800.0))}, "It goes to a depot that often.");
	}
	y += 36;
	auto row = [&](const char *label, const std::string &value, wi::Color colour = INK) {
		this->Text(x, y, label, 15, INK_DIM);
		this->Text(x + width, y, value, 15, colour, wi::font::WIFALIGN_RIGHT);
		y += 22;
	};
	const int reliability = t.vehicles[0].life.reliability * 100 / 65536;
	row("Reliability", Format("%d%%", reliability), reliability < 40 ? INK_BAD : INK);
	row("Breakdowns since the service", Format("%u", t.life.breakdowns));
	row("Age", Format("%u years", static_cast<uint32_t>((this->world->TickCount() - t.built) / calendar::YEAR)));
	row("Value", FormatMoney(t.value));
	row("Profit this year", FormatMoney(this->world->ProfitThisYear(id)));
	row("Profit last year", FormatMoney(this->world->GetTrainResult(id).last_year));
	y += 6;
	if (const Train *train = this->world->GetTrain(id); train != nullptr) {
		if (this->Button({x, y, width, 30}, "Pass the next red signal", train->pass_red)) this->Do(PassRedSignal{id, !train->pass_red}, "It goes on carefully at the next red signal.");
		y += 38;
		this->Text(x, y, Format("%u vehicles, %.0f m", static_cast<uint32_t>(t.vehicles.size()), t.Length()), 15, INK_DIM);
		y += 22;
		const bool in_depot = this->InDepot(id);
		for (size_t i = 0; i < std::min<size_t>(t.vehicles.size(), 9); i++) {
			const Vehicle &v = t.vehicles[i];
			this->Text(x + 6, y + 4, this->world->ModelName(v.kind), 14, INK);
			this->Text(x + width - (in_depot ? 70 : 0), y + 4, GetVehicleSpec(v.kind).capacity == 0 ? std::string() : CargoText(GetVehicleSpec(v.kind).cargo, v.Amount()), 14, INK_DIM, wi::font::WIFALIGN_RIGHT);
			if (in_depot && t.vehicles.size() > 1) {
				if (i > 0 && this->Button({x + width - 62, y, 28, 24}, "^")) this->Do(MoveVehicle{id, static_cast<uint32_t>(i), static_cast<uint32_t>(i - 1)});
				if (this->Button({x + width - 28, y, 28, 24}, "x")) {
					this->Do(SellVehicle{id, static_cast<uint32_t>(i)}, "Sold for");
					return;
				}
			}
			y += 26;
		}
		if (in_depot) {
			y += 4;
			this->ModelChooser("wagon", this->wagon_model, this->ModelsForSale(false), x, y, width);
			if (this->Button({x, y, width, 30}, "Add this wagon for " + FormatMoney(this->world->ModelPrice(this->wagon_model)))) this->Do(BuyVehicles{id, this->wagon_model, 1}, "Bought for");
			y += 38;
		}
	}
}

/** Waiting and travel times for each order, in seconds. */
void Game::TimetablePage(TrainID id, double x, double &y, double width)
{
	const Carrier t = *this->world->GetCarrier(id);
	if (t.orders.empty()) {
		this->Paragraph(x, y, width, "Give orders first. Then you can plan how long each part takes.", 15, INK_DIM);
		return;
	}
	auto seconds = [](uint32_t ticks) { return static_cast<double>(ticks) / TICKS_PER_SECOND; };
	for (size_t i = 0; i < std::min<size_t>(t.orders.size(), 7); i++) {
		const Order &o = t.orders[i];
		if (o.kind == OrderKind::Conditional) continue;
		this->Text(x, y, Format("%u. ", static_cast<uint32_t>(i + 1)) + OrderText(*this->world, o), 15, i == t.current_order ? INK_GOOD : INK);
		y += 22;
		const uint32_t number = static_cast<uint32_t>(i);
		double travel = seconds(o.TimetabledTravel());
		if (this->NumberField(x + 10, y, width - 10, Format("%u. Way there, s", number + 1), travel, 5, "%.0f")) this->Do(SetTimetable{id, number, TimetableField::Travel, static_cast<uint32_t>(std::max(0.0, travel) * TICKS_PER_SECOND), travel > 0}, "The timetable is changed.");
		y += 31;
		if (o.kind == OrderKind::Station && !o.via) {
			double wait = seconds(o.TimetabledWait());
			if (this->NumberField(x + 10, y, width - 10, Format("%u. Stay, s", number + 1), wait, 5, "%.0f")) this->Do(SetTimetable{id, number, TimetableField::Wait, static_cast<uint32_t>(std::max(0.0, wait) * TICKS_PER_SECOND), wait > 0}, "The timetable is changed.");
			y += 31;
		}
	}
	y += 4;
	const uint32_t round = TimetableLength(t.orders);
	this->Text(x, y, round == 0 ? std::string("Some times are missing.") : Format("One round takes %.0f seconds.", seconds(round)), 15, INK_DIM);
	y += 22;
	const double late = static_cast<double>(t.clock.late) / TICKS_PER_SECOND;
	if (t.clock.start != 0 && !t.clock.started) {
		this->Text(x, y, "Starts on " + this->DateText(t.clock.start), 15, INK_DIM);
	} else {
		this->Text(x, y, std::abs(late) < 1 ? std::string("On time") : Format(late > 0 ? "%.0f seconds late" : "%.0f seconds early", std::abs(late)), 15, late >= 1 ? INK_BAD : INK_GOOD);
	}
	y += 28;
	const double b = (width - 8) / 2;
	if (this->Button({x, y, b, 30}, t.clock.measuring ? "Measuring" : "Measure a round", t.clock.measuring)) this->Do(MeasureTimetable{id, !t.clock.measuring}, "The next round fills in the times.");
	if (this->Button({x + b + 8, y, b, 30}, "Forget the delay", false, t.clock.late != 0)) this->Do(ForgetLateness{id}, "It is on time again.");
	y += 36;
	if (this->Button({x, y, b, 30}, "Start tomorrow", false, round != 0)) this->Do(StartTimetable{id, this->world->TickCount() + calendar::DAY}, "The timetable starts tomorrow.");
	if (this->Button({x + b + 8, y, b, 30}, "Spread all evenly", false, round != 0 && t.sharing != 0)) this->Do(StartTimetable{id, this->world->TickCount() + calendar::DAY, true}, "All with these orders start one after the other.");
	y += 40;
}

/* ---- The land. ---- */

std::vector<IndustryKind> Game::IndustriesToBuild() const
{
	std::vector<IndustryKind> kinds;
	for (size_t i = 0; i < static_cast<size_t>(IndustryKind::End); i++) {
		const IndustryKind kind = static_cast<IndustryKind>(i);
		if (!IsIndustryAvailable(*this->world, kind)) continue;
		if (GetIndustrySpec(kind).IsRaw() && this->world->Settings().raw_industries == RawIndustryFunding::No) continue;
		kinds.push_back(kind);
	}
	return kinds;
}

/** Tools that are not in the bar. */
void Game::LandPanel(double x, double &y, double width)
{
	this->Text(x, y, "Land and buildings", 21, INK);
	y += 36;
	const bool creative = this->world->Mode() == GameMode::Creative;
	struct Entry { Tool tool; const char *name; Icon icon; bool allowed; };
	const Entry ENTRIES[] = {
		{Tool::Trees, "Plant trees", Icon::Trees, true}, {Tool::BuyLand, "Buy land", Icon::BuyLand, true}, {Tool::Sign, "Place a sign", Icon::Sign, true},
		{Tool::Headquarters, "Headquarters", Icon::Headquarters, true}, {Tool::Industry, "Build an industry", Icon::Industry, true},
		{Tool::Town, "Found a town", Icon::Towns, creative || this->world->Settings().found_towns != TownFounding::No},
		{Tool::House, "Place a house", Icon::House, creative || this->world->Settings().place_houses != HousePlacing::No},
	};
	const double b = (width - 6 * 6) / 7;
	for (size_t i = 0; i < std::size(ENTRIES); i++) {
		const Entry &e = ENTRIES[i];
		if (this->IconButton({x + i * (b + 6), y, b, 48}, e.icon, e.allowed ? e.name : std::string(e.name) + ". Allow this in the settings first", this->tool == e.tool, e.allowed)) this->tool = this->tool == e.tool ? Tool::Select : e.tool;
	}
	y += 60;
	switch (this->tool) {
		case Tool::Trees: {
			static const char *const KINDS[] = {"Willow", "Broadleaf", "Poplar", "Pine", "Spruce", "Palm", "Rainforest", "Cactus", "Fruit", "Rubber", "Sugar stick", "Lollipop", "Candyfloss"};
			const Climate climate = this->world->GetLand().Settings() != nullptr ? this->world->GetLand().Settings()->climate : Climate::Temperate;
			std::vector<uint8_t> kinds{255};
			for (uint8_t k = 0; k < LAND_TREE_KINDS; k++) {
				const bool fits = climate == Climate::Toyland ? k >= 10 : climate == Climate::Arctic ? k >= 1 && k <= 4 : climate == Climate::Tropic ? k >= 5 && k < 10 : k < 5;
				if (fits) kinds.push_back(k);
			}
			for (size_t i = 0; i < kinds.size(); i++) {
				const double w = (width - 12) / 3;
				if (this->Button({x + (i % 3) * (w + 6), y + static_cast<double>(i / 3) * 34, w, 28}, kinds[i] == 255 ? "What fits here" : KINDS[kinds[i]], this->tree_kind == kinds[i])) this->tree_kind = kinds[i];
			}
			y += (kinds.size() + 2) / 3 * 34 + 6;
			this->Paragraph(x, y, width, Format("Hold the left button and drag over the land. One tree costs %s, and twice as much where trees stand already. Councils like trees.", FormatMoney(this->world->ConstructionPrice(rules::TREE_PRICE)).c_str()), 15, INK_DIM);
			break;
		}
		case Tool::BuyLand:
			this->Paragraph(x, y, width, Format("Drag over the land to buy it, for %s for each square of 16 m. Nobody else can build there. Drag with Ctrl to sell it for a fifth of the price.", FormatMoney(this->world->ConstructionPrice(rules::PLOT_PRICE)).c_str()), 15, INK_DIM);
			break;
		case Tool::Sign: {
			this->Paragraph(x, y, width, "Click on the land to place a sign, or click a sign to change it.", 15, INK_DIM);
			auto sign = this->world->Signs().find(this->selected_sign);
			if (sign == this->world->Signs().end()) break;
			std::string text = sign->second.text;
			if (this->TextField({x, y, width - 100, 30}, "Text of the sign", text)) this->Do(ChangeSign{this->selected_sign, text}, text.empty() ? "The sign is gone." : "The sign is changed.");
			if (this->Button({x + width - 94, y, 94, 30}, "Remove")) this->Do(ChangeSign{this->selected_sign, ""});
			y += 40;
			break;
		}
		case Tool::Headquarters:
			this->Paragraph(x, y, width, this->world->GetCompany(this->me).headquarters == INVALID_ID ? "Click where the building must stand. The first time is free." : "Click the new place. Moving costs 1% of the value of the company.", 15, INK_DIM);
			break;
		case Tool::Industry: {
			const std::vector<IndustryKind> kinds = this->IndustriesToBuild();
			if (kinds.empty()) break;
			if (std::find(kinds.begin(), kinds.end(), this->industry_kind) == kinds.end()) this->industry_kind = kinds[0];
			for (size_t i = 0; i < kinds.size(); i++) {
				const double w = (width - 6) / 2;
				if (this->Button({x + (i % 2) * (w + 6), y + static_cast<double>(i / 2) * 33, w, 28}, GetIndustrySpec(kinds[i]).name, kinds[i] == this->industry_kind)) this->industry_kind = kinds[i];
			}
			y += (kinds.size() + 1) / 2 * 33 + 6;
			const IndustrySpec &spec = GetIndustrySpec(this->industry_kind);
			std::string in, out;
			for (const auto &i : spec.inputs) in += (in.empty() ? "Needs " : ", ") + std::string(GetCargoSpec(i.cargo).name);
			for (const auto &o : spec.outputs) out += (out.empty() ? "Makes " : ", ") + std::string(GetCargoSpec(o.cargo).name);
			for (const auto &i : spec.inputs) if (i.result != CargoType::End && out.find(GetCargoSpec(i.result).name) == std::string::npos) out += (out.empty() ? "Makes " : ", ") + std::string(GetCargoSpec(i.result).name);
			const std::string price = FormatMoney(creative ? 0 : IndustryPrice(*this->world, this->industry_kind));
			this->Paragraph(x, y, width, (in.empty() ? "" : in + ". ") + (out.empty() ? "" : out + ". ") + "It costs " + price + ".", 15, INK);
			if (spec.IsRaw() && this->world->Settings().raw_industries == RawIndustryFunding::Prospect) {
				if (this->Button({x, y, width, 32}, "Search for a place")) {
					this->Do(ProspectIndustry{this->industry_kind}, [this](const CommandResult &result) {
						this->Report(result, (result.id == INVALID_ID ? "Nothing was found. The search cost " : "Found! It cost ") + FormatMoney(result.cost) + ".");
					});
				}
				y += 40;
			} else {
				this->Paragraph(x, y, width, "Click a place on the land.", 15, INK_DIM);
			}
			break;
		}
		case Tool::Town: {
			static const char *const LAYOUTS[] = {"Winding", "Open", "Small blocks", "Large blocks"};
			static constexpr int SIZES[] = {3, 19, 35};
			this->Text(x, y + 6, "Name", 15, INK_DIM);
			if (this->town_seed.name.empty()) this->town_seed.name = MakeTownName(this->new_settings.town_names, std::random_device()());
			(void)this->TextField({x + 70, y, width - 170, 30}, "Name of the town", this->town_seed.name);
			if (this->Button({x + width - 94, y, 94, 30}, "Another")) this->town_seed.name = MakeTownName(this->new_settings.town_names, std::random_device()());
			y += 38;
			for (int i = 0; i < 3; i++) {
				const double w = (width - 18) / 4;
				if (this->Button({x + i * (w + 6), y, w, 28}, i == 0 ? "Small" : i == 1 ? "Medium" : "Large", this->town_seed.size == SIZES[i], i < 2 || creative)) this->town_seed.size = SIZES[i];
				if (i == 2 && this->Button({x + 3 * (w + 6), y, w, 28}, "City", this->town_seed.city)) this->town_seed.city = !this->town_seed.city;
			}
			y += 34;
			for (int i = 0; i < 4; i++) {
				const double w = (width - 18) / 4;
				if (this->Button({x + i * (w + 6), y, w, 28}, LAYOUTS[i], static_cast<int>(this->town_seed.layout) == i, creative || this->world->Settings().found_towns == TownFounding::AnyLayout)) this->town_seed.layout = static_cast<TownLayout>(i);
			}
			y += 38;
			this->Paragraph(x, y, width, "Click the middle of the new town. It costs " + FormatMoney(creative ? 0 : this->world->ConstructionPrice(FoundTownPrice(this->town_seed.size, this->town_seed.city))) + ".", 15, INK_DIM);
			break;
		}
		case Tool::House: {
			const size_t count = CountHouseSpecs();
			auto move = [&](size_t by) { do { this->house_type = static_cast<uint8_t>((this->house_type + by) % count); } while (GetHouseSpec(this->house_type).special == HouseSpec::Special::Statue); };
			if (this->Button({x, y, 30, 30}, "<")) move(count - 1);
			this->buttons.back().label = "House before";
			if (this->Button({x + width - 30, y, 30, 30}, ">")) move(1);
			this->buttons.back().label = "House next";
			const HouseSpec &spec = GetHouseSpec(this->house_type);
			this->Text(x + width / 2, y + 8, spec.name, 16, INK, wi::font::WIFALIGN_CENTER);
			this->Text(x + width / 2, y + 26, Format("%u people, %.0f m high", spec.population, spec.height), 13, INK_DIM, wi::font::WIFALIGN_CENTER);
			y += 44;
			this->Paragraph(x, y, width, "Click a place beside a street. The house faces it.", 15, INK_DIM);
			break;
		}
		default:
			this->Paragraph(x, y, width, "Choose what to do. Every button shows its name when the mouse is on it.", 15, INK_DIM);
			break;
	}
}

uint32_t Game::FindSign(double x, double y) const
{
	for (const auto &[id, s] : this->world->Signs()) {
		const std::optional<Vec2> at = this->ToScreen({s.pos.x, this->world->Ground().HeightAt(s.pos) + 6, s.pos.z});
		if (at.has_value() && std::abs(at->x - x) < 50 && y < at->z + 4 && y > at->z - 28) return id;
	}
	return INVALID_ID;
}

/** Let the player type the text of a sign. */
void Game::WriteSign(uint32_t sign)
{
	this->selected_sign = sign;
	this->side_panel = SidePanel::Land;
	this->field = "Text of the sign";
	const std::string &text = this->world->Signs().at(sign).text;
	this->field_text = text == "Sign" ? "" : text;
}

void Game::UpdateLandTool()
{
	if (this->input.IsPressed(wi::input::KEYBOARD_BUTTON_ESCAPE)) {
		if (this->box_start.has_value()) this->box_start.reset(); else this->tool = Tool::Select;
		return;
	}
	this->land_error.clear();
	if (this->mouse_on_ui || !this->cursor.has_value()) {
		if (!this->input.left) this->box_start.reset();
		return;
	}
	const Vec2 at = this->cursor->Flat();
	const double heading = std::round(-this->view.yaw / (PI / 12)) * (PI / 12);
	if (this->tool == Tool::TramTracks) {
		if (this->left_pressed) this->tram_road = INVALID_ID;
		const RoadID id = this->world->Roads().Closest(at, 10).road;
		if (!this->input.left || id == INVALID_ID || id == this->tram_road) return;
		this->tram_road = id;
		const bool lay = !this->input.IsHeld(wi::input::KEYBOARD_BUTTON_LCONTROL) && !this->input.IsHeld(wi::input::KEYBOARD_BUTTON_RCONTROL);
		if (this->world->Roads().Get(id)->tram != lay) this->Do(SetTramTracks{id, lay}, lay ? "Tram tracks laid for" : "Tram tracks removed for");
		return;
	}
	if (this->tool == Tool::Trees || this->tool == Tool::BuyLand) {
		if (this->left_pressed) this->box_start = at;
		if (this->input.left || !this->box_start.has_value()) return;
		const Vec2 from = *this->box_start;
		this->box_start.reset();
		if (this->tool == Tool::Trees) {
			this->Do(PlantTrees{from, at, this->tree_kind}, "Trees planted for");
		} else if (this->input.IsHeld(wi::input::KEYBOARD_BUTTON_LCONTROL) || this->input.IsHeld(wi::input::KEYBOARD_BUTTON_RCONTROL)) {
			this->Do(SellLand{from, at}, [this](const CommandResult &result) { this->Report(result, "Land sold for " + FormatMoney(-result.cost) + "."); });
		} else {
			this->Do(BuyLand{from, at}, "Land bought for");
		}
		return;
	}
	if (this->tool == Tool::Industry) this->land_error = CheckIndustrySite(*this->world, this->industry_kind, at, heading, this->me);
	if (!this->left_pressed) return;
	switch (this->tool) {
		case Tool::Sign: {
			this->selected_sign = this->FindSign(this->input.x, this->input.y);
			if (this->selected_sign == INVALID_ID) {
				this->Do(PlaceSign{at, "Sign"}, [this](const CommandResult &result) {
					if (!result.Succeeded()) return this->Say(result.error, true);
					this->WriteSign(result.id);
				});
			} else {
				this->WriteSign(this->selected_sign);
			}
			break;
		}
		case Tool::Headquarters: {
			this->Do(BuildHeadquarters{at, heading}, [this](const CommandResult &result) {
				this->Report(result, result.cost == 0 ? "The headquarters opens its doors." : "The headquarters moves for");
				if (result.Succeeded()) this->tool = Tool::Select;
			});
			break;
		}
		case Tool::Industry:
			this->Do(BuildIndustry{this->industry_kind, at, heading}, "Built for");
			break;
		case Tool::Town: {
			this->town_seed.centre = at;
			this->Do(BuildTown{this->town_seed}, [this](const CommandResult &result) {
				this->Report(result, "Founded for");
				if (result.Succeeded()) this->town_seed.name.clear();
			});
			break;
		}
		case Tool::House:
			this->Do(PlaceHouse{this->house_type, at}, "The house is placed.");
			break;
		default: break;
	}
}

/** Direction and use of a road that is selected. */
void Game::SelectedRoadPanel(double x, double &y, double width)
{
	const Road road = *this->world->Roads().Get(this->selected_road);
	const bool street = road.town != INVALID_ID && this->world->Towns().contains(road.town);
	this->Text(x, y, street ? "Street of " + this->world->Towns().at(road.town).name : std::string("Road"), 21, INK);
	y += 32;
	this->Text(x, y, Format("%.0f m long", road.Length()) + (street ? "" : road.owner == 0 ? ", belongs to nobody" : ", belongs to " + this->world->GetCompany(road.owner).name), 15, INK_DIM);
	y += 24;
	if (auto works = this->world->RoadWorks().find(this->selected_road); works != this->world->RoadWorks().end()) this->Paragraph(x, y, width, "Road works until " + this->DateText(works->second) + ". Nobody can drive here.", 15, INK_BAD);
	if (!street) {
		static const char *const NAMES[] = {"One way back", "Both ways", "One way"};
		const double w = (width - 12) / 3;
		for (int8_t way = -1; way <= 1; way++) {
			if (!this->Button({x + (way + 1) * (w + 6), y, w, 30}, NAMES[way + 1], road.one_way == way) || road.one_way == way) continue;
			this->Do(SetRoadDirection{this->selected_road, way}, "The arrows on the road show the direction.");
		}
		y += 40;
	}
	if (this->Button({x + 90, y, width - 90, 36}, road.tram ? "Take the tram tracks out" : "Lay tram tracks", false, road.one_way == 0)) this->Do(SetTramTracks{this->selected_road, !road.tram}, road.tram ? "Tram tracks removed for" : "Tram tracks laid for");
	if (this->IconButton({x, y, 82, 36}, Icon::Demolish, "Demolish road")) this->Do(DemolishRoad{this->selected_road}, "Road removed for");
	y += 48;
}

} // namespace rf
