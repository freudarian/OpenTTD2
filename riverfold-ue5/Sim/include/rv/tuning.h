// Riverfold: the numbers of cargo, industries and money in one place, each with its reason. All chosen for Riverfold.
//
// Everything hangs on one line that a new player can build: 5 km of railway from a coal mine to a power station, with
// three trains at 60 km/h. A year lasts 15 minutes, so each train makes a little more than one round trip in a year.
// The line costs about 6 million and should give back the loan in four to six years. The test "firstline" checks this.
#pragma once
#include <cstdint>

namespace rv::tune {

/* Time. */
constexpr int DAY_TICKS = 50;             ///< 2.5 seconds, so a year takes 15 minutes at normal speed.
constexpr int WORK_TICKS = 100;           ///< An industry works in small steps of two days. Often enough to look steady, rare enough for a thousand of them.
constexpr int MONTH_TICKS = 1522;         ///< A month of average length.
constexpr int LEAVE_TICKS = 200;          ///< The time of leaving is kept to 10 seconds, so that loads can be joined without changing what they earn.

/* Payment. Prices for each kind are in cargo.cpp. */
constexpr int LATE_SLOW = 600;            ///< Of the price is lost for each time the fair duration, in thousandths, while less than half of it too late...
constexpr int LATE_FAST = 1200;           ///< ...and after that. So the first delay hurts little, and a long one much.
constexpr int LATE_LEAST = 120;           ///< It never becomes less than this, in thousandths.

/* Industries. */
constexpr int LAND_FOR_ONE = 4;           ///< Square kilometres for each industry at the normal number. 256 on the largest map, about 2 km apart.
constexpr int STOCK_DAYS = 45;            ///< A store holds the work of this many days: enough to wait for the next train.
constexpr int DRAIN_DAYS = 30;            ///< A factory gives its stock away in about this time.
constexpr int EXTRA_TAKE = 125;           ///< A station takes a little more than its share, in thousandths, so that a full store becomes empty again.
constexpr int SMOOTH_MONTHS = 6;          ///< A producer changes about twice in a year...
constexpr int LIVELY_MONTHS = 4;
constexpr int SMOOTH_LEAST = 50, SMOOTH_MORE = 100; ///< ...by 5 to 15%. A served one doubles in about ten years, one alone loses half in about twelve.
constexpr int BIG_MONTHS = 300;           ///< A big change once in 25 years for each place: one or two in a year on a large map.
constexpr int LIVELY_BIG_MONTHS = 100;
constexpr int BIG_LEAST = 300, BIG_MORE = 300;
constexpr int UP_LEAST = 35, UP_SERVED = 45; ///< Per cent chance that a change is growth: without transport, and what full service adds.
constexpr int GOOD_SHARE = 50;            ///< Per cent carried that counts as good service.
constexpr int SAFE_LEVEL = 400;           ///< With good service production does not fall below this, in thousandths of the start.
constexpr int MOST_LEVEL = 4000;
constexpr int WARN_LEVEL = 250, CLOSE_LEVEL = 150; ///< Little left: first a warning, then the end.
constexpr int WARN_MONTHS = 12;           ///< Time between the warning and the end: enough to build a line.
constexpr int UNUSED_MONTHS = 96;         ///< A factory without supplies gets a warning after this time.
constexpr int UNUSED_CLOSE = 48;          ///< After the warning time, one in so many closes each month.
constexpr int OPEN_MONTHS = 4;            ///< When there are too few, a new one comes after about this time...
constexpr int OPEN_MORE = 6;              ///< ...and one more at the same time for each so many that are missing.
constexpr int BUILD_DAYS = 240;           ///< Building a new one.
constexpr int AWAKE_DAYS = 90;            ///< Without transport an industry falls silent after this time.
constexpr int64_t FOUND_SEARCH = 700000000; ///< 7 million for a search. More than a first line.
constexpr int SEARCH_CHANCE = 55;         ///< Per cent of the searches that find something.

/* Trees around a lumber works. */
constexpr int TREES_EACH = 2;             ///< Trees for one unit of planks.
constexpr double TREES_AROUND = 330;       ///< Metres: about 1,000 trees in a dense wood.
constexpr int TREES_BACK = 40;            ///< One in so many of the missing trees grows back in a year, if some are left.

/* Companies. */
constexpr int64_t LOAN_STEP = 25000000;   ///< 250,000.
constexpr int DEBT_EXTRA = 400;           ///< Extra interest on debt, in hundredths of a per cent.
constexpr int WARN_DEBT[3] = {3, 6, 9};   ///< Months in debt until each warning.
constexpr int SALE_DEBT = 12, CLOSE_DEBT = 15; ///< Months until the company is for sale, and until it ends. A year is enough to turn a line around.
constexpr int HEALTHY_PRICE = 200;        ///< Per cent of its worth for a company that does well...
constexpr int HEALTHY_YEARS = 3;          ///< ...plus its profit of so many years.
constexpr int64_t STATION_MONTH = 60000;  ///< 600 for each part of a station.
constexpr int64_t TRACK_MONTH = 25, ROAD_MONTH = 12, CANAL_MONTH = 40; ///< For each metre, in cents. 5 km of track: 15,000 in a year.
constexpr int64_t SIGNAL_MONTH = 1500, AIRPORT_MONTH = 2500000;
constexpr int NETWORK_DOUBLE = 200000;    ///< Metres (or 100 signals, or one airport for each 20 km) where each piece costs twice as much.
constexpr int64_t HEAD_COST = 15000000;   ///< The first office: 150,000.
constexpr int HEAD_MOVE = 1;              ///< Per cent of the value of the company.
constexpr int HEAD_PEOPLE[5] = {12, 30, 70, 150, 320}; ///< People in a month at each size. Mail is a quarter.
constexpr int HEAD_RATING[4] = {200, 400, 600, 800};   ///< Performance for the next size.

/* Good and bad times. */
constexpr int COSTS_RISE = 2000, PAYMENT_RISE = 1400;  ///< In a month, in millionths: 2.4% and 1.7% in a year. In 100 years costs become 11 times as high, payments 5 times.
constexpr int RISE_YEARS = 100;
constexpr int RECESSION_MONTHS = 180;     ///< About once in 15 years.
constexpr int RECESSION_LEAST = 6, RECESSION_MORE = 13; ///< 6 to 18 months.
constexpr int RECESSION_WORK = 500;       ///< Thousandths that are still made.

/* Subsidies. */
constexpr int OFFER_MONTHS = 5;           ///< A new offer about twice in a year.
constexpr int OFFERS = 6;                 ///< At most so many open at once: a list that can be read.
constexpr int OFFER_DAYS = 365;
constexpr int OFFER_NEAR = 2500, OFFER_FAR = 16000; ///< Metres. Near enough to be built within the time.

} // namespace rv::tune
